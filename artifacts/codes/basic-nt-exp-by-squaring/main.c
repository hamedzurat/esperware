// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define Q16_FRACTION_BITS 16
#define CRC16_GF2_GENERATOR_LOW_BITS 0x1021u
#define EXIT_CODE_MASK 0x7fu

/*
 * Raises base to exponent by squaring from the least significant bit upward.
 * Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_least_significant_bit_first(uint64_t base,
                                               uint64_t exponent) {
  uint64_t result = 1u;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result *= base;
    }

    base *= base;
    exponent >>= 1;
  }

  return result;
}

/*
 * Raises base to exponent by squaring from the most significant bit downward.
 * Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_most_significant_bit_first(uint64_t base,
                                              uint64_t exponent) {
  if (exponent == 0u) {
    return 1u;
  }

  unsigned bit_index = 63u;

  while (((exponent >> bit_index) & 1u) == 0u) {
    --bit_index;
  }

  uint64_t result = 1u;

  for (;;) {
    result *= result;

    if (((exponent >> bit_index) & 1u) != 0u) {
      result *= base;
    }

    if (bit_index == 0u) {
      break;
    }

    --bit_index;
  }

  return result;
}

/*
 * Raises base to exponent with recursive squaring.
 * Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_recursive(uint64_t base, uint64_t exponent) {
  if (exponent == 0u) {
    return 1u;
  }

  uint64_t half_power = power_u64_recursive(base, exponent >> 1);
  uint64_t squared_half = half_power * half_power;

  return (exponent & 1u) != 0u ? squared_half * base : squared_half;
}

/*
 * Raises base to exponent by selecting each factor with a bit mask instead of a
 * branch. Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_branchless(uint64_t base, uint64_t exponent) {
  uint64_t result = 1u;

  while (exponent != 0u) {
    uint64_t mask = 0ULL - (exponent & 1u);
    uint64_t factor = (base & mask) | (1u & ~mask);

    result *= factor;
    base *= base;
    exponent >>= 1;
  }

  return result;
}

/*
 * Raises base to exponent, consuming two exponent bits per loop iteration.
 * Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_unrolled_2x(uint64_t base, uint64_t exponent) {
  uint64_t result = 1u;

  while (exponent >= 2u) {
    if ((exponent & 1u) != 0u) {
      result *= base;
    }

    base *= base;

    if ((exponent & 2u) != 0u) {
      result *= base;
    }

    base *= base;
    exponent >>= 2;
  }

  if (exponent != 0u) {
    result *= base;
  }

  return result;
}

/*
 * Raises base to exponent using a table of base powers 0 to 3, two bits at a
 * time. Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_base4_lookup_table(uint64_t base, uint64_t exponent) {
  uint64_t power_table[4];

  power_table[0] = 1u;
  power_table[1] = base;
  power_table[2] = base * base;
  power_table[3] = power_table[2] * base;

  uint64_t result = 1u;
  unsigned has_started = 0u;

  for (int i = 30; i >= 0; i -= 2) {
    unsigned digit = (unsigned)((exponent >> (unsigned)i) & 3u);

    if (has_started != 0u) {
      result *= result;
      result *= result;
    }

    if (digit != 0u) {
      result *= power_table[digit];
      has_started = 1u;
    }
  }

  return result;
}

/*
 * Raises base to exponent using a table of base powers 0 to 15, four bits at a
 * time. Returns base raised to exponent, wrapping on overflow.
 */
uint64_t power_u64_base16_window(uint64_t base, uint64_t exponent) {
  uint64_t power_table[16];

  power_table[0] = 1u;

  for (size_t i = 1u; i < 16u; ++i) {
    power_table[i] = power_table[i - 1u] * base;
  }

  uint64_t result = 1u;
  unsigned has_started = 0u;

  for (int i = 60; i >= 0; i -= 4) {
    unsigned digit = (unsigned)((exponent >> (unsigned)i) & 0x0fu);

    if (has_started != 0u) {
      result *= result;
      result *= result;
      result *= result;
      result *= result;
    }

    if (digit != 0u) {
      result *= power_table[digit];
      has_started = 1u;
    }
  }

  return result;
}

/*
 * Raises base to exponent, returning UINT64_MAX as soon as any product would
 * overflow. Returns the power, or UINT64_MAX on overflow.
 */
uint64_t power_u64_saturating(uint64_t base, uint64_t exponent) {
  uint64_t result = 1u;
  uint64_t current_base = base;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      if (current_base != 0u && result > UINT64_MAX / current_base) {
        return UINT64_MAX;
      }

      result *= current_base;
    }

    exponent >>= 1;

    if (exponent != 0u) {
      if (current_base != 0u && current_base > UINT64_MAX / current_base) {
        return UINT64_MAX;
      }

      current_base *= current_base;
    }
  }

  return result;
}

/*
 * Raises a Q16 fixed-point base to exponent, keeping 16 fraction bits in each
 * product. Returns the Q16 result truncated to 32 bits.
 */
uint32_t power_q16_fixed(uint32_t base_q16, uint32_t exponent) {
  uint64_t result = 1ULL << Q16_FRACTION_BITS;
  uint64_t current_base = base_q16;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result = (result * current_base) >> Q16_FRACTION_BITS;
    }

    current_base = (current_base * current_base) >> Q16_FRACTION_BITS;
    exponent >>= 1;
  }

  return (uint32_t)result;
}

/*
 * Multiplies two 2x2 matrices stored in row-major order, writing the product to
 * output. Returns nothing.
 */
static void matrix_2x2_multiply(uint64_t output[4], const uint64_t left[4],
                                const uint64_t right[4]) {
  uint64_t top_left = left[0] * right[0] + left[1] * right[2];
  uint64_t top_right = left[0] * right[1] + left[1] * right[3];
  uint64_t bottom_left = left[2] * right[0] + left[3] * right[2];
  uint64_t bottom_right = left[2] * right[1] + left[3] * right[3];

  output[0] = top_left;
  output[1] = top_right;
  output[2] = bottom_left;
  output[3] = bottom_right;
}

/*
 * Raises a 2x2 matrix to exponent by squaring, then combines its entries with
 * XOR. Returns the XOR of the four entries of the result.
 */
uint64_t power_matrix_2x2_u64(const uint64_t base[4], uint64_t exponent) {
  uint64_t result[4] = {1u, 0u, 0u, 1u};
  uint64_t current_matrix[4] = {base[0], base[1], base[2], base[3]};

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      matrix_2x2_multiply(result, result, current_matrix);
    }

    matrix_2x2_multiply(current_matrix, current_matrix, current_matrix);
    exponent >>= 1;
  }

  return result[0] ^ result[1] ^ result[2] ^ result[3];
}

/*
 * Multiplies two bytes in GF(2^8) modulo the given reduction polynomial.
 * Returns the 8-bit product.
 */
static uint32_t gf2_multiply_modulo(uint32_t multiplicand, uint32_t multiplier,
                                    uint32_t reduction_polynomial) {
  uint32_t product = 0u;

  for (unsigned i = 0; i < 8u; ++i) {
    if ((multiplier & 1u) != 0u) {
      product ^= multiplicand;
    }

    uint32_t high_bit = multiplicand & 0x80u;

    multiplicand <<= 1;

    if (high_bit != 0u) {
      multiplicand ^= reduction_polynomial;
    }

    multiplier >>= 1;
  }

  return product & 0xffu;
}

/*
 * Raises a byte to exponent in GF(2^8) using the AES polynomial.
 * Returns the 8-bit power.
 */
uint32_t power_polynomial_xor_gf2(uint32_t base, uint32_t exponent) {
  const uint32_t reduction_polynomial = 0x11bu;
  uint32_t result = 1u;
  uint32_t current_base = base & 0xffu;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result = gf2_multiply_modulo(result, current_base, reduction_polynomial);
    }

    current_base =
        gf2_multiply_modulo(current_base, current_base, reduction_polynomial);
    exponent >>= 1;
  }

  return result;
}

/*
 * Computes CRC-16-CCITT of the bytes as the remainder of the message polynomial
 * divided by x^16 + x^12 + x^5 + 1 over GF(2), starting from 0xffff.
 * Returns the 16-bit remainder.
 */
uint16_t compute_crc16_ccitt_polynomial_remainder(const uint8_t *message_bytes,
                                                  size_t byte_count) {
  uint16_t remainder = 0xffffu;

  for (size_t byte_index = 0; byte_index < byte_count; ++byte_index) {
    remainder ^= (uint16_t)((uint16_t)message_bytes[byte_index] << 8u);

    for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
      if ((remainder & 0x8000u) != 0u) {
        remainder =
            (uint16_t)((remainder << 1u) ^ CRC16_GF2_GENERATOR_LOW_BITS);
      } else {
        remainder = (uint16_t)(remainder << 1u);
      }
    }
  }

  return remainder;
}

int main(int argc, char **argv) {
  uint64_t base =
      (uint64_t)(unsigned)argc * 3u + (unsigned char)argv[0][0] + 3u;
  uint64_t exponent = (uint64_t)((unsigned)argc & 15u) + 19u;
  uint64_t matrix[4] = {1u, 1u, 1u, 0u};
  uint32_t base_q16 =
      (1u << Q16_FRACTION_BITS) + ((uint32_t)(unsigned)argc << 10);

  uint64_t checksum =
      power_u64_least_significant_bit_first(base, exponent) ^
      power_u64_most_significant_bit_first(base, exponent) ^
      power_u64_recursive(base, exponent) ^
      power_u64_branchless(base, exponent) ^
      power_u64_unrolled_2x(base, exponent) ^
      power_u64_base4_lookup_table(base, exponent) ^
      power_u64_base16_window(base, exponent) ^
      power_u64_saturating(3u + (base & 3u), exponent & 15u) ^
      power_q16_fixed(base_q16, (uint32_t)(exponent & 7u)) ^
      power_matrix_2x2_u64(matrix, exponent) ^
      power_polynomial_xor_gf2((uint32_t)base, (uint32_t)exponent);
  uint8_t message_bytes[4] = {(uint8_t)base, (uint8_t)exponent,
                              (uint8_t)(base >> 8u), (uint8_t)(exponent >> 8u)};
  uint16_t message_crc =
      compute_crc16_ccitt_polynomial_remainder(message_bytes, 4u);

  return (int)((checksum ^ message_crc) & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
