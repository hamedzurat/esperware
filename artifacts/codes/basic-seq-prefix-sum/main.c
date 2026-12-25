// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64u
#define PREFIX_CAPACITY 65
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define SEED_SHIFT 16u
#define SEED_ARGC_MULTIPLIER 29u
#define VALUE_MASK 0xffu
#define EXIT_CODE_MASK 0x7fu
#define AIRTIME_WINDOW_SIZE 8u

/*
 * Returns a checksum of the inclusive prefix sums mixed with their indices.
 */
uint64_t prefix_inclusive_index(const uint32_t *values, size_t count) {
  uint64_t prefix_sums[VALUE_COUNT];
  uint64_t running_sum = 0u;

  for (size_t i = 0; i < count; ++i) {
    running_sum += values[i];
    prefix_sums[i] = running_sum;
  }

  uint64_t checksum = 0u;

  for (size_t i = 0; i < count; ++i) {
    checksum ^= prefix_sums[i] + (uint64_t)i;
  }

  return checksum;
}

/*
 * Returns the XOR of the exclusive prefix sum at the end and at the midpoint.
 */
uint64_t prefix_exclusive_index(const uint32_t *values, size_t count) {
  uint64_t prefix_sums[PREFIX_CAPACITY];

  prefix_sums[0] = 0u;

  for (size_t i = 0; i < count; ++i) {
    prefix_sums[i + 1u] = prefix_sums[i] + values[i];
  }

  return prefix_sums[count] ^ prefix_sums[count / 2u];
}

/*
 * Returns the sum of the values after an in-place prefix sum done with a
 * pointer walk.
 */
uint64_t prefix_inplace_pointer(const uint32_t *values, size_t count) {
  uint64_t sums[VALUE_COUNT];

  for (size_t i = 0; i < count; ++i) {
    sums[i] = values[i];
  }

  if (count > 1u) {
    uint64_t *pointer = sums + 1u;
    uint64_t *end_pointer = sums + count;

    while (pointer != end_pointer) {
      *pointer += *(pointer - 1u);
      ++pointer;
    }
  }

  uint64_t total_sum = 0u;

  for (size_t i = 0; i < count; ++i) {
    total_sum += sums[i];
  }

  return total_sum;
}

/*
 * Returns a checksum of the prefix sums, computed four values per loop
 * iteration.
 */
uint64_t prefix_unrolled_by_four(const uint32_t *values, size_t count) {
  uint64_t prefix_sums[VALUE_COUNT];
  uint64_t running_sum = 0u;
  size_t i = 0;

  for (; i + 3u < count; i += 4u) {
    uint64_t first_sum = running_sum + values[i];
    uint64_t second_sum = first_sum + values[i + 1u];
    uint64_t third_sum = second_sum + values[i + 2u];
    uint64_t fourth_sum = third_sum + values[i + 3u];

    prefix_sums[i] = first_sum;
    prefix_sums[i + 1u] = second_sum;
    prefix_sums[i + 2u] = third_sum;
    prefix_sums[i + 3u] = fourth_sum;
    running_sum = fourth_sum;
  }

  for (; i < count; ++i) {
    running_sum += values[i];
    prefix_sums[i] = running_sum;
  }

  uint64_t checksum = 0u;

  for (size_t k = 0; k < count; ++k) {
    checksum = checksum * 31u + prefix_sums[k];
  }

  return checksum;
}

/*
 * Returns a checksum of the suffix sums, each shifted left by its index
 * modulo 8.
 */
uint64_t prefix_suffix_reverse(const uint32_t *values, size_t count) {
  uint64_t suffix_sums[VALUE_COUNT];
  uint64_t running_sum = 0u;

  for (size_t i = count; i > 0u; --i) {
    running_sum += values[i - 1u];
    suffix_sums[i - 1u] = running_sum;
  }

  uint64_t checksum = 0u;

  for (size_t i = 0; i < count; ++i) {
    checksum ^= suffix_sums[i] << (i & 0x7u);
  }

  return checksum;
}

/*
 * Returns the sum of the inclusive prefix sums computed with a Hillis-Steele
 * scan.
 */
uint64_t prefix_hillis_steele_scan(const uint32_t *values, size_t count) {
  uint64_t first_sums[VALUE_COUNT];
  uint64_t second_sums[VALUE_COUNT];
  uint64_t *source_sums = first_sums;
  uint64_t *destination_sums = second_sums;

  for (size_t i = 0; i < count; ++i) {
    source_sums[i] = values[i];
  }

  for (size_t step = 1u; step < count; step <<= 1u) {
    for (size_t i = 0; i < count; ++i) {
      if (i >= step) {
        destination_sums[i] = source_sums[i] + source_sums[i - step];
      } else {
        destination_sums[i] = source_sums[i];
      }
    }

    uint64_t *swap_sums = source_sums;

    source_sums = destination_sums;
    destination_sums = swap_sums;
  }

  uint64_t checksum = 0u;

  for (size_t i = 0; i < count; ++i) {
    checksum += source_sums[i];
  }

  return checksum;
}

/*
 * Returns a checksum of the exclusive prefix sums computed with a Blelloch
 * upsweep and downsweep.
 */
uint64_t prefix_blelloch_upsweep_downsweep(const uint32_t *values,
                                           size_t count) {
  uint64_t sums[VALUE_COUNT];
  size_t padded_count = 1u;

  while (padded_count < count && padded_count < VALUE_COUNT) {
    padded_count <<= 1u;
  }

  for (size_t i = 0; i < padded_count; ++i) {
    sums[i] = i < count ? values[i] : 0u;
  }

  for (size_t stride = 1u; stride < padded_count; stride <<= 1u) {
    size_t step = stride << 1u;

    for (size_t i = step - 1u; i < padded_count; i += step) {
      sums[i] += sums[i - stride];
    }
  }

  uint64_t total_sum = sums[padded_count - 1u];

  sums[padded_count - 1u] = 0u;

  for (size_t stride = padded_count >> 1u; stride > 0u; stride >>= 1u) {
    size_t step = stride << 1u;

    for (size_t i = step - 1u; i < padded_count; i += step) {
      uint64_t left_sum = sums[i - stride];

      sums[i - stride] = sums[i];
      sums[i] += left_sum;
    }
  }

  uint64_t checksum = total_sum;

  for (size_t i = 0; i < count; ++i) {
    checksum ^= sums[i] * 17u + (uint64_t)i;
  }

  return checksum;
}

/*
 * Returns the sum of Fenwick tree prefix queries at every third index.
 */
uint64_t prefix_fenwick_build_query(const uint32_t *values, size_t count) {
  uint64_t fenwick_tree[PREFIX_CAPACITY];

  for (size_t i = 0; i <= count; ++i) {
    fenwick_tree[i] = 0u;
  }

  for (size_t i = 0; i < count; ++i) {
    // Each step moves to the next tree node by adding the lowest set bit.
    for (size_t fenwick_index = i + 1u; fenwick_index <= count;
         fenwick_index += fenwick_index & (0u - fenwick_index)) {
      fenwick_tree[fenwick_index] += values[i];
    }
  }

  uint64_t total_sum = 0u;

  for (size_t query_index = 1u; query_index <= count; query_index += 3u) {
    uint64_t sum = 0u;

    for (size_t fenwick_index = query_index; fenwick_index > 0u;
         fenwick_index -= fenwick_index & (0u - fenwick_index)) {
      sum += fenwick_tree[fenwick_index];
    }

    total_sum += sum;
  }

  return total_sum;
}

/*
 * Returns a checksum of the values rebuilt from their first differences.
 * Returns 0 when the count is 0.
 */
uint64_t prefix_difference_roundtrip(const uint32_t *values, size_t count) {
  uint64_t differences[VALUE_COUNT];

  if (count == 0u) {
    return 0u;
  }

  differences[0] = values[0];

  for (size_t i = 1u; i < count; ++i) {
    differences[i] = (uint64_t)values[i] - (uint64_t)values[i - 1u];
  }

  uint64_t running_sum = 0u;
  uint64_t checksum = 0u;

  for (size_t i = 0; i < count; ++i) {
    running_sum += differences[i];
    checksum ^= running_sum + (uint64_t)(i * 7u);
  }

  return checksum;
}

/*
 * Returns the sum of range sums over ranges that start at even indices.
 */
uint64_t prefix_range_queries_sum(const uint32_t *values, size_t count) {
  uint64_t prefix_sums[PREFIX_CAPACITY];

  prefix_sums[0] = 0u;

  for (size_t i = 0; i < count; ++i) {
    prefix_sums[i + 1u] = prefix_sums[i] + values[i];
  }

  uint64_t total_sum = 0u;

  for (size_t i = 0; i + 5u <= count; i += 2u) {
    size_t range_length = 1u + ((values[i] + i) % (count - i));

    total_sum += prefix_sums[i + range_length] - prefix_sums[i];
  }

  return total_sum;
}

/*
 * Returns the sum of XORs between prefix XORs that are four indices apart.
 */
uint64_t prefix_xor_scan(const uint32_t *values, size_t count) {
  uint32_t prefix_xors[VALUE_COUNT];
  uint32_t running_xor = 0u;

  for (size_t i = 0; i < count; ++i) {
    running_xor ^= values[i];
    prefix_xors[i] = running_xor;
  }

  uint64_t checksum = 0u;

  for (size_t i = 0; i + 4u < count; ++i) {
    checksum += prefix_xors[i + 4u] ^ prefix_xors[i];
  }

  return checksum;
}

/*
 * Returns a checksum of running sums that restart at each segment head.
 */
uint64_t prefix_segmented_reset(const uint32_t *values, size_t count) {
  uint64_t sums[VALUE_COUNT];
  uint64_t running_sum = 0u;

  for (size_t i = 0; i < count; ++i) {
    uint32_t is_segment_head = (values[i] & 0x7u) == 0u ? 1u : 0u;

    running_sum =
        is_segment_head ? (uint64_t)values[i] : (running_sum + values[i]);
    sums[i] = running_sum;
  }

  uint64_t checksum = 0u;

  for (size_t i = 0; i < count; ++i) {
    checksum = (checksum << 1u) ^ sums[i];
  }

  return checksum;
}

/*
 * Returns the largest sum of window_size consecutive values, using prefix sums.
 * Returns 0 when window_size is 0, larger than count, or count does not fit the
 * prefix buffer.
 */
uint64_t maximum_fixed_window_sum(const uint32_t *values, size_t count,
                                  size_t window_size) {
  uint64_t prefix_sums[PREFIX_CAPACITY];

  if (window_size == 0u || window_size > count || count >= PREFIX_CAPACITY) {
    return 0u;
  }

  prefix_sums[0] = 0u;

  for (size_t i = 0; i < count; ++i) {
    prefix_sums[i + 1u] = prefix_sums[i] + values[i];
  }

  uint64_t best_window_sum = 0u;

  for (size_t end_index = window_size; end_index <= count; ++end_index) {
    uint64_t window_sum =
        prefix_sums[end_index] - prefix_sums[end_index - window_size];

    if (window_sum > best_window_sum) {
      best_window_sum = window_sum;
    }
  }

  return best_window_sum;
}

/*
 * Runs every prefix sum variant on the same generated values.
 * Returns an exit code derived from the accumulated checksums and the first
 * argument byte.
 */
int main(int argc, char **argv) {
  uint32_t values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    values[i] = (seed >> SEED_SHIFT) & VALUE_MASK;
  }

  uint64_t accumulator = 0u;

  accumulator += prefix_inclusive_index(values, VALUE_COUNT);
  accumulator += prefix_exclusive_index(values, VALUE_COUNT);
  accumulator += prefix_inplace_pointer(values, VALUE_COUNT);
  accumulator += prefix_unrolled_by_four(values, VALUE_COUNT);
  accumulator += prefix_suffix_reverse(values, VALUE_COUNT);
  accumulator += prefix_hillis_steele_scan(values, VALUE_COUNT);
  accumulator += prefix_blelloch_upsweep_downsweep(values, VALUE_COUNT);
  accumulator += prefix_fenwick_build_query(values, VALUE_COUNT);
  accumulator += prefix_difference_roundtrip(values, VALUE_COUNT);
  accumulator += prefix_range_queries_sum(values, VALUE_COUNT);
  accumulator += prefix_xor_scan(values, VALUE_COUNT);
  accumulator += prefix_segmented_reset(values, VALUE_COUNT);
  accumulator +=
      maximum_fixed_window_sum(values, VALUE_COUNT, AIRTIME_WINDOW_SIZE);

  return (int)((accumulator + (uint64_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
