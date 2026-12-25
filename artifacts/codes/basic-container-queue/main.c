// @esw loop array libc char enum struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum { RING_SLOTS = 7, MASKED_SLOTS = 8, SHIFT_SLOTS = 8 };

#define VALUE_COUNT 64u

typedef struct QueueNode {
  uint32_t value;
  struct QueueNode *next_node;
} QueueNode;

typedef struct {
  QueueNode *head_node;
  QueueNode *tail_node;
} LinkedFifo;

/*
 * Runs values through a queue that shifts its items down on every dequeue.
 * Returns a hash of the dequeued values followed by the remaining items.
 */
uint32_t hash_order_with_shifting_queue(const uint32_t *values,
                                        size_t value_count) {
  uint32_t items[SHIFT_SLOTS] = {0};
  size_t item_count = 0;
  uint32_t hash_value = 0;
  for (size_t i = 0; i < value_count; ++i) {
    if (item_count == SHIFT_SLOTS) {
      hash_value = hash_value * 31u + items[0];
      for (size_t j = 1; j < SHIFT_SLOTS; ++j) {
        items[j - 1] = items[j];
      }

      --item_count;
    }

    items[item_count] = values[i];
    ++item_count;
  }

  for (size_t i = 0; i < item_count; ++i) {
    hash_value = hash_value * 31u + items[i];
  }

  return hash_value;
}

/*
 * Runs values through a ring buffer that wraps its indexes with a modulo.
 * Returns a hash of the dequeued values followed by the remaining items.
 */
uint32_t hash_order_with_modulo_ring_queue(const uint32_t *values,
                                           size_t value_count) {
  uint32_t items[RING_SLOTS] = {0};
  size_t head = 0;
  size_t item_count = 0;
  uint32_t hash_value = 0;
  for (size_t i = 0; i < value_count; ++i) {
    if (item_count == RING_SLOTS) {
      hash_value = hash_value * 31u + items[head];
      head = (head + 1u) % RING_SLOTS;
      --item_count;
    }

    items[(head + item_count) % RING_SLOTS] = values[i];
    ++item_count;
  }

  while (item_count > 0) {
    hash_value = hash_value * 31u + items[head];
    --item_count;
    head = (head + 1u) % RING_SLOTS;
  }

  return hash_value;
}

/*
 * Runs values through a ring buffer that wraps free-running counters with a bit
 * mask. Returns a hash of the dequeued values followed by the remaining items.
 */
uint32_t hash_order_with_masked_ring_queue(const uint32_t *values,
                                           size_t value_count) {
  uint32_t items[MASKED_SLOTS] = {0};
  uint32_t head = 0;
  uint32_t tail = 0;
  uint32_t hash_value = 0;
  for (size_t i = 0; i < value_count; ++i) {
    // Counters run freely; unsigned tail - head stays equal to the size.
    if (tail - head == MASKED_SLOTS) {
      hash_value = hash_value * 31u + items[head & (MASKED_SLOTS - 1u)];
      ++head;
    }

    items[tail & (MASKED_SLOTS - 1u)] = values[i];
    ++tail;
  }

  while (head != tail) {
    hash_value = hash_value * 31u + items[head & (MASKED_SLOTS - 1u)];
    ++head;
  }

  return hash_value;
}

/*
 * Appends a value to the tail of a linked FIFO.
 * Returns 1 on success, or 0 if the allocation fails.
 */
static int enqueue_linked_fifo(LinkedFifo *fifo, uint32_t value) {
  QueueNode *queue_node = malloc(sizeof(*queue_node));
  if (queue_node == NULL) {
    return 0;
  }

  queue_node->value = value;
  queue_node->next_node = NULL;
  if (fifo->tail_node != NULL) {
    fifo->tail_node->next_node = queue_node;
  } else {
    fifo->head_node = queue_node;
  }

  fifo->tail_node = queue_node;
  return 1;
}

/*
 * Removes the head of a linked FIFO and frees its node. The FIFO must not be
 * empty. Returns the removed value.
 */
static uint32_t dequeue_linked_fifo(LinkedFifo *fifo) {
  QueueNode *queue_node = fifo->head_node;
  uint32_t value = queue_node->value;
  fifo->head_node = queue_node->next_node;
  if (fifo->head_node == NULL) {
    fifo->tail_node = NULL;
  }

  free(queue_node);
  return value;
}

/*
 * Runs values through a linked FIFO, then drains it.
 * Returns a hash of the dequeued values.
 */
uint32_t hash_order_with_linked_queue(const uint32_t *values,
                                      size_t value_count) {
  LinkedFifo fifo = {NULL, NULL};
  uint32_t hash_value = 0;
  for (size_t i = 0; i < value_count; ++i) {
    if (!enqueue_linked_fifo(&fifo, values[i])) {
      break;
    }
  }

  while (fifo.head_node != NULL) {
    hash_value = hash_value * 31u + dequeue_linked_fifo(&fifo);
  }

  return hash_value;
}

/*
 * Runs every queue variant on generated values, each over a shifted slice.
 * Returns an exit code derived from the combined hash.
 */
int main(int argc, char **argv) {
  uint32_t values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = seed * 17u + (uint32_t)i * 13u;
  }

  uint32_t result = hash_order_with_shifting_queue(values, VALUE_COUNT);
  result ^= hash_order_with_modulo_ring_queue(values + 1, 63);
  result ^= hash_order_with_masked_ring_queue(values + 2, 62);
  result ^= hash_order_with_linked_queue(values + 3, 61);
  return (int)((result + (argv[0][0] == 0)) & 0x7fu);
}
