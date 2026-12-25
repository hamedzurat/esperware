// @esw loop signed libc char struct bits
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define VALUE_COUNT 64u
#define VALUE_STRIDE 13u
#define VALUE_MASK 0xffu
#define HASH_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

typedef struct Node {
  uint32_t value;
  uintptr_t link;
} Node;

typedef struct {
  Node *head;
  Node *tail;
} XorList;

/*
 * Combines two node addresses with XOR, treating NULL as address zero.
 * Returns the XOR of the two addresses.
 */
uintptr_t xor_addresses(const Node *first, const Node *second) {
  return (uintptr_t)first ^ (uintptr_t)second;
}

/*
 * Recovers the neighbor on the far side of a node from its link and the node it
 * was reached from. Returns the neighbor, which is NULL at the end of the list.
 */
Node *get_xor_neighbor(const Node *node, const Node *from) {
  return (Node *)(node->link ^ (uintptr_t)from);
}

/*
 * Allocates a node and adds it at the front of the list.
 * Returns 1 on success, or 0 if allocation fails.
 */
int push_front_to_xor_list(XorList *list, uint32_t value) {
  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return 0;
  }

  node->value = value;
  node->link = xor_addresses(NULL, list->head);

  if (list->head != NULL) {
    list->head->link ^= xor_addresses(NULL, node);
  } else {
    list->tail = node;
  }

  list->head = node;
  return 1;
}

/*
 * Allocates a node and adds it at the back of the list.
 * Returns 1 on success, or 0 if allocation fails.
 */
int push_back_to_xor_list(XorList *list, uint32_t value) {
  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return 0;
  }

  node->value = value;
  node->link = xor_addresses(list->tail, NULL);

  if (list->tail != NULL) {
    list->tail->link ^= xor_addresses(NULL, node);
  } else {
    list->head = node;
  }

  list->tail = node;
  return 1;
}

/*
 * Hashes the values walking from head to tail.
 * Returns the hash.
 */
uint32_t hash_forward(const XorList *list) {
  uint32_t hash = 0;
  const Node *previous = NULL;
  const Node *current = list->head;

  while (current != NULL) {
    hash = hash * HASH_MULTIPLIER + current->value;

    const Node *next = get_xor_neighbor(current, previous);

    previous = current;
    current = next;
  }

  return hash;
}

/*
 * Hashes the values walking from tail to head.
 * Returns the hash.
 */
uint32_t hash_backward(const XorList *list) {
  uint32_t hash = 0;
  const Node *following = NULL;
  const Node *current = list->tail;

  while (current != NULL) {
    hash = hash * HASH_MULTIPLIER + current->value;

    const Node *previous = get_xor_neighbor(current, following);

    following = current;
    current = previous;
  }

  return hash;
}

/*
 * Walks inward from both ends at once, adding each pair's XOR, until the walks
 * meet. Returns the total, including the middle value when the walks land on
 * the same node.
 */
uint32_t fold_from_both_ends(const XorList *list) {
  uint32_t total = 0;
  const Node *left = list->head;
  const Node *left_previous = NULL;
  const Node *right = list->tail;
  const Node *right_previous = NULL;

  while (left != NULL) {
    if (left == right) {
      return total + left->value;
    }

    total += left->value ^ right->value;

    const Node *left_next = get_xor_neighbor(left, left_previous);

    if (left_next == right) {
      break;
    }

    const Node *right_next = get_xor_neighbor(right, right_previous);

    left_previous = left;
    left = left_next;
    right_previous = right;
    right = right_next;
  }

  return total;
}

/*
 * Inserts a new node after the node at the index, or fails if the index is past
 * the end. Returns 1 on success, or 0 if the index is past the end or
 * allocation fails.
 */
int insert_after_index(XorList *list, size_t index, uint32_t value) {
  Node *previous = NULL;
  Node *current = list->head;

  for (size_t i = 0; current != NULL && i < index; ++i) {
    Node *next = get_xor_neighbor(current, previous);

    previous = current;
    current = next;
  }

  if (current == NULL) {
    return 0;
  }

  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return 0;
  }

  Node *next = get_xor_neighbor(current, previous);

  node->value = value;
  node->link = xor_addresses(current, next);
  current->link ^= xor_addresses(next, node);

  if (next != NULL) {
    next->link ^= xor_addresses(current, node);
  } else {
    list->tail = node;
  }

  return 1;
}

/*
 * Unlinks and frees the first node holding the value.
 * Returns 1 if a node was removed, or 0 if no node holds the value.
 */
int remove_first_match(XorList *list, uint32_t value) {
  Node *previous = NULL;
  Node *current = list->head;

  while (current != NULL) {
    Node *next = get_xor_neighbor(current, previous);

    if (current->value == value) {
      if (previous != NULL) {
        previous->link ^= xor_addresses(current, next);
      } else {
        list->head = next;
      }

      if (next != NULL) {
        next->link ^= xor_addresses(current, previous);
      } else {
        list->tail = previous;
      }

      free(current);
      return 1;
    }

    previous = current;
    current = next;
  }

  return 0;
}

/*
 * Swaps head and tail, which reverses the list because the links are symmetric.
 * Returns the new head value, or 0 if the list is empty.
 */
uint32_t reverse_by_swapping_ends(XorList *list) {
  Node *old_head = list->head;

  list->head = list->tail;
  list->tail = old_head;
  return list->head != NULL ? list->head->value : 0u;
}

/*
 * Frees every node by walking the XOR links, then clears head and tail.
 * Returns the number of nodes freed.
 */
uint32_t destroy_list(XorList *list) {
  uint32_t count = 0;
  uintptr_t previous_address = 0;
  Node *current = list->head;

  while (current != NULL) {
    Node *next = (Node *)(current->link ^ previous_address);

    previous_address = (uintptr_t)current;
    free(current);
    current = next;
    ++count;
  }

  list->head = NULL;
  list->tail = NULL;
  return count;
}

/*
 * Builds an XOR list, edits it, runs every walk, and combines the results.
 * Returns an exit code derived from the combined result.
 */
int main(int argc, char **argv) {
  XorList list = {NULL, NULL};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (uint32_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t value = (i * VALUE_STRIDE + seed) & VALUE_MASK;
    int pushed = (i & 1u) != 0u ? push_front_to_xor_list(&list, value)
                                : push_back_to_xor_list(&list, value);

    if (!pushed) {
      destroy_list(&list);
      return 1;
    }
  }

  if (!insert_after_index(&list, (size_t)(seed % VALUE_COUNT), seed)) {
    destroy_list(&list);
    return 1;
  }

  uint32_t result = (uint32_t)remove_first_match(&list, seed & VALUE_MASK);

  result += hash_forward(&list);
  result ^= hash_backward(&list);
  result += fold_from_both_ends(&list);
  result += reverse_by_swapping_ends(&list);
  result ^= hash_forward(&list);
  result += destroy_list(&list);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
