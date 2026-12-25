// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VARIANT_COUNT 4
#define VALUE_COUNT 64
#define RANGE_STACK_CAPACITY 66
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define SAMPLE_STRIDE 53u
#define VALUE_BIAS 50
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

struct SortRange {
  int32_t *values;
  size_t value_count;
};

/*
 * Sorts values with a Lomuto partition and recursive calls on both sides.
 * Returns the number of partitions made.
 */
size_t quicksort_lomuto_recursive(int32_t *values, size_t value_count) {
  if (value_count < 2) {
    return 0;
  }

  int32_t pivot = values[value_count - 1];
  size_t store_index = 0;
  for (size_t i = 0; i < value_count - 1; ++i) {
    if (values[i] < pivot) {
      int32_t swapped_value = values[i];
      values[i] = values[store_index];
      values[store_index++] = swapped_value;
    }
  }

  values[value_count - 1] = values[store_index];
  values[store_index] = pivot;
  return 1 + quicksort_lomuto_recursive(values, store_index) +
         quicksort_lomuto_recursive(values + store_index + 1,
                                    value_count - store_index - 1);
}

/*
 * Sorts values with a Hoare partition and recursive calls on both sides.
 * Returns the number of partitions made.
 */
size_t quicksort_hoare_recursive(int32_t *values, size_t value_count) {
  if (value_count < 2) {
    return 0;
  }

  int32_t pivot = values[(value_count - 1) / 2];
  size_t left_index = 0;
  size_t right_index = value_count - 1;
  for (;;) {
    while (values[left_index] < pivot) {
      ++left_index;
    }

    while (values[right_index] > pivot) {
      --right_index;
    }

    if (left_index >= right_index) {
      break;
    }

    int32_t swapped_value = values[left_index];
    values[left_index++] = values[right_index];
    values[right_index--] = swapped_value;
  }

  size_t split_index = right_index + 1;
  return 1 + quicksort_hoare_recursive(values, split_index) +
         quicksort_hoare_recursive(values + split_index,
                                   value_count - split_index);
}

/*
 * Sorts values with a Lomuto partition, recursing into the smaller side and
 * looping on the larger one. Returns the maximum recursion depth reached.
 */
size_t quicksort_loop_on_larger_side(int32_t *values, size_t value_count) {
  size_t max_depth = 0;
  while (value_count > 1) {
    int32_t pivot = values[value_count - 1];
    size_t store_index = 0;
    for (size_t i = 0; i < value_count - 1; ++i) {
      if (values[i] < pivot) {
        int32_t swapped_value = values[i];
        values[i] = values[store_index];
        values[store_index++] = swapped_value;
      }
    }

    values[value_count - 1] = values[store_index];
    values[store_index] = pivot;
    size_t upper_count = value_count - store_index - 1;
    size_t child_depth;
    if (store_index < upper_count) {
      child_depth = 1 + quicksort_loop_on_larger_side(values, store_index);
      values += store_index + 1;
      value_count = upper_count;
    } else {
      child_depth = 1 + quicksort_loop_on_larger_side(values + store_index + 1,
                                                      upper_count);
      value_count = store_index;
    }

    max_depth = child_depth > max_depth ? child_depth : max_depth;
  }

  return max_depth;
}

/*
 * Sorts values with a Lomuto partition, driven by an explicit stack of ranges.
 * Returns the number of partitions made.
 */
size_t quicksort_explicit_stack(int32_t *values, size_t value_count) {
  struct SortRange range_stack[RANGE_STACK_CAPACITY] = {{values, value_count}};
  size_t stack_top = 1;
  size_t partition_count = 0;

  while (stack_top > 0) {
    struct SortRange current_range = range_stack[--stack_top];
    if (current_range.value_count < 2) {
      continue;
    }

    int32_t pivot = current_range.values[current_range.value_count - 1];
    size_t store_index = 0;
    for (size_t i = 0; i < current_range.value_count - 1; ++i) {
      if (current_range.values[i] < pivot) {
        int32_t swapped_value = current_range.values[i];
        current_range.values[i] = current_range.values[store_index];
        current_range.values[store_index++] = swapped_value;
      }
    }

    current_range.values[current_range.value_count - 1] =
        current_range.values[store_index];
    current_range.values[store_index] = pivot;
    struct SortRange lower_range = {current_range.values, store_index};
    struct SortRange upper_range = {current_range.values + store_index + 1,
                                    current_range.value_count - store_index -
                                        1};

    // The smaller range goes on top, which bounds the stack logarithmically.
    range_stack[stack_top++] = lower_range.value_count > upper_range.value_count
                                   ? lower_range
                                   : upper_range;
    range_stack[stack_top++] = lower_range.value_count > upper_range.value_count
                                   ? upper_range
                                   : lower_range;
    ++partition_count;
  }

  return partition_count;
}

/*
 * Finds the value that sits at rank_index in sorted order, partitioning only
 * the side that holds it. Reorders values in place and returns the selected
 * value, or 0 when value_count is zero.
 */
int32_t quickselect_value_at_rank(int32_t *values, size_t value_count,
                                  size_t rank_index) {
  if (value_count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = value_count - 1;
  while (low_index < high_index) {
    size_t pivot_index = low_index + (high_index - low_index) / 2;
    int32_t pivot = values[pivot_index];
    values[pivot_index] = values[high_index];
    values[high_index] = pivot;

    size_t store_index = low_index;
    for (size_t i = low_index; i < high_index; ++i) {
      if (values[i] < pivot) {
        int32_t swapped_value = values[i];
        values[i] = values[store_index];
        values[store_index++] = swapped_value;
      }
    }

    values[high_index] = values[store_index];
    values[store_index] = pivot;
    if (store_index == rank_index) {
      return pivot;
    }

    if (rank_index < store_index) {
      high_index = store_index - 1;
    } else {
      low_index = store_index + 1;
    }
  }

  return values[rank_index];
}

/*
 * Runs every quicksort variant on generated values and digests the results.
 * Returns an exit code derived from the work count and the digest.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  int32_t values[VARIANT_COUNT][VALUE_COUNT];

  for (size_t variant_index = 0; variant_index < VARIANT_COUNT;
       ++variant_index) {
    for (size_t i = 0; i < VALUE_COUNT; ++i) {
      values[variant_index][i] =
          (int32_t)(((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS) -
          VALUE_BIAS;
    }
  }

  size_t work_count = quicksort_lomuto_recursive(values[0], VALUE_COUNT);
  work_count += quicksort_hoare_recursive(values[1], VALUE_COUNT);
  work_count += quicksort_loop_on_larger_side(values[2], VALUE_COUNT);
  work_count += quicksort_explicit_stack(values[3], VALUE_COUNT);

  uint32_t value_digest = (uint32_t)work_count;
  for (size_t variant_index = 0; variant_index < VARIANT_COUNT;
       ++variant_index) {
    for (size_t i = 0; i < VALUE_COUNT; ++i) {
      value_digest =
          value_digest * DIGEST_MULTIPLIER + (uint32_t)values[variant_index][i];
    }
  }

  int32_t rank_samples[VALUE_COUNT];
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    rank_samples[i] =
        (int32_t)(((uint32_t)i * SAMPLE_STRIDE + seed) % VALUE_MODULUS);
  }

  int32_t median_sample =
      quickselect_value_at_rank(rank_samples, VALUE_COUNT, VALUE_COUNT / 2);
  return (int)((value_digest + (uint32_t)median_sample) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
