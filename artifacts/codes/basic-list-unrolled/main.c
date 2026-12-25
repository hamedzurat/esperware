// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define NODE_CAPACITY 8u
#define PUSHED_VALUE_COUNT 64u
#define PUSHED_VALUE_STRIDE 7u
#define INSERT_COUNT 16u
#define INSERT_INDEX_STRIDE 11u
#define ERASE_COUNT 48u
#define ERASE_INDEX_STRIDE 5u
#define EXIT_CODE_MASK 0x7fu

struct Node {
  struct Node *next;
  uint32_t count;
  uint32_t values[NODE_CAPACITY];
};

struct UnrolledList {
  struct Node *head;
  struct Node *tail;
  size_t size;
};

/*
 * Allocates a zeroed node with no next node.
 * Returns the new node, or NULL if allocation fails.
 */
struct Node *create_node(void) {
  struct Node *node = calloc(1, sizeof(*node));

  if (node != NULL) {
    node->next = NULL;
  }

  return node;
}

/*
 * Appends the value to the last node, allocating a new node when the last one
 * is full. Returns 1 on success, or 0 if allocation fails.
 */
int push_back_to_unrolled_list(struct UnrolledList *list, uint32_t value) {
  struct Node *tail = list->tail;

  if (tail == NULL || tail->count == NODE_CAPACITY) {
    struct Node *fresh = create_node();

    if (fresh == NULL) {
      return 0;
    }

    if (tail == NULL) {
      list->head = fresh;
    } else {
      tail->next = fresh;
    }

    list->tail = fresh;
    tail = fresh;
  }

  tail->values[tail->count] = value;
  ++tail->count;
  ++list->size;
  return 1;
}

/*
 * Moves the upper half of the left node into a new node after it, updating the
 * tail if needed. Returns the new right node, or NULL if allocation fails.
 */
struct Node *split_node_in_half(struct UnrolledList *list, struct Node *left) {
  struct Node *right = create_node();

  if (right == NULL) {
    return NULL;
  }

  uint32_t half = NODE_CAPACITY / 2u;

  for (uint32_t i = half; i < NODE_CAPACITY; ++i) {
    right->values[i - half] = left->values[i];
    left->values[i] = 0;
  }

  right->count = NODE_CAPACITY - half;
  left->count = half;
  right->next = left->next;
  left->next = right;

  if (list->tail == left) {
    list->tail = right;
  }

  return right;
}

/*
 * Inserts the value at the index, shifting later values right and splitting a
 * full node if needed. Returns 1 on success, or 0 if allocation fails.
 */
int insert_into_unrolled_list_with_shift(struct UnrolledList *list,
                                         size_t index, uint32_t value) {
  if (index >= list->size) {
    return push_back_to_unrolled_list(list, value);
  }

  struct Node *node = list->head;

  while (index >= node->count) {
    index -= node->count;
    node = node->next;
  }

  if (node->count == NODE_CAPACITY) {
    struct Node *right = split_node_in_half(list, node);

    if (right == NULL) {
      return 0;
    }

    if (index > node->count) {
      index -= node->count;
      node = right;
    }
  }

  for (size_t i = node->count; i > index; --i) {
    node->values[i] = node->values[i - 1u];
  }

  node->values[index] = value;
  ++node->count;
  ++list->size;
  return 1;
}

/*
 * Appends the next node's values to the node, unlinks the next node, and frees
 * it. Returns nothing.
 */
void merge_node_with_next(struct UnrolledList *list, struct Node *node) {
  struct Node *next = node->next;

  for (uint32_t i = 0; i < next->count; ++i) {
    node->values[node->count + i] = next->values[i];
  }

  node->count += next->count;
  node->next = next->next;

  if (list->tail == next) {
    list->tail = node;
  }

  free(next);
}

/*
 * Unlinks the empty node from its predecessor, or from the head if there is
 * none, then frees it. Returns nothing.
 */
void unlink_empty_node(struct UnrolledList *list, struct Node *previous,
                       struct Node *node) {
  if (previous == NULL) {
    list->head = node->next;
  } else {
    previous->next = node->next;
  }

  if (list->tail == node) {
    list->tail = previous;
  }

  free(node);
}

/*
 * Removes the value at the index, then drops an emptied node or merges a small
 * next node into this one. Returns 1 if a value was removed, or 0 if the index
 * is out of range.
 */
int erase_from_unrolled_list_with_merge(struct UnrolledList *list,
                                        size_t index) {
  if (index >= list->size) {
    return 0;
  }

  struct Node *previous = NULL;
  struct Node *node = list->head;

  while (index >= node->count) {
    index -= node->count;
    previous = node;
    node = node->next;
  }

  for (size_t i = index + 1u; i < node->count; ++i) {
    node->values[i - 1u] = node->values[i];
  }

  --node->count;
  node->values[node->count] = 0;
  --list->size;

  if (node->count == 0) {
    unlink_empty_node(list, previous, node);
  } else if (node->next != NULL &&
             node->count + node->next->count <= NODE_CAPACITY) {
    merge_node_with_next(list, node);
  }

  return 1;
}

/*
 * Reads the value at the index, skipping whole nodes first.
 * Returns the value, or 0 if the index is past the end of the list.
 */
uint32_t
get_value_from_unrolled_list_skipping_nodes(const struct UnrolledList *list,
                                            size_t index) {
  const struct Node *node = list->head;

  while (node != NULL && index >= node->count) {
    index -= node->count;
    node = node->next;
  }

  return node != NULL ? node->values[index] : 0u;
}

/*
 * Finds the first position of the value, stopping at the first match.
 * Returns that position, or the list size if the value is not present.
 */
size_t find_value_in_unrolled_list_early_exit(const struct UnrolledList *list,
                                              uint32_t value) {
  size_t node_start_index = 0;

  for (const struct Node *node = list->head; node != NULL; node = node->next) {
    for (uint32_t i = 0; i < node->count; ++i) {
      if (node->values[i] == value) {
        return node_start_index + i;
      }
    }

    node_start_index += node->count;
  }

  return list->size;
}

/*
 * Sums the stored values, visiting only the used slots of each node.
 * Returns the sum.
 */
uint64_t sum_unrolled_list_nested(const struct UnrolledList *list) {
  uint64_t sum = 0;

  for (const struct Node *node = list->head; node != NULL; node = node->next) {
    for (uint32_t i = 0; i < node->count; ++i) {
      sum += node->values[i];
    }
  }

  return sum;
}

/*
 * Sums the stored values, visiting every slot of each node including unused
 * ones. Returns the sum.
 */
uint64_t sum_unrolled_list_fixed_width(const struct UnrolledList *list) {
  uint64_t sum = 0;

  for (const struct Node *node = list->head; node != NULL; node = node->next) {
    for (uint32_t i = 0; i < NODE_CAPACITY; ++i) {
      sum += node->values[i];
    }
  }

  return sum;
}

/*
 * Sums the stored values with one cursor that walks the nodes by list size.
 * Returns the sum.
 */
uint64_t sum_unrolled_list_flat_cursor(const struct UnrolledList *list) {
  const struct Node *node = list->head;
  uint32_t slot_index = 0;
  uint64_t sum = 0;

  for (size_t i = 0; i < list->size; ++i) {
    if (slot_index == node->count) {
      node = node->next;
      slot_index = 0;
    }

    sum += node->values[slot_index];
    ++slot_index;
  }

  return sum;
}

/*
 * Frees every node and resets the list to empty.
 * Returns nothing.
 */
void free_unrolled_list(struct UnrolledList *list) {
  struct Node *node = list->head;

  while (node != NULL) {
    struct Node *next = node->next;

    free(node);
    node = next;
  }

  list->head = NULL;
  list->tail = NULL;
  list->size = 0;
}

/*
 * Builds an unrolled list, inserts and erases values by index, and combines the
 * results. Returns an exit code derived from the combined result.
 */
int main(int argc, char **argv) {
  struct UnrolledList list = {NULL, NULL, 0};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (uint32_t i = 0; i < PUSHED_VALUE_COUNT; ++i) {
    if (!push_back_to_unrolled_list(&list,
                                    i * PUSHED_VALUE_STRIDE + (uint32_t)argc)) {
      free_unrolled_list(&list);
      return 1;
    }
  }

  for (uint32_t i = 0; i < INSERT_COUNT; ++i) {
    size_t index = (seed + i * INSERT_INDEX_STRIDE) % (list.size + 1u);

    if (!insert_into_unrolled_list_with_shift(&list, index, seed + i)) {
      free_unrolled_list(&list);
      return 1;
    }
  }

  uint64_t erased = 0;

  for (uint32_t i = 0; i < ERASE_COUNT; ++i) {
    size_t index = (seed + i * ERASE_INDEX_STRIDE) % list.size;

    erased += (uint32_t)erase_from_unrolled_list_with_merge(&list, index);
  }

  uint64_t result = erased;

  result +=
      get_value_from_unrolled_list_skipping_nodes(&list, seed % list.size);
  result += find_value_in_unrolled_list_early_exit(&list, seed);
  result += sum_unrolled_list_nested(&list);
  result += sum_unrolled_list_fixed_width(&list) * 3u;
  result += sum_unrolled_list_flat_cursor(&list) * 5u;
  free_unrolled_list(&list);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
