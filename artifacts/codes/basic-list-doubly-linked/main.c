// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define HASH_MULTIPLIER 31u
#define VALUE_MODULUS 23u
#define SLOT_COUNT 16u
#define EXIT_CODE_MASK 0x7fu

typedef struct Node {
  uint32_t value;
  struct Node *prev;
  struct Node *next;
} Node;

typedef struct {
  Node *head;
  Node *tail;
} List;

/*
 * Allocates a node holding the value, with both links set to NULL.
 * Returns the new node, or NULL if memory allocation fails.
 */
Node *node_create(uint32_t value) {
  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->value = value;
  node->prev = NULL;
  node->next = NULL;

  return node;
}

/*
 * Adds a value to the front of the list.
 * Returns 1 on success, or 0 if memory allocation fails.
 */
int list_push_front(List *list, uint32_t value) {
  Node *node = node_create(value);

  if (node == NULL) {
    return 0;
  }

  node->next = list->head;

  if (list->head != NULL) {
    list->head->prev = node;
  } else {
    list->tail = node;
  }

  list->head = node;

  return 1;
}

/*
 * Adds a value to the back of the list.
 * Returns 1 on success, or 0 if memory allocation fails.
 */
int list_push_back(List *list, uint32_t value) {
  Node *node = node_create(value);

  if (node == NULL) {
    return 0;
  }

  node->prev = list->tail;

  if (list->tail != NULL) {
    list->tail->next = node;
  } else {
    list->head = node;
  }

  list->tail = node;

  return 1;
}

/*
 * Inserts a value into a list sorted in ascending order.
 * Returns 1 on success, or 0 if memory allocation fails.
 */
int list_insert_sorted(List *list, uint32_t value) {
  Node *node = node_create(value);

  if (node == NULL) {
    return 0;
  }

  Node *at = list->head;

  while (at != NULL && at->value < value) {
    at = at->next;
  }

  node->next = at;
  node->prev = at != NULL ? at->prev : list->tail;

  if (node->prev != NULL) {
    node->prev->next = node;
  } else {
    list->head = node;
  }

  if (at != NULL) {
    at->prev = node;
  } else {
    list->tail = node;
  }

  return 1;
}

/*
 * Finds the first node holding the value, scanning from the head.
 * Returns the node, or NULL if the value is missing.
 */
Node *list_find(const List *list, uint32_t value) {
  for (Node *node = list->head; node != NULL; node = node->next) {
    if (node->value == value) {
      return node;
    }
  }

  return NULL;
}

/*
 * Unlinks a node from the list and frees it. Does nothing if the node is NULL.
 */
void list_erase(List *list, Node *node) {
  if (node == NULL) {
    return;
  }

  if (node->prev != NULL) {
    node->prev->next = node->next;
  } else {
    list->head = node->next;
  }

  if (node->next != NULL) {
    node->next->prev = node->prev;
  } else {
    list->tail = node->prev;
  }

  free(node);
}

/*
 * Reverses the list in place by swapping every node's links.
 */
void list_reverse(List *list) {
  Node *node = list->head;

  while (node != NULL) {
    Node *next = node->next;

    node->next = node->prev;
    node->prev = next;
    node = next;
  }

  Node *old_head = list->head;

  list->head = list->tail;
  list->tail = old_head;
}

/*
 * Hashes the values from head to tail.
 * Returns the hash, or 0 for an empty list.
 */
uint32_t list_hash_forward(const List *list) {
  uint32_t hash = 0;

  for (const Node *node = list->head; node != NULL; node = node->next) {
    hash = hash * HASH_MULTIPLIER + node->value;
  }

  return hash;
}

/*
 * Hashes the values from tail to head.
 * Returns the hash, or 0 for an empty list.
 */
uint32_t list_hash_backward(const List *list) {
  uint32_t hash = 0;

  for (const Node *node = list->tail; node != NULL; node = node->prev) {
    hash = hash * HASH_MULTIPLIER + node->value;
  }

  return hash;
}

/*
 * Counts how many values match when comparing the two ends and moving inward.
 * Returns the number of matching mirrored pairs.
 */
uint32_t list_count_mirrored_pairs(const List *list) {
  uint32_t matches = 0;
  const Node *left = list->head;
  const Node *right = list->tail;

  while (left != right) {
    matches += left->value == right->value;

    if (left->next == right) {
      break;
    }

    left = left->next;
    right = right->prev;
  }

  return matches;
}

/*
 * Frees every node in the list and leaves it empty.
 */
void list_destroy(List *list) {
  Node *node = list->head;

  while (node != NULL) {
    Node *next = node->next;

    free(node);
    node = next;
  }

  list->head = NULL;
  list->tail = NULL;
}

/*
 * Turns a sentinel node into an empty circular ring.
 */
void ring_init(Node *sentinel) {
  sentinel->value = 0;
  sentinel->prev = sentinel;
  sentinel->next = sentinel;
}

/*
 * Inserts a node into the ring just before the given position.
 */
void ring_insert_before(Node *position, Node *node) {
  node->prev = position->prev;
  node->next = position;
  position->prev->next = node;
  position->prev = node;
}

/*
 * Removes a node from the ring by linking its neighbours together.
 */
void ring_unlink(Node *node) {
  node->prev->next = node->next;
  node->next->prev = node->prev;
}

/*
 * Hashes the values in the ring, starting after the sentinel.
 * Returns the hash, or 0 for an empty ring.
 */
uint32_t ring_hash(const Node *sentinel) {
  uint32_t hash = 0;

  for (const Node *node = sentinel->next; node != sentinel; node = node->next) {
    hash = hash * HASH_MULTIPLIER + node->value;
  }

  return hash;
}

/*
 * Runs every doubly linked list and ring operation on the same generated
 * values. Returns an exit code derived from the operation results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  List list = {NULL, NULL};
  List sorted_list = {NULL, NULL};
  Node sentinel;

  ring_init(&sentinel);

  Node slot_nodes[SLOT_COUNT];

  for (uint32_t i = 0; i < SLOT_COUNT; ++i) {
    uint32_t value = (i * 7u + seed) % VALUE_MODULUS;
    int pushed = (i & 0x1u) != 0u ? list_push_front(&list, value)
                                  : list_push_back(&list, value);

    if (!pushed || !list_insert_sorted(&sorted_list, value)) {
      list_destroy(&list);
      list_destroy(&sorted_list);
      return 1;
    }

    slot_nodes[i].value = value;
    ring_insert_before(&sentinel, &slot_nodes[i]);
  }

  list_erase(&list, list_find(&list, seed % VALUE_MODULUS));
  list_reverse(&list);
  ring_unlink(&slot_nodes[seed % SLOT_COUNT]);

  uint32_t result = list_hash_forward(&list);

  result ^= list_hash_backward(&list) >> 3;
  result += list_count_mirrored_pairs(&list);
  result ^= list_hash_forward(&sorted_list);
  result += ring_hash(&sentinel);

  list_destroy(&list);
  list_destroy(&sorted_list);

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
