// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define SECANT_FIXED_POINT_SCALE 1024
#define SECANT_VALUE_LIMIT 8192
#define COEFFICIENT_COUNT 3u
#define RING_HISTORY_SIZE 4u
#define RING_HISTORY_MASK 0x3u

/*
 * Evaluates the polynomial at x using fixed-point scaling.
 * Returns the polynomial value in the same fixed-point scale.
 */
int64_t secant_evaluate_polynomial(const int64_t *coefficients,
                                   size_t coefficient_count, int64_t x) {
  int64_t accumulated_value = 0;

  for (size_t i = coefficient_count; i > 0u; --i) {
    accumulated_value = (accumulated_value * x) / SECANT_FIXED_POINT_SCALE +
                        coefficients[i - 1u];
  }

  return accumulated_value;
}

/*
 * Returns the next secant estimate from two points, or current_x when the
 * residuals are equal.
 */
int64_t secant_step_two_point(int64_t previous_x, int64_t previous_residual,
                              int64_t current_x, int64_t current_residual) {
  int64_t denominator = current_residual - previous_residual;

  if (denominator == 0) {
    return current_x;
  }

  return (previous_x * current_residual - current_x * previous_residual) /
         denominator;
}

/*
 * Returns the next secant estimate using the current point as the base, or
 * current_x when the residuals are equal.
 */
int64_t secant_step_incremental(int64_t previous_x, int64_t previous_residual,
                                int64_t current_x, int64_t current_residual) {
  int64_t denominator = current_residual - previous_residual;

  if (denominator == 0) {
    return current_x;
  }

  return current_x -
         (current_residual * (current_x - previous_x)) / denominator;
}

/*
 * Runs the secant method for a fixed number of iterations.
 * Returns the final estimate.
 */
int64_t secant_with_fixed_iterations(const int64_t *coefficients,
                                     size_t coefficient_count,
                                     int64_t previous_x, int64_t current_x,
                                     size_t iteration_count) {
  int64_t previous_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, previous_x);
  int64_t current_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, current_x);

  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t next_x = secant_step_incremental(previous_x, previous_residual,
                                             current_x, current_residual);

    previous_x = current_x;
    previous_residual = current_residual;
    current_x = next_x;
    current_residual =
        secant_evaluate_polynomial(coefficients, coefficient_count, current_x);
  }

  return current_x;
}

/*
 * Runs the secant method until the step size is within tolerance or the
 * iteration limit is reached. Returns the final estimate.
 */
int64_t secant_with_step_tolerance(const int64_t *coefficients,
                                   size_t coefficient_count, int64_t previous_x,
                                   int64_t current_x, int64_t tolerance,
                                   size_t max_iteration_count) {
  int64_t previous_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, previous_x);
  int64_t current_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, current_x);

  for (size_t i = 0; i < max_iteration_count; ++i) {
    int64_t next_x = secant_step_two_point(previous_x, previous_residual,
                                           current_x, current_residual);
    int64_t delta_x =
        (next_x >= current_x) ? (next_x - current_x) : (current_x - next_x);

    previous_x = current_x;
    previous_residual = current_residual;
    current_x = next_x;
    current_residual =
        secant_evaluate_polynomial(coefficients, coefficient_count, current_x);

    if (delta_x <= tolerance) {
      break;
    }
  }

  return current_x;
}

/*
 * Runs the secant method until the absolute residual is within tolerance or the
 * iteration limit is reached. Returns the final estimate.
 */
int64_t secant_with_residual_tolerance(const int64_t *coefficients,
                                       size_t coefficient_count,
                                       int64_t previous_x, int64_t current_x,
                                       int64_t tolerance,
                                       size_t max_iteration_count) {
  int64_t previous_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, previous_x);
  int64_t current_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, current_x);

  for (size_t i = 0; i < max_iteration_count; ++i) {
    int64_t absolute_residual =
        (current_residual < 0) ? -current_residual : current_residual;

    if (absolute_residual <= tolerance) {
      break;
    }

    int64_t next_x = secant_step_incremental(previous_x, previous_residual,
                                             current_x, current_residual);

    previous_x = current_x;
    previous_residual = current_residual;
    current_x = next_x;
    current_residual =
        secant_evaluate_polynomial(coefficients, coefficient_count, current_x);
  }

  return current_x;
}

/*
 * Runs the secant method with each step clamped to between -max_step and
 * max_step. Returns the final estimate.
 */
int64_t secant_with_clamped_step(const int64_t *coefficients,
                                 size_t coefficient_count, int64_t previous_x,
                                 int64_t current_x, int64_t max_step,
                                 size_t iteration_count) {
  int64_t previous_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, previous_x);
  int64_t current_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, current_x);

  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t denominator = current_residual - previous_residual;
    int64_t delta_x =
        (denominator == 0)
            ? 0
            : -(current_residual * (current_x - previous_x)) / denominator;

    if (delta_x > max_step) {
      delta_x = max_step;
    }

    if (delta_x < -max_step) {
      delta_x = -max_step;
    }

    previous_x = current_x;
    previous_residual = current_residual;
    current_x = current_x + delta_x;
    current_residual =
        secant_evaluate_polynomial(coefficients, coefficient_count, current_x);
  }

  return current_x;
}

/*
 * Runs the secant method, bisecting the interval when the denominator is
 * smaller than epsilon. Returns the final estimate.
 */
int64_t secant_with_guarded_denominator(const int64_t *coefficients,
                                        size_t coefficient_count,
                                        int64_t previous_x, int64_t current_x,
                                        int64_t epsilon,
                                        size_t iteration_count) {
  int64_t previous_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, previous_x);
  int64_t current_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, current_x);

  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t denominator = current_residual - previous_residual;
    int64_t absolute_denominator =
        (denominator < 0) ? -denominator : denominator;
    int64_t next_x =
        (absolute_denominator < epsilon)
            ? (previous_x + (current_x - previous_x) / 2)
            : (current_x -
               (current_residual * (current_x - previous_x)) / denominator);

    previous_x = current_x;
    previous_residual = current_residual;
    current_x = next_x;
    current_residual =
        secant_evaluate_polynomial(coefficients, coefficient_count, current_x);
  }

  return current_x;
}

/*
 * Runs the secant method by recursion, one step per call, until depth runs out
 * or the residual is zero. Returns the final estimate.
 */
int64_t secant_recursive(const int64_t *coefficients, size_t coefficient_count,
                         int64_t previous_x, int64_t previous_residual,
                         int64_t current_x, int64_t current_residual,
                         size_t depth) {
  if (depth == 0u || current_residual == 0) {
    return current_x;
  }

  int64_t next_x = secant_step_incremental(previous_x, previous_residual,
                                           current_x, current_residual);
  int64_t next_residual =
      secant_evaluate_polynomial(coefficients, coefficient_count, next_x);

  return secant_recursive(coefficients, coefficient_count, current_x,
                          current_residual, next_x, next_residual, depth - 1u);
}

/*
 * Returns the next estimate from three points with inverse quadratic
 * interpolation. Falls back to a two-point step when two residuals are equal.
 */
int64_t secant_three_point_iqi(int64_t previous_x, int64_t previous_residual,
                               int64_t current_x, int64_t current_residual,
                               int64_t next_x, int64_t next_residual) {
  int64_t difference_previous_current = previous_residual - current_residual;
  int64_t difference_previous_next = previous_residual - next_residual;
  int64_t difference_current_next = current_residual - next_residual;

  if (difference_previous_current == 0 || difference_previous_next == 0 ||
      difference_current_next == 0) {
    return secant_step_incremental(current_x, current_residual, next_x,
                                   next_residual);
  }

  int64_t first_term = (previous_x * current_residual * next_residual) /
                       (difference_previous_current * difference_previous_next);
  int64_t second_term =
      (current_x * previous_residual * next_residual) /
      (-difference_previous_current * difference_current_next);
  int64_t third_term = (next_x * previous_residual * current_residual) /
                       (difference_previous_next * difference_current_next);

  return first_term + second_term + third_term;
}

/*
 * Runs the secant method using the last four estimates as a ring buffer,
 * clamping each new estimate. Returns the most recent estimate.
 */
int64_t secant_with_ring_history(const int64_t *coefficients,
                                 size_t coefficient_count, int64_t previous_x,
                                 int64_t current_x, size_t iteration_count) {
  int64_t history_x[RING_HISTORY_SIZE] = {previous_x, current_x, previous_x,
                                          current_x};
  int64_t history_residual[RING_HISTORY_SIZE];

  history_residual[0] =
      secant_evaluate_polynomial(coefficients, coefficient_count, previous_x);
  history_residual[1] =
      secant_evaluate_polynomial(coefficients, coefficient_count, current_x);
  history_residual[2] = history_residual[0];
  history_residual[3] = history_residual[1];

  size_t head_index = 1u;

  for (size_t i = 0; i < iteration_count; ++i) {
    size_t previous_index =
        (head_index + RING_HISTORY_SIZE - 1u) & RING_HISTORY_MASK;
    int64_t next_x = secant_step_incremental(
        history_x[previous_index], history_residual[previous_index],
        history_x[head_index], history_residual[head_index]);

    if (next_x > SECANT_VALUE_LIMIT) {
      next_x = SECANT_VALUE_LIMIT;
    }

    if (next_x < -SECANT_VALUE_LIMIT) {
      next_x = -SECANT_VALUE_LIMIT;
    }

    head_index = (head_index + 1u) & RING_HISTORY_MASK;
    history_x[head_index] = next_x;
    history_residual[head_index] =
        secant_evaluate_polynomial(coefficients, coefficient_count, next_x);
  }

  return history_x[head_index];
}

/*
 * Runs every secant variant on a quadratic polynomial and combines their
 * results. Returns an exit code derived from the combined result.
 */
int main(int argc, char **argv) {
  int64_t base_value = (int64_t)(argc & 0x7);
  // Polynomial x^2 - (2 + base_value), in fixed point with
  // SECANT_FIXED_POINT_SCALE.
  int64_t coefficients[COEFFICIENT_COUNT] = {-(2 + base_value) *
                                                 SECANT_FIXED_POINT_SCALE,
                                             0, SECANT_FIXED_POINT_SCALE};
  int64_t previous_x = SECANT_FIXED_POINT_SCALE;
  int64_t current_x = 3 * SECANT_FIXED_POINT_SCALE;
  int64_t previous_residual =
      secant_evaluate_polynomial(coefficients, COEFFICIENT_COUNT, previous_x);
  int64_t current_residual =
      secant_evaluate_polynomial(coefficients, COEFFICIENT_COUNT, current_x);
  int64_t next_x = 2 * SECANT_FIXED_POINT_SCALE;
  int64_t next_residual =
      secant_evaluate_polynomial(coefficients, COEFFICIENT_COUNT, next_x);
  int64_t accumulated_value = 0;

  accumulated_value += secant_step_two_point(previous_x, previous_residual,
                                             current_x, current_residual);
  accumulated_value += secant_step_incremental(previous_x, previous_residual,
                                               current_x, current_residual);
  accumulated_value += secant_with_fixed_iterations(
      coefficients, COEFFICIENT_COUNT, previous_x, current_x, 8u);
  accumulated_value += secant_with_step_tolerance(
      coefficients, COEFFICIENT_COUNT, previous_x, current_x, 2, 12u);
  accumulated_value += secant_with_residual_tolerance(
      coefficients, COEFFICIENT_COUNT, previous_x, current_x, 2, 12u);
  accumulated_value +=
      secant_with_clamped_step(coefficients, COEFFICIENT_COUNT, previous_x,
                               current_x, SECANT_FIXED_POINT_SCALE, 10u);
  accumulated_value += secant_with_guarded_denominator(
      coefficients, COEFFICIENT_COUNT, previous_x, current_x, 4, 8u);
  accumulated_value +=
      secant_recursive(coefficients, COEFFICIENT_COUNT, previous_x,
                       previous_residual, current_x, current_residual, 8u);
  accumulated_value +=
      secant_three_point_iqi(previous_x, previous_residual, current_x,
                             current_residual, next_x, next_residual);
  accumulated_value += secant_with_ring_history(coefficients, COEFFICIENT_COUNT,
                                                previous_x, current_x, 10u);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
