// @esw loop array bits
#include <stddef.h>
#include <stdint.h>

#define TERNARY_DIGIT_COUNT 6
#define REFLECTIVE_SEQUENCE_SIZE 64

/*
 * Converts a binary number to its Gray code by XORing it with itself shifted
 * right. Returns the Gray code.
 */
uint32_t gray_encode_u32(uint32_t value) { return value ^ (value >> 1u); }

/*
 * Converts a Gray code back to binary by XORing in every higher shifted copy,
 * one shift at a time. Returns the binary value.
 */
uint32_t gray_decode_loop_u32(uint32_t gray_code) {
  uint32_t value = gray_code;

  for (uint32_t mask = gray_code >> 1u; mask != 0u; mask >>= 1u) {
    value ^= mask;
  }

  return value;
}

/*
 * Converts a Gray code back to binary with five logarithmic XOR folds.
 * Returns the binary value.
 */
uint32_t gray_decode_log_u32(uint32_t gray_code) {
  gray_code ^= gray_code >> 16u;
  gray_code ^= gray_code >> 8u;
  gray_code ^= gray_code >> 4u;
  gray_code ^= gray_code >> 2u;
  gray_code ^= gray_code >> 1u;

  return gray_code;
}

/*
 * Converts a 64-bit Gray code back to binary with six logarithmic XOR folds.
 * Returns the binary value.
 */
uint64_t gray_decode_u64(uint64_t gray_code) {
  gray_code ^= gray_code >> 32u;
  gray_code ^= gray_code >> 16u;
  gray_code ^= gray_code >> 8u;
  gray_code ^= gray_code >> 4u;
  gray_code ^= gray_code >> 2u;
  gray_code ^= gray_code >> 1u;

  return gray_code;
}

/*
 * Counts the trailing zero bits of a 32-bit value.
 * Returns the count, or 32 if the value is 0.
 */
static uint32_t count_trailing_zeros_u32(uint32_t value) {
  uint32_t count = 0;

  if (value == 0u) {
    return 32u;
  }

  while ((value & 1u) == 0u) {
    value >>= 1u;
    ++count;
  }

  return count;
}

/*
 * Returns the index of the bit that changes between Gray code index and index
 * + 1. Returns the bit index, from 0 to 32.
 */
uint32_t gray_next_bit(uint32_t index) {
  return count_trailing_zeros_u32(index + 1u);
}

/*
 * Sums the XOR of each Gray code with the previous one, for every value below
 * count. Returns the running total.
 */
uint32_t gray_encode_range_xor(uint32_t count) {
  uint32_t running_total = 0;
  uint32_t previous_code = 0;

  for (uint32_t i = 0; i < count; ++i) {
    uint32_t gray_code = i ^ (i >> 1u);

    running_total += gray_code ^ previous_code;
    previous_code = gray_code;
  }

  return running_total;
}

/*
 * Builds Gray codes for a bit width by flipping one bit at a time and hashes
 * them in order. Returns the hash, or 0 if the bit width is too large.
 */
uint32_t gray_encode_incremental(uint32_t bits) {
  if (bits > 10u) {
    return 0u;
  }

  uint32_t limit = 1u << bits;
  uint32_t gray_code = 0u;
  uint32_t running_hash = 0u;

  for (uint32_t i = 1u; i < limit; ++i) {
    gray_code ^= 1u << count_trailing_zeros_u32(i);
    running_hash = running_hash * 31u + gray_code;
  }

  return running_hash;
}

/*
 * Encodes each nibble of a value to Gray code with a lookup table, carrying the
 * top bit of the previous nibble. Returns the encoded value.
 */
uint32_t gray_encode_nibble_lookup(uint32_t value) {
  const uint8_t lookup_table[16] = {0,  1,  3,  2,  6,  7,  5, 4,
                                    12, 13, 15, 14, 10, 11, 9, 8};
  uint32_t encoded_value = 0u;
  uint32_t previous_top_bit = 0u;

  for (uint32_t shift = 28u;; shift -= 4u) {
    uint32_t nibble = (value >> shift) & 0xfu;
    uint32_t encoded_nibble =
        (uint32_t)lookup_table[nibble] ^ (previous_top_bit ? 8u : 0u);

    encoded_value |= encoded_nibble << shift;
    previous_top_bit = (value >> shift) & 1u;

    if (shift == 0u) {
      break;
    }
  }

  return encoded_value;
}

/*
 * Checks whether two values differ in exactly one bit.
 * Returns 1 if they are adjacent in Gray code order, otherwise 0.
 */
uint32_t gray_is_adjacent(uint32_t first_value, uint32_t second_value) {
  uint32_t difference = first_value ^ second_value;

  return (uint32_t)(difference != 0u && (difference & (difference - 1u)) == 0u);
}

/*
 * Builds the reflected Gray code sequence for a bit width and hashes it in
 * order. Returns the hash, or 0 if the bit width is too large.
 */
uint32_t gray_reflective_build(uint32_t bits) {
  uint32_t sequence[REFLECTIVE_SEQUENCE_SIZE] = {0};

  if (bits > 6u) {
    return 0u;
  }

  size_t sequence_length = 1;

  for (uint32_t bit_index = 0; bit_index < bits; ++bit_index) {
    uint32_t high_bit = 1u << bit_index;

    for (size_t i = 0; i < sequence_length; ++i) {
      sequence[sequence_length + i] =
          sequence[sequence_length - 1 - i] | high_bit;
    }

    sequence_length <<= 1u;
  }

  uint32_t running_hash = 0;

  for (size_t i = 0; i < sequence_length; ++i) {
    running_hash = running_hash * 17u + sequence[i];
  }

  return running_hash;
}

/*
 * Decodes a Gray code by scanning from the most significant bit down to bit 0.
 * Returns the binary value.
 */
uint32_t gray_decode_msb_scan(uint32_t gray_code) {
  uint32_t decoded_value = 0u;
  uint32_t running_bit = 0u;

  for (uint32_t i = 31u;; --i) {
    running_bit ^= (gray_code >> i) & 1u;
    decoded_value |= running_bit << i;

    if (i == 0u) {
      break;
    }
  }

  return decoded_value;
}

/*
 * Computes the parity of a 32-bit value by XOR folding.
 * Returns 1 if the number of set bits is odd, otherwise 0.
 */
static uint32_t parity_u32(uint32_t value) {
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;
  value ^= value >> 2u;
  value ^= value >> 1u;

  return value & 1u;
}

/*
 * Applies the parity-driven Gray walk step count times, flipping the lowest bit
 * or the bit above the lowest set bit. Returns the resulting code.
 */
uint32_t gray_next_parity_step(uint32_t gray_code, uint32_t step_count) {
  for (uint32_t i = 0; i < step_count; ++i) {
    if (parity_u32(gray_code) == 0u) {
      gray_code ^= 1u;
    } else {
      uint32_t lowest_set_bit = gray_code & (0u - gray_code);

      gray_code ^= lowest_set_bit << 1u;
    }
  }

  return gray_code;
}

/*
 * Encodes a value as a reflected ternary Gray code, with six base-3 digits.
 * Returns the encoded value.
 */
uint32_t gray_ternary_encode(uint32_t value) {
  uint32_t ternary_digits[TERNARY_DIGIT_COUNT] = {0};
  uint32_t gray_digits[TERNARY_DIGIT_COUNT] = {0};

  for (size_t i = 0; i < TERNARY_DIGIT_COUNT; ++i) {
    ternary_digits[i] = value % 3u;
    value /= 3u;
  }

  uint32_t shift = 0u;

  for (size_t i = TERNARY_DIGIT_COUNT; i > 0; --i) {
    size_t index = i - 1;

    gray_digits[index] = (ternary_digits[index] + shift) % 3u;
    shift = (shift + 3u - gray_digits[index]) % 3u;
  }

  uint32_t encoded_value = 0u;

  for (size_t i = TERNARY_DIGIT_COUNT; i > 0; --i) {
    encoded_value = encoded_value * 3u + gray_digits[i - 1];
  }

  return encoded_value;
}

/*
 * Runs every Gray code variant on values derived from argc and the program
 * name. Returns an exit code derived from all the results.
 */
int main(int argc, char **argv) {
  uint32_t x = (uint32_t)(unsigned)argc * 2654435761u + 0x12345u;
  uint32_t bits = 4u + ((uint32_t)(unsigned)argc & 0x1u);
  uint32_t gray_code = gray_encode_u32(x);
  uint32_t combined_result = 0;

  combined_result ^= gray_code;
  combined_result += gray_decode_loop_u32(gray_code);
  combined_result ^= gray_decode_log_u32(gray_code);
  combined_result +=
      (uint32_t)(gray_decode_u64(((uint64_t)x << 17u) ^ x) & 0xffffffffu);
  combined_result ^= gray_next_bit((uint32_t)(unsigned)argc * 3u);
  combined_result +=
      gray_encode_range_xor(32u + ((uint32_t)(unsigned)argc & 0xfu));
  combined_result ^= gray_encode_incremental(bits + 2u);
  combined_result += gray_encode_nibble_lookup(x);
  combined_result ^= gray_is_adjacent(gray_code, gray_encode_u32(x + 1u)) * 11u;
  combined_result += gray_reflective_build(bits);
  combined_result ^= gray_decode_msb_scan(gray_code);
  combined_result += gray_next_parity_step(
      gray_code & 0xffu, 7u + ((uint32_t)(unsigned)argc & 0x3u));
  combined_result ^= gray_ternary_encode((uint32_t)(unsigned)argc * 19u + 7u);

  return (int)((combined_result + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
