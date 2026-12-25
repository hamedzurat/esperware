// @esw loop array
#include <stddef.h>
#include <stdint.h>

#define ADLER_MODULUS 65521u
#define MAX_DEFERRED_CHUNK_SIZE 5552u
#define DATA_SIZE 64u
#define SEED_BYTE_STEP 23u
#define EXIT_CODE_MASK 0x7fu

/*
 * Computes Adler-32 by reducing both sums modulo ADLER_MODULUS after every
 * byte. Returns the checksum, with the weighted sum in the high 16 bits.
 */
uint32_t adler32_naive_mod(const uint8_t *data, size_t length) {
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;

  for (size_t i = 0; i < length; ++i) {
    byte_sum = (byte_sum + data[i]) % ADLER_MODULUS;
    weighted_sum = (weighted_sum + byte_sum) % ADLER_MODULUS;
  }

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Computes Adler-32 by walking a byte pointer from start to end, reducing after
 * every byte. Returns the checksum, with the weighted sum in the high 16 bits.
 */
uint32_t adler32_pointer_walk(const uint8_t *data, size_t length) {
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;
  const uint8_t *end_pointer = data + length;

  for (const uint8_t *byte_pointer = data; byte_pointer != end_pointer;
       ++byte_pointer) {
    byte_sum = (byte_sum + *byte_pointer) % ADLER_MODULUS;
    weighted_sum = (weighted_sum + byte_sum) % ADLER_MODULUS;
  }

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Computes Adler-32 by reducing the sums only once per chunk of up to
 * MAX_DEFERRED_CHUNK_SIZE bytes. Returns the checksum, with the weighted sum in
 * the high 16 bits.
 */
uint32_t adler32_deferred_mod(const uint8_t *data, size_t length) {
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;

  while (length > 0u) {
    size_t chunk_length =
        length > MAX_DEFERRED_CHUNK_SIZE ? MAX_DEFERRED_CHUNK_SIZE : length;

    length -= chunk_length;

    for (size_t i = 0; i < chunk_length; ++i) {
      byte_sum += data[i];
      weighted_sum += byte_sum;
    }

    data += chunk_length;
    byte_sum %= ADLER_MODULUS;
    weighted_sum %= ADLER_MODULUS;
  }

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Computes Adler-32 four bytes at a time, reducing the sums every 1024 groups
 * of four bytes. Returns the checksum, with the weighted sum in the high 16
 * bits.
 */
uint32_t adler32_unrolled_by_four(const uint8_t *data, size_t length) {
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;
  size_t i = 0;

  for (; i + 4u <= length; i += 4u) {
    uint32_t first_byte = data[i];
    uint32_t second_byte = data[i + 1u];
    uint32_t third_byte = data[i + 2u];
    uint32_t fourth_byte = data[i + 3u];

    weighted_sum += 4u * byte_sum + 4u * first_byte + 3u * second_byte +
                    2u * third_byte + fourth_byte;
    byte_sum += first_byte + second_byte + third_byte + fourth_byte;

    if ((i & 0xffcu) == 0xffcu) {
      byte_sum %= ADLER_MODULUS;
      weighted_sum %= ADLER_MODULUS;
    }
  }

  for (; i < length; ++i) {
    byte_sum += data[i];
    weighted_sum += byte_sum;
  }

  byte_sum %= ADLER_MODULUS;
  weighted_sum %= ADLER_MODULUS;

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Computes Adler-32 by folding the sums back under ADLER_MODULUS with
 * subtraction after every byte. Returns the checksum, with the weighted sum in
 * the high 16 bits.
 */
uint32_t adler32_subtract_fold(const uint8_t *data, size_t length) {
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;

  for (size_t i = 0; i < length; ++i) {
    byte_sum += data[i];

    if (byte_sum >= ADLER_MODULUS) {
      byte_sum -= ADLER_MODULUS;
    }

    weighted_sum += byte_sum;

    if (weighted_sum >= ADLER_MODULUS) {
      weighted_sum -= ADLER_MODULUS;
    }
  }

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Continues an Adler-32 checksum from previous_checksum over more bytes.
 * Returns the updated checksum, with the weighted sum in the high 16 bits.
 */
uint32_t adler32_chained(uint32_t previous_checksum, const uint8_t *data,
                         size_t length) {
  uint32_t byte_sum = previous_checksum & 0xffffu;
  uint32_t weighted_sum = (previous_checksum >> 16u) & 0xffffu;

  for (size_t i = 0; i < length; ++i) {
    byte_sum = (byte_sum + data[i]) % ADLER_MODULUS;
    weighted_sum = (weighted_sum + byte_sum) % ADLER_MODULUS;
  }

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Combines the Adler-32 checksums of two adjacent blocks into the checksum of
 * their concatenation. Returns the combined checksum, with the weighted sum in
 * the high 16 bits.
 */
uint32_t adler32_combine(uint32_t first_checksum, uint32_t second_checksum,
                         size_t second_length) {
  const uint32_t base = ADLER_MODULUS;
  uint32_t length_remainder = (uint32_t)(second_length % base);
  uint32_t byte_sum = first_checksum & 0xffffu;
  uint32_t weighted_sum =
      (uint32_t)(((uint64_t)length_remainder * (uint64_t)byte_sum) % base);

  byte_sum = byte_sum + (second_checksum & 0xffffu) + base - 1u;
  weighted_sum = weighted_sum + ((first_checksum >> 16u) & 0xffffu) +
                 ((second_checksum >> 16u) & 0xffffu) + base - length_remainder;

  if (byte_sum >= base) {
    byte_sum -= base;
  }

  if (byte_sum >= base) {
    byte_sum -= base;
  }

  if (weighted_sum >= base) {
    weighted_sum -= base;
  }

  if (weighted_sum >= base) {
    weighted_sum -= base;
  }

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Updates an Adler-32 checksum for a sliding window by removing outgoing_byte
 * and adding incoming_byte. Returns the updated checksum, with the weighted sum
 * in the high 16 bits.
 */
uint32_t adler32_rolling_update(uint32_t previous_checksum,
                                uint8_t outgoing_byte, uint8_t incoming_byte,
                                size_t window_size) {
  const uint32_t base = ADLER_MODULUS;
  uint32_t byte_sum = previous_checksum & 0xffffu;
  uint32_t weighted_sum = (previous_checksum >> 16u) & 0xffffu;
  uint32_t window_residue = (uint32_t)(window_size % base);

  byte_sum = (byte_sum + base - outgoing_byte + incoming_byte) % base;
  weighted_sum =
      (weighted_sum + base -
       ((uint32_t)(((uint64_t)window_residue * outgoing_byte) % base)) +
       byte_sum + base - 1u) %
      base;

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Computes Adler-32 while splitting the bytes into even and odd positions.
 * Returns the checksum, with the weighted sum in the high 16 bits.
 */
uint32_t adler32_split_even_odd(const uint8_t *data, size_t length) {
  uint32_t even_byte_sum = 0u;
  uint32_t odd_byte_sum = 0u;
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;

  for (size_t i = 0; i < length; ++i) {
    uint32_t weight = (uint32_t)((length - i) % ADLER_MODULUS);

    if ((i & 1u) == 0u) {
      even_byte_sum += data[i];
      weighted_sum = (weighted_sum + weight * data[i]) % ADLER_MODULUS;
    } else {
      odd_byte_sum += data[i];
      weighted_sum = (weighted_sum + weight * data[i]) % ADLER_MODULUS;
    }
  }

  byte_sum = (byte_sum + even_byte_sum + odd_byte_sum) % ADLER_MODULUS;
  weighted_sum =
      (weighted_sum + (uint32_t)(length % ADLER_MODULUS)) % ADLER_MODULUS;

  return (weighted_sum << 16u) | byte_sum;
}

/*
 * Checks whether the Adler-32 checksum of the data equals expected_checksum.
 * Returns 1 if it matches, otherwise 0.
 */
uint32_t adler32_verify(const uint8_t *data, size_t length,
                        uint32_t expected_checksum) {
  return (uint32_t)(adler32_deferred_mod(data, length) == expected_checksum);
}

/*
 * Computes Adler-32 over every stride-th byte only.
 * Returns the checksum, with the weighted sum in the high 16 bits.
 */
uint32_t adler32_stride(const uint8_t *data, size_t length, size_t stride) {
  uint32_t byte_sum = 1u;
  uint32_t weighted_sum = 0u;

  for (size_t i = 0; i < length; i += stride) {
    byte_sum = (byte_sum + data[i]) % ADLER_MODULUS;
    weighted_sum = (weighted_sum + byte_sum) % ADLER_MODULUS;
  }

  return (weighted_sum << 16u) | byte_sum;
}

int main(int argc, char **argv) {
  uint8_t data[DATA_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < DATA_SIZE; ++i) {
    data[i] = (uint8_t)((seed + (uint32_t)i * SEED_BYTE_STEP) & 0xffu);
  }

  uint32_t naive_checksum = adler32_naive_mod(data, DATA_SIZE);
  uint32_t pointer_walk_checksum = adler32_pointer_walk(data, DATA_SIZE);
  uint32_t deferred_checksum = adler32_deferred_mod(data, DATA_SIZE);
  uint32_t unrolled_checksum = adler32_unrolled_by_four(data, DATA_SIZE);
  uint32_t sub_fold_checksum = adler32_subtract_fold(data, DATA_SIZE);
  uint32_t first_half_checksum = adler32_naive_mod(data, 32u);
  uint32_t second_half_checksum = adler32_naive_mod(data + 32u, 32u);
  uint32_t chained_checksum =
      adler32_chained(first_half_checksum, data + 32u, 32u);
  uint32_t combined_checksum =
      adler32_combine(first_half_checksum, second_half_checksum, 32u);
  uint32_t rolled_checksum =
      adler32_rolling_update(first_half_checksum, data[0], data[32], 32u);
  uint32_t even_odd_checksum = adler32_split_even_odd(data, DATA_SIZE);
  uint32_t is_verified = adler32_verify(data, DATA_SIZE, naive_checksum);
  uint32_t stride_checksum = adler32_stride(data, DATA_SIZE, 2u);
  uint32_t result_checksum = naive_checksum ^ pointer_walk_checksum ^
                             deferred_checksum ^ unrolled_checksum ^
                             sub_fold_checksum ^ chained_checksum ^
                             combined_checksum ^ rolled_checksum ^
                             even_odd_checksum ^ is_verified ^ stride_checksum;

  return (int)((result_checksum ^ (result_checksum >> 16u) ^
                (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
