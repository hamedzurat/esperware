// @esw loop char bits
#include <stddef.h>
#include <stdint.h>

#define CUBE_ROOT_SEARCH_MAX 1625u

/*
 * Raises base to exponent, stopping early once the result would exceed limit.
 * Returns the power, or limit + 1 if it exceeds limit.
 */
static uint64_t power_saturating_u64(uint64_t base, unsigned exponent,
                                     uint64_t limit) {
  uint64_t accumulator = 1u;

  for (unsigned i = 0u; i < exponent; ++i) {
    if (base != 0u && accumulator > limit / base) {
      return limit + 1u;
    }

    accumulator *= base;
  }

  return accumulator;
}

/*
 * Finds the largest integer whose root_index-th power is at most value, using
 * binary search. Returns the integer root, 0 when root_index is 0, or value
 * when root_index is 1 or value is below 2.
 */
uint64_t nth_root_u64_binary_search(uint64_t value, unsigned root_index) {
  if (root_index == 0u) {
    return 0u;
  }

  if (root_index == 1u || value < 2u) {
    return value;
  }

  uint64_t low = 1u;
  uint64_t high = value;
  uint64_t answer = 1u;

  while (low <= high) {
    uint64_t middle = low + ((high - low) >> 1u);
    uint64_t power = power_saturating_u64(middle, root_index, value);

    if (power <= value) {
      answer = middle;
      low = middle + 1u;
    } else {
      high = middle - 1u;
    }
  }

  return answer;
}

/*
 * Finds the integer root_index-th root of value with Newton iteration, starting
 * from value. Returns the integer root, 0 when root_index is 0, or value when
 * root_index is 1 or value is below 2.
 */
uint64_t nth_root_u64_newton(uint64_t value, unsigned root_index) {
  if (root_index == 0u) {
    return 0u;
  }

  if (root_index == 1u || value < 2u) {
    return value;
  }

  uint64_t root_index_minus_one = (uint64_t)(root_index - 1u);
  uint64_t estimate = value;

  while (1) {
    uint64_t power = power_saturating_u64(estimate, root_index - 1u, value);
    uint64_t quotient = power > value ? 0u : (value / power);
    uint64_t next_estimate =
        (root_index_minus_one * estimate + quotient) / (uint64_t)root_index;

    if (next_estimate >= estimate) {
      return estimate;
    }

    estimate = next_estimate;
  }
}

/*
 * Finds the integer root_index-th root of value with Newton iteration, seeded
 * from the bit length of value. Returns the integer root, 0 when root_index is
 * 0, or value when root_index is 1 or value is below 2.
 */
uint64_t nth_root_u64_newton_shift_seed(uint64_t value, unsigned root_index) {
  if (root_index == 0u) {
    return 0u;
  }

  if (root_index == 1u || value < 2u) {
    return value;
  }

  unsigned bit_length = 0u;
  uint64_t shifted_value = value;

  while (shifted_value != 0u) {
    shifted_value >>= 1u;
    ++bit_length;
  }

  unsigned shift_amount = (bit_length + root_index - 1u) / root_index;
  uint64_t estimate = 1ull << (shift_amount < 63u ? shift_amount : 62u);
  uint64_t root_index_minus_one = (uint64_t)(root_index - 1u);

  while (1) {
    uint64_t power = power_saturating_u64(estimate, root_index - 1u, value);
    uint64_t quotient = power > value ? 0u : (value / power);
    uint64_t next_estimate =
        (root_index_minus_one * estimate + quotient) / (uint64_t)root_index;

    if (next_estimate >= estimate) {
      return estimate;
    }

    estimate = next_estimate;
  }
}

/*
 * Finds the largest integer whose cube is at most value, using binary search up
 * to CUBE_ROOT_SEARCH_MAX. Returns the integer cube root.
 */
uint32_t cube_root_u32_binary_search(uint32_t value) {
  uint32_t low = 0u;
  uint32_t high = CUBE_ROOT_SEARCH_MAX;
  uint32_t answer = 0u;

  while (low <= high) {
    uint32_t middle = low + ((high - low) >> 1u);
    uint64_t cube = (uint64_t)middle * (uint64_t)middle * (uint64_t)middle;

    if (cube <= (uint64_t)value) {
      answer = middle;
      low = middle + 1u;
    } else {
      if (middle == 0u) {
        break;
      }

      high = middle - 1u;
    }
  }

  return answer;
}

/*
 * Finds the integer cube root of value one digit at a time, from the most
 * significant digit down. Returns the integer cube root.
 */
uint32_t cube_root_u32_digit_by_digit(uint32_t value) {
  uint32_t root = 0u;

  for (int shift_amount = 30; shift_amount >= 0; shift_amount -= 3) {
    root += root;

    uint32_t trial_term = 3u * root * (root + 1u) + 1u;

    if ((value >> (unsigned)shift_amount) >= trial_term) {
      value -= trial_term << (unsigned)shift_amount;
      root += 1u;
    }
  }

  return root;
}

/*
 * Finds the integer cube root of value with Newton iteration, starting from
 * value. Returns the integer cube root.
 */
uint32_t cube_root_u32_newton(uint32_t value) {
  if (value < 2u) {
    return value;
  }

  uint64_t estimate = (uint64_t)value;
  uint64_t target = (uint64_t)value;

  while (1) {
    uint64_t square = estimate * estimate;
    uint64_t quotient = square > target ? 0u : (target / square);
    uint64_t next_estimate = (2u * estimate + quotient) / 3u;

    if (next_estimate >= estimate) {
      return (uint32_t)estimate;
    }

    estimate = next_estimate;
  }
}

/*
 * Finds the integer square root of value bit by bit, from the highest bit down.
 * Returns the floor of the square root.
 */
static uint64_t integer_square_root_u64(uint64_t value) {
  uint64_t result = 0u;
  uint64_t bit = 1ull << 62u;

  while (bit > value) {
    bit >>= 2u;
  }

  while (bit != 0u) {
    if (value >= result + bit) {
      value -= result + bit;
      result = (result >> 1u) + bit;
    } else {
      result >>= 1u;
    }

    bit >>= 2u;
  }

  return result;
}

/*
 * Finds the fourth root of value by taking the integer square root twice.
 * Returns the floor of the fourth root.
 */
uint64_t fourth_root_u64_nested_square_roots(uint64_t value) {
  return integer_square_root_u64(integer_square_root_u64(value));
}

/*
 * Refines the shift-seeded root with a Halley step, then corrects it to the
 * exact integer root. Returns the integer root_index-th root, 0 when root_index
 * is 0, or value when root_index is 1 or below 2.
 */
uint64_t nth_root_u64_halley(uint64_t value, unsigned root_index) {
  if (root_index == 0u) {
    return 0u;
  }

  if (root_index == 1u || value < 2u) {
    return value;
  }

  uint64_t estimate = nth_root_u64_newton_shift_seed(value, root_index);
  uint64_t root_index_plus_one = (uint64_t)(root_index + 1u);
  uint64_t root_index_minus_one = (uint64_t)(root_index - 1u);
  uint64_t power = power_saturating_u64(estimate, root_index, value);
  uint64_t numerator =
      root_index_plus_one * value + root_index_minus_one * power;
  uint64_t denominator =
      root_index_minus_one * value + root_index_plus_one * power;

  if (denominator == 0u) {
    return estimate;
  }

  uint64_t candidate = (estimate * (numerator / 1u)) / denominator;

  while (candidate != 0u &&
         power_saturating_u64(candidate, root_index, value) > value) {
    --candidate;
  }

  while (power_saturating_u64(candidate + 1u, root_index, value) <= value) {
    ++candidate;
  }

  return candidate;
}

/*
 * Finds the integer root_index-th root of value, rounded up when the root is
 * not exact. Returns the rounded-up root, or 0 when root_index is 0.
 */
uint64_t nth_root_u64_ceiling(uint64_t value, unsigned root_index) {
  uint64_t root = nth_root_u64_newton_shift_seed(value, root_index);

  if (root_index == 0u) {
    return 0u;
  }

  uint64_t power = power_saturating_u64(root, root_index, value);

  return (power < value) ? (root + 1u) : root;
}

/*
 * Finds the integer root_index-th root of value and reports whether it is
 * exact. Returns the root in the low 32 bits, with bit 32 set when the root is
 * exact.
 */
uint64_t nth_root_u64_exact_flag(uint64_t value, unsigned root_index) {
  uint64_t root = nth_root_u64_newton_shift_seed(value, root_index);
  uint64_t is_exact = (root_index != 0u &&
                       power_saturating_u64(root, root_index, value) == value)
                          ? 1u
                          : 0u;

  return (is_exact << 32u) | (root & 0xffffffffu);
}

/*
 * Estimates the root_index-th root of integer_value in Q16 fixed-point, using
 * four Newton steps. Returns the Q16 root, integer_value shifted left by 16
 * when root_index is 1, or 0 when root_index is 0.
 */
uint32_t nth_root_u32_fixed_q16(uint32_t integer_value, unsigned root_index) {
  if (root_index == 0u) {
    return 0u;
  }

  if (root_index == 1u) {
    return integer_value << 16u;
  }

  uint64_t target = (uint64_t)integer_value;
  uint32_t root_seed =
      (uint32_t)nth_root_u64_newton_shift_seed(target, root_index);
  uint64_t estimate = (uint64_t)root_seed << 16u;

  for (unsigned i = 0u; i < 4u; ++i) {
    uint64_t power = 1u << 16u;

    for (unsigned j = 0u; j < root_index - 1u; ++j) {
      power = (power * estimate) >> 16u;
    }

    if (power == 0u) {
      break;
    }

    uint64_t quotient = (target << 32u) / power;

    estimate = ((uint64_t)(root_index - 1u) * estimate + quotient) /
               (uint64_t)root_index;
  }

  return (uint32_t)estimate;
}

/*
 * Approximates the IQ magnitude sqrt(in_phase^2 + quadrature^2) with the
 * alpha-max-plus-beta-min rule, using 1 and 3/8 and no square root.
 * Returns the magnitude estimate, within about 7 percent of the true value.
 */
uint64_t approximate_iq_magnitude_alpha_beta(int32_t in_phase,
                                             int32_t quadrature) {
  uint32_t abs_in_phase =
      in_phase < 0 ? 0u - (uint32_t)in_phase : (uint32_t)in_phase;
  uint32_t abs_quadrature =
      quadrature < 0 ? 0u - (uint32_t)quadrature : (uint32_t)quadrature;

  if (abs_in_phase >= abs_quadrature) {
    return (uint64_t)abs_in_phase + ((uint64_t)abs_quadrature * 3u) / 8u;
  }

  return (uint64_t)abs_quadrature + ((uint64_t)abs_in_phase * 3u) / 8u;
}

/*
 * Runs every root variant on the same generated inputs and combines the
 * results. Returns an exit code derived from the combined value and the first
 * byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t input_seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t value_32 = (input_seed * 2654435761u) ^ (input_seed << 7u);
  uint64_t value_64 =
      ((uint64_t)value_32 << 16u) | (uint64_t)(input_seed * 997u);
  unsigned root_index = (input_seed % 4u) + 2u;
  uint64_t iq_magnitude_estimate = approximate_iq_magnitude_alpha_beta(
      (int32_t)(value_32 >> 16u), (int32_t)(0u - input_seed));

  uint64_t checksum =
      nth_root_u64_binary_search(value_64, root_index) ^
      nth_root_u64_newton(value_64, root_index) ^
      nth_root_u64_newton_shift_seed(value_64, root_index) ^
      (uint64_t)cube_root_u32_binary_search(value_32) ^
      (uint64_t)cube_root_u32_digit_by_digit(value_32) ^
      (uint64_t)cube_root_u32_newton(value_32) ^
      fourth_root_u64_nested_square_roots(value_64) ^
      nth_root_u64_halley(value_64, root_index) ^
      nth_root_u64_ceiling(value_64, root_index) ^
      nth_root_u64_exact_flag(value_64, root_index) ^
      (uint64_t)nth_root_u32_fixed_q16((value_32 & 0xfffu) + 2u, 3u);

  return (int)(((checksum ^ iq_magnitude_estimate) ^
                ((checksum ^ iq_magnitude_estimate) >> 32u)) &
               0x7fu) +
         (argv[0][0] == 0);
}
