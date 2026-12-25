// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define FIXED_POINT_SCALE 1024
#define COEFFICIENT_COUNT 3u
#define UINT64_SIGN_BIT_INDEX 63u
#define SAMPLE_COUNT 32u
#define SAMPLE_STEP 96
#define ITERATION_COUNT 10u
#define RESIDUAL_TOLERANCE 2
#define BRACKET_TOLERANCE 8
#define TOLERANCE_MAX_ITERATIONS 16u
#define DISCRETE_TABLE_ITERATIONS 6u
#define EXIT_CODE_MASK 0x7fu

/*
 * Evaluates the polynomial at point using Horner's rule on fixed-point
 * coefficients. Returns the scaled value of the polynomial at point.
 */
int64_t false_position_evaluate_polynomial(const int64_t *coefficients,
                                           size_t coefficient_count,
                                           int64_t point) {
  int64_t accumulator = 0;

  for (size_t i = coefficient_count; i > 0u; --i) {
    accumulator =
        (accumulator * point) / FIXED_POINT_SCALE + coefficients[i - 1u];
  }

  return accumulator;
}

/*
 * Computes the root estimate of the secant line by dividing the cross products
 * by the function difference. Returns the estimate, or the midpoint when the
 * function values are equal.
 */
int64_t false_position_secant_step_by_division(int64_t lower_bound,
                                               int64_t lower_function_value,
                                               int64_t upper_bound,
                                               int64_t upper_function_value) {
  int64_t denominator = upper_function_value - lower_function_value;

  if (denominator == 0) {
    return lower_bound + (upper_bound - lower_bound) / 2;
  }

  return (lower_bound * upper_function_value -
          upper_bound * lower_function_value) /
         denominator;
}

/*
 * Computes the root estimate of the secant line by subtracting a scaled step
 * from the upper bound. Returns the estimate, or the midpoint when the function
 * values are equal.
 */
int64_t false_position_secant_step_by_delta(int64_t lower_bound,
                                            int64_t lower_function_value,
                                            int64_t upper_bound,
                                            int64_t upper_function_value) {
  int64_t denominator = upper_function_value - lower_function_value;

  if (denominator == 0) {
    return lower_bound + (upper_bound - lower_bound) / 2;
  }

  return upper_bound -
         (upper_function_value * (upper_bound - lower_bound)) / denominator;
}

/*
 * Checks whether two values have the same sign by testing the sign bit of their
 * XOR. Returns 1 if both are nonzero with the same sign, otherwise 0.
 */
int false_position_has_same_sign(int64_t first, int64_t second) {
  if (first == 0 || second == 0) {
    return 0;
  }

  return (((uint64_t)first ^ (uint64_t)second) >> UINT64_SIGN_BIT_INDEX) == 0u;
}

/*
 * Runs regula falsi for a fixed number of iterations, keeping the bracket
 * endpoint that shares the sign. Returns the last estimate.
 */
int64_t false_position_classic_loop(const int64_t *coefficients,
                                    size_t coefficient_count,
                                    int64_t lower_bound, int64_t upper_bound,
                                    size_t iteration_count) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < iteration_count; ++i) {
    estimate = false_position_secant_step_by_division(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);

    if (estimate_function_value == 0) {
      return estimate;
    }

    if (false_position_has_same_sign(lower_function_value,
                                     estimate_function_value)) {
      lower_bound = estimate;
      lower_function_value = estimate_function_value;
    } else {
      upper_bound = estimate;
      upper_function_value = estimate_function_value;
    }
  }

  return estimate;
}

/*
 * Runs regula falsi until the function value at the estimate is within
 * tolerance or the iteration limit is hit. Returns the last estimate.
 */
int64_t false_position_with_residual_tolerance(
    const int64_t *coefficients, size_t coefficient_count, int64_t lower_bound,
    int64_t upper_bound, int64_t tolerance, size_t maximum_iterations) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < maximum_iterations; ++i) {
    estimate = false_position_secant_step_by_delta(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);
    int64_t absolute_function_value = (estimate_function_value < 0)
                                          ? -estimate_function_value
                                          : estimate_function_value;

    if (absolute_function_value <= tolerance) {
      return estimate;
    }

    if (false_position_has_same_sign(lower_function_value,
                                     estimate_function_value)) {
      lower_bound = estimate;
      lower_function_value = estimate_function_value;
    } else {
      upper_bound = estimate;
      upper_function_value = estimate_function_value;
    }
  }

  return estimate;
}

/*
 * Runs regula falsi until the bracket width is within tolerance or the
 * iteration limit is hit. Returns the last estimate.
 */
int64_t false_position_with_bracket_tolerance(
    const int64_t *coefficients, size_t coefficient_count, int64_t lower_bound,
    int64_t upper_bound, int64_t tolerance, size_t maximum_iterations) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < maximum_iterations; ++i) {
    int64_t bracket_width = (upper_bound >= lower_bound)
                                ? (upper_bound - lower_bound)
                                : (lower_bound - upper_bound);

    if (bracket_width <= tolerance) {
      break;
    }

    estimate = false_position_secant_step_by_delta(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);

    if (estimate_function_value == 0) {
      return estimate;
    }

    if (false_position_has_same_sign(lower_function_value,
                                     estimate_function_value)) {
      lower_bound = estimate;
      lower_function_value = estimate_function_value;
    } else {
      upper_bound = estimate;
      upper_function_value = estimate_function_value;
    }
  }

  return estimate;
}

/*
 * Runs the Illinois variant of regula falsi, halving the stale endpoint's
 * function value on repeated updates. Returns the last estimate.
 */
int64_t false_position_illinois_loop(const int64_t *coefficients,
                                     size_t coefficient_count,
                                     int64_t lower_bound, int64_t upper_bound,
                                     size_t iteration_count) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int last_update_side = 0;
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < iteration_count; ++i) {
    estimate = false_position_secant_step_by_delta(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);

    if (estimate_function_value == 0) {
      return estimate;
    }

    if (false_position_has_same_sign(lower_function_value,
                                     estimate_function_value)) {
      lower_bound = estimate;
      lower_function_value = estimate_function_value;

      if (last_update_side == -1) {
        upper_function_value /= 2;
      }

      last_update_side = -1;
    } else {
      upper_bound = estimate;
      upper_function_value = estimate_function_value;

      if (last_update_side == 1) {
        lower_function_value /= 2;
      }

      last_update_side = 1;
    }
  }

  return estimate;
}

/*
 * Runs the Pegasus variant of regula falsi, scaling the retained endpoint's
 * function value on repeated updates. Returns the last estimate.
 */
int64_t false_position_pegasus_loop(const int64_t *coefficients,
                                    size_t coefficient_count,
                                    int64_t lower_bound, int64_t upper_bound,
                                    size_t iteration_count) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < iteration_count; ++i) {
    estimate = false_position_secant_step_by_delta(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);

    if (estimate_function_value == 0) {
      return estimate;
    }

    if (false_position_has_same_sign(upper_function_value,
                                     estimate_function_value)) {
      int64_t denominator = upper_function_value + estimate_function_value;

      if (denominator != 0) {
        lower_function_value =
            (lower_function_value * upper_function_value) / denominator;
      }
    } else {
      lower_bound = upper_bound;
      lower_function_value = upper_function_value;
    }

    upper_bound = estimate;
    upper_function_value = estimate_function_value;
  }

  return estimate;
}

/*
 * Runs the Anderson-Bjork variant of regula falsi, damping the retained
 * endpoint's function value. Returns the last estimate.
 */
int64_t false_position_anderson_bjork_loop(const int64_t *coefficients,
                                           size_t coefficient_count,
                                           int64_t lower_bound,
                                           int64_t upper_bound,
                                           size_t iteration_count) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < iteration_count; ++i) {
    estimate = false_position_secant_step_by_delta(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);

    if (estimate_function_value == 0) {
      return estimate;
    }

    if (false_position_has_same_sign(upper_function_value,
                                     estimate_function_value)) {
      int64_t damping_factor = 0;

      if (upper_function_value != 0) {
        int64_t scaled_ratio = (estimate_function_value * FIXED_POINT_SCALE) /
                               upper_function_value;

        damping_factor = FIXED_POINT_SCALE - scaled_ratio;
      }

      if (damping_factor <= 0) {
        damping_factor = FIXED_POINT_SCALE / 2;
      }

      lower_function_value =
          (lower_function_value * damping_factor) / FIXED_POINT_SCALE;
    } else {
      lower_bound = upper_bound;
      lower_function_value = upper_function_value;
    }

    upper_bound = estimate;
    upper_function_value = estimate_function_value;
  }

  return estimate;
}

/*
 * Runs regula falsi, choosing which endpoint to replace with conditional
 * expressions. Returns the last estimate.
 */
int64_t false_position_branchless_update(const int64_t *coefficients,
                                         size_t coefficient_count,
                                         int64_t lower_bound,
                                         int64_t upper_bound,
                                         size_t iteration_count) {
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, upper_bound);
  int64_t estimate = lower_bound;

  for (size_t i = 0; i < iteration_count; ++i) {
    estimate = false_position_secant_step_by_delta(
        lower_bound, lower_function_value, upper_bound, upper_function_value);

    int64_t estimate_function_value = false_position_evaluate_polynomial(
        coefficients, coefficient_count, estimate);
    int should_replace_lower_bound = false_position_has_same_sign(
        lower_function_value, estimate_function_value);

    lower_bound = should_replace_lower_bound ? estimate : lower_bound;
    lower_function_value = should_replace_lower_bound ? estimate_function_value
                                                      : lower_function_value;
    upper_bound = should_replace_lower_bound ? upper_bound : estimate;
    upper_function_value = should_replace_lower_bound ? upper_function_value
                                                      : estimate_function_value;
  }

  return estimate;
}

/*
 * Runs regula falsi with one recursive call per step, up to depth steps.
 * Returns the last estimate, or the estimate where a root is found.
 */
int64_t false_position_recursive(const int64_t *coefficients,
                                 size_t coefficient_count, int64_t lower_bound,
                                 int64_t lower_function_value,
                                 int64_t upper_bound,
                                 int64_t upper_function_value, size_t depth) {
  int64_t estimate = false_position_secant_step_by_delta(
      lower_bound, lower_function_value, upper_bound, upper_function_value);

  if (depth == 0u) {
    return estimate;
  }

  int64_t estimate_function_value = false_position_evaluate_polynomial(
      coefficients, coefficient_count, estimate);

  if (estimate_function_value == 0) {
    return estimate;
  }

  if (false_position_has_same_sign(lower_function_value,
                                   estimate_function_value)) {
    return false_position_recursive(coefficients, coefficient_count, estimate,
                                    estimate_function_value, upper_bound,
                                    upper_function_value, depth - 1u);
  }

  return false_position_recursive(coefficients, coefficient_count, lower_bound,
                                  lower_function_value, estimate,
                                  estimate_function_value, depth - 1u);
}

/*
 * Finds a root estimate on a table of sampled points by repeatedly narrowing
 * the index range. Returns the root estimate, or 0 when count is below 2.
 */
int64_t false_position_discrete_table(const int64_t *x_values,
                                      const int64_t *y_values, size_t count) {
  if (count < 2u) {
    return 0;
  }

  size_t lower_index = 0u;
  size_t upper_index = count - 1u;

  for (size_t i = 0;
       i < DISCRETE_TABLE_ITERATIONS && lower_index + 1u < upper_index; ++i) {
    int64_t candidate_x = false_position_secant_step_by_delta(
        x_values[lower_index], y_values[lower_index], x_values[upper_index],
        y_values[upper_index]);
    size_t middle_index = lower_index + (upper_index - lower_index) / 2u;

    for (size_t j = lower_index + 1u; j < upper_index; ++j) {
      if (x_values[j] >= candidate_x) {
        middle_index = j;
        break;
      }
    }

    if (false_position_has_same_sign(y_values[lower_index],
                                     y_values[middle_index])) {
      lower_index = middle_index;
    } else {
      upper_index = middle_index;
    }
  }

  return false_position_secant_step_by_delta(
      x_values[lower_index], y_values[lower_index], x_values[upper_index],
      y_values[upper_index]);
}

/*
 * Looks up the value at query in a table sorted by x_values, interpolating
 * linearly between the bracketing entries. Returns the first or last entry's
 * value when query lies outside the table, or 0 when count is 0.
 */
int64_t false_position_interpolate_table_value(const int64_t *x_values,
                                               const int64_t *y_values,
                                               size_t count, int64_t query) {
  if (count == 0u) {
    return 0;
  }

  if (query <= x_values[0]) {
    return y_values[0];
  }

  if (query >= x_values[count - 1u]) {
    return y_values[count - 1u];
  }

  size_t lower_index = 0u;
  size_t upper_index = count - 1u;

  while (upper_index - lower_index > 1u) {
    size_t middle_index = lower_index + (upper_index - lower_index) / 2u;

    if (x_values[middle_index] <= query) {
      lower_index = middle_index;
    } else {
      upper_index = middle_index;
    }
  }

  int64_t x_span = x_values[upper_index] - x_values[lower_index];
  int64_t y_span = y_values[upper_index] - y_values[lower_index];

  return y_values[lower_index] +
         ((query - x_values[lower_index]) * y_span) / x_span;
}

/*
 * Runs every regula falsi variant on a polynomial derived from argc and folds
 * the results into an exit code. Returns the low bits of the combined checksum,
 * plus 1 when argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  int64_t base_offset = (int64_t)(argc & 0x7);

  // P(x) = x^2 - (2 + base_offset) in fixed point, positive root in [1, 4].
  int64_t coefficients[COEFFICIENT_COUNT] = {
      -(2 + base_offset) * FIXED_POINT_SCALE, 0, FIXED_POINT_SCALE};
  int64_t lower_bound = FIXED_POINT_SCALE;
  int64_t upper_bound = 4 * FIXED_POINT_SCALE;
  int64_t lower_function_value = false_position_evaluate_polynomial(
      coefficients, COEFFICIENT_COUNT, lower_bound);
  int64_t upper_function_value = false_position_evaluate_polynomial(
      coefficients, COEFFICIENT_COUNT, upper_bound);
  int64_t x_values[SAMPLE_COUNT];
  int64_t y_values[SAMPLE_COUNT];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    x_values[i] = lower_bound + (int64_t)i * SAMPLE_STEP;
    y_values[i] = false_position_evaluate_polynomial(
        coefficients, COEFFICIENT_COUNT, x_values[i]);
  }

  int64_t checksum = 0;

  checksum += false_position_secant_step_by_division(
      lower_bound, lower_function_value, upper_bound, upper_function_value);
  checksum += false_position_secant_step_by_delta(
      lower_bound, lower_function_value, upper_bound, upper_function_value);
  checksum +=
      false_position_has_same_sign(lower_function_value, upper_function_value);
  checksum +=
      false_position_classic_loop(coefficients, COEFFICIENT_COUNT, lower_bound,
                                  upper_bound, ITERATION_COUNT);
  checksum += false_position_with_residual_tolerance(
      coefficients, COEFFICIENT_COUNT, lower_bound, upper_bound,
      RESIDUAL_TOLERANCE, TOLERANCE_MAX_ITERATIONS);
  checksum += false_position_with_bracket_tolerance(
      coefficients, COEFFICIENT_COUNT, lower_bound, upper_bound,
      BRACKET_TOLERANCE, TOLERANCE_MAX_ITERATIONS);
  checksum +=
      false_position_illinois_loop(coefficients, COEFFICIENT_COUNT, lower_bound,
                                   upper_bound, ITERATION_COUNT);
  checksum +=
      false_position_pegasus_loop(coefficients, COEFFICIENT_COUNT, lower_bound,
                                  upper_bound, ITERATION_COUNT);
  checksum += false_position_anderson_bjork_loop(coefficients,
                                                 COEFFICIENT_COUNT, lower_bound,
                                                 upper_bound, ITERATION_COUNT);
  checksum += false_position_branchless_update(coefficients, COEFFICIENT_COUNT,
                                               lower_bound, upper_bound,
                                               ITERATION_COUNT);
  checksum += false_position_recursive(
      coefficients, COEFFICIENT_COUNT, lower_bound, lower_function_value,
      upper_bound, upper_function_value, ITERATION_COUNT);
  checksum += false_position_discrete_table(x_values, y_values, SAMPLE_COUNT);
  checksum += false_position_interpolate_table_value(
      x_values, y_values, SAMPLE_COUNT, x_values[16] + base_offset);

  uint64_t combined_checksum = (uint64_t)checksum ^ (uint64_t)(argv[0][0] == 0);

  return (int)(combined_checksum & EXIT_CODE_MASK);
}
