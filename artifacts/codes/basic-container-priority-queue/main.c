// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64u
#define POP_COUNT 16u

/*
 * Builds a min-heap by sifting each value up from the end of the array.
 * Returns the weighted checksum of the heap array.
 */
uint32_t build_heap_by_push(const uint32_t *values, size_t element_count,
                            uint32_t *heap) {
  for (size_t i = 0; i < element_count; ++i) {
    heap[i] = values[i];
    size_t child = i;
    while (child > 0) {
      size_t parent = (child - 1) / 2;
      if (heap[parent] <= heap[child]) {
        break;
      }

      uint32_t swapped_value = heap[parent];
      heap[parent] = heap[child];
      heap[child] = swapped_value;
      child = parent;
    }
  }

  uint32_t checksum = 0;
  for (size_t i = 0; i < element_count; ++i) {
    checksum += heap[i] * (uint32_t)(i + 1);
  }

  return checksum;
}

/*
 * Builds a min-heap in place by sifting down from the last parent to the root.
 * Returns the weighted checksum of the heap array.
 */
uint32_t build_heap_with_floyd(uint32_t *heap, size_t element_count) {
  for (size_t start_index = element_count / 2; start_index-- > 0;) {
    size_t parent = start_index;
    while (1) {
      size_t child = 2 * parent + 1;
      if (child >= element_count) {
        break;
      }

      if (child + 1 < element_count && heap[child + 1] < heap[child]) {
        ++child;
      }

      if (heap[parent] <= heap[child]) {
        break;
      }

      uint32_t swapped_value = heap[parent];
      heap[parent] = heap[child];
      heap[child] = swapped_value;
      parent = child;
    }
  }

  uint32_t checksum = 0;
  for (size_t i = 0; i < element_count; ++i) {
    checksum += heap[i] * (uint32_t)(i + 1);
  }

  return checksum;
}

/*
 * Pops the minimum from a min-heap the given number of times.
 * Requires a valid min-heap, and pop_count must not exceed element_count.
 * Returns the sum of the popped values.
 */
uint64_t pop_min_heap_sum(uint32_t *heap, size_t element_count,
                          size_t pop_count) {
  uint64_t sum = 0;
  for (; pop_count > 0; --pop_count) {
    sum += heap[0];
    --element_count;
    heap[0] = heap[element_count];
    size_t parent = 0;
    while (1) {
      size_t child = 2 * parent + 1;
      if (child >= element_count) {
        break;
      }

      if (child + 1 < element_count && heap[child + 1] < heap[child]) {
        ++child;
      }

      if (heap[parent] <= heap[child]) {
        break;
      }

      uint32_t swapped_value = heap[parent];
      heap[parent] = heap[child];
      heap[child] = swapped_value;
      parent = child;
    }
  }

  return sum;
}

/*
 * Keeps the values in a sorted array and sums the first pop_count values from
 * the minimum end. Returns the sum of the popped values.
 */
uint64_t sum_sorted_array_queue_pops(const uint32_t *values,
                                     size_t element_count,
                                     uint32_t *sorted_values,
                                     size_t pop_count) {
  // Descending sorted array: minimum sits at the end, so pop is O(1).
  for (size_t i = 0; i < element_count; ++i) {
    uint32_t value = values[i];
    size_t position = i;
    while (position > 0 && sorted_values[position - 1] < value) {
      sorted_values[position] = sorted_values[position - 1];
      --position;
    }

    sorted_values[position] = value;
  }

  uint64_t sum = 0;
  for (size_t pop_index = 0; pop_index < pop_count; ++pop_index) {
    sum += sorted_values[element_count - 1 - pop_index];
  }

  return sum;
}

/*
 * Keeps the k smallest values in a bounded max-heap, so the largest kept value
 * sits at the root. Returns the sum of the k smallest values, or 0 if k is 0 or
 * larger than VALUE_COUNT.
 */
uint64_t sum_k_smallest_values_with_bounded_heap(const uint32_t *values,
                                                 size_t value_count, size_t k) {
  uint32_t max_heap[VALUE_COUNT];
  size_t heap_size = 0;
  uint64_t sum = 0;
  if (k == 0 || k > VALUE_COUNT) {
    return 0;
  }

  for (size_t i = 0; i < value_count; ++i) {
    if (heap_size < k) {
      size_t child = heap_size;
      max_heap[child] = values[i];
      ++heap_size;
      while (child > 0) {
        size_t parent = (child - 1) / 2;
        if (max_heap[parent] >= max_heap[child]) {
          break;
        }

        uint32_t swapped_value = max_heap[parent];
        max_heap[parent] = max_heap[child];
        max_heap[child] = swapped_value;
        child = parent;
      }
    } else if (values[i] < max_heap[0]) {
      max_heap[0] = values[i];
      size_t parent = 0;
      while (1) {
        size_t child = 2 * parent + 1;
        if (child >= heap_size) {
          break;
        }

        if (child + 1 < heap_size && max_heap[child + 1] > max_heap[child]) {
          ++child;
        }

        if (max_heap[parent] >= max_heap[child]) {
          break;
        }

        uint32_t swapped_value = max_heap[parent];
        max_heap[parent] = max_heap[child];
        max_heap[child] = swapped_value;
        parent = child;
      }
    }
  }

  for (size_t j = 0; j < heap_size; ++j) {
    sum += max_heap[j];
  }

  return sum;
}

/*
 * Runs every heap and sorted array variant on generated values.
 * Returns an exit code derived from the combined totals.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t values[VALUE_COUNT];
  uint32_t push_heap[VALUE_COUNT];
  uint32_t floyd_heap[VALUE_COUNT];
  uint32_t popped_heap[VALUE_COUNT];
  uint32_t sorted_values[VALUE_COUNT];
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = (seed + (uint32_t)i * 0x9e3779b1u) >> 8;
    floyd_heap[i] = values[i];
  }

  uint64_t total = build_heap_by_push(values, VALUE_COUNT, push_heap);
  total += build_heap_with_floyd(floyd_heap, VALUE_COUNT);
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    popped_heap[i] = floyd_heap[i];
  }

  total += pop_min_heap_sum(popped_heap, VALUE_COUNT, POP_COUNT);
  total += sum_sorted_array_queue_pops(values, VALUE_COUNT, sorted_values,
                                       POP_COUNT);
  uint64_t smallest_five_sum =
      sum_k_smallest_values_with_bounded_heap(values, VALUE_COUNT, 5);
  return (int)((total ^ smallest_five_sum) & 0x7fu) + (argv[0][0] == 0);
}
