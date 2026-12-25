// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define ELEMENT_COUNT 24
#define MERGED_CAPACITY 48
#define SEED_MASK 0x1fu
#define SEED_EXTRA_MASK 0x0fu
#define RIGHT_SEED_OFFSET 5
#define LEFT_STEP_STRIDE 3u
#define RIGHT_STEP_STRIDE 2u
#define STEP_MODULUS 5u
#define KEY_BASE 100
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t key;
  uint32_t value;
} MergeItem;

/*
 * Merges two sorted arrays by comparing their heads with branches.
 * Returns the number of values written to output.
 */
size_t merge_branch_index(const int32_t *left, size_t left_count,
                          const int32_t *right, size_t right_count,
                          int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;

  while (i < left_count && j < right_count) {
    if (left[i] <= right[j]) {
      output[output_index] = left[i];
      ++i;
    } else {
      output[output_index] = right[j];
      ++j;
    }

    ++output_index;
  }

  while (i < left_count) {
    output[output_index] = left[i];
    ++i;
    ++output_index;
  }

  while (j < right_count) {
    output[output_index] = right[j];
    ++j;
    ++output_index;
  }

  return output_index;
}

/*
 * Merges two sorted arrays by walking raw pointers over both inputs.
 * Returns the number of values written to output.
 */
size_t merge_pointer_walk(const int32_t *left, size_t left_count,
                          const int32_t *right, size_t right_count,
                          int32_t *output) {
  const int32_t *left_pointer = left;
  const int32_t *right_pointer = right;
  const int32_t *left_end = left + left_count;
  const int32_t *right_end = right + right_count;
  int32_t *output_pointer = output;

  while (left_pointer != left_end && right_pointer != right_end) {
    if (*left_pointer <= *right_pointer) {
      *output_pointer = *left_pointer;
      ++left_pointer;
    } else {
      *output_pointer = *right_pointer;
      ++right_pointer;
    }

    ++output_pointer;
  }

  while (left_pointer != left_end) {
    *output_pointer = *left_pointer;
    ++left_pointer;
    ++output_pointer;
  }

  while (right_pointer != right_end) {
    *output_pointer = *right_pointer;
    ++right_pointer;
    ++output_pointer;
  }

  return (size_t)(output_pointer - output);
}

/*
 * Merges two sorted arrays by selecting each value with arithmetic instead of a
 * branch. Returns the number of values written to output.
 */
size_t merge_branchless_select(const int32_t *left, size_t left_count,
                               const int32_t *right, size_t right_count,
                               int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;

  while (i < left_count && j < right_count) {
    int32_t left_value = left[i];
    int32_t right_value = right[j];
    size_t is_left_chosen = (size_t)(left_value <= right_value);

    output[output_index] = is_left_chosen ? left_value : right_value;
    ++output_index;
    i += is_left_chosen;
    j += (1u - is_left_chosen);
  }

  while (i < left_count) {
    output[output_index] = left[i];
    ++i;
    ++output_index;
  }

  while (j < right_count) {
    output[output_index] = right[j];
    ++j;
    ++output_index;
  }

  return output_index;
}

/*
 * Merges two sorted arrays that end in sentinels, so no bounds checks are
 * needed in the loop. Returns the total number of values written to output.
 */
size_t merge_sentinel_guarded(const int32_t *left_sentinel, size_t left_count,
                              const int32_t *right_sentinel, size_t right_count,
                              int32_t *output) {
  // Callers must place INT32_MAX at left_sentinel[left_count] and
  // right_sentinel[right_count].
  size_t i = 0;
  size_t j = 0;
  size_t total = left_count + right_count;

  for (size_t output_index = 0; output_index < total; ++output_index) {
    if (left_sentinel[i] <= right_sentinel[j]) {
      output[output_index] = left_sentinel[i];
      ++i;
    } else {
      output[output_index] = right_sentinel[j];
      ++j;
    }
  }

  return total;
}

/*
 * Merges two sorted arrays from their largest values down, filling output from
 * the end. Returns the total number of values written to output.
 */
size_t merge_reverse_from_end(const int32_t *left, size_t left_count,
                              const int32_t *right, size_t right_count,
                              int32_t *output) {
  size_t i = left_count;
  size_t j = right_count;
  size_t output_index = left_count + right_count;

  while (i > 0 && j > 0) {
    if (left[i - 1] >= right[j - 1]) {
      --output_index;
      --i;
      output[output_index] = left[i];
    } else {
      --output_index;
      --j;
      output[output_index] = right[j];
    }
  }

  while (i > 0) {
    --output_index;
    --i;
    output[output_index] = left[i];
  }

  while (j > 0) {
    --output_index;
    --j;
    output[output_index] = right[j];
  }

  return left_count + right_count;
}

/*
 * Merges the two sorted halves of buf in place by shifting larger values right.
 * Returns the number of single-slot shifts made.
 */
size_t merge_inplace_shift(int32_t *buf, size_t mid, size_t total) {
  size_t i = 0;
  size_t j = mid;
  size_t shifts = 0;

  while (i < j && j < total) {
    if (buf[i] <= buf[j]) {
      ++i;
    } else {
      int32_t moved_value = buf[j];
      size_t shift_index = j;

      while (shift_index > i) {
        buf[shift_index] = buf[shift_index - 1];
        --shift_index;
        ++shifts;
      }

      buf[i] = moved_value;
      ++i;
      ++j;
    }
  }

  return shifts;
}

/*
 * Sorts buf in place with shell sort, halving the gap each round.
 * Returns the number of swaps made.
 */
size_t merge_inplace_gap_shell(int32_t *buf, size_t total) {
  size_t swaps = 0;
  size_t gap = total;

  while (gap > 1) {
    gap = (gap + 1u) / 2u;

    for (size_t i = 0; i + gap < total; ++i) {
      if (buf[i] > buf[i + gap]) {
        int32_t swapped_value = buf[i];

        buf[i] = buf[i + gap];
        buf[i + gap] = swapped_value;
        ++swaps;
      }
    }
  }

  return swaps;
}

/*
 * Merges two sorted arrays into their sorted union, writing each distinct value
 * once. Returns the number of distinct values written to output.
 */
size_t merge_union_dedup(const int32_t *left, size_t left_count,
                         const int32_t *right, size_t right_count,
                         int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;

  while (i < left_count && j < right_count) {
    int32_t value = 0;

    if (left[i] < right[j]) {
      value = left[i];
      ++i;
    } else if (right[j] < left[i]) {
      value = right[j];
      ++j;
    } else {
      value = left[i];
      ++i;
      ++j;
    }

    if (output_index == 0 || output[output_index - 1] != value) {
      output[output_index] = value;
      ++output_index;
    }
  }

  while (i < left_count) {
    if (output_index == 0 || output[output_index - 1] != left[i]) {
      output[output_index] = left[i];
      ++output_index;
    }

    ++i;
  }

  while (j < right_count) {
    if (output_index == 0 || output[output_index - 1] != right[j]) {
      output[output_index] = right[j];
      ++output_index;
    }

    ++j;
  }

  return output_index;
}

/*
 * Writes the values present in both sorted arrays.
 * Returns the number of values written to output.
 */
size_t merge_intersection(const int32_t *left, size_t left_count,
                          const int32_t *right, size_t right_count,
                          int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;

  while (i < left_count && j < right_count) {
    if (left[i] < right[j]) {
      ++i;
    } else if (right[j] < left[i]) {
      ++j;
    } else {
      output[output_index] = left[i];
      ++output_index;
      ++i;
      ++j;
    }
  }

  return output_index;
}

/*
 * Writes the values of the left array that are not in the right array.
 * Returns the number of values written to output.
 */
size_t merge_difference_ab(const int32_t *left, size_t left_count,
                           const int32_t *right, size_t right_count,
                           int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;

  while (i < left_count && j < right_count) {
    if (left[i] < right[j]) {
      output[output_index] = left[i];
      ++output_index;
      ++i;
    } else if (right[j] < left[i]) {
      ++j;
    } else {
      ++i;
      ++j;
    }
  }

  while (i < left_count) {
    output[output_index] = left[i];
    ++i;
    ++output_index;
  }

  return output_index;
}

/*
 * Merges two sorted arrays while counting the pairs that are out of order
 * across the inputs. Returns the inversion count.
 */
uint64_t merge_count_inversions(const int32_t *left, size_t left_count,
                                const int32_t *right, size_t right_count,
                                int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;
  uint64_t inversion_count = 0;

  while (i < left_count && j < right_count) {
    if (left[i] <= right[j]) {
      output[output_index] = left[i];
      ++i;
    } else {
      output[output_index] = right[j];
      ++j;
      inversion_count += (uint64_t)(left_count - i);
    }

    ++output_index;
  }

  while (i < left_count) {
    output[output_index] = left[i];
    ++i;
    ++output_index;
  }

  while (j < right_count) {
    output[output_index] = right[j];
    ++j;
    ++output_index;
  }

  return inversion_count;
}

/*
 * Merges two arrays of keyed items by key, keeping left items before equal
 * right items. Returns the number of items written to output.
 */
size_t merge_stable_keyed(const MergeItem *left, size_t left_count,
                          const MergeItem *right, size_t right_count,
                          MergeItem *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_index = 0;

  while (i < left_count && j < right_count) {
    if (left[i].key <= right[j].key) {
      output[output_index] = left[i];
      ++i;
    } else {
      output[output_index] = right[j];
      ++j;
    }

    ++output_index;
  }

  while (i < left_count) {
    output[output_index] = left[i];
    ++i;
    ++output_index;
  }

  while (j < right_count) {
    output[output_index] = right[j];
    ++j;
    ++output_index;
  }

  return output_index;
}

/*
 * Counts the values in the sorted array that are at least low and below high,
 * using two binary searches. Returns the count.
 */
size_t count_values_in_range_by_binary_search(const int32_t *sorted,
                                              size_t count, int32_t low,
                                              int32_t high) {
  size_t lower = 0;
  size_t upper = count;

  while (lower < upper) {
    size_t middle = lower + (upper - lower) / 2u;

    if (sorted[middle] < low) {
      lower = middle + 1u;
    } else {
      upper = middle;
    }
  }

  size_t range_start = lower;

  upper = count;

  while (lower < upper) {
    size_t middle = lower + (upper - lower) / 2u;

    if (sorted[middle] < high) {
      lower = middle + 1u;
    } else {
      upper = middle;
    }
  }

  return lower - range_start;
}

/*
 * Builds two sorted inputs from the arguments, runs every merge variant, and
 * combines the results. Returns an exit code derived from the combined
 * checksum.
 */
int main(int argc, char **argv) {
  const size_t element_count = ELEMENT_COUNT;
  int32_t left[ELEMENT_COUNT + 1];
  int32_t right[ELEMENT_COUNT + 1];
  int32_t output[MERGED_CAPACITY];
  int32_t shift_buffer[MERGED_CAPACITY];
  int32_t gap_buffer[MERGED_CAPACITY];
  MergeItem left_keyed[ELEMENT_COUNT];
  MergeItem right_keyed[ELEMENT_COUNT];
  MergeItem keyed_output[MERGED_CAPACITY];
  int32_t seed = (int32_t)((unsigned)argc & SEED_MASK);

  if (argv[0][0]) {
    seed += (int32_t)((unsigned char)argv[0][0] & SEED_EXTRA_MASK);
  }

  left[0] = seed;
  right[0] = seed - RIGHT_SEED_OFFSET;

  for (size_t i = 1; i < element_count; ++i) {
    left[i] = left[i - 1] +
              (int32_t)((i * LEFT_STEP_STRIDE + (unsigned)argc) % STEP_MODULUS);
    right[i] =
        right[i - 1] +
        (int32_t)((i * RIGHT_STEP_STRIDE + (unsigned)argc + 1u) % STEP_MODULUS);
  }

  left[element_count] = INT32_MAX;
  right[element_count] = INT32_MAX;

  for (size_t i = 0; i < element_count; ++i) {
    shift_buffer[i] = left[i];
    shift_buffer[element_count + i] = right[i];
    gap_buffer[i] = left[i];
    gap_buffer[element_count + i] = right[i];
    left_keyed[i].key = (uint32_t)(left[i] + KEY_BASE);
    left_keyed[i].value = (uint32_t)i;
    right_keyed[i].key = (uint32_t)(right[i] + KEY_BASE);
    right_keyed[i].value = (uint32_t)(i + element_count);
  }

  uint64_t checksum = 0;

  checksum += (uint64_t)merge_branch_index(left, element_count, right,
                                           element_count, output) +
              (uint32_t)output[17];
  checksum += (uint64_t)merge_pointer_walk(left, element_count, right,
                                           element_count, output) +
              (uint32_t)output[23];
  checksum += (uint64_t)merge_branchless_select(left, element_count, right,
                                                element_count, output) +
              (uint32_t)output[31];
  checksum += (uint64_t)merge_sentinel_guarded(left, element_count, right,
                                               element_count, output) +
              (uint32_t)output[40];
  checksum += (uint64_t)merge_reverse_from_end(left, element_count, right,
                                               element_count, output) +
              (uint32_t)output[9];
  checksum += (uint64_t)merge_inplace_shift(shift_buffer, element_count,
                                            element_count * 2u) +
              (uint32_t)shift_buffer[27];
  checksum +=
      (uint64_t)merge_inplace_gap_shell(gap_buffer, element_count * 2u) +
      (uint32_t)gap_buffer[19];
  checksum += (uint64_t)merge_union_dedup(left, element_count, right,
                                          element_count, output) +
              (uint32_t)output[0];
  checksum += (uint64_t)merge_intersection(left, element_count, right,
                                           element_count, output);
  checksum += (uint64_t)merge_difference_ab(left, element_count, right,
                                            element_count, output);
  checksum += merge_count_inversions(left, element_count, right, element_count,
                                     output) +
              (uint32_t)output[5];
  checksum +=
      (uint64_t)merge_stable_keyed(left_keyed, element_count, right_keyed,
                                   element_count, keyed_output) +
      keyed_output[14].value;
  checksum += count_values_in_range_by_binary_search(output, element_count * 2u,
                                                     seed, seed + 20);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
