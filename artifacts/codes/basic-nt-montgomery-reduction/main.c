// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define NEWTON_ITERATION_COUNT 5u
#define UINT32_BIT_COUNT 32u
#define UINT32_HIGHEST_BIT_INDEX 31
#define UINT64_SIGN_BIT_INDEX 63u
#define DOUBLINGS_TO_RADIX_SQUARED 64u
#define HALF_WORD_BIT_COUNT 16u
#define HALF_WORD_MASK 0xffffu
#define EXIT_CODE_MASK 0x7fu

/*
 * Computes the negated inverse of modulus modulo 2^32 using Newton iterations.
 * Returns the negated inverse.
 */
uint32_t montgomery_negated_inverse_uint32_newton(uint32_t modulus) {
  uint32_t inverse = 1u;

  for (unsigned i = 0u; i < NEWTON_ITERATION_COUNT; ++i) {
    inverse *= 2u - modulus * inverse;
  }

  return 0u - inverse;
}

/*
 * Computes the negated inverse of modulus modulo 2^32 using the extended
 * Euclidean bit method. Returns the negated inverse.
 */
uint32_t montgomery_negated_inverse_uint32_extended_euclid(uint32_t modulus) {
  uint32_t result = 0u;
  uint32_t coefficient = 0u;
  uint32_t current_bit = 1u;

  for (unsigned i = 0u; i < UINT32_BIT_COUNT; ++i) {
    if (((coefficient ^ 0x1u) & 0x1u) != 0u) {
      coefficient += modulus;
      result |= current_bit;
    }

    coefficient >>= 1u;
    current_bit <<= 1u;
  }

  return result;
}

/*
 * Reduces product by 2^32 in Montgomery form, subtracting the modulus with a
 * branch. Returns the reduced value, which is below modulus when the inputs are
 * in range.
 */
uint32_t montgomery_reduce_uint32_branch(uint64_t product, uint32_t modulus,
                                         uint32_t negated_inverse) {
  uint32_t reduction_factor = (uint32_t)product * negated_inverse;
  uint64_t reduced_value =
      (product + (uint64_t)reduction_factor * (uint64_t)modulus) >>
      UINT32_BIT_COUNT;

  if (reduced_value >= (uint64_t)modulus) {
    reduced_value -= (uint64_t)modulus;
  }

  return (uint32_t)reduced_value;
}

/*
 * Reduces product by 2^32 in Montgomery form, selecting the result with a bit
 * mask instead of a branch. Returns the reduced value, which is below modulus
 * when the inputs are in range.
 */
uint32_t montgomery_reduce_uint32_branchless(uint64_t product, uint32_t modulus,
                                             uint32_t negated_inverse) {
  uint32_t reduction_factor = (uint32_t)product * negated_inverse;
  uint64_t reduced_value =
      (product + (uint64_t)reduction_factor * (uint64_t)modulus) >>
      UINT32_BIT_COUNT;
  uint64_t difference = reduced_value - (uint64_t)modulus;
  uint64_t borrow = difference >> UINT64_SIGN_BIT_INDEX;
  uint64_t borrow_mask = 0u - borrow;

  return (uint32_t)((reduced_value & borrow_mask) |
                    (difference & ~borrow_mask));
}

/*
 * Computes multiplicand times multiplier times 2^-32 modulo modulus, one bit of
 * the multiplicand at a time. Returns the reduced product, which is below
 * modulus when the inputs are in range.
 */
uint32_t montgomery_reduce_uint32_bit_by_bit(uint32_t multiplicand,
                                             uint32_t multiplier,
                                             uint32_t modulus) {
  uint64_t product = 0u;

  for (unsigned i = 0u; i < UINT32_BIT_COUNT; ++i) {
    if (((multiplicand >> i) & 0x1u) != 0u) {
      product += (uint64_t)multiplier;
    }

    if ((product & 0x1u) != 0u) {
      product += (uint64_t)modulus;
    }

    product >>= 1u;
  }

  if (product >= (uint64_t)modulus) {
    product -= (uint64_t)modulus;
  }

  return (uint32_t)product;
}

/*
 * Computes multiplicand times multiplier times 2^-32 modulo modulus with
 * separated operand scanning on 16-bit words. Returns the reduced product,
 * which is below modulus when the inputs are in range.
 */
uint32_t montgomery_reduce_uint32_sos_words(uint32_t multiplicand,
                                            uint32_t multiplier,
                                            uint32_t modulus,
                                            uint32_t negated_inverse_low_half) {
  uint32_t multiplicand_limbs[2] = {multiplicand & HALF_WORD_MASK,
                                    multiplicand >> HALF_WORD_BIT_COUNT};
  uint32_t multiplier_limbs[2] = {multiplier & HALF_WORD_MASK,
                                  multiplier >> HALF_WORD_BIT_COUNT};
  uint32_t modulus_limbs[2] = {modulus & HALF_WORD_MASK,
                               modulus >> HALF_WORD_BIT_COUNT};
  uint32_t product_words[5] = {0u, 0u, 0u, 0u, 0u};

  for (unsigned i = 0u; i < 2u; ++i) {
    uint32_t carry = 0u;

    for (unsigned j = 0u; j < 2u; ++j) {
      uint32_t sum = product_words[i + j] +
                     multiplicand_limbs[i] * multiplier_limbs[j] + carry;

      product_words[i + j] = sum & HALF_WORD_MASK;
      carry = sum >> HALF_WORD_BIT_COUNT;
    }

    product_words[i + 2u] += carry;
  }

  for (unsigned i = 0u; i < 2u; ++i) {
    uint32_t reduction_factor =
        (product_words[i] * negated_inverse_low_half) & HALF_WORD_MASK;
    uint32_t carry = 0u;

    for (unsigned j = 0u; j < 2u; ++j) {
      uint32_t sum =
          product_words[i + j] + reduction_factor * modulus_limbs[j] + carry;

      product_words[i + j] = sum & HALF_WORD_MASK;
      carry = sum >> HALF_WORD_BIT_COUNT;
    }

    for (unsigned j = i + 2u; carry != 0u && j < 5u; ++j) {
      uint32_t sum = product_words[j] + carry;

      product_words[j] = sum & HALF_WORD_MASK;
      carry = sum >> HALF_WORD_BIT_COUNT;
    }
  }

  uint32_t result =
      product_words[2] | (product_words[3] << HALF_WORD_BIT_COUNT);

  if (product_words[4] != 0u || result >= modulus) {
    result -= modulus;
  }

  return result;
}

/*
 * Computes multiplicand times multiplier times 2^-32 modulo modulus with
 * coarsely integrated operand scanning. Returns the reduced product, which is
 * below modulus when the inputs are in range.
 */
uint32_t
montgomery_reduce_uint32_cios_words(uint32_t multiplicand, uint32_t multiplier,
                                    uint32_t modulus,
                                    uint32_t negated_inverse_low_half) {
  uint32_t multiplicand_limbs[2] = {multiplicand & HALF_WORD_MASK,
                                    multiplicand >> HALF_WORD_BIT_COUNT};
  uint32_t multiplier_limbs[2] = {multiplier & HALF_WORD_MASK,
                                  multiplier >> HALF_WORD_BIT_COUNT};
  uint32_t modulus_limbs[2] = {modulus & HALF_WORD_MASK,
                               modulus >> HALF_WORD_BIT_COUNT};
  uint32_t product_words[4] = {0u, 0u, 0u, 0u};

  for (unsigned i = 0u; i < 2u; ++i) {
    uint32_t carry = 0u;

    for (unsigned j = 0u; j < 2u; ++j) {
      uint32_t sum = product_words[j] +
                     multiplicand_limbs[j] * multiplier_limbs[i] + carry;

      product_words[j] = sum & HALF_WORD_MASK;
      carry = sum >> HALF_WORD_BIT_COUNT;
    }

    uint32_t upper_sum = product_words[2] + carry;

    product_words[2] = upper_sum & HALF_WORD_MASK;
    product_words[3] = upper_sum >> HALF_WORD_BIT_COUNT;

    uint32_t reduction_factor =
        (product_words[0] * negated_inverse_low_half) & HALF_WORD_MASK;

    carry = (product_words[0] + reduction_factor * modulus_limbs[0]) >>
            HALF_WORD_BIT_COUNT;

    uint32_t first_sum =
        product_words[1] + reduction_factor * modulus_limbs[1] + carry;

    product_words[0] = first_sum & HALF_WORD_MASK;
    carry = first_sum >> HALF_WORD_BIT_COUNT;

    uint32_t second_sum = product_words[2] + carry;

    product_words[1] = second_sum & HALF_WORD_MASK;
    product_words[2] = product_words[3] + (second_sum >> HALF_WORD_BIT_COUNT);
    product_words[3] = 0u;
  }

  uint32_t result =
      product_words[0] | (product_words[1] << HALF_WORD_BIT_COUNT);

  if (product_words[2] != 0u || result >= modulus) {
    result -= modulus;
  }

  return result;
}

/*
 * Computes 2^64 modulo modulus by repeated doubling, which is the Montgomery
 * radix squared. Returns the residue, which is below modulus.
 */
static uint32_t montgomery_radix_squared_modulo(uint32_t modulus) {
  uint32_t residue = 1u % modulus;

  for (unsigned i = 0u; i < DOUBLINGS_TO_RADIX_SQUARED; ++i) {
    uint64_t doubled_value = (uint64_t)residue << 1u;

    residue = (uint32_t)(doubled_value >= (uint64_t)modulus
                             ? (doubled_value - (uint64_t)modulus)
                             : doubled_value);
  }

  return residue;
}

/*
 * Converts value into Montgomery form by multiplying with the radix squared and
 * reducing. Returns the Montgomery form of value.
 */
uint32_t montgomery_to_space_uint32(uint32_t value, uint32_t modulus,
                                    uint32_t negated_inverse) {
  uint32_t radix_squared = montgomery_radix_squared_modulo(modulus);

  return montgomery_reduce_uint32_branchless((uint64_t)(value % modulus) *
                                                 (uint64_t)radix_squared,
                                             modulus, negated_inverse);
}

/*
 * Converts a Montgomery form value back to ordinary form by reducing it.
 * Returns the ordinary value.
 */
uint32_t montgomery_from_space_uint32(uint32_t montgomery_value,
                                      uint32_t modulus,
                                      uint32_t negated_inverse) {
  return montgomery_reduce_uint32_branchless((uint64_t)montgomery_value,
                                             modulus, negated_inverse);
}

/*
 * Computes base raised to exponent modulo modulus using Montgomery
 * multiplication over the exponent bits. Returns the modular power, or 0 when
 * modulus is 1 or less.
 */
uint32_t montgomery_modular_power_uint32_binary(uint32_t base,
                                                uint32_t exponent,
                                                uint32_t modulus) {
  if (modulus <= 1u) {
    return 0u;
  }

  uint32_t negated_inverse = montgomery_negated_inverse_uint32_newton(modulus);
  uint32_t accumulator =
      montgomery_to_space_uint32(1u, modulus, negated_inverse);
  uint32_t current_base =
      montgomery_to_space_uint32(base, modulus, negated_inverse);

  while (exponent != 0u) {
    if ((exponent & 0x1u) != 0u) {
      accumulator = montgomery_reduce_uint32_branchless(
          (uint64_t)accumulator * (uint64_t)current_base, modulus,
          negated_inverse);
    }

    current_base = montgomery_reduce_uint32_branchless(
        (uint64_t)current_base * (uint64_t)current_base, modulus,
        negated_inverse);
    exponent >>= 1u;
  }

  return montgomery_from_space_uint32(accumulator, modulus, negated_inverse);
}

/*
 * Computes base raised to exponent modulo modulus with a Montgomery ladder,
 * doing one multiply and one square per bit. Returns the modular power, or 0
 * when modulus is 1 or less.
 */
uint32_t montgomery_modular_power_uint32_ladder(uint32_t base,
                                                uint32_t exponent,
                                                uint32_t modulus) {
  if (modulus <= 1u) {
    return 0u;
  }

  uint32_t negated_inverse = montgomery_negated_inverse_uint32_newton(modulus);
  uint32_t lower_value =
      montgomery_to_space_uint32(1u, modulus, negated_inverse);
  uint32_t upper_value =
      montgomery_to_space_uint32(base, modulus, negated_inverse);

  for (int i = UINT32_HIGHEST_BIT_INDEX; i >= 0; --i) {
    uint32_t bit_value = (exponent >> (unsigned)i) & 0x1u;
    uint32_t selection_mask = 0u - bit_value;
    uint32_t first_selected =
        (upper_value & selection_mask) | (lower_value & ~selection_mask);
    uint32_t second_selected =
        (lower_value & selection_mask) | (upper_value & ~selection_mask);
    uint32_t product_value = montgomery_reduce_uint32_branchless(
        (uint64_t)first_selected * (uint64_t)second_selected, modulus,
        negated_inverse);
    uint32_t square_value = montgomery_reduce_uint32_branchless(
        (uint64_t)first_selected * (uint64_t)first_selected, modulus,
        negated_inverse);

    lower_value =
        (product_value & selection_mask) | (square_value & ~selection_mask);
    upper_value =
        (square_value & selection_mask) | (product_value & ~selection_mask);
  }

  return montgomery_from_space_uint32(lower_value, modulus, negated_inverse);
}

/*
 * Runs every Montgomery variant on the same derived inputs and folds the
 * results into an exit code. Returns the low bits of the combined checksum,
 * plus 1 when argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t modulus = (base * 131u) | 0x10001u;
  uint32_t first_operand = (base * 2654435761u) % modulus;
  uint32_t second_operand = (base * 40503u + 17u) % modulus;
  uint32_t exponent = (base * 173u) & HALF_WORD_MASK;
  uint32_t negated_inverse = montgomery_negated_inverse_uint32_newton(modulus);
  uint32_t negated_inverse_euclid =
      montgomery_negated_inverse_uint32_extended_euclid(modulus);
  uint32_t negated_inverse_low_half = negated_inverse & HALF_WORD_MASK;
  uint64_t product = (uint64_t)first_operand * (uint64_t)second_operand;
  uint32_t checksum =
      negated_inverse ^ negated_inverse_euclid ^
      montgomery_reduce_uint32_branch(product, modulus, negated_inverse) ^
      montgomery_reduce_uint32_branchless(product, modulus, negated_inverse) ^
      montgomery_reduce_uint32_bit_by_bit(first_operand, second_operand,
                                          modulus) ^
      montgomery_reduce_uint32_sos_words(first_operand, second_operand, modulus,
                                         negated_inverse_low_half) ^
      montgomery_reduce_uint32_cios_words(first_operand, second_operand,
                                          modulus, negated_inverse_low_half) ^
      montgomery_to_space_uint32(first_operand, modulus, negated_inverse) ^
      montgomery_from_space_uint32(second_operand, modulus, negated_inverse) ^
      montgomery_modular_power_uint32_binary(first_operand, exponent, modulus) ^
      montgomery_modular_power_uint32_ladder(first_operand, exponent, modulus);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
