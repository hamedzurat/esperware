// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define UINT64_BIT_INDEX_MAX 63u
#define UINT64_BASE_FOUR_SHIFT_MAX 62
#define UINT32_BIT_COUNT 32u
#define BARRETT_SHIFT_BIT_COUNT 16u
#define NEWTON_ITERATION_COUNT 5u
#define BATCH_COUNT 16u
#define EXPONENT_STRIDE 19u
#define LARGE_PRIME_MODULUS 1000000007u
#define SMALL_PRIME_MODULUS 65521u
#define FERMAT_EXPONENT_MULTIPLIER 1000003u
#define BASE_ARGC_MULTIPLIER 7u
#define BASE_OFFSET 5u
#define EXPONENT_ARGC_MULTIPLIER 13u
#define EXPONENT_OFFSET 97u
#define EXIT_CODE_MASK 0x7fu

/*
 * Multiplies two values modulo modulus by doubling and adding, so no
 * intermediate overflows. Returns the product modulo modulus.
 */
static uint64_t modular_multiply_uint64(uint64_t multiplicand,
                                        uint64_t multiplier, uint64_t modulus) {
  uint64_t result = 0u;

  multiplicand %= modulus;
  multiplier %= modulus;
  while (multiplier != 0u) {
    if ((multiplier & 0x1u) != 0u) {
      if (result >= modulus - multiplicand) {
        result -= modulus - multiplicand;
      } else {
        result += multiplicand;
      }
    }

    if (multiplicand >= modulus - multiplicand) {
      multiplicand -= modulus - multiplicand;
    } else {
      multiplicand += multiplicand;
    }

    multiplier >>= 1;
  }

  return result;
}

/*
 * Computes base raised to exponent modulo modulus, scanning exponent bits from
 * least to most significant. Returns the modular power, or 0 when modulus is 1.
 */
uint64_t modular_power_uint64_least_significant_bit_first(uint64_t base,
                                                          uint64_t exponent,
                                                          uint64_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;

  base %= modulus;
  while (exponent != 0u) {
    if ((exponent & 0x1u) != 0u) {
      result = modular_multiply_uint64(result, base, modulus);
    }

    base = modular_multiply_uint64(base, base, modulus);
    exponent >>= 1;
  }

  return result;
}

/*
 * Computes base raised to exponent modulo modulus, scanning exponent bits from
 * most to least significant. Returns the modular power, or 0 when modulus is 1.
 */
uint64_t modular_power_uint64_most_significant_bit_first(uint64_t base,
                                                         uint64_t exponent,
                                                         uint64_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  if (exponent == 0u) {
    return 1u;
  }

  base %= modulus;

  unsigned bit_index = UINT64_BIT_INDEX_MAX;

  while (((exponent >> bit_index) & 0x1u) == 0u) {
    --bit_index;
  }

  uint64_t result = 1u;

  for (;;) {
    result = modular_multiply_uint64(result, result, modulus);
    if (((exponent >> bit_index) & 0x1u) != 0u) {
      result = modular_multiply_uint64(result, base, modulus);
    }

    if (bit_index == 0u) {
      break;
    }

    --bit_index;
  }

  return result;
}

/*
 * Computes base raised to exponent modulo modulus with one recursive call per
 * exponent bit. Returns the modular power, or 0 when modulus is 1.
 */
uint64_t modular_power_uint64_recursive(uint64_t base, uint64_t exponent,
                                        uint64_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  if (exponent == 0u) {
    return 1u;
  }

  uint64_t half_power =
      modular_power_uint64_recursive(base % modulus, exponent >> 1, modulus);
  uint64_t squared_power =
      modular_multiply_uint64(half_power, half_power, modulus);

  if ((exponent & 0x1u) != 0u) {
    return modular_multiply_uint64(squared_power, base % modulus, modulus);
  }

  return squared_power;
}

/*
 * Computes base raised to exponent modulo modulus using direct 64-bit products.
 * Returns the modular power, or 0 when modulus is 1.
 */
uint32_t modular_power_uint32_direct(uint32_t base, uint32_t exponent,
                                     uint32_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;
  uint64_t current_power = base % modulus;

  while (exponent != 0u) {
    if ((exponent & 0x1u) != 0u) {
      result = (result * current_power) % modulus;
    }

    current_power = (current_power * current_power) % modulus;
    exponent >>= 1;
  }

  return (uint32_t)result;
}

/*
 * Computes base raised to exponent modulo modulus, selecting each factor with a
 * bit mask instead of a branch. Returns the modular power, or 0 when modulus
 * is 1.
 */
uint64_t modular_power_uint64_branchless(uint64_t base, uint64_t exponent,
                                         uint64_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;

  base %= modulus;
  while (exponent != 0u) {
    uint64_t selection_mask = 0ULL - (exponent & 0x1u);
    uint64_t factor = (base & selection_mask) | (1u & ~selection_mask);

    result = modular_multiply_uint64(result, factor, modulus);
    base = modular_multiply_uint64(base, base, modulus);
    exponent >>= 1;
  }

  return result;
}

/*
 * Computes base raised to exponent modulo modulus, consuming the exponent two
 * bits at a time. Returns the modular power, or 0 when modulus is 1.
 */
uint64_t modular_power_uint64_base_four_window(uint64_t base, uint64_t exponent,
                                               uint64_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t window_table[4];

  window_table[0] = 1u;
  window_table[1] = base % modulus;
  window_table[2] =
      modular_multiply_uint64(window_table[1], window_table[1], modulus);
  window_table[3] =
      modular_multiply_uint64(window_table[2], window_table[1], modulus);

  uint64_t result = 1u;
  unsigned has_started = 0u;

  for (int i = UINT64_BASE_FOUR_SHIFT_MAX; i >= 0; i -= 2) {
    unsigned digit = (unsigned)((exponent >> (unsigned)i) & 0x3u);

    if (has_started != 0u) {
      result = modular_multiply_uint64(result, result, modulus);
      result = modular_multiply_uint64(result, result, modulus);
    }

    if (digit != 0u) {
      result = modular_multiply_uint64(result, window_table[digit], modulus);
      has_started = 1u;
    }
  }

  return result;
}

/*
 * Reduces product by 2^32 in Montgomery form, using the negated inverse of the
 * modulus. Returns the reduced value, which is below modulus when the inputs
 * are in range.
 */
static uint32_t montgomery_reduce(uint64_t product, uint32_t modulus,
                                  uint32_t negated_modulus_inverse) {
  uint32_t reduction_factor = (uint32_t)product * negated_modulus_inverse;
  uint64_t reduced_value =
      (product + (uint64_t)reduction_factor * modulus) >> UINT32_BIT_COUNT;

  return reduced_value >= modulus ? (uint32_t)(reduced_value - modulus)
                                  : (uint32_t)reduced_value;
}

/*
 * Computes base raised to exponent modulo modulus using Montgomery reduction
 * for odd moduli. Returns the modular power, falling back to the direct method
 * for even moduli or a modulus of 1.
 */
uint32_t modular_power_uint32_montgomery(uint32_t base, uint32_t exponent,
                                         uint32_t modulus) {
  if (modulus <= 1u || (modulus & 0x1u) == 0u) {
    return modular_power_uint32_direct(base, exponent, modulus);
  }

  // Newton iterations for -modulus^(-1) mod 2^32.
  uint32_t negated_modulus_inverse = 1u;

  for (unsigned i = 0; i < NEWTON_ITERATION_COUNT; ++i) {
    negated_modulus_inverse *= 2u - modulus * negated_modulus_inverse;
  }

  negated_modulus_inverse = 0u - negated_modulus_inverse;

  uint64_t radix_remainder = ((uint64_t)1u << UINT32_BIT_COUNT) % modulus;
  uint32_t montgomery_radix_squared =
      (uint32_t)((radix_remainder * radix_remainder) % modulus);
  uint64_t base_product = (uint64_t)(base % modulus) * montgomery_radix_squared;
  uint32_t current_base =
      montgomery_reduce(base_product, modulus, negated_modulus_inverse);
  uint32_t result = montgomery_reduce((uint64_t)montgomery_radix_squared,
                                      modulus, negated_modulus_inverse);

  while (exponent != 0u) {
    if ((exponent & 0x1u) != 0u) {
      result = montgomery_reduce((uint64_t)result * current_base, modulus,
                                 negated_modulus_inverse);
    }

    current_base = montgomery_reduce((uint64_t)current_base * current_base,
                                     modulus, negated_modulus_inverse);
    exponent >>= 1;
  }

  return montgomery_reduce((uint64_t)result, modulus, negated_modulus_inverse);
}

/*
 * Reduces value modulo modulus using a precomputed Barrett constant.
 * Returns the remainder, which is below modulus.
 */
static uint32_t barrett_reduce(uint64_t value, uint32_t modulus,
                               uint64_t barrett_constant) {
  uint64_t shifted_value = value >> BARRETT_SHIFT_BIT_COUNT;
  uint64_t quotient_estimate =
      (shifted_value * barrett_constant) >> BARRETT_SHIFT_BIT_COUNT;
  uint64_t remainder = value - quotient_estimate * modulus;

  while (remainder >= modulus) {
    remainder -= modulus;
  }

  return (uint32_t)remainder;
}

/*
 * Computes base raised to exponent modulo modulus using Barrett reduction.
 * Returns the modular power, or 0 when modulus is 1 or less.
 */
uint32_t modular_power_uint32_barrett(uint32_t base, uint32_t exponent,
                                      uint32_t modulus) {
  if (modulus <= 1u) {
    return 0u;
  }

  uint64_t barrett_constant = ((uint64_t)1u << UINT32_BIT_COUNT) / modulus;
  uint32_t current_base = base % modulus;
  uint32_t result = 1u;

  while (exponent != 0u) {
    if ((exponent & 0x1u) != 0u) {
      result = barrett_reduce((uint64_t)result * current_base, modulus,
                              barrett_constant);
    }

    current_base = barrett_reduce((uint64_t)current_base * current_base,
                                  modulus, barrett_constant);
    exponent >>= 1;
  }

  return result;
}

/*
 * Computes base raised to exponent modulo a prime, first reducing the exponent
 * with Fermat's little theorem. Returns the modular power, or 0 when the prime
 * is 1 or less or the base is a multiple of the prime.
 */
uint32_t modular_power_fermat_reduced_exponent(uint32_t base, uint64_t exponent,
                                               uint32_t prime) {
  if (prime <= 1u) {
    return 0u;
  }

  uint32_t reduced_base = base % prime;

  if (reduced_base == 0u) {
    return exponent == 0u ? 1u : 0u;
  }

  uint32_t reduced_exponent = (uint32_t)(exponent % (uint64_t)(prime - 1u));

  return modular_power_uint32_direct(reduced_base, reduced_exponent, prime);
}

/*
 * Computes base raised to exponent modulo modulus, handling two exponent bits
 * per loop iteration. Returns the modular power, or 0 when modulus is 1.
 */
uint64_t modular_power_uint64_unrolled_by_two(uint64_t base, uint64_t exponent,
                                              uint64_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;

  base %= modulus;
  while (exponent >= 2u) {
    if ((exponent & 0x1u) != 0u) {
      result = modular_multiply_uint64(result, base, modulus);
    }

    base = modular_multiply_uint64(base, base, modulus);
    if ((exponent & 0x2u) != 0u) {
      result = modular_multiply_uint64(result, base, modulus);
    }

    base = modular_multiply_uint64(base, base, modulus);
    exponent >>= 2;
  }

  if (exponent != 0u) {
    result = modular_multiply_uint64(result, base, modulus);
  }

  return result;
}

/*
 * Computes base raised to each exponent in exponents, reusing precomputed
 * powers of two of the base. Writes the count modular powers to results.
 */
void modular_power_batch_same_base(uint32_t base, const uint32_t *exponents,
                                   uint32_t *results, size_t count,
                                   uint32_t modulus) {
  uint32_t base_powers_of_two[UINT32_BIT_COUNT];

  base_powers_of_two[0] = base % modulus;

  for (unsigned bit_index = 1u; bit_index < UINT32_BIT_COUNT; ++bit_index) {
    uint64_t previous_power = base_powers_of_two[bit_index - 1u];

    base_powers_of_two[bit_index] =
        (uint32_t)((previous_power * previous_power) % modulus);
  }

  for (size_t i = 0; i < count; ++i) {
    uint32_t exponent_value = exponents[i];
    uint64_t result = 1u;
    unsigned bit_index = 0u;

    while (exponent_value != 0u) {
      if ((exponent_value & 0x1u) != 0u) {
        result = (result * base_powers_of_two[bit_index]) % modulus;
      }

      ++bit_index;
      exponent_value >>= 1;
    }

    results[i] = (uint32_t)result;
  }
}

/*
 * Runs every modular power variant on the same inputs and folds the results
 * into an exit code. Returns the low bits of the combined checksum, plus 1 when
 * argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc * BASE_ARGC_MULTIPLIER +
                  (unsigned char)argv[0][0] + BASE_OFFSET;
  uint32_t exponent =
      (uint32_t)argc * EXPONENT_ARGC_MULTIPLIER + EXPONENT_OFFSET;
  uint32_t modulus = LARGE_PRIME_MODULUS;
  uint32_t small_modulus = SMALL_PRIME_MODULUS;
  uint32_t exponents[BATCH_COUNT];
  uint32_t results[BATCH_COUNT];

  for (size_t i = 0; i < BATCH_COUNT; ++i) {
    exponents[i] = exponent + (uint32_t)(i * EXPONENT_STRIDE);
  }

  modular_power_batch_same_base(base, exponents, results, BATCH_COUNT, modulus);

  uint64_t checksum =
      modular_power_uint64_least_significant_bit_first(base, exponent,
                                                       modulus) ^
      modular_power_uint64_most_significant_bit_first(base, exponent, modulus) ^
      modular_power_uint64_recursive(base, exponent, modulus) ^
      modular_power_uint32_direct(base, exponent, modulus) ^
      modular_power_uint64_branchless(base, exponent, modulus) ^
      modular_power_uint64_base_four_window(base, exponent, modulus) ^
      modular_power_uint32_montgomery(base, exponent, modulus) ^
      modular_power_uint32_barrett(base, exponent, small_modulus) ^
      modular_power_fermat_reduced_exponent(
          base, (uint64_t)exponent * FERMAT_EXPONENT_MULTIPLIER, modulus) ^
      modular_power_uint64_unrolled_by_two(base, exponent, modulus);

  for (size_t i = 0; i < BATCH_COUNT; ++i) {
    checksum ^= results[i];
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
