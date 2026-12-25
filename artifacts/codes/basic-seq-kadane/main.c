// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64u
#define SMALL_FACTOR_COUNT 16u
#define GRID_ROW_COUNT 8u
#define GRID_COLUMN_COUNT 8u
#define BOUNDED_LENGTH_LIMIT 10u
#define MAX_GRID_COLUMN_COUNT 16
#define PREFIX_SUM_CAPACITY 65
#define RIGHT_INDEX_BIT_WIDTH 6u
#define VALUE_MASK 0x7fu
#define VALUE_BIAS 64
#define SMALL_FACTOR_MODULUS 5u
#define SMALL_FACTOR_BIAS 2
#define SEED_SHIFT 16u
#define SEED_ARGC_MULTIPLIER 41u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define EXIT_CODE_MASK 0x7fu
#define RUN_THRESHOLD 0

struct DivideConquerSegment {
  int64_t total;
  int64_t prefix;
  int64_t suffix;
  int64_t best;
};

/*
 * Returns the larger of the two values.
 */
static int64_t maximum_int64(int64_t first, int64_t second) {
  return first > second ? first : second;
}

/*
 * Returns the larger of the two values, computed with a comparison result
 * multiplied by the difference.
 */
static int64_t maximum_int64_with_cmov(int64_t first, int64_t second) {
  int64_t difference = second - first;

  return first + (int64_t)(second > first) * difference;
}

/*
 * Returns the larger of the two values, selected with an all-ones or all-zeros
 * XOR mask.
 */
static int64_t maximum_int64_with_xor_mask(int64_t first, int64_t second) {
  uint64_t first_unsigned = (uint64_t)first;
  uint64_t second_unsigned = (uint64_t)second;
  uint64_t mask = UINT64_C(0) - (uint64_t)(second > first);

  return (int64_t)(first_unsigned ^
                   ((first_unsigned ^ second_unsigned) & mask));
}

/*
 * Returns the maximum subarray sum, clamping the running sum to zero with a
 * branch. Returns 0 when no positive subarray exists.
 */
int64_t kadane_classic_branch(const int32_t *values, size_t count) {
  int64_t best_sum = 0;
  int64_t current_sum = 0;

  for (size_t i = 0; i < count; ++i) {
    current_sum += values[i];

    if (current_sum < 0) {
      current_sum = 0;
    }

    if (current_sum > best_sum) {
      best_sum = current_sum;
    }
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum, clamping the running sum to zero with a
 * branchless select. Returns 0 when no positive subarray exists.
 */
int64_t kadane_branchless_select(const int32_t *values, size_t count) {
  int64_t best_sum = 0;
  int64_t current_sum = 0;

  for (size_t i = 0; i < count; ++i) {
    current_sum = maximum_int64_with_cmov(0, current_sum + values[i]);
    best_sum = maximum_int64_with_cmov(best_sum, current_sum);
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum, walking the values with a pointer.
 * Returns 0 when no positive subarray exists.
 */
int64_t kadane_pointer_walk(const int32_t *values, size_t count) {
  int64_t best_sum = 0;
  int64_t current_sum = 0;
  const int32_t *value_pointer = values;
  const int32_t *end_pointer = values + count;

  while (value_pointer != end_pointer) {
    current_sum += *value_pointer++;

    if (current_sum < 0) {
      current_sum = 0;
    }

    if (current_sum > best_sum) {
      best_sum = current_sum;
    }
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum, allowing all-negative input to return the
 * largest single value. Returns 0 when the count is 0.
 */
int64_t kadane_non_empty_all_neg(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t current_sum = values[0];
  int64_t best_sum = current_sum;

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];

    current_sum = current_sum + value > value ? current_sum + value : value;

    if (current_sum > best_sum) {
      best_sum = current_sum;
    }
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum XORed with its start and end indices packed
 * into one value. Returns 0 when the count is 0.
 */
int64_t kadane_track_bounds_hash(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t current_sum = values[0];
  int64_t best_sum = current_sum;
  size_t segment_start_index = 0u;
  size_t best_left_index = 0u;
  size_t best_right_index = 0u;

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];

    if (value > current_sum + value) {
      current_sum = value;
      segment_start_index = i;
    } else {
      current_sum += value;
    }

    if (current_sum > best_sum) {
      best_sum = current_sum;
      best_left_index = segment_start_index;
      best_right_index = i;
    }
  }

  return best_sum ^ (int64_t)((best_left_index << RIGHT_INDEX_BIT_WIDTH) |
                              best_right_index);
}

/*
 * Returns the maximum subarray sum, found as the largest prefix sum minus the
 * smallest earlier prefix sum. Returns 0 when the count is 0.
 */
int64_t kadane_prefix_min_diff(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t prefix_sum = 0;
  int64_t minimum_prefix_sum = 0;
  int64_t best_sum = values[0];

  for (size_t i = 0; i < count; ++i) {
    prefix_sum += values[i];

    int64_t candidate_sum = prefix_sum - minimum_prefix_sum;

    if (candidate_sum > best_sum) {
      best_sum = candidate_sum;
    }

    if (prefix_sum < minimum_prefix_sum) {
      minimum_prefix_sum = prefix_sum;
    }
  }

  return best_sum;
}

/*
 * Returns the maximum of the best non-wrapping subarray sum and the best
 * wrapping subarray sum. Returns 0 when the count is 0.
 */
int64_t kadane_circular_wrap(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t total_sum = 0;
  int64_t current_max_sum = values[0];
  int64_t best_max_sum = current_max_sum;
  int64_t current_min_sum = values[0];
  int64_t best_min_sum = current_min_sum;

  total_sum += values[0];

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];

    total_sum += value;
    current_max_sum =
        current_max_sum + value > value ? current_max_sum + value : value;
    best_max_sum = maximum_int64(best_max_sum, current_max_sum);
    current_min_sum =
        current_min_sum + value < value ? current_min_sum + value : value;

    if (current_min_sum < best_min_sum) {
      best_min_sum = current_min_sum;
    }
  }

  if (best_max_sum < 0) {
    return best_max_sum;
  }

  return maximum_int64(best_max_sum, total_sum - best_min_sum);
}

/*
 * Returns the minimum subarray sum.
 * Returns 0 when the count is 0.
 */
int64_t kadane_min_subarray(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t current_sum = values[0];
  int64_t best_sum = current_sum;

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];

    current_sum = current_sum + value < value ? current_sum + value : value;

    if (current_sum < best_sum) {
      best_sum = current_sum;
    }
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum that may skip at most one value.
 * Returns 0 when the count is 0.
 */
int64_t kadane_at_most_one_skip(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t keep_sum = values[0];
  int64_t skip_sum = 0;
  int64_t best_sum = keep_sum;

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];
    int64_t next_skip_sum = maximum_int64(keep_sum, skip_sum + value);
    int64_t next_keep_sum = maximum_int64(value, keep_sum + value);

    keep_sum = next_keep_sum;
    skip_sum = next_skip_sum;
    best_sum = maximum_int64(best_sum, maximum_int64(keep_sum, skip_sum));
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum within the half-open range [range_begin,
 * range_end). The range must not be empty.
 */
static int64_t kadane_divide_conquer_range(const int32_t *values,
                                           size_t range_begin,
                                           size_t range_end) {
  if (range_begin + 1u == range_end) {
    return values[range_begin];
  }

  size_t middle = range_begin + (range_end - range_begin) / 2u;
  int64_t left_best = kadane_divide_conquer_range(values, range_begin, middle);
  int64_t right_best = kadane_divide_conquer_range(values, middle, range_end);
  int64_t running_sum = 0;
  int64_t best_suffix_sum = values[middle - 1u];

  for (size_t i = middle; i > range_begin; --i) {
    running_sum += values[i - 1u];

    if (running_sum > best_suffix_sum) {
      best_suffix_sum = running_sum;
    }
  }

  running_sum = 0;

  int64_t best_prefix_sum = values[middle];

  for (size_t i = middle; i < range_end; ++i) {
    running_sum += values[i];

    if (running_sum > best_prefix_sum) {
      best_prefix_sum = running_sum;
    }
  }

  return maximum_int64(maximum_int64(left_best, right_best),
                       best_suffix_sum + best_prefix_sum);
}

/*
 * Returns the maximum subarray sum using divide and conquer.
 * Returns 0 when the count is 0.
 */
int64_t kadane_divide_conquer(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  return kadane_divide_conquer_range(values, 0u, count);
}

/*
 * Returns the maximum subarray sum whose length is at most max_length, using a
 * monotonic deque of prefix sums. Returns 0 when the count is 0.
 */
int64_t kadane_bounded_length(const int32_t *values, size_t count,
                              size_t max_length) {
  int64_t prefix_sums[PREFIX_SUM_CAPACITY];
  size_t deque_indices[PREFIX_SUM_CAPACITY];

  prefix_sums[0] = 0;

  for (size_t i = 0; i < count; ++i) {
    prefix_sums[i + 1u] = prefix_sums[i] + values[i];
  }

  size_t head_index = 0u;
  size_t tail_index = 0u;

  deque_indices[tail_index++] = 0u;

  int64_t best_sum = count > 0u ? values[0] : 0;

  for (size_t i = 1u; i <= count; ++i) {
    while (head_index < tail_index &&
           i - deque_indices[head_index] > max_length) {
      ++head_index;
    }

    int64_t candidate_sum =
        prefix_sums[i] - prefix_sums[deque_indices[head_index]];

    if (candidate_sum > best_sum) {
      best_sum = candidate_sum;
    }

    while (head_index < tail_index &&
           prefix_sums[deque_indices[tail_index - 1u]] >= prefix_sums[i]) {
      --tail_index;
    }

    deque_indices[tail_index++] = i;
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum over all row bands of a grid, compressing
 * each band into column sums. The grid is stored row by row with column_count
 * values per row.
 */
int64_t kadane_two_dimensional_compressed_rows(const int32_t *grid,
                                               size_t row_count,
                                               size_t column_count) {
  int64_t column_sums[MAX_GRID_COLUMN_COUNT];
  int64_t best_sum = grid[0];

  for (size_t top_row = 0; top_row < row_count; ++top_row) {
    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      column_sums[column_index] = 0;
    }

    for (size_t bottom_row = top_row; bottom_row < row_count; ++bottom_row) {
      size_t row_start_index = bottom_row * column_count;
      int64_t current_sum = 0;

      for (size_t column_index = 0; column_index < column_count;
           ++column_index) {
        column_sums[column_index] += grid[row_start_index + column_index];

        int64_t extended_sum = current_sum + column_sums[column_index];

        current_sum =
            column_index == 0u
                ? column_sums[column_index]
                : maximum_int64(column_sums[column_index], extended_sum);

        if (current_sum > best_sum) {
          best_sum = current_sum;
        }
      }
    }
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum, selecting each extension with an XOR mask
 * instead of a branch. Returns 0 when the count is 0.
 */
int64_t kadane_branchless_xormask(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t current_sum = values[0];
  int64_t best_sum = current_sum;

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];

    current_sum = maximum_int64_with_xor_mask(current_sum + value, value);
    best_sum = maximum_int64_with_xor_mask(best_sum, current_sum);
  }

  return best_sum;
}

/*
 * Returns the maximum subarray sum, walking the values with a pointer and
 * starting from the first value. Returns 0 when the count is 0.
 */
int64_t kadane_pointer_walk_non_empty(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  const int32_t *value_pointer = values;
  const int32_t *end_pointer = values + count;
  int64_t current_sum = *value_pointer++;
  int64_t best_sum = current_sum;

  while (value_pointer != end_pointer) {
    int64_t value = *value_pointer++;

    current_sum = current_sum > 0 ? current_sum + value : value;

    if (current_sum > best_sum) {
      best_sum = current_sum;
    }
  }

  return best_sum;
}

/*
 * Returns the maximum product of a contiguous subarray.
 * Returns 0 when the count is 0.
 */
int64_t kadane_max_product(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  int64_t current_max = values[0];
  int64_t current_min = values[0];
  int64_t best_product = current_max;

  for (size_t i = 1u; i < count; ++i) {
    int64_t value = values[i];

    if (value < 0) {
      int64_t saved_max = current_max;

      current_max = current_min;
      current_min = saved_max;
    }

    int64_t product_max = (int64_t)((uint64_t)current_max * (uint64_t)value);
    int64_t product_min = (int64_t)((uint64_t)current_min * (uint64_t)value);

    current_max = maximum_int64(value, product_max);
    current_min = value < product_min ? value : product_min;

    if (current_max > best_product) {
      best_product = current_max;
    }
  }

  return best_product;
}

/*
 * Returns the summary of the half-open range [range_begin, range_end) for
 * divide and conquer. The range must not be empty.
 */
static struct DivideConquerSegment
kadane_divide_conquer_monoid_range(const int32_t *values, size_t range_begin,
                                   size_t range_end) {
  if (range_begin + 1u == range_end) {
    int64_t value = values[range_begin];
    struct DivideConquerSegment leaf = {value, value, value, value};

    return leaf;
  }

  size_t middle = range_begin + (range_end - range_begin) / 2u;
  struct DivideConquerSegment left_segment =
      kadane_divide_conquer_monoid_range(values, range_begin, middle);
  struct DivideConquerSegment right_segment =
      kadane_divide_conquer_monoid_range(values, middle, range_end);
  struct DivideConquerSegment result;

  result.total = left_segment.total + right_segment.total;
  result.prefix = maximum_int64(left_segment.prefix,
                                left_segment.total + right_segment.prefix);
  result.suffix = maximum_int64(right_segment.suffix,
                                right_segment.total + left_segment.suffix);

  int64_t crossing_best = left_segment.suffix + right_segment.prefix;

  result.best = maximum_int64(
      maximum_int64(left_segment.best, right_segment.best), crossing_best);

  return result;
}

/*
 * Returns the maximum subarray sum using divide and conquer with a segment
 * summary monoid. Returns 0 when the count is 0.
 */
int64_t kadane_divide_conquer_monoid(const int32_t *values, size_t count) {
  if (count == 0u) {
    return 0;
  }

  return kadane_divide_conquer_monoid_range(values, 0u, count).best;
}

/*
 * Returns the length of the longest run of consecutive values above threshold.
 * Returns 0 when no value is above threshold.
 */
size_t longest_run_above_threshold(const int32_t *values, size_t count,
                                   int32_t threshold) {
  size_t longest_run = 0;
  size_t current_run = 0;

  for (size_t i = 0; i < count; ++i) {
    if (values[i] > threshold) {
      ++current_run;

      if (current_run > longest_run) {
        longest_run = current_run;
      }
    } else {
      current_run = 0;
    }
  }

  return longest_run;
}

/*
 * Runs every Kadane variant on the same generated values.
 * Returns an exit code derived from the accumulated results and the first
 * argument byte.
 */
int main(int argc, char **argv) {
  int32_t values[VALUE_COUNT];
  int32_t small_factors[SMALL_FACTOR_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    values[i] = (int32_t)((seed >> SEED_SHIFT) & VALUE_MASK) - VALUE_BIAS;
  }

  for (size_t i = 0; i < SMALL_FACTOR_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    small_factors[i] = (int32_t)((seed >> SEED_SHIFT) % SMALL_FACTOR_MODULUS) -
                       SMALL_FACTOR_BIAS;
  }

  int64_t accumulator = 0;

  accumulator += kadane_classic_branch(values, VALUE_COUNT);
  accumulator += kadane_branchless_select(values, VALUE_COUNT);
  accumulator += kadane_pointer_walk(values, VALUE_COUNT);
  accumulator += kadane_non_empty_all_neg(values, VALUE_COUNT);
  accumulator += kadane_track_bounds_hash(values, VALUE_COUNT);
  accumulator += kadane_prefix_min_diff(values, VALUE_COUNT);
  accumulator += kadane_circular_wrap(values, VALUE_COUNT);
  accumulator += kadane_min_subarray(values, VALUE_COUNT);
  accumulator += kadane_at_most_one_skip(values, VALUE_COUNT);
  accumulator += kadane_divide_conquer(values, VALUE_COUNT);
  accumulator +=
      kadane_bounded_length(values, VALUE_COUNT, BOUNDED_LENGTH_LIMIT);
  accumulator += kadane_two_dimensional_compressed_rows(values, GRID_ROW_COUNT,
                                                        GRID_COLUMN_COUNT);
  accumulator += kadane_branchless_xormask(values, VALUE_COUNT);
  accumulator += kadane_pointer_walk_non_empty(values, VALUE_COUNT);
  accumulator += kadane_max_product(small_factors, SMALL_FACTOR_COUNT);
  accumulator += kadane_divide_conquer_monoid(values, VALUE_COUNT);
  accumulator +=
      (int64_t)longest_run_above_threshold(values, VALUE_COUNT, RUN_THRESHOLD);

  uint64_t exit_value = (uint64_t)accumulator + (uint64_t)(argv[0][0] == 0);

  return (int)(exit_value & EXIT_CODE_MASK);
}
