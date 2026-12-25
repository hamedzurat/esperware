// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define BUCKET_COUNT 256
#define BYTE_MASK 0xffu
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts values by one byte with a most-significant-digit bucket pass, then
 * recurses into each bucket. Returns nothing.
 */
void postman_sort_msd_bytes(uint32_t *values, uint32_t *scratch,
                            size_t value_count, unsigned shift_bits) {
  if (value_count < 2) {
    return;
  }

  size_t bucket_starts[BUCKET_COUNT + 1] = {0};
  size_t bucket_next_index[BUCKET_COUNT];

  for (size_t i = 0; i < value_count; ++i) {
    ++bucket_starts[((values[i] >> shift_bits) & BYTE_MASK) + 1];
  }

  for (size_t bucket_index = 0; bucket_index < BUCKET_COUNT; ++bucket_index) {
    bucket_starts[bucket_index + 1] += bucket_starts[bucket_index];
    bucket_next_index[bucket_index] = bucket_starts[bucket_index];
  }

  for (size_t i = 0; i < value_count; ++i) {
    scratch[bucket_next_index[(values[i] >> shift_bits) & BYTE_MASK]++] =
        values[i];
  }

  for (size_t i = 0; i < value_count; ++i) {
    values[i] = scratch[i];
  }

  if (shift_bits == 0) {
    return;
  }

  for (size_t bucket_index = 0; bucket_index < BUCKET_COUNT; ++bucket_index) {
    postman_sort_msd_bytes(values + bucket_starts[bucket_index],
                           scratch + bucket_starts[bucket_index],
                           bucket_starts[bucket_index + 1] -
                               bucket_starts[bucket_index],
                           shift_bits - 8);
  }
}

/*
 * Sorts values by one byte in place with the American flag method, then
 * recurses into each bucket. Returns nothing.
 */
void american_flag_sort_bytes(uint32_t *values, size_t value_count,
                              unsigned shift_bits) {
  if (value_count < 2) {
    return;
  }

  size_t bucket_starts[BUCKET_COUNT + 1] = {0};
  size_t bucket_next_index[BUCKET_COUNT];

  for (size_t i = 0; i < value_count; ++i) {
    ++bucket_starts[((values[i] >> shift_bits) & BYTE_MASK) + 1];
  }

  for (size_t bucket_index = 0; bucket_index < BUCKET_COUNT; ++bucket_index) {
    bucket_starts[bucket_index + 1] += bucket_starts[bucket_index];
    bucket_next_index[bucket_index] = bucket_starts[bucket_index];
  }

  for (size_t bucket_index = 0; bucket_index < BUCKET_COUNT; ++bucket_index) {
    while (bucket_next_index[bucket_index] < bucket_starts[bucket_index + 1]) {
      uint32_t current_value = values[bucket_next_index[bucket_index]];
      size_t destination_bucket = (current_value >> shift_bits) & BYTE_MASK;
      if (destination_bucket == bucket_index) {
        ++bucket_next_index[bucket_index];
      } else {
        values[bucket_next_index[bucket_index]] =
            values[bucket_next_index[destination_bucket]];
        values[bucket_next_index[destination_bucket]] = current_value;
        ++bucket_next_index[destination_bucket];
      }
    }
  }

  if (shift_bits == 0) {
    return;
  }

  for (size_t bucket_index = 0; bucket_index < BUCKET_COUNT; ++bucket_index) {
    american_flag_sort_bytes(values + bucket_starts[bucket_index],
                             bucket_starts[bucket_index + 1] -
                                 bucket_starts[bucket_index],
                             shift_bits - 8);
  }
}

/*
 * Partitions values by one bit so that zero-bit values come first, then
 * recurses on each half. Returns nothing.
 */
void radix_exchange_sort_bits(uint32_t *values, size_t value_count,
                              unsigned bit_index) {
  if (value_count < 2) {
    return;
  }

  uint32_t bit_mask = UINT32_C(1) << bit_index;
  size_t low_index = 0;
  size_t high_index = value_count;

  while (low_index < high_index) {
    if ((values[low_index] & bit_mask) == 0) {
      ++low_index;
    } else {
      --high_index;
      uint32_t swapped_value = values[low_index];
      values[low_index] = values[high_index];
      values[high_index] = swapped_value;
    }
  }

  if (bit_index == 0) {
    return;
  }

  radix_exchange_sort_bits(values, low_index, bit_index - 1);
  radix_exchange_sort_bits(values + low_index, value_count - low_index,
                           bit_index - 1);
}

/*
 * Sorts values with four least-significant-digit byte passes, alternating
 * between values and scratch. Returns nothing.
 */
void lsd_radix_sort_bytes(uint32_t *values, uint32_t *scratch,
                          size_t value_count) {
  uint32_t *source_values = values;
  uint32_t *destination_values = scratch;

  for (unsigned shift_bits = 0; shift_bits < 32; shift_bits += 8) {
    size_t bucket_offsets[BUCKET_COUNT] = {0};
    for (size_t i = 0; i < value_count; ++i) {
      ++bucket_offsets[(source_values[i] >> shift_bits) & BYTE_MASK];
    }

    size_t running_total = 0;
    for (size_t bucket_index = 0; bucket_index < BUCKET_COUNT; ++bucket_index) {
      size_t bucket_size = bucket_offsets[bucket_index];
      bucket_offsets[bucket_index] = running_total;
      running_total += bucket_size;
    }

    for (size_t i = 0; i < value_count; ++i) {
      destination_values[bucket_offsets[(source_values[i] >> shift_bits) &
                                        BYTE_MASK]++] = source_values[i];
    }

    uint32_t *swap_buffer = source_values;
    source_values = destination_values;
    destination_values = swap_buffer;
  }
}

/*
 * Sorts the same generated values with four radix variants and digests the
 * results. Returns an exit code derived from the digest and the count of
 * adjacent inversions.
 */
int main(int argc, char **argv) {
  uint32_t msd_values[VALUE_COUNT];
  uint32_t american_flag_values[VALUE_COUNT];
  uint32_t exchange_values[VALUE_COUNT];
  uint32_t lsd_values[VALUE_COUNT];
  uint32_t scratch[VALUE_COUNT];
  uint32_t lcg_state = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    lcg_state = lcg_state * LCG_MULTIPLIER + LCG_INCREMENT;
    msd_values[i] = lcg_state;
    american_flag_values[i] = lcg_state;
    exchange_values[i] = lcg_state;
    lsd_values[i] = lcg_state;
  }

  postman_sort_msd_bytes(msd_values, scratch, VALUE_COUNT, 24);
  american_flag_sort_bytes(american_flag_values, VALUE_COUNT, 24);
  radix_exchange_sort_bits(exchange_values, VALUE_COUNT, 31);
  lsd_radix_sort_bytes(lsd_values, scratch, VALUE_COUNT);

  uint32_t value_digest = 0;
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest = value_digest * DIGEST_MULTIPLIER + msd_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + american_flag_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + exchange_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + lsd_values[i];
  }

  for (size_t i = 0; i + 1 < VALUE_COUNT; ++i) {
    value_digest += (msd_values[i] > msd_values[i + 1]) +
                    (american_flag_values[i] > american_flag_values[i + 1]) +
                    (exchange_values[i] > exchange_values[i + 1]) +
                    (lsd_values[i] > lsd_values[i + 1]);
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
