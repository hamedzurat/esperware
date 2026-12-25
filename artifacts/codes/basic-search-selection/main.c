// @esw loop signed array char enum
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu
#define SEED_MULTIPLIER 1103515245u
#define SEED_INCREMENT 12345u
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define VALUE_BIAS 100
#define BUCKET_COUNT 64
#define BUCKET_MASK 0x3fu
#define MAX_WINDOW_SIZE 64

/*
 * Partitions with the Lomuto scheme and narrows toward target_index.
 * Returns the value at target_index in sorted order.
 */
int32_t select_quickselect_lomuto(int32_t *work, size_t count,
                                  size_t target_index) {
  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index < high_index) {
    int32_t pivot = work[high_index];
    size_t store_index = low_index;

    for (size_t i = low_index; i < high_index; ++i) {
      if (work[i] < pivot) {
        int32_t swapped_value = work[store_index];
        work[store_index] = work[i];
        work[i] = swapped_value;
        ++store_index;
      }
    }

    int32_t swapped_value = work[store_index];

    work[store_index] = work[high_index];
    work[high_index] = swapped_value;

    if (store_index == target_index) {
      return work[store_index];
    }

    if (store_index < target_index) {
      low_index = store_index + 1;
    } else {
      high_index = store_index - 1;
    }
  }

  return work[low_index];
}

/*
 * Partitions with the Hoare scheme and narrows toward target_index.
 * Returns the value at target_index in sorted order.
 */
int32_t select_quickselect_hoare(int32_t *work, size_t count,
                                 size_t target_index) {
  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index < high_index) {
    int32_t pivot = work[low_index + (high_index - low_index) / 2];
    size_t i = low_index;
    size_t j = high_index;

    while (true) {
      while (work[i] < pivot) {
        ++i;
      }

      while (work[j] > pivot) {
        --j;
      }

      if (i >= j) {
        break;
      }

      int32_t swapped_value = work[i];

      work[i] = work[j];
      work[j] = swapped_value;
      ++i;
      --j;
    }

    if (target_index <= j) {
      high_index = j;
    } else {
      low_index = j + 1;
    }
  }

  return work[low_index];
}

/*
 * Partitions the range [low_index, high_index] with one recursive call per
 * step. Returns the value at target_index in sorted order.
 */
int32_t select_quickselect_recursive(int32_t *work, size_t low_index,
                                     size_t high_index, size_t target_index) {
  if (low_index >= high_index) {
    return work[low_index];
  }

  int32_t pivot = work[high_index];
  size_t store_index = low_index;

  for (size_t i = low_index; i < high_index; ++i) {
    if (work[i] < pivot) {
      int32_t swapped_value = work[store_index];
      work[store_index] = work[i];
      work[i] = swapped_value;
      ++store_index;
    }
  }

  int32_t swapped_value = work[store_index];

  work[store_index] = work[high_index];
  work[high_index] = swapped_value;

  if (store_index == target_index) {
    return work[store_index];
  }

  if (store_index < target_index) {
    return select_quickselect_recursive(work, store_index + 1, high_index,
                                        target_index);
  }

  return select_quickselect_recursive(work, low_index, store_index - 1,
                                      target_index);
}

/*
 * Partitions with the Lomuto scheme after ordering the first, middle and last
 * values. Returns the value at target_index in sorted order.
 */
int32_t select_quickselect_median_of_three(int32_t *work, size_t count,
                                           size_t target_index) {
  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2;

    if (work[middle_index] < work[low_index]) {
      int32_t swapped_value = work[middle_index];
      work[middle_index] = work[low_index];
      work[low_index] = swapped_value;
    }

    if (work[high_index] < work[low_index]) {
      int32_t swapped_value = work[high_index];
      work[high_index] = work[low_index];
      work[low_index] = swapped_value;
    }

    if (work[middle_index] < work[high_index]) {
      int32_t swapped_value = work[middle_index];
      work[middle_index] = work[high_index];
      work[high_index] = swapped_value;
    }

    int32_t pivot = work[high_index];
    size_t store_index = low_index;

    for (size_t i = low_index; i < high_index; ++i) {
      if (work[i] < pivot) {
        int32_t swapped_value = work[store_index];
        work[store_index] = work[i];
        work[i] = swapped_value;
        ++store_index;
      }
    }

    int32_t swapped_value = work[store_index];

    work[store_index] = work[high_index];
    work[high_index] = swapped_value;

    if (store_index == target_index) {
      return work[store_index];
    }

    if (store_index < target_index) {
      low_index = store_index + 1;
    } else {
      high_index = store_index - 1;
    }
  }

  return work[low_index];
}

/*
 * Selects the target_index smallest values by repeated minimum selection.
 * Returns the value at target_index in sorted order.
 */
int32_t select_partial_selection_sort(int32_t *work, size_t count,
                                      size_t target_index) {
  for (size_t i = 0; i <= target_index; ++i) {
    size_t min_index = i;

    for (size_t j = i + 1; j < count; ++j) {
      if (work[j] < work[min_index]) {
        min_index = j;
      }
    }

    int32_t swapped_value = work[i];

    work[i] = work[min_index];
    work[min_index] = swapped_value;
  }

  return work[target_index];
}

/*
 * Keeps the target_index + 1 smallest values in a sorted window using
 * insertion. Returns the value at target_index in sorted order.
 */
int32_t select_partial_insertion(const int32_t *values, size_t count,
                                 size_t target_index) {
  size_t window_size = target_index + 1;
  int32_t window_values[MAX_WINDOW_SIZE];

  for (size_t i = 0; i < window_size; ++i) {
    window_values[i] = values[i];
  }

  for (size_t i = 1; i < window_size; ++i) {
    int32_t current_value = window_values[i];
    size_t j = i;

    while (j > 0 && window_values[j - 1] > current_value) {
      window_values[j] = window_values[j - 1];
      --j;
    }

    window_values[j] = current_value;
  }

  for (size_t i = window_size; i < count; ++i) {
    if (values[i] < window_values[target_index]) {
      size_t j = target_index;

      while (j > 0 && window_values[j - 1] > values[i]) {
        window_values[j] = window_values[j - 1];
        --j;
      }

      window_values[j] = values[i];
    }
  }

  return window_values[target_index];
}

/*
 * Keeps the target_index + 1 smallest values in a max heap.
 * Returns the largest value kept in the heap, which is the value at
 * target_index in sorted order.
 */
int32_t select_max_heap_k(const int32_t *values, size_t count,
                          size_t target_index) {
  size_t heap_size = target_index + 1;
  int32_t heap[MAX_WINDOW_SIZE];

  for (size_t i = 0; i < heap_size; ++i) {
    heap[i] = values[i];
  }

  for (size_t i = heap_size / 2; i > 0; --i) {
    size_t parent_index = i - 1;

    while (parent_index * 2 + 1 < heap_size) {
      size_t child_index = parent_index * 2 + 1;

      if (child_index + 1 < heap_size &&
          heap[child_index + 1] > heap[child_index]) {
        ++child_index;
      }

      if (heap[parent_index] >= heap[child_index]) {
        break;
      }

      int32_t swapped_value = heap[parent_index];

      heap[parent_index] = heap[child_index];
      heap[child_index] = swapped_value;
      parent_index = child_index;
    }
  }

  for (size_t i = heap_size; i < count; ++i) {
    if (values[i] < heap[0]) {
      heap[0] = values[i];

      size_t parent_index = 0;

      while (parent_index * 2 + 1 < heap_size) {
        size_t child_index = parent_index * 2 + 1;

        if (child_index + 1 < heap_size &&
            heap[child_index + 1] > heap[child_index]) {
          ++child_index;
        }

        if (heap[parent_index] >= heap[child_index]) {
          break;
        }

        int32_t swapped_value = heap[parent_index];

        heap[parent_index] = heap[child_index];
        heap[child_index] = swapped_value;
        parent_index = child_index;
      }
    }
  }

  return heap[0];
}

/*
 * Builds a min heap in place and pops target_index + 1 values from it.
 * Returns the last value popped.
 */
int32_t select_min_heap_extract(int32_t *work, size_t count,
                                size_t target_index) {
  size_t heap_size = count;

  for (size_t i = heap_size / 2; i > 0; --i) {
    size_t parent_index = i - 1;

    while (parent_index * 2 + 1 < heap_size) {
      size_t child_index = parent_index * 2 + 1;

      if (child_index + 1 < heap_size &&
          work[child_index + 1] < work[child_index]) {
        ++child_index;
      }

      if (work[parent_index] <= work[child_index]) {
        break;
      }

      int32_t swapped_value = work[parent_index];

      work[parent_index] = work[child_index];
      work[child_index] = swapped_value;
      parent_index = child_index;
    }
  }

  int32_t extracted_value = work[0];

  for (size_t extract_index = 0; extract_index <= target_index;
       ++extract_index) {
    extracted_value = work[0];
    --heap_size;
    work[0] = work[heap_size];

    size_t parent_index = 0;

    while (parent_index * 2 + 1 < heap_size) {
      size_t child_index = parent_index * 2 + 1;

      if (child_index + 1 < heap_size &&
          work[child_index + 1] < work[child_index]) {
        ++child_index;
      }

      if (work[parent_index] <= work[child_index]) {
        break;
      }

      int32_t swapped_value = work[parent_index];

      work[parent_index] = work[child_index];
      work[child_index] = swapped_value;
      parent_index = child_index;
    }
  }

  return extracted_value;
}

/*
 * Partitions into less-than, equal and greater-than regions and narrows toward
 * target_index. Returns the value at target_index in sorted order.
 */
int32_t select_three_way_partition(int32_t *work, size_t count,
                                   size_t target_index) {
  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index < high_index) {
    int32_t pivot = work[low_index + (high_index - low_index) / 2];
    size_t equal_start_index = low_index;
    size_t i = low_index;
    size_t equal_end_index = high_index;

    while (i <= equal_end_index) {
      if (work[i] < pivot) {
        int32_t swapped_value = work[equal_start_index];
        work[equal_start_index] = work[i];
        work[i] = swapped_value;
        ++equal_start_index;
        ++i;
      } else if (work[i] > pivot) {
        int32_t swapped_value = work[i];
        work[i] = work[equal_end_index];
        work[equal_end_index] = swapped_value;

        if (equal_end_index == 0) {
          break;
        }

        --equal_end_index;
      } else {
        ++i;
      }
    }

    if (target_index < equal_start_index) {
      high_index = equal_start_index - 1;
    } else if (target_index > equal_end_index) {
      low_index = equal_end_index + 1;
    } else {
      return pivot;
    }
  }

  return work[low_index];
}

/*
 * Picks pivots as medians of groups of five, then partitions around them.
 * Returns the value at target_index in sorted order.
 */
int32_t select_median_of_medians(int32_t *work, size_t count,
                                 size_t target_index) {
  size_t low_index = 0;
  size_t high_index = count - 1;

  while (high_index - low_index >= 5) {
    size_t medians_end = low_index;

    for (size_t group_start = low_index; group_start <= high_index;
         group_start += 5) {
      size_t group_end =
          (group_start + 4 < high_index) ? (group_start + 4) : high_index;

      for (size_t i = group_start + 1; i <= group_end; ++i) {
        int32_t current_value = work[i];
        size_t j = i;

        while (j > group_start && work[j - 1] > current_value) {
          work[j] = work[j - 1];
          --j;
        }

        work[j] = current_value;
      }

      size_t middle_index = group_start + (group_end - group_start) / 2;
      int32_t swapped_value = work[medians_end];

      work[medians_end] = work[middle_index];
      work[middle_index] = swapped_value;
      ++medians_end;
    }

    int32_t pivot = work[low_index + (medians_end - low_index) / 2];
    size_t equal_start_index = low_index;
    size_t i = low_index;
    size_t equal_end_index = high_index;

    while (i <= equal_end_index) {
      if (work[i] < pivot) {
        int32_t swapped_value = work[equal_start_index];
        work[equal_start_index] = work[i];
        work[i] = swapped_value;
        ++equal_start_index;
        ++i;
      } else if (work[i] > pivot) {
        int32_t swapped_value = work[i];
        work[i] = work[equal_end_index];
        work[equal_end_index] = swapped_value;

        if (equal_end_index == 0) {
          break;
        }

        --equal_end_index;
      } else {
        ++i;
      }
    }

    if (target_index < equal_start_index) {
      high_index = equal_start_index - 1;
    } else if (target_index > equal_end_index) {
      low_index = equal_end_index + 1;
    } else {
      return pivot;
    }
  }

  for (size_t i = low_index + 1; i <= high_index; ++i) {
    int32_t current_value = work[i];
    size_t j = i;

    while (j > low_index && work[j - 1] > current_value) {
      work[j] = work[j - 1];
      --j;
    }

    work[j] = current_value;
  }

  return work[target_index];
}

/*
 * Counts values into buckets by their low bits and returns the bucket holding
 * target_index. Returns -1 when no bucket reaches target_index.
 */
int32_t select_counting_range(const uint32_t *values, size_t count,
                              size_t target_index) {
  size_t frequency[BUCKET_COUNT] = {0};

  for (size_t i = 0; i < count; ++i) {
    ++frequency[values[i] & BUCKET_MASK];
  }

  size_t seen_count = 0;

  for (size_t bucket = 0; bucket < BUCKET_COUNT; ++bucket) {
    seen_count += frequency[bucket];

    if (seen_count > target_index) {
      return (int32_t)bucket;
    }
  }

  return -1;
}

/*
 * Selects the value at the given position counted from the largest value.
 * Returns the value at that position in ascending order.
 */
int32_t select_kth_largest_branchless(int32_t *work, size_t count,
                                      size_t target_index) {
  size_t ascending_index = count - 1 - target_index;
  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index < high_index) {
    int32_t first_value = work[low_index];
    int32_t second_value = work[high_index];
    int32_t pivot = first_value < second_value ? first_value : second_value;
    size_t equal_start_index = low_index;
    size_t i = low_index;
    size_t equal_end_index = high_index;

    while (i <= equal_end_index) {
      if (work[i] < pivot) {
        int32_t swapped_value = work[equal_start_index];
        work[equal_start_index] = work[i];
        work[i] = swapped_value;
        ++equal_start_index;
        ++i;
      } else if (work[i] > pivot) {
        int32_t swapped_value = work[i];
        work[i] = work[equal_end_index];
        work[equal_end_index] = swapped_value;

        if (equal_end_index == 0) {
          break;
        }

        --equal_end_index;
      } else {
        ++i;
      }
    }

    if (ascending_index < equal_start_index) {
      high_index = equal_start_index - 1;
    } else if (ascending_index > equal_end_index) {
      low_index = equal_end_index + 1;
    } else {
      return pivot;
    }
  }

  return work[low_index];
}

/*
 * Runs every selection variant on generated values.
 * Returns an exit code derived from the summed results.
 */
int main(int argc, char **argv) {
  enum { VALUE_COUNT = 48 };

  int32_t base_values[VALUE_COUNT];
  int32_t work[VALUE_COUNT];
  uint32_t small_values[VALUE_COUNT];
  uint32_t state = (uint32_t)(unsigned)argc * SEED_MULTIPLIER +
                   (uint32_t)(unsigned char)argv[0][0] + SEED_INCREMENT;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    state = state * LCG_MULTIPLIER + LCG_INCREMENT;
    base_values[i] = (int32_t)((state >> 20) & 0x1ffu) - VALUE_BIAS;
    small_values[i] = (state >> 24) & BUCKET_MASK;
  }

  size_t target_index = ((size_t)(unsigned)argc * 11u + 5u) % VALUE_COUNT;
  int64_t total_work = 0;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_quickselect_lomuto(work, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_quickselect_hoare(work, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work +=
      select_quickselect_recursive(work, 0, VALUE_COUNT - 1, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work +=
      select_quickselect_median_of_three(work, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_partial_selection_sort(work, VALUE_COUNT, target_index);
  total_work +=
      select_partial_insertion(base_values, VALUE_COUNT, target_index);
  total_work += select_max_heap_k(base_values, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_min_heap_extract(work, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_three_way_partition(work, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_median_of_medians(work, VALUE_COUNT, target_index);
  total_work += select_counting_range(small_values, VALUE_COUNT, target_index);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    work[i] = base_values[i];
  }

  total_work += select_kth_largest_branchless(work, VALUE_COUNT, target_index);

  return (int)((uint64_t)total_work & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
