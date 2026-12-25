// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define FACTOR_BUFFER_SIZE 32u
#define PRIME_POWER_BUFFER_SIZE 16u
#define RHO_MAX_ITERATIONS 100000u
#define BRENT_BATCH_SIZE 16u
#define BRENT_MAX_WINDOW 65536u
#define FERMAT_MAX_ITERATIONS 4096u
#define SEMIPRIME_VALUE 10403u
#define EXIT_CODE_MASK 0x7fu

struct PrimePower {
  uint32_t prime;
  uint32_t exponent;
};

/*
 * Computes the greatest common divisor with the Euclidean algorithm.
 * Returns the GCD.
 */
static uint32_t gcd_u32(uint32_t first_value, uint32_t second_value) {
  while (second_value != 0u) {
    uint32_t remainder = first_value % second_value;

    first_value = second_value;
    second_value = remainder;
  }

  return first_value;
}

/*
 * Computes the integer square root with Newton's method.
 * Returns the largest x with x * x <= value.
 */
static uint32_t integer_square_root_u32(uint32_t value) {
  uint32_t estimate = value;
  uint32_t next_estimate = (estimate + 1u) / 2u;

  while (next_estimate < estimate) {
    estimate = next_estimate;
    next_estimate = (estimate + value / estimate) / 2u;
  }

  return estimate;
}

/*
 * Applies the Pollard rho step x -> x * x + constant modulo modulus.
 * Returns the next value.
 */
static uint32_t pollard_rho_step(uint32_t value, uint32_t constant,
                                 uint32_t modulus) {
  return (uint32_t)(((uint64_t)value * value + constant) % modulus);
}

/*
 * Factors number by trial division, stopping once max_factor_count factors are
 * stored. Returns the number of factors written to factors.
 */
size_t factor_trial_basic(uint32_t number, uint32_t *factors,
                          size_t max_factor_count) {
  size_t factor_count = 0u;

  for (uint32_t divisor = 2u;
       divisor <= number / divisor && factor_count < max_factor_count;
       ++divisor) {
    while (number % divisor == 0u && factor_count < max_factor_count) {
      factors[factor_count++] = divisor;
      number /= divisor;
    }
  }

  if (number > 1u && factor_count < max_factor_count) {
    factors[factor_count++] = number;
  }

  return factor_count;
}

/*
 * Factors number by trial division with a 6k +/- 1 wheel, stopping after
 * max_factor_count factors. Returns the number of factors written to factors.
 */
size_t factor_trial_wheel_6k(uint32_t number, uint32_t *factors,
                             size_t max_factor_count) {
  size_t factor_count = 0u;

  while ((number & 1u) == 0u && factor_count < max_factor_count) {
    factors[factor_count++] = 2u;
    number >>= 1;
  }

  while (number % 3u == 0u && factor_count < max_factor_count) {
    factors[factor_count++] = 3u;
    number /= 3u;
  }

  for (uint32_t divisor = 5u;
       divisor <= number / divisor && factor_count < max_factor_count;
       divisor += 6u) {
    while (number % divisor == 0u && factor_count < max_factor_count) {
      factors[factor_count++] = divisor;
      number /= divisor;
    }

    while (number % (divisor + 2u) == 0u && factor_count < max_factor_count) {
      factors[factor_count++] = divisor + 2u;
      number /= divisor + 2u;
    }
  }

  if (number > 1u && factor_count < max_factor_count) {
    factors[factor_count++] = number;
  }

  return factor_count;
}

/*
 * Factors number into distinct primes with their exponents, stopping after
 * max_prime_count entries. Returns the number of entries written to
 * prime_powers.
 */
size_t factor_with_exponents(uint32_t number, struct PrimePower *prime_powers,
                             size_t max_prime_count) {
  size_t prime_count = 0u;

  for (uint32_t divisor = 2u;
       divisor <= number / divisor && prime_count < max_prime_count;
       ++divisor) {
    if (number % divisor == 0u) {
      uint32_t exponent = 0u;

      while (number % divisor == 0u) {
        number /= divisor;
        ++exponent;
      }

      prime_powers[prime_count].prime = divisor;
      prime_powers[prime_count].exponent = exponent;
      ++prime_count;
    }
  }

  if (number > 1u && prime_count < max_prime_count) {
    prime_powers[prime_count].prime = number;
    prime_powers[prime_count].exponent = 1u;
    ++prime_count;
  }

  return prime_count;
}

/*
 * Finds a non-trivial factor of number with Pollard rho and Floyd cycle
 * detection. Returns a factor, 2 for even inputs, or 0 if none is found.
 */
uint32_t factor_pollard_rho_floyd(uint32_t number, uint32_t seed_constant) {
  if (number <= 1u) {
    return number;
  }

  if ((number & 1u) == 0u) {
    return 2u;
  }

  uint32_t constant = (seed_constant % (number - 1u)) + 1u;
  uint32_t tortoise_value = 2u % number;
  uint32_t hare_value = tortoise_value;
  uint32_t divisor = 1u;

  for (uint32_t iteration = 0u; divisor == 1u && iteration < RHO_MAX_ITERATIONS;
       ++iteration) {
    tortoise_value = pollard_rho_step(tortoise_value, constant, number);
    hare_value = pollard_rho_step(
        pollard_rho_step(hare_value, constant, number), constant, number);

    uint32_t difference = tortoise_value > hare_value
                              ? tortoise_value - hare_value
                              : hare_value - tortoise_value;

    divisor = gcd_u32(difference, number);
  }

  return divisor == number ? 0u : divisor;
}

/*
 * Finds a non-trivial factor of number with Pollard rho and Brent's batched
 * cycle detection. Returns a factor, 2 for even inputs, or 0 if none is found.
 */
uint32_t factor_pollard_rho_brent(uint32_t number, uint32_t seed_constant) {
  if (number <= 1u) {
    return number;
  }

  if ((number & 1u) == 0u) {
    return 2u;
  }

  uint32_t constant = (seed_constant % (number - 1u)) + 1u;
  uint32_t hare_value = 2u % number;
  uint32_t tortoise_value = hare_value;
  uint32_t saved_value = hare_value;
  uint32_t window_size = 1u;
  uint32_t gcd_value = 1u;
  uint32_t product = 1u;

  while (gcd_value == 1u && window_size < BRENT_MAX_WINDOW) {
    tortoise_value = hare_value;

    for (uint32_t i = 0; i < window_size; ++i) {
      hare_value = pollard_rho_step(hare_value, constant, number);
    }

    uint32_t batch_start = 0u;

    while (batch_start < window_size && gcd_value == 1u) {
      saved_value = hare_value;

      uint32_t batch_limit = BRENT_BATCH_SIZE < (window_size - batch_start)
                                 ? BRENT_BATCH_SIZE
                                 : (window_size - batch_start);

      for (uint32_t i = 0; i < batch_limit; ++i) {
        hare_value = pollard_rho_step(hare_value, constant, number);

        uint32_t difference = tortoise_value > hare_value
                                  ? tortoise_value - hare_value
                                  : hare_value - tortoise_value;

        product = (uint32_t)(((uint64_t)product * difference) % number);
      }

      gcd_value = gcd_u32(product, number);
      batch_start += BRENT_BATCH_SIZE;
    }

    window_size <<= 1;
  }

  if (gcd_value == number) {
    do {
      saved_value = pollard_rho_step(saved_value, constant, number);

      uint32_t difference = tortoise_value > saved_value
                                ? tortoise_value - saved_value
                                : saved_value - tortoise_value;

      gcd_value = gcd_u32(difference, number);
    } while (gcd_value == 1u);
  }

  return gcd_value == number ? 0u : gcd_value;
}

/*
 * Finds a factor of number by searching for a square a^2 - number that is also
 * a square. Returns a factor, 2 for even inputs, or 1 if none is found.
 */
uint32_t factor_fermat_difference_of_squares(uint32_t number) {
  if (number <= 1u) {
    return number;
  }

  if ((number & 1u) == 0u) {
    return 2u;
  }

  uint32_t candidate = integer_square_root_u32(number);

  if (candidate * candidate < number) {
    ++candidate;
  }

  for (uint32_t iteration = 0u; iteration < FERMAT_MAX_ITERATIONS;
       ++iteration) {
    uint32_t square_difference = candidate * candidate - number;
    uint32_t root_difference = integer_square_root_u32(square_difference);

    if (root_difference * root_difference == square_difference) {
      return candidate - root_difference;
    }

    ++candidate;
  }

  return 1u;
}

/*
 * Counts the distinct prime factors of number.
 * Returns the count.
 */
uint32_t count_distinct_prime_factors(uint32_t number) {
  uint32_t distinct_count = 0u;

  for (uint32_t divisor = 2u; divisor <= number / divisor; ++divisor) {
    if (number % divisor == 0u) {
      ++distinct_count;

      while (number % divisor == 0u) {
        number /= divisor;
      }
    }
  }

  if (number > 1u) {
    ++distinct_count;
  }

  return distinct_count;
}

/*
 * Counts the prime factors of number with multiplicity.
 * Returns the count.
 */
uint32_t count_prime_factors_with_multiplicity(uint32_t number) {
  uint32_t prime_factor_count = 0u;

  for (uint32_t divisor = 2u; divisor <= number / divisor; ++divisor) {
    while (number % divisor == 0u) {
      ++prime_factor_count;
      number /= divisor;
    }
  }

  if (number > 1u) {
    ++prime_factor_count;
  }

  return prime_factor_count;
}

/*
 * Computes Euler's totient of number from its prime factors.
 * Returns the count of integers up to number that are coprime to it.
 */
uint32_t compute_euler_totient(uint32_t number) {
  uint32_t totient = number;

  for (uint32_t divisor = 2u; divisor <= number / divisor; ++divisor) {
    if (number % divisor == 0u) {
      while (number % divisor == 0u) {
        number /= divisor;
      }

      totient -= totient / divisor;
    }
  }

  if (number > 1u) {
    totient -= totient / number;
  }

  return totient;
}

/*
 * Counts the divisors of number from the exponents of its prime factors.
 * Returns the count.
 */
uint32_t count_divisors(uint32_t number) {
  uint32_t divisor_count = 1u;

  for (uint32_t divisor = 2u; divisor <= number / divisor; ++divisor) {
    if (number % divisor == 0u) {
      uint32_t exponent = 0u;

      while (number % divisor == 0u) {
        number /= divisor;
        ++exponent;
      }

      divisor_count *= exponent + 1u;
    }
  }

  if (number > 1u) {
    divisor_count *= 2u;
  }

  return divisor_count;
}

/*
 * Finds the largest prime factor of number by trial division.
 * Returns the largest prime factor, or 1 if number has none.
 */
uint32_t find_largest_prime_factor(uint32_t number) {
  uint32_t largest_prime = 1u;

  for (uint32_t divisor = 2u; divisor <= number / divisor; ++divisor) {
    while (number % divisor == 0u) {
      largest_prime = divisor;
      number /= divisor;
    }
  }

  return number > 1u ? number : largest_prime;
}

int main(int argc, char **argv) {
  uint32_t number = (uint32_t)argc * 30u + (unsigned char)argv[0][0] + 210u;
  uint32_t factors_basic[FACTOR_BUFFER_SIZE];
  uint32_t factors_wheel[FACTOR_BUFFER_SIZE];
  struct PrimePower prime_powers[PRIME_POWER_BUFFER_SIZE];

  size_t basic_count =
      factor_trial_basic(number, factors_basic, FACTOR_BUFFER_SIZE);
  size_t wheel_count =
      factor_trial_wheel_6k(number, factors_wheel, FACTOR_BUFFER_SIZE);
  size_t exponent_count =
      factor_with_exponents(number, prime_powers, PRIME_POWER_BUFFER_SIZE);
  uint32_t checksum =
      (uint32_t)(basic_count + wheel_count + exponent_count) +
      factor_pollard_rho_floyd(SEMIPRIME_VALUE, (uint32_t)argc) +
      factor_pollard_rho_brent(SEMIPRIME_VALUE, (uint32_t)argc + 2u) +
      factor_fermat_difference_of_squares(SEMIPRIME_VALUE) +
      count_distinct_prime_factors(number) +
      count_prime_factors_with_multiplicity(number) +
      compute_euler_totient(number) + count_divisors(number) +
      find_largest_prime_factor(number);

  for (size_t i = 0; i < basic_count; ++i) {
    checksum ^= factors_basic[i];
  }

  for (size_t i = 0; i < wheel_count; ++i) {
    checksum ^= factors_wheel[i];
  }

  for (size_t i = 0; i < exponent_count; ++i) {
    checksum += prime_powers[i].prime * prime_powers[i].exponent;
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
