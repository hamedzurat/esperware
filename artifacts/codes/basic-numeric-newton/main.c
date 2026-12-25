// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define FIXED_POINT_SCALE 1024
#define ISQRT_MAX_ITERATIONS 16u
#define ICBRT_MAX_ITERATIONS 20u
#define ICBRT_INITIAL_GUESS_LIMIT 1024u
#define DERIVATIVE_MINIMUM 4
#define BACKTRACKING_LIMIT 4u
#define INPUT_BASE 1000u
#define INPUT_STEP 37u
#define INPUT_ARGC_MASK 0x3fu
#define CUBE_ROOT_INPUT_MULTIPLIER 8u
#define INITIAL_ESTIMATE 3072
#define DAMPING_FACTOR_Q10 768
#define MAX_STEP 1024
#define EXIT_CODE_MASK 0x7fu

/*
 * Evaluates the polynomial at point using Horner's rule on fixed-point
 * coefficients. Returns the scaled value of the polynomial at point.
 */
int64_t newton_evaluate_polynomial_value(const int64_t *coefficients,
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
 * Evaluates the derivative of the polynomial at point using Horner's rule.
 * Returns the scaled value of the derivative at point.
 */
int64_t newton_evaluate_polynomial_derivative(const int64_t *coefficients,
                                              size_t coefficient_count,
                                              int64_t point) {
  int64_t accumulator = 0;

  for (size_t i = coefficient_count; i > 1u; --i) {
    accumulator = (accumulator * point) / FIXED_POINT_SCALE +
                  (int64_t)(i - 1u) * coefficients[i - 1u];
  }

  return accumulator;
}

/*
 * Evaluates the polynomial and its derivative at point in one pass.
 * Returns the polynomial value, and stores the derivative in out_derivative.
 */
int64_t newton_evaluate_polynomial_value_and_derivative(
    const int64_t *coefficients, size_t coefficient_count, int64_t point,
    int64_t *out_derivative) {
  int64_t value = 0;
  int64_t derivative = 0;

  for (size_t i = coefficient_count; i > 0u; --i) {
    derivative = (derivative * point) / FIXED_POINT_SCALE + value;
    value = (value * point) / FIXED_POINT_SCALE + coefficients[i - 1u];
  }

  *out_derivative = derivative;

  return value;
}

/*
 * Runs Newton iterations for a fixed number of steps, stopping early if the
 * derivative is zero. Returns the last estimate.
 */
int64_t newton_with_fixed_iterations(const int64_t *coefficients,
                                     size_t coefficient_count, int64_t estimate,
                                     size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t derivative = 0;
    int64_t value = newton_evaluate_polynomial_value_and_derivative(
        coefficients, coefficient_count, estimate, &derivative);

    if (derivative == 0) {
      break;
    }

    estimate -= (value * FIXED_POINT_SCALE) / derivative;
  }

  return estimate;
}

/*
 * Runs Newton iterations until the step is within tolerance or the iteration
 * limit is hit. Returns the last estimate.
 */
int64_t newton_with_tolerance_stop(const int64_t *coefficients,
                                   size_t coefficient_count, int64_t estimate,
                                   int64_t tolerance,
                                   size_t maximum_iterations) {
  for (size_t i = 0; i < maximum_iterations; ++i) {
    int64_t derivative = 0;
    int64_t value = newton_evaluate_polynomial_value_and_derivative(
        coefficients, coefficient_count, estimate, &derivative);

    if (derivative == 0) {
      break;
    }

    int64_t step = (value * FIXED_POINT_SCALE) / derivative;

    estimate -= step;

    int64_t absolute_step = (step < 0) ? -step : step;

    if (absolute_step <= tolerance) {
      break;
    }
  }

  return estimate;
}

/*
 * Runs damped Newton iterations, scaling each step by the damping factor.
 * Returns the last estimate.
 */
int64_t newton_damped_step(const int64_t *coefficients,
                           size_t coefficient_count, int64_t estimate,
                           int64_t damping_factor, size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t value = newton_evaluate_polynomial_value(
        coefficients, coefficient_count, estimate);
    int64_t derivative = newton_evaluate_polynomial_derivative(
        coefficients, coefficient_count, estimate);

    if (derivative == 0) {
      break;
    }

    int64_t step = (value * FIXED_POINT_SCALE) / derivative;

    estimate -= (step * damping_factor) / FIXED_POINT_SCALE;
  }

  return estimate;
}

/*
 * Runs Newton iterations with each step clamped to plus or minus max_step.
 * Returns the last estimate.
 */
int64_t newton_clamped_step(const int64_t *coefficients,
                            size_t coefficient_count, int64_t estimate,
                            int64_t max_step, size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t derivative = 0;
    int64_t value = newton_evaluate_polynomial_value_and_derivative(
        coefficients, coefficient_count, estimate, &derivative);
    int64_t absolute_derivative = (derivative < 0) ? -derivative : derivative;

    if (absolute_derivative < DERIVATIVE_MINIMUM) {
      break;
    }

    int64_t step = (value * FIXED_POINT_SCALE) / derivative;

    if (step > max_step) {
      step = max_step;
    }

    if (step < -max_step) {
      step = -max_step;
    }

    estimate -= step;
  }

  return estimate;
}

/*
 * Runs Newton iterations with the derivative fixed at its value at the starting
 * estimate. Returns the last estimate, or the starting estimate when that
 * derivative is zero.
 */
int64_t newton_fixed_slope(const int64_t *coefficients,
                           size_t coefficient_count, int64_t estimate,
                           size_t iteration_count) {
  int64_t initial_derivative = newton_evaluate_polynomial_derivative(
      coefficients, coefficient_count, estimate);

  if (initial_derivative == 0) {
    return estimate;
  }

  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t value = newton_evaluate_polynomial_value(
        coefficients, coefficient_count, estimate);

    estimate -= (value * FIXED_POINT_SCALE) / initial_derivative;
  }

  return estimate;
}

/*
 * Runs Newton iterations, halving each step up to BACKTRACKING_LIMIT times
 * until the residual does not grow. Returns the last estimate.
 */
int64_t newton_backtracking(const int64_t *coefficients,
                            size_t coefficient_count, int64_t estimate,
                            size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t derivative = 0;
    int64_t value = newton_evaluate_polynomial_value_and_derivative(
        coefficients, coefficient_count, estimate, &derivative);

    if (derivative == 0) {
      break;
    }

    int64_t absolute_value = (value < 0) ? -value : value;
    int64_t step = (value * FIXED_POINT_SCALE) / derivative;

    for (size_t k = 0; k < BACKTRACKING_LIMIT; ++k) {
      int64_t trial_value = newton_evaluate_polynomial_value(
          coefficients, coefficient_count, estimate - step);
      int64_t absolute_trial_value =
          (trial_value < 0) ? -trial_value : trial_value;

      if (absolute_trial_value <= absolute_value) {
        break;
      }

      step /= 2;
    }

    estimate -= step;
  }

  return estimate;
}

/*
 * Computes the integer square root of value with Newton's method.
 * Returns the largest integer whose square is at most value, up to the
 * iteration limit.
 */
uint32_t newton_integer_square_root(uint32_t value) {
  if (value < 2u) {
    return value;
  }

  uint32_t root_estimate = value;

  for (size_t i = 0; i < ISQRT_MAX_ITERATIONS; ++i) {
    uint32_t next_estimate = (root_estimate + value / root_estimate) / 2u;

    if (next_estimate >= root_estimate) {
      return root_estimate;
    }

    root_estimate = next_estimate;
  }

  return root_estimate;
}

/*
 * Computes the integer cube root of value with Newton's method.
 * Returns the cube root estimate, up to the iteration limit.
 */
uint32_t newton_integer_cube_root(uint32_t value) {
  if (value < 2u) {
    return value;
  }

  uint32_t root_estimate =
      (value > ICBRT_INITIAL_GUESS_LIMIT) ? ICBRT_INITIAL_GUESS_LIMIT : value;

  for (size_t i = 0; i < ICBRT_MAX_ITERATIONS; ++i) {
    uint32_t squared_estimate = root_estimate * root_estimate;

    if (squared_estimate == 0u) {
      break;
    }

    uint32_t next_estimate =
        (2u * root_estimate + value / squared_estimate) / 3u;

    if (next_estimate >= root_estimate) {
      return root_estimate;
    }

    root_estimate = next_estimate;
  }

  return root_estimate;
}

/*
 * Runs Halley iterations, which use the second derivative for a cubic-order
 * step. Returns the last estimate, or stops early when the denominator is zero.
 */
int64_t newton_halley_step(const int64_t *coefficients,
                           size_t coefficient_count, int64_t estimate,
                           size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t value = newton_evaluate_polynomial_value(
        coefficients, coefficient_count, estimate);
    int64_t derivative = newton_evaluate_polynomial_derivative(
        coefficients, coefficient_count, estimate);
    int64_t second_derivative =
        (coefficient_count > 2u) ? (2 * coefficients[2]) : 0;
    int64_t denominator =
        2 * derivative * derivative - (value * second_derivative);

    if (denominator == 0) {
      break;
    }

    estimate -= (2 * value * derivative * FIXED_POINT_SCALE) / denominator;
  }

  return estimate;
}

/*
 * Runs every Newton variant on a polynomial derived from argc and folds the
 * results into an exit code. Returns the low bits of the combined checksum,
 * plus 1 when argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  int64_t base_offset = (int64_t)(argc & 0x7);

  // P(x) = x^2 - (3 + base_offset) in fixed point.
  int64_t coefficients[3] = {-(3 + base_offset) * FIXED_POINT_SCALE, 0,
                             FIXED_POINT_SCALE};
  int64_t initial_estimate = INITIAL_ESTIMATE;
  int64_t initial_derivative = 0;
  int64_t initial_value = newton_evaluate_polynomial_value_and_derivative(
      coefficients, 3u, initial_estimate, &initial_derivative);
  uint32_t input_value =
      INPUT_BASE + (uint32_t)(argc & INPUT_ARGC_MASK) * INPUT_STEP;
  int64_t checksum = initial_value + initial_derivative;

  checksum +=
      newton_evaluate_polynomial_value(coefficients, 3u, initial_estimate);
  checksum +=
      newton_evaluate_polynomial_derivative(coefficients, 3u, initial_estimate);
  checksum +=
      newton_with_fixed_iterations(coefficients, 3u, initial_estimate, 6u);
  checksum +=
      newton_with_tolerance_stop(coefficients, 3u, initial_estimate, 2, 10u);
  checksum += newton_damped_step(coefficients, 3u, initial_estimate,
                                 DAMPING_FACTOR_Q10, 8u);
  checksum +=
      newton_clamped_step(coefficients, 3u, initial_estimate, MAX_STEP, 8u);
  checksum += newton_fixed_slope(coefficients, 3u, initial_estimate, 8u);
  checksum += newton_backtracking(coefficients, 3u, initial_estimate, 8u);
  checksum += (int64_t)newton_integer_square_root(input_value);
  checksum += (int64_t)newton_integer_cube_root(input_value *
                                                CUBE_ROOT_INPUT_MULTIPLIER);
  checksum += newton_halley_step(coefficients, 3u, initial_estimate, 5u);

  uint64_t combined_checksum = (uint64_t)checksum ^ (uint64_t)(argv[0][0] == 0);

  return (int)(combined_checksum & EXIT_CODE_MASK);
}
