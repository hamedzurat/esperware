// @esw loop array static_local bits
#include <stddef.h>
#include <stdint.h>

#define SEED_MULTIPLIER 0x45d9f3bu
#define MIXING_CONSTANT 0xa5a55a5au
#define EXIT_CODE_MASK 0x7fu

/*
 * Counts the set bits by shifting the value right one bit at a time.
 * Returns the number of set bits.
 */
uint32_t popcount_shift_loop(uint32_t value) {
  uint32_t set_bit_count = 0;

  while (value != 0u) {
    set_bit_count += value & 1u;
    value >>= 1;
  }

  return set_bit_count;
}

/*
 * Counts the set bits by testing each of the 32 bit positions.
 * Returns the number of set bits.
 */
uint32_t popcount_fixed_32_loop(uint32_t value) {
  uint32_t set_bit_count = 0;

  for (unsigned i = 0; i < 32u; ++i) {
    set_bit_count += (value >> i) & 1u;
  }

  return set_bit_count;
}

/*
 * Counts the set bits by clearing the lowest set bit on each step (Kernighan's
 * method). Returns the number of set bits.
 */
uint32_t popcount_kernighan(uint32_t value) {
  uint32_t set_bit_count = 0;

  while (value != 0u) {
    value &= value - 1u;
    ++set_bit_count;
  }

  return set_bit_count;
}

/*
 * Counts the set bits of a 32-bit value with SWAR bit-parallel arithmetic.
 * Returns the number of set bits.
 */
uint32_t popcount_swar_32(uint32_t value) {
  value -= (value >> 1) & 0x55555555u;
  value = (value & 0x33333333u) + ((value >> 2) & 0x33333333u);
  value = (value + (value >> 4)) & 0x0f0f0f0fu;

  return (value * 0x01010101u) >> 24;
}

/*
 * Counts the set bits of a 64-bit value with SWAR bit-parallel arithmetic.
 * Returns the number of set bits.
 */
uint32_t popcount_swar_64(uint64_t value) {
  value -= (value >> 1) & 0x5555555555555555ULL;
  value =
      (value & 0x3333333333333333ULL) + ((value >> 2) & 0x3333333333333333ULL);
  value = (value + (value >> 4)) & 0x0f0f0f0f0f0f0f0fULL;

  return (uint32_t)((value * 0x0101010101010101ULL) >> 56);
}

/*
 * Counts the set bits one nibble at a time with a 16-entry lookup table.
 * Returns the number of set bits.
 */
uint32_t popcount_nibble_lookup_table(uint32_t value) {
  static const uint8_t nibble_lookup_table[16] = {0, 1, 1, 2, 1, 2, 2, 3,
                                                  1, 2, 2, 3, 2, 3, 3, 4};
  uint32_t set_bit_count = 0;

  for (unsigned i = 0; i < 8u; ++i) {
    set_bit_count += nibble_lookup_table[value & 0x0fu];
    value >>= 4;
  }

  return set_bit_count;
}

/*
 * Counts the set bits one nibble at a time, reading the counts from one packed
 * 64-bit constant. Returns the number of set bits.
 */
uint32_t popcount_packed_nibble_lookup_table(uint32_t value) {
  const uint64_t packed_nibble_counts = 0x4332322132212110ULL;
  uint32_t set_bit_count = 0;

  for (unsigned i = 0; i < 8u; ++i) {
    set_bit_count +=
        (uint32_t)((packed_nibble_counts >> ((value & 0x0fu) * 4u)) & 0x0fu);
    value >>= 4;
  }

  return set_bit_count;
}

/*
 * Counts the set bits one byte at a time with a 256-entry lookup table.
 * Returns the number of set bits.
 */
uint32_t popcount_byte_lookup_table(uint32_t value) {
  static const uint8_t byte_lookup_table[256] = {
      0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 1, 2, 2, 3, 2, 3, 3, 4,
      2, 3, 3, 4, 3, 4, 4, 5, 1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 1, 2, 2, 3, 2, 3, 3, 4,
      2, 3, 3, 4, 3, 4, 4, 5, 2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6,
      4, 5, 5, 6, 5, 6, 6, 7, 1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 2, 3, 3, 4, 3, 4, 4, 5,
      3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6,
      4, 5, 5, 6, 5, 6, 6, 7, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
      4, 5, 5, 6, 5, 6, 6, 7, 5, 6, 6, 7, 6, 7, 7, 8};

  return (uint32_t)byte_lookup_table[value & 0xffu] +
         (uint32_t)byte_lookup_table[(value >> 8) & 0xffu] +
         (uint32_t)byte_lookup_table[(value >> 16) & 0xffu] +
         (uint32_t)byte_lookup_table[(value >> 24) & 0xffu];
}

/*
 * Counts the set bits by summing 3-bit octal groups and reducing modulo 63.
 * Returns the number of set bits.
 */
uint32_t popcount_octal_groups_mod_63(uint32_t value) {
  // 3-bit octal groups fold mod 63 since 2^6 == 1 (mod 63).
  uint32_t octal_group_sums =
      value - ((value >> 1) & 0x5b6db6dbu) - ((value >> 2) & 0x09249249u);

  return ((octal_group_sums + (octal_group_sums >> 3)) & 0xc71c71c7u) % 63u;
}

/*
 * Counts the set bits one nibble at a time, adding the four bit tests in each
 * nibble. Returns the number of set bits.
 */
uint32_t popcount_unrolled_4x(uint32_t value) {
  uint32_t set_bit_count = 0;

  for (unsigned i = 0; i < 8u; ++i) {
    set_bit_count += (value & 1u) + ((value >> 1) & 1u) + ((value >> 2) & 1u) +
                     ((value >> 3) & 1u);
    value >>= 4;
  }

  return set_bit_count;
}

/*
 * Counts the set bits by recursively splitting the low bit_count bits into two
 * halves. Returns the number of set bits.
 */
uint32_t popcount_recursive_split(uint32_t value, unsigned bit_count) {
  if (bit_count <= 1u) {
    return value & 1u;
  }

  unsigned half_bit_count = bit_count / 2u;
  uint32_t low_half_mask = (1u << half_bit_count) - 1u;

  return popcount_recursive_split(value & low_half_mask, half_bit_count) +
         popcount_recursive_split(value >> half_bit_count,
                                  bit_count - half_bit_count);
}

/*
 * Counts the bit positions where two values differ (Hamming distance).
 * Returns the number of differing bits.
 */
uint32_t popcount_hamming_distance(uint32_t first_value,
                                   uint32_t second_value) {
  uint32_t differing_bits = first_value ^ second_value;
  uint32_t difference_count = 0;

  while (differing_bits != 0u) {
    differing_bits &= differing_bits - 1u;
    ++difference_count;
  }

  return difference_count;
}

/*
 * Sums the SWAR popcount of each value in the array.
 * Returns the total number of set bits across all values.
 */
uint32_t popcount_array_sum(const uint32_t *values, size_t value_count) {
  uint32_t total_count = 0;

  for (size_t i = 0; i < value_count; ++i) {
    total_count += popcount_swar_32(values[i]);
  }

  return total_count;
}

/*
 * Encodes a 4-bit nibble as a Hamming(7,4) codeword, with parity bits at
 * positions 1, 2 and 4. Returns the 7-bit codeword (bit 0 is position 1).
 */
uint8_t hamming_7_4_encode_nibble(uint8_t nibble) {
  const uint8_t data_positions[4] = {3u, 5u, 6u, 7u};
  uint8_t codeword = 0u;

  for (uint32_t data_index = 0; data_index < 4u; ++data_index) {
    if (((nibble >> data_index) & 1u) != 0u) {
      codeword |= (uint8_t)(1u << (data_positions[data_index] - 1u));
    }
  }

  for (uint32_t parity_position = 1u; parity_position <= 4u;
       parity_position <<= 1u) {
    uint32_t parity_bit = 0u;

    for (uint32_t position = 1u; position <= 7u; ++position) {
      if ((position & parity_position) != 0u && position != parity_position) {
        parity_bit ^= (codeword >> (position - 1u)) & 1u;
      }
    }

    codeword |= (uint8_t)(parity_bit << (parity_position - 1u));
  }

  return codeword;
}

/*
 * Decodes a 7-bit Hamming(7,4) codeword, correcting one flipped bit found by
 * the syndrome. Returns the recovered 4-bit nibble.
 */
uint8_t hamming_7_4_decode_codeword(uint8_t codeword) {
  const uint8_t data_positions[4] = {3u, 5u, 6u, 7u};
  uint32_t syndrome = 0u;
  uint8_t nibble = 0u;

  for (uint32_t position = 1u; position <= 7u; ++position) {
    if (((codeword >> (position - 1u)) & 1u) != 0u) {
      syndrome ^= position;
    }
  }

  if (syndrome != 0u) {
    codeword ^= (uint8_t)(1u << (syndrome - 1u));
  }

  for (uint32_t data_index = 0; data_index < 4u; ++data_index) {
    nibble |= (uint8_t)(((codeword >> (data_positions[data_index] - 1u)) & 1u)
                        << data_index);
  }

  return nibble;
}

int main(int argc, char **argv) {
  uint32_t value = (uint32_t)argc * SEED_MULTIPLIER + (unsigned char)argv[0][0];
  uint32_t mixed_value = value ^ MIXING_CONSTANT;
  uint64_t combined_value = ((uint64_t)value << 32) | mixed_value;
  uint32_t values[32];

  for (size_t i = 0; i < 32u; ++i) {
    values[i] = value ^ (uint32_t)(i * 0x01010101u);
  }

  uint32_t result_checksum =
      popcount_shift_loop(value) + popcount_fixed_32_loop(value) +
      popcount_kernighan(mixed_value) + popcount_swar_32(value) +
      popcount_swar_64(combined_value) +
      popcount_nibble_lookup_table(mixed_value) +
      popcount_packed_nibble_lookup_table(value) +
      popcount_byte_lookup_table(mixed_value) +
      popcount_octal_groups_mod_63(value) + popcount_unrolled_4x(mixed_value) +
      popcount_recursive_split(value, 32u) +
      popcount_hamming_distance(value, mixed_value) +
      popcount_array_sum(values, 32u);

  uint8_t hamming_codeword =
      hamming_7_4_encode_nibble((uint8_t)(value & 0x0fu));
  uint8_t hamming_recovered_nibble =
      hamming_7_4_decode_codeword((uint8_t)(hamming_codeword ^ 0x10u));

  return (int)((result_checksum ^ hamming_codeword ^ hamming_recovered_nibble) &
               EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
