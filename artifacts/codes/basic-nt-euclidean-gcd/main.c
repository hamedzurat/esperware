// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 16
#define EXIT_CODE_MASK 0x7fu

struct GcdResult {
  uint64_t value;
  uint32_t step_count;
};

struct FractionU64 {
  uint64_t numerator;
  uint64_t denominator;
};

/*
 * Computes the GCD with the iterative Euclidean algorithm using modulo.
 * Returns the GCD.
 */
uint64_t gcd_modulo_iterative(uint64_t first_value, uint64_t second_value) {
  while (second_value != 0u) {
    uint64_t remainder = first_value % second_value;

    first_value = second_value;
    second_value = remainder;
  }

  return first_value;
}

/*
 * Computes the GCD with the recursive Euclidean algorithm using modulo.
 * Returns the GCD.
 */
uint64_t gcd_modulo_recursive(uint64_t first_value, uint64_t second_value) {
  return second_value == 0u
             ? first_value
             : gcd_modulo_recursive(second_value, first_value % second_value);
}

/*
 * Computes the GCD by repeated subtraction.
 * Returns the GCD, or the other input when one input is 0.
 */
uint64_t gcd_subtraction_iterative(uint64_t first_value,
                                   uint64_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  while (first_value != second_value) {
    if (first_value > second_value) {
      first_value -= second_value;
    } else {
      second_value -= first_value;
    }
  }

  return first_value;
}

/*
 * Computes the GCD by repeated subtraction, selecting each update with a bit
 * mask. Returns the GCD, or the other input when one input is 0.
 */
uint64_t gcd_subtraction_branchless(uint64_t first_value,
                                    uint64_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  while (first_value != second_value) {
    uint64_t greater_mask = 0ULL - (uint64_t)(first_value > second_value);
    uint64_t first_difference = first_value - second_value;
    uint64_t second_difference = second_value - first_value;

    first_value =
        (greater_mask & first_difference) | (~greater_mask & first_value);
    second_value =
        (greater_mask & second_value) | (~greater_mask & second_difference);
  }

  return first_value;
}

/*
 * Computes the GCD with the modulo algorithm after ordering the inputs with a
 * branch. Returns the GCD.
 */
uint64_t gcd_modulo_swap_branch(uint64_t first_value, uint64_t second_value) {
  if (first_value < second_value) {
    uint64_t swapped_value = first_value;

    first_value = second_value;
    second_value = swapped_value;
  }

  while (second_value != 0u) {
    uint64_t remainder = first_value % second_value;

    first_value = second_value;
    second_value = remainder;
  }

  return first_value;
}

/*
 * Computes the GCD with the modulo algorithm, unrolled to two modulo steps per
 * loop. Returns the GCD.
 */
uint64_t gcd_modulo_unrolled_2x(uint64_t first_value, uint64_t second_value) {
  while (second_value != 0u) {
    first_value %= second_value;

    if (first_value == 0u) {
      return second_value;
    }

    second_value %= first_value;
  }

  return first_value;
}

/*
 * Computes the GCD of the absolute values of two signed inputs.
 * Returns the GCD.
 */
uint64_t gcd_signed_absolute(int64_t first_input, int64_t second_input) {
  uint64_t first_absolute_value =
      first_input < 0 ? (0ULL - (uint64_t)first_input) : (uint64_t)first_input;
  uint64_t second_absolute_value = second_input < 0
                                       ? (0ULL - (uint64_t)second_input)
                                       : (uint64_t)second_input;

  while (second_absolute_value != 0u) {
    uint64_t remainder = first_absolute_value % second_absolute_value;

    first_absolute_value = second_absolute_value;
    second_absolute_value = remainder;
  }

  return first_absolute_value;
}

/*
 * Folds the GCD across an array, stopping early once the running GCD reaches 1.
 * Returns the GCD of all values, or 0 for an empty array.
 */
uint64_t gcd_array_fold(const uint64_t *values, size_t count) {
  if (count == 0u) {
    return 0u;
  }

  uint64_t gcd_value = values[0];

  for (size_t i = 1u; i < count && gcd_value != 1u; ++i) {
    gcd_value = gcd_modulo_iterative(gcd_value, values[i]);
  }

  return gcd_value;
}

/*
 * Computes the LCM from the GCD, returning 0 if either input is 0.
 * Returns the LCM.
 */
uint64_t gcd_lcm_safe(uint64_t first_value, uint64_t second_value) {
  if (first_value == 0u || second_value == 0u) {
    return 0u;
  }

  return (first_value / gcd_modulo_iterative(first_value, second_value)) *
         second_value;
}

/*
 * Computes the GCD while counting the modulo steps.
 * Returns the GCD in value, along with the step count.
 */
struct GcdResult gcd_count_steps(uint64_t first_value, uint64_t second_value) {
  struct GcdResult result = {0u, 0u};

  while (second_value != 0u) {
    uint64_t remainder = first_value % second_value;

    first_value = second_value;
    second_value = remainder;
    ++result.step_count;
  }

  result.value = first_value;
  return result;
}

/*
 * Reduces a fraction by the GCD of its terms, leaving a zero denominator
 * unchanged. Returns the reduced fraction.
 */
struct FractionU64 gcd_reduce_fraction(uint64_t numerator,
                                       uint64_t denominator) {
  struct FractionU64 reduced = {numerator, denominator};

  if (denominator == 0u) {
    return reduced;
  }

  uint64_t gcd_value = gcd_modulo_iterative(numerator, denominator);

  reduced.numerator = numerator / gcd_value;
  reduced.denominator = denominator / gcd_value;
  return reduced;
}

/*
 * Returns the smallest GCD of each adjacent pair in the array.
 * Returns 0 when the array has fewer than two values.
 */
uint64_t gcd_pairwise_min(const uint64_t *values, size_t count) {
  uint64_t minimum_gcd = UINT64_MAX;

  for (size_t i = 0; i + 1u < count; ++i) {
    uint64_t gcd_value = gcd_modulo_iterative(values[i], values[i + 1u]);

    if (gcd_value < minimum_gcd) {
      minimum_gcd = gcd_value;
    }
  }

  return count < 2u ? 0u : minimum_gcd;
}

int main(int argc, char **argv) {
  uint64_t first_input =
      (uint64_t)(unsigned)argc * 12u + (unsigned char)argv[0][0] + 6u;
  uint64_t second_input =
      first_input + 36u + (uint64_t)((unsigned)argc & 7u) * 6u;
  uint64_t values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = 12u * ((uint64_t)i + 1u) + (uint64_t)((unsigned)argc & 3u) * 6u;
  }

  struct GcdResult counted =
      gcd_count_steps(first_input * 7u, second_input * 5u);
  struct FractionU64 fraction =
      gcd_reduce_fraction(first_input * 3u, second_input * 3u);

  uint64_t checksum =
      gcd_modulo_iterative(first_input, second_input) +
      gcd_modulo_recursive(first_input, second_input) +
      gcd_subtraction_iterative(first_input & 255u, second_input & 255u) +
      gcd_subtraction_branchless(first_input & 255u, second_input & 255u) +
      gcd_modulo_swap_branch(first_input, second_input) +
      gcd_modulo_unrolled_2x(second_input, first_input) +
      gcd_signed_absolute(-(int64_t)first_input, (int64_t)second_input) +
      gcd_array_fold(values, VALUE_COUNT) +
      gcd_lcm_safe(first_input, second_input) + counted.value +
      counted.step_count + fraction.numerator + fraction.denominator +
      gcd_pairwise_min(values, VALUE_COUNT);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
