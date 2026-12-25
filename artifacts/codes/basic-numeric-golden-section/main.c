// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define GOLDEN_SECTION_SCALE 1024
#define GOLDEN_SECTION_INV_PHI 633
#define GOLDEN_SECTION_INV_PHI_SQUARED 391
#define SAMPLE_COUNT 64u
#define SAMPLE_SPACING 64
#define TARGET_BASE 1500
#define TARGET_ARGC_MASK 0x1fu
#define TARGET_STEP 40
#define LOWER_BOUND 0
#define UPPER_BOUND (4 * GOLDEN_SECTION_SCALE)
#define ITERATION_COUNT 12u
#define WIDTH_TOLERANCE 8
#define TOLERANCE_MAX_ITERATIONS 16u
#define FIBONACCI_INDEX 12u
#define MAX_FIBONACCI_INDEX 14u
#define FIBONACCI_TABLE_SIZE 16u
#define EXIT_CODE_MASK 0x7fu

/*
 * Places the left probe point at the inverse-squared-phi fraction of the
 * bracket. Returns the left probe point.
 */
static int64_t golden_section_left_point(int64_t lower_bound,
                                         int64_t upper_bound) {
  return lower_bound +
         ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI_SQUARED) /
             GOLDEN_SECTION_SCALE;
}

/*
 * Evaluates the squared distance from point to target, scaled by the
 * fixed-point scale. Returns the scaled squared distance.
 */
int64_t golden_section_evaluate_quadratic(int64_t point, int64_t target) {
  int64_t difference = point - target;

  return (difference * difference) / GOLDEN_SECTION_SCALE;
}

/*
 * Evaluates the sum of the absolute distance and a scaled squared distance from
 * point to target. Returns the combined value.
 */
int64_t golden_section_evaluate_absolute_mix(int64_t point, int64_t target) {
  int64_t difference = point - target;
  int64_t absolute_difference = (difference < 0) ? -difference : difference;

  return absolute_difference +
         (difference * difference) / (4 * GOLDEN_SECTION_SCALE);
}

/*
 * Narrows the bracket for a fixed number of iterations, evaluating both
 * interior points on every step. Returns the midpoint of the final bracket.
 */
int64_t golden_section_naive_evaluate_both(int64_t lower_bound,
                                           int64_t upper_bound, int64_t target,
                                           size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t span = upper_bound - lower_bound;
    int64_t left_point = lower_bound + (span * GOLDEN_SECTION_INV_PHI_SQUARED) /
                                           GOLDEN_SECTION_SCALE;
    int64_t right_point =
        lower_bound + (span * GOLDEN_SECTION_INV_PHI) / GOLDEN_SECTION_SCALE;

    int64_t left_value = golden_section_evaluate_quadratic(left_point, target);
    int64_t right_value =
        golden_section_evaluate_quadratic(right_point, target);

    if (left_value < right_value) {
      upper_bound = right_point;
    } else {
      lower_bound = left_point;
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket for a fixed number of iterations, reusing one interior
 * point on every step. Returns the midpoint of the final bracket.
 */
int64_t golden_section_cached_reuse(int64_t lower_bound, int64_t upper_bound,
                                    int64_t target, size_t iteration_count) {
  int64_t left_point = golden_section_left_point(lower_bound, upper_bound);
  int64_t right_point =
      lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                        GOLDEN_SECTION_SCALE;
  int64_t left_value = golden_section_evaluate_quadratic(left_point, target);
  int64_t right_value = golden_section_evaluate_quadratic(right_point, target);

  for (size_t i = 0; i < iteration_count; ++i) {
    if (left_value < right_value) {
      upper_bound = right_point;
      right_point = left_point;
      right_value = left_value;
      left_point = golden_section_left_point(lower_bound, upper_bound);
      left_value = golden_section_evaluate_quadratic(left_point, target);
    } else {
      lower_bound = left_point;
      left_point = right_point;
      left_value = right_value;
      right_point =
          lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                            GOLDEN_SECTION_SCALE;
      right_value = golden_section_evaluate_quadratic(right_point, target);
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket for a fixed number of iterations using the absolute-mix
 * objective. Returns the midpoint of the final bracket.
 */
int64_t golden_section_with_fixed_iterations_absolute(int64_t lower_bound,
                                                      int64_t upper_bound,
                                                      int64_t target,
                                                      size_t iteration_count) {
  int64_t left_point = golden_section_left_point(lower_bound, upper_bound);
  int64_t right_point =
      lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                        GOLDEN_SECTION_SCALE;
  int64_t left_value = golden_section_evaluate_absolute_mix(left_point, target);
  int64_t right_value =
      golden_section_evaluate_absolute_mix(right_point, target);

  for (size_t i = 0; i < iteration_count; ++i) {
    if (left_value <= right_value) {
      upper_bound = right_point;
      right_point = left_point;
      right_value = left_value;
      left_point = golden_section_left_point(lower_bound, upper_bound);
      left_value = golden_section_evaluate_absolute_mix(left_point, target);
    } else {
      lower_bound = left_point;
      left_point = right_point;
      left_value = right_value;
      right_point =
          lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                            GOLDEN_SECTION_SCALE;
      right_value = golden_section_evaluate_absolute_mix(right_point, target);
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket until its width is within tolerance or the iteration
 * limit is hit. Returns the midpoint of the final bracket.
 */
int64_t golden_section_with_width_tolerance(int64_t lower_bound,
                                            int64_t upper_bound, int64_t target,
                                            int64_t tolerance,
                                            size_t maximum_iterations) {
  int64_t left_point = golden_section_left_point(lower_bound, upper_bound);
  int64_t right_point =
      lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                        GOLDEN_SECTION_SCALE;
  int64_t left_value = golden_section_evaluate_quadratic(left_point, target);
  int64_t right_value = golden_section_evaluate_quadratic(right_point, target);

  for (size_t i = 0;
       i < maximum_iterations && (upper_bound - lower_bound) > tolerance; ++i) {
    if (left_value < right_value) {
      upper_bound = right_point;
      right_point = left_point;
      right_value = left_value;
      left_point = golden_section_left_point(lower_bound, upper_bound);
      left_value = golden_section_evaluate_quadratic(left_point, target);
    } else {
      lower_bound = left_point;
      left_point = right_point;
      left_value = right_value;
      right_point =
          lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                            GOLDEN_SECTION_SCALE;
      right_value = golden_section_evaluate_quadratic(right_point, target);
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket for a fixed number of iterations, choosing each bound
 * with conditional expressions. Returns the midpoint of the final bracket.
 */
int64_t golden_section_branchless_narrow(int64_t lower_bound,
                                         int64_t upper_bound, int64_t target,
                                         size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t span = upper_bound - lower_bound;
    int64_t left_point = lower_bound + (span * GOLDEN_SECTION_INV_PHI_SQUARED) /
                                           GOLDEN_SECTION_SCALE;
    int64_t right_point =
        lower_bound + (span * GOLDEN_SECTION_INV_PHI) / GOLDEN_SECTION_SCALE;
    int should_take_left =
        golden_section_evaluate_quadratic(left_point, target) <
        golden_section_evaluate_quadratic(right_point, target);

    lower_bound = should_take_left ? lower_bound : left_point;
    upper_bound = should_take_left ? right_point : upper_bound;
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket with one recursive call per step, stopping at depth or
 * when the bracket is at most 2 wide. Returns the midpoint where the search
 * stops.
 */
int64_t golden_section_recursive(int64_t lower_bound, int64_t upper_bound,
                                 int64_t left_point, int64_t left_value,
                                 int64_t right_point, int64_t right_value,
                                 int64_t target, size_t depth) {
  if (depth == 0u || upper_bound - lower_bound <= 2) {
    return lower_bound + (upper_bound - lower_bound) / 2;
  }

  if (left_value < right_value) {
    int64_t new_left_point = lower_bound + ((right_point - lower_bound) *
                                            GOLDEN_SECTION_INV_PHI_SQUARED) /
                                               GOLDEN_SECTION_SCALE;

    return golden_section_recursive(
        lower_bound, right_point, new_left_point,
        golden_section_evaluate_quadratic(new_left_point, target), left_point,
        left_value, target, depth - 1u);
  }

  int64_t new_right_point =
      left_point + ((upper_bound - left_point) * GOLDEN_SECTION_INV_PHI) /
                       GOLDEN_SECTION_SCALE;

  return golden_section_recursive(
      left_point, upper_bound, right_point, right_value, new_right_point,
      golden_section_evaluate_quadratic(new_right_point, target), target,
      depth - 1u);
}

/*
 * Maximizes the concave objective (the negated quadratic) by narrowing the
 * bracket with reused points. Returns the midpoint of the final bracket.
 */
int64_t golden_section_maximize_concave(int64_t lower_bound,
                                        int64_t upper_bound, int64_t target,
                                        size_t iteration_count) {
  int64_t left_point = golden_section_left_point(lower_bound, upper_bound);
  int64_t right_point =
      lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                        GOLDEN_SECTION_SCALE;
  int64_t left_value = -golden_section_evaluate_quadratic(left_point, target);
  int64_t right_value = -golden_section_evaluate_quadratic(right_point, target);

  for (size_t i = 0; i < iteration_count; ++i) {
    if (left_value > right_value) {
      upper_bound = right_point;
      right_point = left_point;
      right_value = left_value;
      left_point = golden_section_left_point(lower_bound, upper_bound);
      left_value = -golden_section_evaluate_quadratic(left_point, target);
    } else {
      lower_bound = left_point;
      left_point = right_point;
      left_value = right_value;
      right_point =
          lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                            GOLDEN_SECTION_SCALE;
      right_value = -golden_section_evaluate_quadratic(right_point, target);
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket by splitting it into thirds and comparing the two probe
 * points. Returns the midpoint of the final bracket.
 */
int64_t golden_section_ternary_compare(int64_t lower_bound, int64_t upper_bound,
                                       int64_t target, size_t iteration_count) {
  for (size_t i = 0; i < iteration_count; ++i) {
    int64_t third_width = (upper_bound - lower_bound) / 3;
    int64_t first_probe = lower_bound + third_width;
    int64_t second_probe = upper_bound - third_width;

    int64_t first_value =
        golden_section_evaluate_quadratic(first_probe, target);
    int64_t second_value =
        golden_section_evaluate_quadratic(second_probe, target);

    if (first_value < second_value) {
      upper_bound = second_probe;
    } else {
      lower_bound = first_probe;
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Narrows the bracket using Fibonacci-number spacing of the probe points, for
 * up to 14 steps. Returns the midpoint of the final bracket.
 */
int64_t golden_section_fibonacci_search(int64_t lower_bound,
                                        int64_t upper_bound, int64_t target,
                                        size_t fibonacci_index) {
  int64_t fibonacci_numbers[FIBONACCI_TABLE_SIZE];

  fibonacci_numbers[0] = 1;
  fibonacci_numbers[1] = 1;

  for (size_t i = 2u; i < FIBONACCI_TABLE_SIZE; ++i) {
    fibonacci_numbers[i] =
        fibonacci_numbers[i - 1u] + fibonacci_numbers[i - 2u];
  }

  if (fibonacci_index > MAX_FIBONACCI_INDEX) {
    fibonacci_index = MAX_FIBONACCI_INDEX;
  }

  if (fibonacci_index < 2u) {
    return lower_bound + (upper_bound - lower_bound) / 2;
  }

  int64_t left_point = lower_bound + ((upper_bound - lower_bound) *
                                      fibonacci_numbers[fibonacci_index - 2u]) /
                                         fibonacci_numbers[fibonacci_index];
  int64_t right_point =
      lower_bound +
      ((upper_bound - lower_bound) * fibonacci_numbers[fibonacci_index - 1u]) /
          fibonacci_numbers[fibonacci_index];
  int64_t left_value = golden_section_evaluate_quadratic(left_point, target);
  int64_t right_value = golden_section_evaluate_quadratic(right_point, target);

  for (size_t k = fibonacci_index; k > 2u; --k) {
    if (left_value < right_value) {
      upper_bound = right_point;
      right_point = left_point;
      right_value = left_value;
      left_point = lower_bound +
                   ((upper_bound - lower_bound) * fibonacci_numbers[k - 3u]) /
                       fibonacci_numbers[k - 1u];
      left_value = golden_section_evaluate_quadratic(left_point, target);
    } else {
      lower_bound = left_point;
      left_point = right_point;
      left_value = right_value;
      right_point = lower_bound +
                    ((upper_bound - lower_bound) * fibonacci_numbers[k - 2u]) /
                        fibonacci_numbers[k - 1u];
      right_value = golden_section_evaluate_quadratic(right_point, target);
    }
  }

  return lower_bound + (upper_bound - lower_bound) / 2;
}

/*
 * Finds the index of the smallest value in an array by narrowing a bracket with
 * golden-section probes. Returns the index of the smallest value found, or 0
 * when count is 0.
 */
size_t golden_section_discrete_array(const int64_t *values, size_t count) {
  if (count == 0u) {
    return 0u;
  }

  size_t lower_index = 0u;
  size_t upper_index = count - 1u;

  while (upper_index - lower_index > 3u) {
    size_t span = upper_index - lower_index;
    size_t left_index =
        lower_index + (span * (size_t)GOLDEN_SECTION_INV_PHI_SQUARED) /
                          (size_t)GOLDEN_SECTION_SCALE;
    size_t right_index = lower_index + (span * (size_t)GOLDEN_SECTION_INV_PHI) /
                                           (size_t)GOLDEN_SECTION_SCALE;

    if (values[left_index] < values[right_index]) {
      upper_index = right_index;
    } else {
      lower_index = left_index;
    }
  }

  size_t best_index = lower_index;

  for (size_t i = lower_index + 1u; i <= upper_index; ++i) {
    if (values[i] < values[best_index]) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Runs every golden-section search variant on a target derived from argc and
 * folds the results into an exit code. Returns the low bits of the combined
 * checksum, plus 1 when argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  int64_t target =
      TARGET_BASE + (int64_t)(argc & TARGET_ARGC_MASK) * TARGET_STEP;
  int64_t lower_bound = LOWER_BOUND;
  int64_t upper_bound = UPPER_BOUND;
  int64_t left_point = golden_section_left_point(lower_bound, upper_bound);
  int64_t right_point =
      lower_bound + ((upper_bound - lower_bound) * GOLDEN_SECTION_INV_PHI) /
                        GOLDEN_SECTION_SCALE;
  int64_t values[SAMPLE_COUNT];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    values[i] =
        golden_section_evaluate_quadratic((int64_t)i * SAMPLE_SPACING, target);
  }

  int64_t checksum = 0;

  checksum += golden_section_evaluate_quadratic(left_point, target);
  checksum += golden_section_evaluate_absolute_mix(right_point, target);
  checksum += golden_section_naive_evaluate_both(lower_bound, upper_bound,
                                                 target, ITERATION_COUNT);
  checksum += golden_section_cached_reuse(lower_bound, upper_bound, target,
                                          ITERATION_COUNT);
  checksum += golden_section_with_fixed_iterations_absolute(
      lower_bound, upper_bound, target, ITERATION_COUNT);
  checksum += golden_section_with_width_tolerance(lower_bound, upper_bound,
                                                  target, WIDTH_TOLERANCE,
                                                  TOLERANCE_MAX_ITERATIONS);
  checksum += golden_section_branchless_narrow(lower_bound, upper_bound, target,
                                               ITERATION_COUNT);
  checksum += golden_section_recursive(
      lower_bound, upper_bound, left_point,
      golden_section_evaluate_quadratic(left_point, target), right_point,
      golden_section_evaluate_quadratic(right_point, target), target,
      ITERATION_COUNT);
  checksum += golden_section_maximize_concave(lower_bound, upper_bound, target,
                                              ITERATION_COUNT);
  checksum += golden_section_ternary_compare(lower_bound, upper_bound, target,
                                             ITERATION_COUNT);
  checksum += golden_section_fibonacci_search(lower_bound, upper_bound, target,
                                              FIBONACCI_INDEX);
  checksum += (int64_t)golden_section_discrete_array(values, SAMPLE_COUNT);

  uint64_t combined_checksum = (uint64_t)checksum ^ (uint64_t)(argv[0][0] == 0);

  return (int)(combined_checksum & EXIT_CODE_MASK);
}
