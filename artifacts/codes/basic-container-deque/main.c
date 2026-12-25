// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define DEQUE_CAPACITY 64u

typedef struct DequeNode {
  uint32_t value;
  struct DequeNode *previous_node;
  struct DequeNode *next_node;
} DequeNode;

typedef struct {
  DequeNode *front_node;
  DequeNode *back_node;
} LinkedDeque;

/*
 * Fills a ring buffer with the values, wrapping indexes with a bit mask.
 * Returns a hash of the values in the order they are popped from both ends.
 */
uint32_t hash_deque_ring_buffer_with_mask(const uint32_t *values,
                                          size_t value_count) {
  uint32_t slots[DEQUE_CAPACITY] = {0};
  size_t head = 0;
  size_t element_count = 0;
  uint32_t hash = 0;
  for (size_t i = 0; i < value_count && element_count < DEQUE_CAPACITY;
       ++i, ++element_count) {
    if (values[i] & 1u) {
      head = (head - 1u) & (DEQUE_CAPACITY - 1u);
      slots[head] = values[i];
    } else {
      slots[(head + element_count) & (DEQUE_CAPACITY - 1u)] = values[i];
    }
  }

  while (element_count > 0) {
    hash = hash * 31u + slots[head];
    head = (head + 1u) & (DEQUE_CAPACITY - 1u);
    if (--element_count > 0) {
      --element_count;
      hash = hash * 37u + slots[(head + element_count) & (DEQUE_CAPACITY - 1u)];
    }
  }

  return hash;
}

/*
 * Fills a ring buffer with the values, wrapping indexes with compare and reset.
 * Returns a hash of the values in the order they are popped from both ends.
 */
uint32_t hash_deque_ring_buffer_with_branch(const uint32_t *values,
                                            size_t value_count) {
  uint32_t slots[DEQUE_CAPACITY] = {0};
  size_t head = 0;
  size_t tail = 0;
  size_t element_count = 0;
  uint32_t hash = 0;
  for (size_t i = 0; i < value_count && element_count < DEQUE_CAPACITY;
       ++i, ++element_count) {
    if (values[i] & 1u) {
      head = head == 0 ? DEQUE_CAPACITY - 1u : head - 1u;
      slots[head] = values[i];
    } else {
      slots[tail] = values[i];
      tail = tail == DEQUE_CAPACITY - 1u ? 0 : tail + 1u;
    }
  }

  while (element_count > 0) {
    hash = hash * 31u + slots[head];
    head = head == DEQUE_CAPACITY - 1u ? 0 : head + 1u;
    if (--element_count > 0) {
      tail = tail == 0 ? DEQUE_CAPACITY - 1u : tail - 1u;
      hash = hash * 37u + slots[tail];
      --element_count;
    }
  }

  return hash;
}

/*
 * Fills a ring buffer of the given capacity, wrapping indexes with a modulo.
 * Returns a hash of the values, or 0 if the capacity is 0 or larger than the
 * buffer.
 */
uint32_t hash_deque_ring_buffer_with_modulo(const uint32_t *values,
                                            size_t value_count,
                                            size_t capacity) {
  uint32_t slots[DEQUE_CAPACITY] = {0};
  size_t head = 0;
  size_t element_count = 0;
  uint32_t hash = 0;
  if (capacity == 0 || capacity > DEQUE_CAPACITY) {
    return 0;
  }

  for (size_t i = 0; i < value_count && element_count < capacity;
       ++i, ++element_count) {
    if (values[i] & 1u) {
      head = (head + capacity - 1u) % capacity;
      slots[head] = values[i];
    } else {
      slots[(head + element_count) % capacity] = values[i];
    }
  }

  while (element_count > 0) {
    hash = hash * 31u + slots[head];
    head = (head + 1u) % capacity;
    if (--element_count > 0) {
      --element_count;
      hash = hash * 37u + slots[(head + element_count) % capacity];
    }
  }

  return hash;
}

/*
 * Allocates a node and pushes it onto the front of the deque.
 * Returns 1 on success, or 0 if the allocation fails.
 */
int push_linked_deque_front(LinkedDeque *deque, uint32_t value) {
  DequeNode *node = malloc(sizeof(*node));
  if (node == NULL) {
    return 0;
  }

  node->value = value;
  node->previous_node = NULL;
  node->next_node = deque->front_node;
  if (deque->front_node != NULL) {
    deque->front_node->previous_node = node;
  } else {
    deque->back_node = node;
  }

  deque->front_node = node;
  return 1;
}

/*
 * Allocates a node and pushes it onto the back of the deque.
 * Returns 1 on success, or 0 if the allocation fails.
 */
int push_linked_deque_back(LinkedDeque *deque, uint32_t value) {
  DequeNode *node = malloc(sizeof(*node));
  if (node == NULL) {
    return 0;
  }

  node->value = value;
  node->previous_node = deque->back_node;
  node->next_node = NULL;
  if (deque->back_node != NULL) {
    deque->back_node->next_node = node;
  } else {
    deque->front_node = node;
  }

  deque->back_node = node;
  return 1;
}

/*
 * Removes and frees the front node. The deque must not be empty.
 * Returns the value of the removed node.
 */
uint32_t pop_linked_deque_front(LinkedDeque *deque) {
  DequeNode *node = deque->front_node;
  uint32_t value = node->value;
  deque->front_node = node->next_node;
  if (deque->front_node != NULL) {
    deque->front_node->previous_node = NULL;
  } else {
    deque->back_node = NULL;
  }

  free(node);
  return value;
}

/*
 * Removes and frees the back node. The deque must not be empty.
 * Returns the value of the removed node.
 */
uint32_t pop_linked_deque_back(LinkedDeque *deque) {
  DequeNode *node = deque->back_node;
  uint32_t value = node->value;
  deque->back_node = node->previous_node;
  if (deque->back_node != NULL) {
    deque->back_node->next_node = NULL;
  } else {
    deque->front_node = NULL;
  }

  free(node);
  return value;
}

/*
 * Pushes the values into a linked deque, then pops them alternately from both
 * ends. Returns a hash of the popped values.
 */
uint32_t hash_deque_with_linked_nodes(const uint32_t *values,
                                      size_t value_count) {
  LinkedDeque deque = {NULL, NULL};
  uint32_t hash = 0;
  for (size_t i = 0; i < value_count; ++i) {
    int is_pushed = (values[i] & 1u)
                        ? push_linked_deque_front(&deque, values[i])
                        : push_linked_deque_back(&deque, values[i]);
    if (!is_pushed) {
      break;
    }
  }

  while (deque.front_node != NULL) {
    hash = hash * 31u + pop_linked_deque_front(&deque);
    if (deque.back_node != NULL) {
      hash = hash * 37u + pop_linked_deque_back(&deque);
    }
  }

  return hash;
}

/*
 * Finds the minimum of every sliding window using a deque of indexes in
 * increasing value order. Returns the sum of the window minimums, or 0 if the
 * window size is 0 or too large.
 */
uint32_t sum_sliding_window_minimums_with_monotonic_deque(
    const uint32_t *values, size_t value_count, size_t window_size) {
  size_t window_indexes[DEQUE_CAPACITY];
  size_t front = 0;
  size_t back = 0;
  uint32_t minimum_sum = 0;
  if (window_size == 0 || window_size > DEQUE_CAPACITY) {
    return 0;
  }

  for (size_t i = 0; i < value_count; ++i) {
    // Expire the front index before pushing, so the deque never holds more than
    // window_size entries.
    while (front < back &&
           window_indexes[front % DEQUE_CAPACITY] + window_size <= i) {
      ++front;
    }

    // Drop indexes whose values can no longer be a window minimum.
    while (back > front &&
           values[window_indexes[(back - 1) % DEQUE_CAPACITY]] >= values[i]) {
      --back;
    }

    window_indexes[back % DEQUE_CAPACITY] = i;
    ++back;
    if (i + 1 >= window_size) {
      minimum_sum += values[window_indexes[front % DEQUE_CAPACITY]];
    }
  }

  return minimum_sum;
}

/*
 * Runs every deque variant on generated values.
 * Returns an exit code derived from the combined hash.
 */
int main(int argc, char **argv) {
  uint32_t values[48];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i) {
    values[i] = seed + ((uint32_t)(i * 7u) ^ (uint32_t)(i >> 1));
  }

  size_t capacity = 48u + ((size_t)argc & 0xfu);
  uint32_t result =
      hash_deque_ring_buffer_with_mask(values, 48) +
      hash_deque_ring_buffer_with_branch(values + 1, 47) +
      hash_deque_ring_buffer_with_modulo(values + 2, 46, capacity) +
      hash_deque_with_linked_nodes(values + 3, 45);
  uint32_t window_minimum_sum =
      sum_sliding_window_minimums_with_monotonic_deque(values, 48, 5);
  return (int)((result ^ window_minimum_sum) & 0x7fu) + (argv[0][0] == 0);
}
