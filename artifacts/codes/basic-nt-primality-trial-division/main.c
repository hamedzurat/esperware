// @esw loop signed array static_local char
#include <stddef.h>
#include <stdint.h>

#define SMALL_PRIME_COUNT 15u
#define FIRST_WHEEL_CANDIDATE 53u
#define PRIME_RANGE_WIDTH 120u
#define CANDIDATE_ARGC_MULTIPLIER 4u
#define CANDIDATE_OFFSET 101u
#define LOWER_BOUND_OFFSET 50u
#define LOWER_BOUND_ARGC_MASK 0x1fu
#define NEXT_PRIME_SEARCH_OFFSET 1000u
#define EXIT_CODE_MASK 0x7fu

/*
 * Checks whether candidate is prime by trying every divisor below it.
 * Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_naive_all(uint32_t candidate) {
  if (candidate < 2u) {
    return 0u;
  }

  for (uint32_t divisor = 2u; divisor < candidate; ++divisor) {
    if (candidate % divisor == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Checks whether candidate is prime by trying divisors up to half of it.
 * Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_half_bound(uint32_t candidate) {
  if (candidate < 2u) {
    return 0u;
  }

  for (uint32_t divisor = 2u; divisor <= candidate / 2u; ++divisor) {
    if (candidate % divisor == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Checks whether candidate is prime by trying divisors up to its square root.
 * Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_sqrt_bound(uint32_t candidate) {
  if (candidate < 2u) {
    return 0u;
  }

  for (uint32_t divisor = 2u; divisor <= candidate / divisor; ++divisor) {
    if (candidate % divisor == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Checks whether candidate is prime by trying odd divisors up to its square
 * root. Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_skip_even(uint32_t candidate) {
  if (candidate < 2u) {
    return 0u;
  }

  if (candidate == 2u) {
    return 1u;
  }

  if ((candidate & 0x1u) == 0u) {
    return 0u;
  }

  for (uint32_t divisor = 3u; divisor <= candidate / divisor; divisor += 2u) {
    if (candidate % divisor == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Checks whether candidate is prime using the 6k +/- 1 wheel.
 * Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_wheel_6k(uint32_t candidate) {
  if (candidate < 2u) {
    return 0u;
  }

  if (candidate == 2u || candidate == 3u) {
    return 1u;
  }

  if (candidate % 2u == 0u || candidate % 3u == 0u) {
    return 0u;
  }

  for (uint32_t divisor = 5u; divisor <= candidate / divisor; divisor += 6u) {
    if (candidate % divisor == 0u || candidate % (divisor + 2u) == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Checks whether candidate is prime using a wheel of increments that skips
 * multiples of 2, 3 and 5. Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_wheel_30(uint32_t candidate) {
  static const uint8_t wheel_increments[8] = {4, 2, 4, 2, 4, 6, 2, 6};

  if (candidate < 2u) {
    return 0u;
  }

  if (candidate == 2u || candidate == 3u || candidate == 5u) {
    return 1u;
  }

  if (candidate % 2u == 0u || candidate % 3u == 0u || candidate % 5u == 0u) {
    return 0u;
  }

  size_t increment_index = 0u;

  for (uint32_t divisor = 7u; divisor <= candidate / divisor;
       divisor += wheel_increments[increment_index]) {
    if (candidate % divisor == 0u) {
      return 0u;
    }

    increment_index = (increment_index + 1u) & 0x7u;
  }

  return 1u;
}

/*
 * Checks whether candidate is prime by recursing over divisors from the given
 * starting divisor. Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_recursive_divisor(uint32_t candidate, uint32_t divisor) {
  if (candidate < 2u) {
    return 0u;
  }

  if (divisor > candidate / divisor) {
    return 1u;
  }

  if (candidate % divisor == 0u) {
    return 0u;
  }

  return is_prime_recursive_divisor(candidate,
                                    divisor == 2u ? 3u : divisor + 2u);
}

/*
 * Checks whether candidate is prime by comparing against a small prime table,
 * then using the 6k wheel. Returns 1 if prime, otherwise 0.
 */
uint32_t is_prime_small_table_then_wheel(uint32_t candidate) {
  static const uint8_t small_primes[SMALL_PRIME_COUNT] = {
      2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47};

  if (candidate < 2u) {
    return 0u;
  }

  for (size_t i = 0; i < SMALL_PRIME_COUNT; ++i) {
    if (candidate == small_primes[i]) {
      return 1u;
    }

    if (candidate % small_primes[i] == 0u) {
      return 0u;
    }
  }

  for (uint32_t divisor = FIRST_WHEEL_CANDIDATE; divisor <= candidate / divisor;
       divisor += 6u) {
    if (candidate % divisor == 0u || candidate % (divisor + 2u) == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Finds the smallest prime factor of candidate, or returns candidate when it is
 * prime or below 2. Returns the smallest prime factor.
 */
uint32_t smallest_prime_factor(uint32_t candidate) {
  if (candidate < 2u) {
    return candidate;
  }

  if ((candidate & 0x1u) == 0u) {
    return 2u;
  }

  if (candidate % 3u == 0u) {
    return 3u;
  }

  for (uint32_t divisor = 5u; divisor <= candidate / divisor; divisor += 6u) {
    if (candidate % divisor == 0u) {
      return divisor;
    }

    if (candidate % (divisor + 2u) == 0u) {
      return divisor + 2u;
    }
  }

  return candidate;
}

/*
 * Counts the primes from lower_bound to upper_bound inclusive, using the 6k
 * wheel test. Returns the number of primes in the range.
 */
uint32_t count_primes_range(uint32_t lower_bound, uint32_t upper_bound) {
  uint32_t prime_count = 0u;

  for (uint32_t candidate = lower_bound; candidate <= upper_bound;
       ++candidate) {
    prime_count += is_prime_wheel_6k(candidate);
  }

  return prime_count;
}

/*
 * Finds the smallest prime greater than or equal to candidate, stepping over
 * odd numbers. Returns the next prime.
 */
uint32_t next_prime_wheel(uint32_t candidate) {
  if (candidate <= 2u) {
    return 2u;
  }

  if ((candidate & 0x1u) == 0u) {
    ++candidate;
  }

  while (is_prime_wheel_30(candidate) == 0u) {
    candidate += 2u;
  }

  return candidate;
}

/*
 * Runs every primality helper on a candidate derived from argc and argv[0] and
 * folds the results into an exit code. Returns the low bits of the combined
 * checksum, plus 1 when argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  uint32_t candidate = (uint32_t)argc * CANDIDATE_ARGC_MULTIPLIER +
                       (unsigned char)argv[0][0] + CANDIDATE_OFFSET;
  uint32_t lower_bound =
      LOWER_BOUND_OFFSET + ((uint32_t)(unsigned)argc & LOWER_BOUND_ARGC_MASK);
  uint32_t upper_bound = lower_bound + PRIME_RANGE_WIDTH;

  uint32_t checksum =
      is_prime_naive_all(candidate) + is_prime_half_bound(candidate) +
      is_prime_sqrt_bound(candidate) + is_prime_skip_even(candidate) +
      is_prime_wheel_6k(candidate) + is_prime_wheel_30(candidate) +
      is_prime_recursive_divisor(candidate, 2u) +
      is_prime_small_table_then_wheel(candidate) +
      smallest_prime_factor(candidate) +
      count_primes_range(lower_bound, upper_bound) +
      next_prime_wheel(candidate + NEXT_PRIME_SEARCH_OFFSET);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
