// @esw loop signed array float char enum
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu

/*
 * Narrows the sorted range by thirds with a loop.
 * Returns the index of the target, or count when it is missing.
 */
size_t ternary_search_iterative(const int32_t *values, size_t count,
                                int32_t target_value) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;

    if (values[first_mark_index] == target_value) {
      return first_mark_index;
    }

    if (values[second_mark_index] == target_value) {
      return second_mark_index;
    }

    if (target_value < values[first_mark_index]) {
      high_index = first_mark_index;
    } else if (target_value > values[second_mark_index]) {
      low_index = second_mark_index + 1;
    } else {
      low_index = first_mark_index + 1;
      high_index = second_mark_index;
    }
  }

  return count;
}

/*
 * Narrows the sorted range [low_index, high_index) by thirds with one recursive
 * call per step. Returns the index of the target, or count when it is missing.
 */
size_t ternary_search_recursive(const int32_t *values, size_t low_index,
                                size_t high_index, size_t count,
                                int32_t target_value) {
  if (low_index >= high_index) {
    return count;
  }

  size_t third_length = (high_index - low_index) / 3;
  size_t first_mark_index = low_index + third_length;
  size_t second_mark_index = high_index - third_length - 1;

  if (values[first_mark_index] == target_value) {
    return first_mark_index;
  }

  if (values[second_mark_index] == target_value) {
    return second_mark_index;
  }

  if (target_value < values[first_mark_index]) {
    return ternary_search_recursive(values, low_index, first_mark_index, count,
                                    target_value);
  }

  if (target_value > values[second_mark_index]) {
    return ternary_search_recursive(values, second_mark_index + 1, high_index,
                                    count, target_value);
  }

  return ternary_search_recursive(values, first_mark_index + 1,
                                  second_mark_index, count, target_value);
}

/*
 * Narrows the sorted range by thirds using pointer arithmetic.
 * Returns the index of the target, or count when it is missing.
 */
size_t ternary_search_pointer_walk(const int32_t *values, size_t count,
                                   int32_t target_value) {
  const int32_t *low_pointer = values;
  const int32_t *high_pointer = values + count;

  while (low_pointer < high_pointer) {
    size_t third_length = (size_t)(high_pointer - low_pointer) / 3;
    const int32_t *first_mark_pointer = low_pointer + third_length;
    const int32_t *second_mark_pointer = high_pointer - third_length - 1;

    if (*first_mark_pointer == target_value) {
      return (size_t)(first_mark_pointer - values);
    }

    if (*second_mark_pointer == target_value) {
      return (size_t)(second_mark_pointer - values);
    }

    if (target_value < *first_mark_pointer) {
      high_pointer = first_mark_pointer;
    } else if (target_value > *second_mark_pointer) {
      low_pointer = second_mark_pointer + 1;
    } else {
      low_pointer = first_mark_pointer + 1;
      high_pointer = second_mark_pointer;
    }
  }

  return count;
}

/*
 * Narrows a descending sorted range by thirds with a loop.
 * Returns the index of the target, or count when it is missing.
 */
size_t ternary_search_descending(const int32_t *values, size_t count,
                                 int32_t target_value) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;

    if (values[first_mark_index] == target_value) {
      return first_mark_index;
    }

    if (values[second_mark_index] == target_value) {
      return second_mark_index;
    }

    if (target_value > values[first_mark_index]) {
      high_index = first_mark_index;
    } else if (target_value < values[second_mark_index]) {
      low_index = second_mark_index + 1;
    } else {
      low_index = first_mark_index + 1;
      high_index = second_mark_index;
    }
  }

  return count;
}

/*
 * Narrows the sorted range by thirds to find the first index whose value is not
 * below the target. Returns that index, which is count when every value is
 * below the target.
 */
size_t ternary_search_lower_bound(const int32_t *values, size_t count,
                                  int32_t target_value) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;

    if (values[first_mark_index] >= target_value) {
      high_index = first_mark_index;
    } else if (values[second_mark_index] >= target_value) {
      low_index = first_mark_index + 1;
      high_index = second_mark_index;
    } else {
      low_index = second_mark_index + 1;
    }
  }

  return low_index;
}

/*
 * Finds the minimum of a valley-shaped array by narrowing thirds.
 * Returns 0 for an empty array, otherwise the index of the minimum value.
 */
size_t ternary_search_unimodal_min_index(const int32_t *values, size_t count) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (high_index - low_index >= 3) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length;

    if (values[first_mark_index] > values[second_mark_index]) {
      low_index = first_mark_index;
    } else {
      high_index = second_mark_index;
    }
  }

  size_t best_index = low_index;

  for (size_t i = low_index + 1; i <= high_index; ++i) {
    if (values[i] < values[best_index]) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Finds the maximum of a peak-shaped array by narrowing thirds.
 * Returns 0 for an empty array, otherwise the index of the maximum value.
 */
size_t ternary_search_unimodal_max_index(const int32_t *values, size_t count) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (high_index - low_index >= 3) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length;

    if (values[first_mark_index] < values[second_mark_index]) {
      low_index = first_mark_index;
    } else {
      high_index = second_mark_index;
    }
  }

  size_t best_index = low_index;

  for (size_t i = low_index + 1; i <= high_index; ++i) {
    if (values[i] > values[best_index]) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Finds the position of the minimum of the quadratic cost a*x*x + b*x within
 * the bounds. Returns the position with the lowest cost.
 */
int64_t ternary_search_quadratic_min(int64_t low_bound, int64_t high_bound,
                                     int64_t coeff_a, int64_t coeff_b) {
  while (high_bound - low_bound >= 3) {
    int64_t third_length = (high_bound - low_bound) / 3;
    int64_t first_mark = low_bound + third_length;
    int64_t second_mark = high_bound - third_length;
    int64_t first_cost =
        coeff_a * first_mark * first_mark + coeff_b * first_mark;
    int64_t second_cost =
        coeff_a * second_mark * second_mark + coeff_b * second_mark;

    if (first_cost > second_cost) {
      low_bound = first_mark;
    } else {
      high_bound = second_mark;
    }
  }

  int64_t best_position = low_bound;
  int64_t best_cost = coeff_a * low_bound * low_bound + coeff_b * low_bound;

  for (int64_t candidate_position = low_bound + 1;
       candidate_position <= high_bound; ++candidate_position) {
    int64_t current_cost = coeff_a * candidate_position * candidate_position +
                           coeff_b * candidate_position;

    if (current_cost < best_cost) {
      best_cost = current_cost;
      best_position = candidate_position;
    }
  }

  return best_position;
}

/*
 * Narrows the sorted range by thirds, choosing the next bounds without
 * branching. Returns the index of the target, or count when it is missing.
 */
size_t ternary_search_branchless_narrow(const int32_t *values, size_t count,
                                        int32_t target_value) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;
    int32_t first_value = values[first_mark_index];
    int32_t second_value = values[second_mark_index];

    if (first_value == target_value) {
      return first_mark_index;
    }

    if (second_value == target_value) {
      return second_mark_index;
    }

    size_t is_below_first = (size_t)(target_value < first_value);
    size_t is_above_second = (size_t)(target_value > second_value);
    size_t next_low_index =
        is_above_second ? (second_mark_index + 1)
                        : (is_below_first ? low_index : (first_mark_index + 1));
    size_t next_high_index =
        is_below_first ? first_mark_index
                       : (is_above_second ? high_index : second_mark_index);

    low_index = next_low_index;
    high_index = next_high_index;
  }

  return count;
}

/*
 * Narrows the sorted range by thirds until few values remain, then scans
 * linearly. Returns the index of the target, or count when it is missing.
 */
size_t ternary_search_hybrid_linear(const int32_t *values, size_t count,
                                    int32_t target_value) {
  size_t low_index = 0;
  size_t high_index = count;

  while (high_index - low_index > 6) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;

    if (values[first_mark_index] == target_value) {
      return first_mark_index;
    }

    if (values[second_mark_index] == target_value) {
      return second_mark_index;
    }

    if (target_value < values[first_mark_index]) {
      high_index = first_mark_index;
    } else if (target_value > values[second_mark_index]) {
      low_index = second_mark_index + 1;
    } else {
      low_index = first_mark_index + 1;
      high_index = second_mark_index;
    }
  }

  for (size_t i = low_index; i < high_index; ++i) {
    if (values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Narrows a column of a row-major matrix by thirds of its rows.
 * Returns the row index of the target, or row_count when it is missing or the
 * column is out of range.
 */
size_t ternary_search_strided_column(const int32_t *matrix, size_t row_count,
                                     size_t column_count, size_t column_index,
                                     int32_t target_value) {
  if (column_index >= column_count) {
    return row_count;
  }

  size_t low_index = 0;
  size_t high_index = row_count;

  while (low_index < high_index) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;
    int32_t first_value =
        matrix[first_mark_index * column_count + column_index];
    int32_t second_value =
        matrix[second_mark_index * column_count + column_index];

    if (first_value == target_value) {
      return first_mark_index;
    }

    if (second_value == target_value) {
      return second_mark_index;
    }

    if (target_value < first_value) {
      high_index = first_mark_index;
    } else if (target_value > second_value) {
      low_index = second_mark_index + 1;
    } else {
      low_index = first_mark_index + 1;
      high_index = second_mark_index;
    }
  }

  return row_count;
}

/*
 * Narrows the sorted range by thirds and counts each value probed.
 * Returns the number of probes made.
 */
size_t ternary_search_count_probes(const int32_t *values, size_t count,
                                   int32_t target_value) {
  size_t low_index = 0;
  size_t high_index = count;
  size_t probe_count = 0;

  while (low_index < high_index) {
    size_t third_length = (high_index - low_index) / 3;
    size_t first_mark_index = low_index + third_length;
    size_t second_mark_index = high_index - third_length - 1;

    ++probe_count;

    if (values[first_mark_index] == target_value) {
      return probe_count;
    }

    ++probe_count;

    if (values[second_mark_index] == target_value) {
      return probe_count;
    }

    if (target_value < values[first_mark_index]) {
      high_index = first_mark_index;
    } else if (target_value > values[second_mark_index]) {
      low_index = second_mark_index + 1;
    } else {
      low_index = first_mark_index + 1;
      high_index = second_mark_index;
    }
  }

  return probe_count;
}

/*
 * Narrows a real-valued function that rises then falls toward its maximum over
 * a fixed iteration count. Returns the midpoint of the final bracket.
 */
double ternary_search_real_maximum(double (*objective_function)(double),
                                   double low_bound, double high_bound,
                                   unsigned iteration_count) {
  for (unsigned iteration = 0; iteration < iteration_count; ++iteration) {
    double third_length = (high_bound - low_bound) / 3.0;
    double first_mark = low_bound + third_length;
    double second_mark = high_bound - third_length;

    if (objective_function(first_mark) < objective_function(second_mark)) {
      low_bound = first_mark;
    } else {
      high_bound = second_mark;
    }
  }

  return (low_bound + high_bound) / 2.0;
}

/*
 * Runs every ternary search variant on generated values.
 * Returns an exit code derived from the summed results.
 */
int main(int argc, char **argv) {
  enum { VALUE_COUNT = 48, ROW_COUNT = 12, COLUMN_COUNT = 4 };

  int32_t ascending_values[VALUE_COUNT];
  int32_t descending_values[VALUE_COUNT];
  int32_t valley_values[VALUE_COUNT];
  int32_t peak_values[VALUE_COUNT];
  int32_t matrix[ROW_COUNT * COLUMN_COUNT];
  int32_t seed = (int32_t)((unsigned)argc & 0x3fu);
  int32_t center = (seed % 30) + 8;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t current_value = seed + (int32_t)(i * 2) + (int32_t)(i / 3);
    int32_t distance_from_center = (int32_t)i - center;

    ascending_values[i] = current_value;
    descending_values[VALUE_COUNT - 1 - i] = current_value;
    valley_values[i] = distance_from_center * distance_from_center + seed;
    peak_values[i] = 2000 - distance_from_center * distance_from_center + seed;
  }

  for (size_t row_index = 0; row_index < ROW_COUNT; ++row_index) {
    for (size_t column_index = 0; column_index < COLUMN_COUNT; ++column_index) {
      matrix[row_index * COLUMN_COUNT + column_index] =
          seed + (int32_t)(row_index * 6 + column_index);
    }
  }

  size_t pick_index =
      ((size_t)(unsigned)argc * 5u + (size_t)(unsigned char)argv[0][0]) %
      VALUE_COUNT;
  int32_t target_value = ascending_values[pick_index];
  int32_t matrix_target = matrix[(pick_index % ROW_COUNT) * COLUMN_COUNT + 1];
  size_t total_work = 0;

  total_work +=
      ternary_search_iterative(ascending_values, VALUE_COUNT, target_value);
  total_work += ternary_search_recursive(ascending_values, 0, VALUE_COUNT,
                                         VALUE_COUNT, target_value);
  total_work +=
      ternary_search_pointer_walk(ascending_values, VALUE_COUNT, target_value);
  total_work +=
      ternary_search_descending(descending_values, VALUE_COUNT, target_value);
  total_work += ternary_search_lower_bound(ascending_values, VALUE_COUNT,
                                           target_value + 1);
  total_work += ternary_search_unimodal_min_index(valley_values, VALUE_COUNT);
  total_work += ternary_search_unimodal_max_index(peak_values, VALUE_COUNT);
  total_work +=
      (size_t)(uint64_t)ternary_search_quadratic_min(-100, 100, 3, -6 * center);
  total_work += ternary_search_branchless_narrow(ascending_values, VALUE_COUNT,
                                                 target_value);
  total_work +=
      ternary_search_hybrid_linear(ascending_values, VALUE_COUNT, target_value);
  total_work += ternary_search_strided_column(matrix, ROW_COUNT, COLUMN_COUNT,
                                              1, matrix_target);
  total_work += ternary_search_count_probes(ascending_values, VALUE_COUNT,
                                            target_value + 2);

  double tuning_bound = 2.0 + (double)(seed & 0x7) * 0.1;
  double tuning_peak =
      ternary_search_real_maximum(cos, -tuning_bound, tuning_bound, 60u);

  total_work += (size_t)((tuning_peak + 4.0) * 1000.0);

  return (int)(total_work & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
