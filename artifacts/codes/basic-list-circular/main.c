// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define LIST_NODE_COUNT 64u
#define RING_NODE_COUNT 17
#define EXIT_CODE_MASK 0x7fu

typedef struct Node {
  uint32_t value;
  struct Node *next;
} Node;

/*
 * Appends a value after the tail of a circular list and makes it the new tail.
 * Returns 1 on success, or 0 if memory allocation fails.
 */
int list_append(Node **tail, uint32_t value) {
  Node *node = malloc(sizeof(*node));

  if (node == NULL) {
    return 0;
  }

  node->value = value;

  if (*tail == NULL) {
    node->next = node;
  } else {
    node->next = (*tail)->next;
    (*tail)->next = node;
  }

  *tail = node;

  return 1;
}

/*
 * Links an array of nodes into a ring and fills each value from seed.
 * The last node points back to the first.
 */
void link_sentinel_ring(Node *nodes, size_t count, uint32_t seed) {
  for (size_t i = 0; i < count; ++i) {
    nodes[i].value = seed + (uint32_t)i;
    nodes[i].next = i + 1 < count ? &nodes[i + 1] : &nodes[0];
  }
}

/*
 * Sums every value in the circular list, starting at the head, with a do-while
 * loop. Returns 0 if the list is empty.
 */
uint32_t sum_do_while(const Node *tail) {
  if (tail == NULL) {
    return 0;
  }

  const Node *head = tail->next;
  const Node *node = head;
  uint32_t sum = 0;

  do {
    sum += node->value;
    node = node->next;
  } while (node != head);

  return sum;
}

/*
 * Sums every value in a ring, stopping when the walk returns to the sentinel
 * node. Returns the sum of the values after the sentinel.
 */
uint32_t sum_until_sentinel(const Node *sentinel) {
  uint32_t sum = 0;

  for (const Node *node = sentinel->next; node != sentinel; node = node->next) {
    sum += node->value;
  }

  return sum;
}

/*
 * Sums the values from node to the head of the ring, using recursion.
 * Returns the sum of those values.
 */
uint32_t sum_recursive(const Node *node, const Node *head) {
  if (node->next == head) {
    return node->value;
  }

  return node->value + sum_recursive(node->next, head);
}

/*
 * Finds the position of the first node with the value, starting at the head.
 * Returns the position, or the list length if the value is missing.
 */
size_t index_of_early_exit(const Node *tail, uint32_t value) {
  if (tail == NULL) {
    return 0;
  }

  const Node *node = tail->next;
  size_t index = 0;

  do {
    if (node->value == value) {
      return index;
    }

    node = node->next;
    ++index;
  } while (node != tail->next);

  return index;
}

/*
 * Walks the given number of steps from the head without wrapping the step
 * count. Returns the value at the reached node.
 */
uint32_t value_after_steps_walk(const Node *tail, size_t steps) {
  if (tail == NULL) {
    return 0;
  }

  const Node *node = tail->next;

  for (size_t i = 0; i < steps; ++i) {
    node = node->next;
  }

  return node->value;
}

/*
 * Walks the given number of steps from the head, reduced modulo the list
 * length. Returns the value at the reached node.
 */
uint32_t value_after_steps_modulo(const Node *tail, size_t steps) {
  if (tail == NULL) {
    return 0;
  }

  size_t length = 1;

  for (const Node *node = tail->next; node != tail; node = node->next) {
    ++length;
  }

  const Node *node = tail->next;

  for (size_t i = 0; i < steps % length; ++i) {
    node = node->next;
  }

  return node->value;
}

/*
 * Removes the first node with the value and frees it.
 * Returns 1 if a node was removed, otherwise 0.
 */
int remove_first_match(Node **tail, uint32_t value) {
  if (*tail == NULL) {
    return 0;
  }

  Node *previous = *tail;

  do {
    Node *current = previous->next;

    if (current->value == value) {
      if (current == previous) {
        *tail = NULL;
      } else {
        previous->next = current->next;

        if (current == *tail) {
          *tail = previous;
        }
      }

      free(current);
      return 1;
    }

    previous = current;
  } while (previous != *tail);

  return 0;
}

/*
 * Removes every step-th node until one remains, as in the Josephus problem.
 * Returns the value of the surviving node, or 0 if the list is empty or step is
 * 0.
 */
uint32_t josephus_survivor(Node **tail, size_t step) {
  if (*tail == NULL || step == 0) {
    return 0;
  }

  Node *previous = *tail;

  while (previous->next != previous) {
    for (size_t i = 1; i < step; ++i) {
      previous = previous->next;
    }

    Node *removed = previous->next;

    previous->next = removed->next;
    free(removed);
  }

  *tail = previous;

  return previous->value;
}

/*
 * Frees every node in the circular list and leaves the tail detached.
 */
void list_destroy(Node *tail) {
  if (tail == NULL) {
    return;
  }

  Node *node = tail->next;

  tail->next = NULL;

  while (node != NULL) {
    Node *next = node->next;

    free(node);
    node = next;
  }
}

/*
 * Runs every circular list operation on the same generated values.
 * Returns an exit code derived from the operation results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  Node *tail = NULL;

  for (uint32_t i = 0; i < LIST_NODE_COUNT; ++i) {
    if (!list_append(&tail, seed + i * 7u)) {
      list_destroy(tail);
      return 1;
    }
  }

  Node sentinel_ring[RING_NODE_COUNT];

  link_sentinel_ring(sentinel_ring, RING_NODE_COUNT, seed);

  uint32_t result = sum_do_while(tail);

  result += sum_until_sentinel(&sentinel_ring[0]);
  result += sum_recursive(tail->next, tail->next);
  result += (uint32_t)index_of_early_exit(tail, seed + 140u);
  result += value_after_steps_walk(tail, (size_t)seed);
  result += value_after_steps_modulo(tail, (size_t)seed * 3u);
  result += (uint32_t)remove_first_match(&tail, seed);
  result += (uint32_t)remove_first_match(&tail, seed + 441u);
  result += sum_do_while(tail);
  result += josephus_survivor(&tail, 2u + (size_t)(seed & 0x3u));

  list_destroy(tail);

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
