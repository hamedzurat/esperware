// @esw loop array bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DECIMAL_DIGITS_16BIT 5u
#define DECIMAL_DIGITS_32BIT 10u
#define NIBBLE_ADD3_CONSTANT 0x33333333u
#define NIBBLE_HIGH_BIT_MASK 0x88888888u
#define SEED_ARGC_MULTIPLIER 131u
#define SEED_VALUE_16BIT_MULTIPLIER 257u
#define SEED_VALUE_32BIT_MULTIPLIER 0x9e37u
#define SEED_VALUE_32BIT_OFFSET 12345u
#define EXIT_CODE_MASK 0x7fu

/*
 * Converts an 8-bit value to packed BCD with the shift-and-add-3 loop.
 * Returns the packed decimal digits, one per nibble.
 */
uint32_t double_dabble_8bit_loop(uint8_t value) {
  uint32_t packed_decimal = 0;

  for (unsigned i = 0; i < 8u; ++i) {
    if ((packed_decimal & 0x00fu) >= 5u) {
      packed_decimal += 0x003u;
    }

    if ((packed_decimal & 0x0f0u) >= 0x050u) {
      packed_decimal += 0x030u;
    }

    if ((packed_decimal & 0xf00u) >= 0x500u) {
      packed_decimal += 0x300u;
    }

    packed_decimal =
        (packed_decimal << 1) | (((uint32_t)value >> (7u - i)) & 1u);
  }

  return packed_decimal;
}

/*
 * Converts a 16-bit value to packed BCD, adding 3 to each nibble of 5 or more
 * before each shift. Returns the packed decimal digits, one per nibble.
 */
uint32_t double_dabble_16bit_loop(uint16_t value) {
  uint32_t packed_decimal = 0;

  for (unsigned i = 0; i < 16u; ++i) {
    for (unsigned digit_index = 0; digit_index < DECIMAL_DIGITS_16BIT;
         ++digit_index) {
      unsigned nibble_shift = digit_index * 4u;

      if (((packed_decimal >> nibble_shift) & 0x0fu) >= 5u) {
        packed_decimal += 3u << nibble_shift;
      }
    }

    packed_decimal =
        (packed_decimal << 1) | (((uint32_t)value >> (15u - i)) & 1u);
  }

  return packed_decimal;
}

/*
 * Converts a 32-bit value to packed BCD, adding 3 to each nibble of 5 or more
 * before each shift. Returns the packed decimal digits, one per nibble, in 64
 * bits.
 */
uint64_t double_dabble_32bit_loop(uint32_t value) {
  uint64_t packed_decimal = 0;

  for (unsigned i = 0; i < 32u; ++i) {
    for (unsigned digit_index = 0; digit_index < DECIMAL_DIGITS_32BIT;
         ++digit_index) {
      unsigned nibble_shift = digit_index * 4u;

      if (((packed_decimal >> nibble_shift) & 0x0fu) >= 5u) {
        packed_decimal += 3ULL << nibble_shift;
      }
    }

    packed_decimal =
        (packed_decimal << 1) | (uint64_t)((value >> (31u - i)) & 1u);
  }

  return packed_decimal;
}

/*
 * Converts a 16-bit value to packed BCD, adding 3 to each nibble without
 * branches. Returns the packed decimal digits, one per nibble.
 */
uint32_t double_dabble_branchless_add3(uint16_t value) {
  uint32_t packed_decimal = 0;

  for (unsigned i = 0; i < 16u; ++i) {
    for (unsigned digit_index = 0; digit_index < DECIMAL_DIGITS_16BIT;
         ++digit_index) {
      unsigned nibble_shift = digit_index * 4u;
      uint32_t nibble = (packed_decimal >> nibble_shift) & 0x0fu;
      uint32_t is_nibble_at_least_five = ((nibble + 3u) >> 3) & 1u;

      packed_decimal += (is_nibble_at_least_five * 3u) << nibble_shift;
    }

    packed_decimal =
        (packed_decimal << 1) | (((uint32_t)value >> (15u - i)) & 1u);
  }

  return packed_decimal;
}

/*
 * Converts a 16-bit value to packed BCD, adding 3 to all nibbles at once with
 * SWAR arithmetic. Returns the packed decimal digits, one per nibble.
 */
uint32_t double_dabble_swar_add3(uint16_t value) {
  uint32_t packed_decimal = 0;

  for (unsigned i = 0; i < 16u; ++i) {
    // Bit 3 of (nibble + 3) is 1 iff nibble >= 5 for valid BCD digits 0..9.
    uint32_t carry =
        ((packed_decimal + NIBBLE_ADD3_CONSTANT) & NIBBLE_HIGH_BIT_MASK) >> 3;

    packed_decimal += carry * 3u;
    packed_decimal =
        (packed_decimal << 1) | (((uint32_t)value >> (15u - i)) & 1u);
  }

  return packed_decimal;
}

/*
 * Converts a 16-bit value into an array of decimal digits, least significant
 * first. Returns the number of digits written, which is always
 * DECIMAL_DIGITS_16BIT.
 */
size_t double_dabble_unpacked_array(uint16_t value,
                                    uint8_t digits[DECIMAL_DIGITS_16BIT]) {
  for (size_t digit_index = 0; digit_index < DECIMAL_DIGITS_16BIT;
       ++digit_index) {
    digits[digit_index] = 0;
  }

  for (unsigned i = 0; i < 16u; ++i) {
    for (size_t digit_index = 0; digit_index < DECIMAL_DIGITS_16BIT;
         ++digit_index) {
      if (digits[digit_index] >= 5u) {
        digits[digit_index] = (uint8_t)(digits[digit_index] + 3u);
      }
    }

    uint8_t carry = (uint8_t)((value >> (15u - i)) & 1u);

    for (size_t digit_index = 0; digit_index < DECIMAL_DIGITS_16BIT;
         ++digit_index) {
      uint8_t shifted_digit = (uint8_t)((digits[digit_index] << 1) | carry);

      carry = (uint8_t)((shifted_digit >> 4) & 1u);
      digits[digit_index] = (uint8_t)(shifted_digit & 0x0fu);
    }
  }

  return DECIMAL_DIGITS_16BIT;
}

/*
 * Converts a 16-bit value to packed BCD, starting at its highest set bit to
 * skip leading zeros. Returns the packed decimal digits, or 0 if the value is
 * 0.
 */
uint32_t double_dabble_early_skip(uint16_t value) {
  if (value == 0u) {
    return 0u;
  }

  unsigned bit_index = 15u;

  while (((value >> bit_index) & 1u) == 0u) {
    --bit_index;
  }

  uint32_t packed_decimal = 0;

  while (true) {
    uint32_t carry =
        ((packed_decimal + NIBBLE_ADD3_CONSTANT) & NIBBLE_HIGH_BIT_MASK) >> 3;

    packed_decimal += carry * 3u;
    packed_decimal =
        (packed_decimal << 1) | (((uint32_t)value >> bit_index) & 1u);

    if (bit_index == 0u) {
      break;
    }

    --bit_index;
  }

  return packed_decimal;
}

/*
 * Converts an 8-bit value to packed BCD with the shift-and-add-3 steps unrolled
 * by hand. Returns the packed decimal digits, one per nibble.
 */
uint32_t double_dabble_unrolled_8bit(uint8_t value) {
  uint32_t packed_decimal = (uint32_t)(value >> 5);

  if ((packed_decimal & 0x0fu) >= 5u) {
    packed_decimal += 3u;
  }

  packed_decimal = (packed_decimal << 1) | (((uint32_t)value >> 4) & 1u);

  if ((packed_decimal & 0x0fu) >= 5u) {
    packed_decimal += 3u;
  }

  packed_decimal = (packed_decimal << 1) | (((uint32_t)value >> 3) & 1u);

  if ((packed_decimal & 0x0fu) >= 5u) {
    packed_decimal += 3u;
  }

  if ((packed_decimal & 0xf0u) >= 0x50u) {
    packed_decimal += 0x30u;
  }

  packed_decimal = (packed_decimal << 1) | (((uint32_t)value >> 2) & 1u);

  if ((packed_decimal & 0x0fu) >= 5u) {
    packed_decimal += 3u;
  }

  if ((packed_decimal & 0xf0u) >= 0x50u) {
    packed_decimal += 0x30u;
  }

  packed_decimal = (packed_decimal << 1) | (((uint32_t)value >> 1) & 1u);

  if ((packed_decimal & 0x0fu) >= 5u) {
    packed_decimal += 3u;
  }

  if ((packed_decimal & 0xf0u) >= 0x50u) {
    packed_decimal += 0x30u;
  }

  packed_decimal = (packed_decimal << 1) | ((uint32_t)value & 1u);

  return packed_decimal;
}

/*
 * Processes the remaining value bits one per recursive call, adding 3 to each
 * nibble before each shift. Returns the packed decimal digits after all bits
 * are processed.
 */
uint32_t double_dabble_recursive_step(uint16_t value,
                                      unsigned remaining_bit_count,
                                      uint32_t packed_decimal) {
  if (remaining_bit_count == 0u) {
    return packed_decimal;
  }

  uint32_t carry =
      ((packed_decimal + NIBBLE_ADD3_CONSTANT) & NIBBLE_HIGH_BIT_MASK) >> 3;

  packed_decimal += carry * 3u;
  packed_decimal = (packed_decimal << 1) |
                   (((uint32_t)value >> (remaining_bit_count - 1u)) & 1u);

  return double_dabble_recursive_step(value, remaining_bit_count - 1u,
                                      packed_decimal);
}

/*
 * Converts packed BCD back to binary by undoing the add-3 and shift steps.
 * Returns the binary value of the lowest bit_count bits.
 */
uint32_t reverse_double_dabble_to_binary(uint32_t packed_decimal,
                                         unsigned bit_count) {
  uint32_t binary_value = 0;

  for (unsigned i = 0; i < bit_count; ++i) {
    binary_value |= (packed_decimal & 1u) << i;
    packed_decimal >>= 1;

    uint32_t nibble_bit3_flags = (packed_decimal & NIBBLE_HIGH_BIT_MASK) >> 3;

    packed_decimal -= nibble_bit3_flags * 3u;
  }

  return binary_value;
}

/*
 * Packs the decimal digits of a 16-bit value into nibbles using repeated
 * division by 10. Returns the packed decimal digits, one per nibble.
 */
uint32_t pack_decimal_digits_div10_compare(uint16_t value) {
  uint32_t packed_decimal = 0;
  unsigned nibble_shift = 0;

  while (value != 0u) {
    packed_decimal |= (uint32_t)(value % 10u) << nibble_shift;
    value = (uint16_t)(value / 10u);
    nibble_shift += 4u;
  }

  return packed_decimal;
}

int main(int argc, char **argv) {
  uint32_t seed =
      (uint32_t)argc * SEED_ARGC_MULTIPLIER + (unsigned char)argv[0][0];
  uint8_t value_8bit = (uint8_t)(seed & 0xffu);
  uint16_t value_16bit =
      (uint16_t)((seed * SEED_VALUE_16BIT_MULTIPLIER) & 0xffffu);
  uint32_t value_32bit =
      seed * SEED_VALUE_32BIT_MULTIPLIER + SEED_VALUE_32BIT_OFFSET;
  uint8_t digits[DECIMAL_DIGITS_16BIT];

  uint32_t loop_8bit_result = double_dabble_8bit_loop(value_8bit);
  uint32_t loop_16bit_result = double_dabble_16bit_loop(value_16bit);
  uint64_t loop_32bit_result = double_dabble_32bit_loop(value_32bit);
  uint32_t branchless_add3_result = double_dabble_branchless_add3(value_16bit);
  uint32_t swar_add3_result = double_dabble_swar_add3(value_16bit);
  size_t digit_count = double_dabble_unpacked_array(value_16bit, digits);
  uint32_t packed_unpacked_digits = 0;

  for (size_t i = 0; i < digit_count; ++i) {
    packed_unpacked_digits = (packed_unpacked_digits << 4) | digits[i];
  }

  uint32_t early_skip_result = double_dabble_early_skip(value_16bit);
  uint32_t unrolled_8bit_result = double_dabble_unrolled_8bit(value_8bit);
  uint32_t recursive_step_result =
      double_dabble_recursive_step(value_16bit, 16u, 0u);
  uint32_t reverse_to_binary_result =
      reverse_double_dabble_to_binary(swar_add3_result, 16u);
  uint32_t div10_compare_result =
      pack_decimal_digits_div10_compare(value_16bit);

  uint32_t result_checksum =
      loop_8bit_result ^ loop_16bit_result ^ (uint32_t)loop_32bit_result ^
      (uint32_t)(loop_32bit_result >> 32) ^ branchless_add3_result ^
      swar_add3_result ^ packed_unpacked_digits ^ early_skip_result ^
      unrolled_8bit_result ^ recursive_step_result ^ reverse_to_binary_result ^
      div10_compare_result;

  return (int)(result_checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
