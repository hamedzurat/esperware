// @esw loop signed array char struct
#include <stdint.h>

#define HEAP_CAPACITY 64u

typedef struct BinaryHeap {
  int32_t elements[HEAP_CAPACITY];
  uint32_t element_count;
} BinaryHeap;

/*
 * Moves the value at index down until the min-heap property holds below it.
 */
static void binary_heap_sift_down(BinaryHeap *heap, uint32_t index) {
  int32_t value = heap->elements[index];

  while (index * 2u + 1u < heap->element_count) {
    uint32_t child = index * 2u + 1u;

    if (child + 1u < heap->element_count &&
        heap->elements[child + 1u] < heap->elements[child]) {
      child += 1u;
    }

    if (value <= heap->elements[child]) {
      break;
    }

    heap->elements[index] = heap->elements[child];
    index = child;
  }

  heap->elements[index] = value;
}

/*
 * Pushes a value onto the min-heap, sifting it up from the end.
 * Does nothing when the heap is full.
 */
void binary_heap_push(BinaryHeap *heap, int32_t value) {
  if (heap->element_count >= HEAP_CAPACITY) {
    return;
  }

  uint32_t index = heap->element_count++;

  while (index > 0u) {
    uint32_t parent_index = (index - 1u) / 2u;

    if (heap->elements[parent_index] <= value) {
      break;
    }

    heap->elements[index] = heap->elements[parent_index];
    index = parent_index;
  }

  heap->elements[index] = value;
}

/*
 * Removes the value at index from the min-heap and writes it to out_value.
 * Returns 1 if a value was removed, or 0 if index is out of range.
 */
int binary_heap_remove_at_index(BinaryHeap *heap, uint32_t index,
                                int32_t *out_value) {
  if (index >= heap->element_count) {
    return 0;
  }

  *out_value = heap->elements[index];
  heap->element_count -= 1u;

  if (index == heap->element_count) {
    return 1;
  }

  int32_t moved_value = heap->elements[heap->element_count];

  heap->elements[index] = moved_value;
  binary_heap_sift_down(heap, index);

  // Sifting down left the moved value in place, so it may be smaller than its
  // parent.
  if (heap->elements[index] == moved_value) {
    uint32_t current_index = index;

    while (current_index > 0u) {
      uint32_t parent_index = (current_index - 1u) / 2u;

      if (heap->elements[parent_index] <= moved_value) {
        break;
      }

      heap->elements[current_index] = heap->elements[parent_index];
      current_index = parent_index;
    }

    heap->elements[current_index] = moved_value;
  }

  return 1;
}

/*
 * Removes and returns the smallest value in the min-heap.
 * Returns 0 when the heap is empty.
 */
int32_t binary_heap_pop(BinaryHeap *heap) {
  if (heap->element_count == 0u) {
    return 0;
  }

  int32_t minimum_value = heap->elements[0];

  heap->element_count -= 1u;

  if (heap->element_count > 0u) {
    heap->elements[0] = heap->elements[heap->element_count];
    binary_heap_sift_down(heap, 0u);
  }

  return minimum_value;
}

/*
 * Builds a min-heap from the values in one bottom-up pass (Floyd heapify).
 * Copies at most HEAP_CAPACITY values.
 */
void binary_heap_build_floyd(BinaryHeap *heap, const int32_t *values,
                             uint32_t count) {
  uint32_t build_count = count < HEAP_CAPACITY ? count : HEAP_CAPACITY;

  heap->element_count = build_count;

  for (uint32_t i = 0u; i < build_count; ++i) {
    heap->elements[i] = values[i];
  }

  for (uint32_t i = build_count / 2u; i > 0u; --i) {
    binary_heap_sift_down(heap, i - 1u);
  }
}

/*
 * Checks that every parent is less than or equal to its children.
 * Returns 1 if the heap is valid, otherwise 0.
 */
int binary_heap_is_valid(const BinaryHeap *heap) {
  for (uint32_t i = 1u; i < heap->element_count; ++i) {
    if (heap->elements[(i - 1u) / 2u] > heap->elements[i]) {
      return 0;
    }
  }

  return 1;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t values[HEAP_CAPACITY];
  BinaryHeap pushed_heap = {{0}, 0u};

  for (uint32_t i = 0u; i < HEAP_CAPACITY; ++i) {
    values[i] = (int32_t)((i * 37u + seed) % 101u);
    binary_heap_push(&pushed_heap, values[i]);
  }

  BinaryHeap floyd_heap = {{0}, 0u};

  binary_heap_build_floyd(&floyd_heap, values, HEAP_CAPACITY);

  int is_valid =
      binary_heap_is_valid(&pushed_heap) && binary_heap_is_valid(&floyd_heap);
  int32_t popped_sum = 0;

  for (uint32_t i = 0u; i < 8u; ++i) {
    popped_sum += binary_heap_pop(&pushed_heap) + binary_heap_pop(&floyd_heap);
  }

  uint32_t combined_result = (uint32_t)popped_sum + (uint32_t)is_valid;

  BinaryHeap removal_heap = {{0}, 0u};
  int32_t removed_value = 0;

  binary_heap_build_floyd(&removal_heap, values, HEAP_CAPACITY);

  int is_removed = binary_heap_remove_at_index(
      &removal_heap, seed % HEAP_CAPACITY, &removed_value);

  combined_result ^= (uint32_t)removed_value ^ (uint32_t)is_removed;

  return (int)(combined_result & 0x7fu) + (argv[0][0] == 0);
}
