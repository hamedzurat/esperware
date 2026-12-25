// @esw loop signed array char struct
#include <stdint.h>

#define HEAP_CAPACITY 64u
#define HEAP_ARITY 4u
#define VALUE_STRIDE 29u
#define VALUE_MODULUS 97u
#define POP_ROUND_COUNT 8u
#define EXIT_CODE_MASK 0x7fu

typedef struct DaryHeap {
  int32_t values[HEAP_CAPACITY];
  uint32_t value_count;
} DaryHeap;

/*
 * Moves the value at the index down until the min-heap order holds again.
 */
static void sift_down_dary_heap(DaryHeap *heap, uint32_t index) {
  int32_t value = heap->values[index];

  while (index * HEAP_ARITY + 1u < heap->value_count) {
    uint32_t first_child_index = index * HEAP_ARITY + 1u;
    uint32_t end_child_index = first_child_index + HEAP_ARITY;

    if (end_child_index > heap->value_count) {
      end_child_index = heap->value_count;
    }

    uint32_t smallest_child_index = first_child_index;

    for (uint32_t child_index = first_child_index + 1u;
         child_index < end_child_index; ++child_index) {
      if (heap->values[child_index] < heap->values[smallest_child_index]) {
        smallest_child_index = child_index;
      }
    }

    if (value <= heap->values[smallest_child_index]) {
      break;
    }

    heap->values[index] = heap->values[smallest_child_index];
    index = smallest_child_index;
  }

  heap->values[index] = value;
}

/*
 * Inserts a value into the heap. Values beyond the capacity are dropped.
 */
void push_dary_heap(DaryHeap *heap, int32_t value) {
  if (heap->value_count >= HEAP_CAPACITY) {
    return;
  }

  uint32_t index = heap->value_count++;

  while (index > 0u) {
    uint32_t parent_index = (index - 1u) / HEAP_ARITY;

    if (heap->values[parent_index] <= value) {
      break;
    }

    heap->values[index] = heap->values[parent_index];
    index = parent_index;
  }

  heap->values[index] = value;
}

/*
 * Removes and returns the smallest value, or 0 if the heap is empty.
 */
int32_t pop_dary_heap(DaryHeap *heap) {
  if (heap->value_count == 0u) {
    return 0;
  }

  int32_t min_value = heap->values[0];

  heap->value_count -= 1u;

  if (heap->value_count > 0u) {
    heap->values[0] = heap->values[heap->value_count];
    sift_down_dary_heap(heap, 0u);
  }

  return min_value;
}

/*
 * Fills the heap from the input values and restores the heap order bottom-up.
 */
void build_dary_heap(DaryHeap *heap, const int32_t *input_values,
                     uint32_t input_count) {
  uint32_t value_count =
      input_count < HEAP_CAPACITY ? input_count : HEAP_CAPACITY;

  heap->value_count = value_count;

  for (uint32_t i = 0u; i < value_count; ++i) {
    heap->values[i] = input_values[i];
  }

  for (uint32_t i = (value_count + 2u) / HEAP_ARITY; i > 0u; --i) {
    sift_down_dary_heap(heap, i - 1u);
  }
}

/*
 * Returns 1 if every value is at least as large as its parent, otherwise 0.
 */
int is_dary_heap_valid(const DaryHeap *heap) {
  for (uint32_t i = 1u; i < heap->value_count; ++i) {
    if (heap->values[(i - 1u) / HEAP_ARITY] > heap->values[i]) {
      return 0;
    }
  }

  return 1;
}

/*
 * Pushes and builds the same generated values, pops some of each, and returns
 * an exit code.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t values[HEAP_CAPACITY];
  DaryHeap pushed_heap = {{0}, 0u};

  for (uint32_t i = 0u; i < HEAP_CAPACITY; ++i) {
    values[i] = (int32_t)((i * VALUE_STRIDE + seed) % VALUE_MODULUS);
    push_dary_heap(&pushed_heap, values[i]);
  }

  DaryHeap built_heap = {{0}, 0u};

  build_dary_heap(&built_heap, values, HEAP_CAPACITY);

  int is_valid =
      is_dary_heap_valid(&pushed_heap) && is_dary_heap_valid(&built_heap);
  int32_t popped_sum = 0;

  for (uint32_t i = 0u; i < POP_ROUND_COUNT; ++i) {
    popped_sum += pop_dary_heap(&pushed_heap) + pop_dary_heap(&built_heap);
  }

  uint32_t checksum = (uint32_t)popped_sum + (uint32_t)is_valid;

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
