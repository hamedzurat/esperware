// @esw loop array static_local char struct bits
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 24
#define MONTGOMERY_BITS 32
#define EXIT_CODE_MASK 0x7fu

struct MillerRabinDecomposition {
  uint64_t odd_part;
  uint32_t two_exponent;
};

/*
 * Multiplies two values modulo modulus by doubling and adding, avoiding
 * overflow. Returns the product modulo modulus.
 */
static uint64_t modular_multiply_u64(uint64_t multiplicand, uint64_t multiplier,
                                     uint64_t modulus) {
  uint64_t result = 0u;

  multiplicand %= modulus;
  multiplier %= modulus;

  while (multiplier != 0u) {
    if ((multiplier & 1u) != 0u) {
      result = result >= modulus - multiplicand
                   ? result - (modulus - multiplicand)
                   : result + multiplicand;
    }

    multiplicand = multiplicand >= modulus - multiplicand
                       ? multiplicand - (modulus - multiplicand)
                       : multiplicand + multiplicand;
    multiplier >>= 1;
  }

  return result;
}

/*
 * Raises base to exponent modulo modulus, using modular_multiply_u64 for each
 * product. Returns the power modulo modulus.
 */
static uint64_t modular_power_u64(uint64_t base, uint64_t exponent,
                                  uint64_t modulus) {
  uint64_t result = 1u;

  base %= modulus;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result = modular_multiply_u64(result, base, modulus);
    }

    base = modular_multiply_u64(base, base, modulus);
    exponent >>= 1;
  }

  return result;
}

/*
 * Raises base to exponent modulo modulus for 32-bit values.
 * Returns the power modulo modulus.
 */
static uint32_t modular_power_u32(uint32_t base, uint32_t exponent,
                                  uint32_t modulus) {
  uint64_t result = 1u;
  uint64_t current_base = base % modulus;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result = (result * current_base) % modulus;
    }

    current_base = (current_base * current_base) % modulus;
    exponent >>= 1;
  }

  return (uint32_t)result;
}

/*
 * Splits number - 1 into an odd part and a power of two.
 * Returns the odd part and the exponent of two, with a zero number giving odd
 * part 0.
 */
struct MillerRabinDecomposition miller_rabin_decompose(uint64_t number) {
  struct MillerRabinDecomposition decomposition = {
      number > 0u ? number - 1u : 0u, 0u};

  while (decomposition.odd_part != 0u && (decomposition.odd_part & 1u) == 0u) {
    decomposition.odd_part >>= 1;
    ++decomposition.two_exponent;
  }

  return decomposition;
}

/*
 * Runs one Miller-Rabin round for a 32-bit number and base.
 * Returns 1 if the number passes the round, or 0 if the base proves it
 * composite or it is even or below 2.
 */
uint32_t miller_rabin_witness_u32(uint32_t number, uint32_t base) {
  if (number < 2u || (number & 1u) == 0u) {
    return 0u;
  }

  uint32_t odd_part = number - 1u;
  uint32_t two_exponent = 0u;

  while ((odd_part & 1u) == 0u) {
    odd_part >>= 1;
    ++two_exponent;
  }

  uint32_t reduced_base = base % number;

  if (reduced_base == 0u) {
    return 1u;
  }

  uint64_t power_value = modular_power_u32(reduced_base, odd_part, number);

  if (power_value == 1u || power_value == number - 1u) {
    return 1u;
  }

  for (uint32_t i = 1u; i < two_exponent; ++i) {
    power_value = (power_value * power_value) % number;

    if (power_value == number - 1u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs one Miller-Rabin round for a 64-bit number and base.
 * Returns 1 if the number passes the round, or 0 if the base proves it
 * composite or it is even or below 2.
 */
uint32_t miller_rabin_witness_u64_safe(uint64_t number, uint64_t base) {
  if (number < 2u || (number & 1u) == 0u) {
    return 0u;
  }

  struct MillerRabinDecomposition decomposition =
      miller_rabin_decompose(number);
  uint64_t reduced_base = base % number;

  if (reduced_base == 0u) {
    return 1u;
  }

  uint64_t power_value =
      modular_power_u64(reduced_base, decomposition.odd_part, number);

  if (power_value == 1u || power_value == number - 1u) {
    return 1u;
  }

  for (uint32_t i = 1u; i < decomposition.two_exponent; ++i) {
    power_value = modular_multiply_u64(power_value, power_value, number);

    if (power_value == number - 1u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs one Miller-Rabin round without early exits, accumulating each check with
 * OR. Returns 1 if every check passes, otherwise 0; returns 1 for 2 and 0 for
 * even or small inputs.
 */
uint32_t miller_rabin_witness_branchless_check(uint32_t number, uint32_t base) {
  if (number < 3u || (number & 1u) == 0u) {
    return (uint32_t)(number == 2u);
  }

  uint32_t odd_part = number - 1u;
  uint32_t two_exponent = 0u;

  while ((odd_part & 1u) == 0u) {
    odd_part >>= 1;
    ++two_exponent;
  }

  uint32_t reduced_base = base % number;

  if (reduced_base == 0u) {
    return 1u;
  }

  uint64_t power_value = modular_power_u32(reduced_base, odd_part, number);
  uint32_t has_passed =
      (uint32_t)(power_value == 1u || power_value == number - 1u);

  for (uint32_t i = 1u; i < two_exponent; ++i) {
    power_value = (power_value * power_value) % number;
    has_passed |= (uint32_t)(power_value == number - 1u);
  }

  return has_passed;
}

/*
 * Tests a 32-bit number with the fixed bases 2, 7 and 61, which are exact below
 * 4,759,123,141. Returns 1 if the number is prime, otherwise 0.
 */
uint32_t miller_rabin_deterministic_u32(uint32_t number) {
  static const uint32_t witness_bases[3] = {2u, 7u, 61u};

  if (number < 2u) {
    return 0u;
  }

  if (number == 2u || number == 7u || number == 61u) {
    return 1u;
  }

  if ((number & 1u) == 0u) {
    return 0u;
  }

  for (size_t i = 0; i < 3u; ++i) {
    if (witness_bases[i] < number &&
        miller_rabin_witness_u32(number, witness_bases[i]) == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Tests a 64-bit number with the first seven prime bases, which are exact below
 * 341,550,071,728,321. Returns 1 if the number is prime, otherwise 0.
 */
uint32_t miller_rabin_deterministic_u64_small(uint64_t number) {
  static const uint64_t witness_bases[7] = {2u, 3u, 5u, 7u, 11u, 13u, 17u};

  if (number < 2u) {
    return 0u;
  }

  for (size_t i = 0; i < 7u; ++i) {
    if (number == witness_bases[i]) {
      return 1u;
    }

    if (number % witness_bases[i] == 0u) {
      return 0u;
    }
  }

  for (size_t i = 0; i < 7u; ++i) {
    if (miller_rabin_witness_u64_safe(number, witness_bases[i]) == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Performs Montgomery reduction of t, returning t * 2^-32 modulo mod.
 * Returns the reduced value in [0, mod).
 */
static uint32_t montgomery_reduce_u32(uint64_t value, uint32_t modulus,
                                      uint32_t inverse) {
  uint32_t factor = (uint32_t)value * inverse;
  uint64_t reduced = (value + (uint64_t)factor * modulus) >> MONTGOMERY_BITS;

  return reduced >= modulus ? (uint32_t)(reduced - modulus) : (uint32_t)reduced;
}

/*
 * Runs one Miller-Rabin round for a 32-bit number, doing the arithmetic in
 * Montgomery form. Returns 1 if the number passes the round, or 0 if the base
 * proves it composite or it is even or below 3.
 */
uint32_t miller_rabin_montgomery_witness(uint32_t number, uint32_t base) {
  if (number < 3u || (number & 1u) == 0u) {
    return (uint32_t)(number == 2u);
  }

  uint32_t montgomery_inverse = 1u;

  for (unsigned i = 0; i < 5u; ++i) {
    montgomery_inverse *= 2u - number * montgomery_inverse;
  }

  montgomery_inverse = 0u - montgomery_inverse;

  uint64_t radix_remainder = ((uint64_t)1u << MONTGOMERY_BITS) % number;
  uint32_t radix_squared =
      (uint32_t)((radix_remainder * radix_remainder) % number);
  uint32_t one_montgomery = montgomery_reduce_u32((uint64_t)radix_squared,
                                                  number, montgomery_inverse);
  uint32_t negative_one_montgomery = number - one_montgomery;
  uint32_t current_base = montgomery_reduce_u32(
      (uint64_t)(base % number) * radix_squared, number, montgomery_inverse);
  uint32_t odd_part = number - 1u;
  uint32_t two_exponent = 0u;

  while ((odd_part & 1u) == 0u) {
    odd_part >>= 1;
    ++two_exponent;
  }

  uint32_t power_value = one_montgomery;

  while (odd_part != 0u) {
    if ((odd_part & 1u) != 0u) {
      power_value = montgomery_reduce_u32((uint64_t)power_value * current_base,
                                          number, montgomery_inverse);
    }

    current_base = montgomery_reduce_u32((uint64_t)current_base * current_base,
                                         number, montgomery_inverse);
    odd_part >>= 1;
  }

  if (power_value == one_montgomery || power_value == negative_one_montgomery) {
    return 1u;
  }

  for (uint32_t i = 1u; i < two_exponent; ++i) {
    power_value = montgomery_reduce_u32((uint64_t)power_value * power_value,
                                        number, montgomery_inverse);

    if (power_value == negative_one_montgomery) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs the base-2 strong probable prime test on a 32-bit number.
 * Returns 1 if the number passes, otherwise 0.
 */
uint32_t miller_rabin_strong_probable_prime_base2(uint32_t number) {
  return miller_rabin_witness_u32(number, 2u);
}

/*
 * Counts how many bases from 2 up to max_base fail to prove number composite.
 * Returns the count.
 */
uint32_t miller_rabin_count_liars(uint32_t number, uint32_t max_base) {
  uint32_t liar_count = 0u;

  for (uint32_t base = 2u; base <= max_base && base < number; ++base) {
    liar_count += miller_rabin_witness_u32(number, base);
  }

  return liar_count;
}

/*
 * Finds the smallest prime that is at least number, testing odd candidates.
 * Returns the prime found.
 */
uint32_t miller_rabin_next_probable_prime(uint32_t number) {
  if (number <= 2u) {
    return 2u;
  }

  if ((number & 1u) == 0u) {
    ++number;
  }

  while (miller_rabin_deterministic_u32(number) == 0u) {
    number += 2u;
  }

  return number;
}

/*
 * Counts how many values in the array are prime.
 * Returns the count.
 */
uint32_t miller_rabin_count_primes_array(const uint32_t *values, size_t count) {
  uint32_t prime_count = 0u;

  for (size_t i = 0; i < count; ++i) {
    prime_count += miller_rabin_deterministic_u32(values[i]);
  }

  return prime_count;
}

int main(int argc, char **argv) {
  uint32_t number = (uint32_t)argc * 6u + (unsigned char)argv[0][0] + 1009u;

  if ((number & 1u) == 0u) {
    ++number;
  }

  uint32_t composite_number = 341u;
  uint32_t values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = number + (uint32_t)(i * 2u);
  }

  struct MillerRabinDecomposition decomposition =
      miller_rabin_decompose(number);
  uint64_t checksum =
      decomposition.odd_part + decomposition.two_exponent +
      miller_rabin_witness_u32(number, 2u) +
      miller_rabin_witness_u64_safe((uint64_t)number * 1000003ULL + 2ULL, 3u) +
      miller_rabin_witness_branchless_check(number, 7u) +
      miller_rabin_deterministic_u32(number) +
      miller_rabin_deterministic_u64_small(number) +
      miller_rabin_montgomery_witness(number, 7u) +
      miller_rabin_strong_probable_prime_base2(composite_number) +
      miller_rabin_count_liars(composite_number, 20u) +
      miller_rabin_next_probable_prime(number + 50u) +
      miller_rabin_count_primes_array(values, VALUE_COUNT);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
