// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define FIXED_POINT_SCALE 1024
#define COEFFICIENT_COUNT 4u
#define UINT64_SIGN_BIT_INDEX 63u
#define SAMPLE_COUNT 64u
#define SAMPLE_STEP 64
#define SAMPLE_OFFSET 2048
#define BRACKET_STEP 256
#define BRACKET_MAX_STEPS 32u
#define FIXED_ITERATION_COUNT 12u
#define TOLERANCE 4
#define TOLERANCE_MAX_ITERATIONS 16u
#define RECURSIVE_DEPTH 12u
#define UNROLLED_PAIR_COUNT 6u
#define EXIT_CODE_MASK 0x7fu
#define AIRTIME_PREAMBLE_SYMBOL_COUNT 8
#define AIRTIME_MAXIMUM_PAYLOAD_BYTES 255
#define MICROSECONDS_PER_SECOND 1000000

/*
 * Evaluates the polynomial at point using Horner's rule on fixed-point
 * coefficients. Returns the scaled value of the polynomial at point.
 */
int64_t bisection_evaluate_polynomial(const int64_t *coefficients,
                                      size_t coefficient_count, int64_t point) {
  int64_t accumulator = 0;

  for (size_t i = coefficient_count; i > 0u; --i) {
    accumulator =
        (accumulator * point) / FIXED_POINT_SCALE + coefficients[i - 1u];
  }

  return accumulator;
}

/*
 * Checks whether two values have the same sign by comparing them with branches.
 * Returns 1 if both are nonzero with the same sign, otherwise 0.
 */
int bisection_has_same_sign_with_branch(int64_t first, int64_t second) {
  if (first == 0 || second == 0) {
    return 0;
  }

  return (first < 0 && second < 0) || (first > 0 && second > 0);
}

/*
 * Checks whether two values have the same sign by testing the sign bit of their
 * XOR. Returns 1 if both are nonzero with the same sign, otherwise 0.
 */
int bisection_has_same_sign_with_xor(int64_t first, int64_t second) {
  if (first == 0 || second == 0) {
    return 0;
  }

  return (((uint64_t)first ^ (uint64_t)second) >> UINT64_SIGN_BIT_INDEX) == 0u;
}

/*
 * Computes the midpoint of two bounds by summing them before dividing.
 * Returns the midpoint, which may overflow for large bounds.
 */
int64_t bisection_midpoint_classic(int64_t lower_bound, int64_t upper_bound) {
  return (lower_bound + upper_bound) / 2;
}

/*
 * Computes the midpoint of two bounds without overflowing.
 * Returns the midpoint between lower_bound and upper_bound.
 */
int64_t bisection_midpoint_safe(int64_t lower_bound, int64_t upper_bound) {
  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket for a fixed number of iterations.
 * Returns the midpoint of the final bracket.
 */
int64_t bisection_with_fixed_iterations(const int64_t *coefficients,
                                        size_t coefficient_count,
                                        int64_t lower_bound,
                                        int64_t upper_bound,
                                        size_t iteration_count) {
  int64_t lower_function_value = bisection_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);

  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t middle = bisection_midpoint_safe(lower_bound, upper_bound);
    int64_t middle_function_value =
        bisection_evaluate_polynomial(coefficients, coefficient_count, middle);

    if (bisection_has_same_sign_with_branch(lower_function_value,
                                            middle_function_value)) {
      lower_bound = middle;
      lower_function_value = middle_function_value;
    } else {
      upper_bound = middle;
    }
  }

  return bisection_midpoint_safe(lower_bound, upper_bound);
}

/*
 * Narrows the bracket until its width reaches tolerance or the iteration limit
 * is hit. Returns an exact root when one is found, otherwise the midpoint of
 * the final bracket.
 */
int64_t bisection_with_tolerance_stop(const int64_t *coefficients,
                                      size_t coefficient_count,
                                      int64_t lower_bound, int64_t upper_bound,
                                      int64_t tolerance,
                                      size_t maximum_iterations) {
  int64_t lower_function_value = bisection_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);

  for (size_t i = 0; i < maximum_iterations; ++i) {
    if (upper_bound - lower_bound <= tolerance) {
      break;
    }

    int64_t middle = bisection_midpoint_safe(lower_bound, upper_bound);
    int64_t middle_function_value =
        bisection_evaluate_polynomial(coefficients, coefficient_count, middle);

    if (middle_function_value == 0) {
      return middle;
    }

    if (bisection_has_same_sign_with_xor(lower_function_value,
                                         middle_function_value)) {
      lower_bound = middle;
      lower_function_value = middle_function_value;
    } else {
      upper_bound = middle;
    }
  }

  return bisection_midpoint_safe(lower_bound, upper_bound);
}

/*
 * Narrows the bracket for a fixed number of iterations, selecting each update
 * with conditional expressions. Returns the midpoint of the final bracket,
 * computed with the classic midpoint.
 */
int64_t bisection_with_branchless_update(const int64_t *coefficients,
                                         size_t coefficient_count,
                                         int64_t lower_bound,
                                         int64_t upper_bound,
                                         size_t iteration_count) {
  int64_t lower_function_value = bisection_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);

  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t middle = bisection_midpoint_classic(lower_bound, upper_bound);
    int64_t middle_function_value =
        bisection_evaluate_polynomial(coefficients, coefficient_count, middle);
    int should_go_right = bisection_has_same_sign_with_xor(
        lower_function_value, middle_function_value);

    lower_bound = should_go_right ? middle : lower_bound;
    lower_function_value =
        should_go_right ? middle_function_value : lower_function_value;
    upper_bound = should_go_right ? upper_bound : middle;
  }

  return bisection_midpoint_classic(lower_bound, upper_bound);
}

/*
 * Narrows the bracket with one recursive call per step, up to depth steps.
 * Returns the midpoint where the search stops, or an exact root when one is
 * found.
 */
int64_t bisection_recursive(const int64_t *coefficients,
                            size_t coefficient_count, int64_t lower_bound,
                            int64_t upper_bound, int64_t lower_function_value,
                            size_t depth) {
  int64_t middle = bisection_midpoint_safe(lower_bound, upper_bound);

  if (depth == 0u || upper_bound - lower_bound <= 1) {
    return middle;
  }

  int64_t middle_function_value =
      bisection_evaluate_polynomial(coefficients, coefficient_count, middle);

  if (middle_function_value == 0) {
    return middle;
  }

  if (bisection_has_same_sign_with_branch(lower_function_value,
                                          middle_function_value)) {
    return bisection_recursive(coefficients, coefficient_count, middle,
                               upper_bound, middle_function_value, depth - 1u);
  }

  return bisection_recursive(coefficients, coefficient_count, lower_bound,
                             middle, lower_function_value, depth - 1u);
}

/*
 * Walks from start in steps of step until the polynomial changes sign.
 * Returns the last point before the sign change, or start if none is found
 * within max_steps.
 */
int64_t bisection_bracket_scan(const int64_t *coefficients,
                               size_t coefficient_count, int64_t start,
                               int64_t step, size_t maximum_steps) {
  int64_t current_point = start;
  int64_t current_function_value = bisection_evaluate_polynomial(
      coefficients, coefficient_count, current_point);

  for (size_t i = 0; i < maximum_steps; ++i) {
    int64_t next_point = current_point + step;
    int64_t next_function_value = bisection_evaluate_polynomial(
        coefficients, coefficient_count, next_point);

    if (!bisection_has_same_sign_with_xor(current_function_value,
                                          next_function_value)) {
      return current_point;
    }

    current_point = next_point;
    current_function_value = next_function_value;
  }

  return start;
}

/*
 * Narrows the bracket for a fixed number of pairs, doing two midpoint updates
 * per pair. Returns the midpoint of the final bracket.
 */
int64_t bisection_unrolled_by_two(const int64_t *coefficients,
                                  size_t coefficient_count, int64_t lower_bound,
                                  int64_t upper_bound, size_t pair_count) {
  int64_t lower_function_value = bisection_evaluate_polynomial(
      coefficients, coefficient_count, lower_bound);

  for (size_t i = 0; i < pair_count; ++i) {
    int64_t first_middle = bisection_midpoint_safe(lower_bound, upper_bound);
    int64_t first_function_value = bisection_evaluate_polynomial(
        coefficients, coefficient_count, first_middle);

    if (bisection_has_same_sign_with_branch(lower_function_value,
                                            first_function_value)) {
      lower_bound = first_middle;
      lower_function_value = first_function_value;
    } else {
      upper_bound = first_middle;
    }

    int64_t second_middle = bisection_midpoint_safe(lower_bound, upper_bound);
    int64_t second_function_value = bisection_evaluate_polynomial(
        coefficients, coefficient_count, second_middle);

    if (bisection_has_same_sign_with_branch(lower_function_value,
                                            second_function_value)) {
      lower_bound = second_middle;
      lower_function_value = second_function_value;
    } else {
      upper_bound = second_middle;
    }
  }

  return bisection_midpoint_safe(lower_bound, upper_bound);
}

/*
 * Finds an index where the sign of the samples changes, by bisecting over the
 * array. Returns the lower index of the sign change, or 0 when count is 0.
 */
size_t bisection_array_sign_change(const int64_t *samples, size_t count) {
  if (count == 0u) {
    return 0u;
  }

  size_t lower_index = 0u;
  size_t upper_index = count - 1u;
  int64_t lower_sample = samples[lower_index];

  while (lower_index + 1u < upper_index) {
    size_t middle_index = lower_index + (upper_index - lower_index) / 2u;

    if (bisection_has_same_sign_with_xor(lower_sample, samples[middle_index])) {
      lower_index = middle_index;
      lower_sample = samples[middle_index];
    } else {
      upper_index = middle_index;
    }
  }

  return lower_index;
}

/*
 * Bisects the payload size in bytes for the largest payload whose approximate
 * LoRa time on air fits the budget. Assumes an explicit header, CRC on and
 * coding rate 4/5. Returns the payload size, or -1 when none fits.
 */
int64_t
bisection_largest_payload_within_airtime(int64_t spreading_factor,
                                         int64_t bandwidth_hertz,
                                         int64_t airtime_budget_microseconds) {
  int64_t symbol_duration_microseconds = ((int64_t)1 << spreading_factor) *
                                         MICROSECONDS_PER_SECOND /
                                         bandwidth_hertz;
  int64_t preamble_duration_microseconds =
      ((AIRTIME_PREAMBLE_SYMBOL_COUNT * 4 + 17) *
       symbol_duration_microseconds) /
      4;
  int64_t low_data_rate_optimize =
      (spreading_factor >= 11 && bandwidth_hertz <= 125000) ? 1 : 0;
  int64_t fitting_payload = -1;
  int64_t unfitting_payload = AIRTIME_MAXIMUM_PAYLOAD_BYTES + 1;

  while (unfitting_payload - fitting_payload > 1) {
    int64_t middle_payload =
        fitting_payload + (unfitting_payload - fitting_payload) / 2;
    int64_t numerator = 8 * middle_payload - 4 * spreading_factor + 28 + 16;
    int64_t denominator = 4 * (spreading_factor - 2 * low_data_rate_optimize);
    int64_t coded_blocks =
        (numerator > 0) ? (numerator + denominator - 1) / denominator : 0;
    int64_t payload_symbol_count =
        AIRTIME_PREAMBLE_SYMBOL_COUNT + coded_blocks * 5;
    int64_t airtime_microseconds =
        preamble_duration_microseconds +
        payload_symbol_count * symbol_duration_microseconds;

    if (airtime_microseconds <= airtime_budget_microseconds) {
      fitting_payload = middle_payload;
    } else {
      unfitting_payload = middle_payload;
    }
  }

  return fitting_payload;
}

/*
 * Runs every bisection variant on a polynomial derived from argc and folds the
 * results into an exit code. Returns the low bits of the combined checksum.
 */
int main(int argc, char **argv) {
  int64_t base_offset = (int64_t)(argc & 0x7);

  // P(x) = x^3 - (3 + base_offset)*x + 1 (scaled by FIXED_POINT_SCALE).
  int64_t coefficients[COEFFICIENT_COUNT] = {1024, -(3 + base_offset) * 1024, 0,
                                             1024};
  int64_t samples[SAMPLE_COUNT];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    int64_t point = (int64_t)i * SAMPLE_STEP - SAMPLE_OFFSET;

    samples[i] =
        bisection_evaluate_polynomial(coefficients, COEFFICIENT_COUNT, point);
  }

  int64_t bracket_start = bisection_bracket_scan(
      coefficients, COEFFICIENT_COUNT, 0, BRACKET_STEP, BRACKET_MAX_STEPS);
  int64_t lower_bound = bracket_start;
  int64_t upper_bound = bracket_start + BRACKET_STEP;
  int64_t lower_function_value = bisection_evaluate_polynomial(
      coefficients, COEFFICIENT_COUNT, lower_bound);
  int64_t checksum = 0;

  checksum += bisection_evaluate_polynomial(coefficients, COEFFICIENT_COUNT,
                                            lower_bound + 64);
  checksum +=
      bisection_has_same_sign_with_branch(lower_function_value, samples[63]);
  checksum +=
      bisection_has_same_sign_with_xor(lower_function_value, samples[0]);
  checksum += bisection_midpoint_classic(lower_bound, upper_bound);
  checksum += bisection_midpoint_safe(lower_bound, upper_bound);
  checksum += bisection_with_fixed_iterations(coefficients, COEFFICIENT_COUNT,
                                              lower_bound, upper_bound,
                                              FIXED_ITERATION_COUNT);
  checksum += bisection_with_tolerance_stop(coefficients, COEFFICIENT_COUNT,
                                            lower_bound, upper_bound, TOLERANCE,
                                            TOLERANCE_MAX_ITERATIONS);
  checksum += bisection_with_branchless_update(coefficients, COEFFICIENT_COUNT,
                                               lower_bound, upper_bound,
                                               FIXED_ITERATION_COUNT);
  checksum +=
      bisection_recursive(coefficients, COEFFICIENT_COUNT, lower_bound,
                          upper_bound, lower_function_value, RECURSIVE_DEPTH);
  checksum +=
      bisection_unrolled_by_two(coefficients, COEFFICIENT_COUNT, lower_bound,
                                upper_bound, UNROLLED_PAIR_COUNT);
  checksum += (int64_t)bisection_array_sign_change(samples, SAMPLE_COUNT);
  checksum += bisection_largest_payload_within_airtime(
      7 + base_offset, 125000 * (1 + (base_offset & 0x1)),
      400000 + base_offset * 100000);

  uint64_t combined_checksum = (uint64_t)checksum ^ (uint64_t)(argv[0][0] == 0);

  return (int)(combined_checksum & EXIT_CODE_MASK);
}
