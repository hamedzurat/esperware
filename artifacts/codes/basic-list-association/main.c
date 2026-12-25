// @esw loop signed array libc char struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define PAIR_COUNT 64
#define EXIT_CODE_MASK 0x7fu

typedef struct Pair {
  uint32_t key;
  uint32_t value;
} Pair;

typedef struct Node {
  Pair pair;
  struct Node *next;
} Node;

/*
 * Adds a key and value to the front of the list.
 * Returns true on success, or false if memory allocation fails.
 */
bool list_push_front(Node **head, uint32_t key, uint32_t value) {
  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return false;
  }

  node->pair.key = key;
  node->pair.value = value;
  node->next = *head;
  *head = node;

  return true;
}

/*
 * Inserts a key and value into a list sorted by key.
 * An equal key is placed before older bindings. Returns false if memory
 * allocation fails.
 */
bool list_insert_sorted(Node **head, uint32_t key, uint32_t value) {
  Node **link = head;

  while (*link != NULL && (*link)->pair.key < key) {
    link = &(*link)->next;
  }

  return list_push_front(link, key, value);
}

/*
 * Replaces the value of an existing key, or adds the key at the front.
 * Returns true on success, or false if memory allocation fails.
 */
bool list_upsert(Node **head, uint32_t key, uint32_t value) {
  for (Node *node = *head; node != NULL; node = node->next) {
    if (node->pair.key == key) {
      node->pair.value = value;
      return true;
    }
  }

  return list_push_front(head, key, value);
}

/*
 * Finds the value for a key by walking the list with a loop.
 * Returns the value, or fallback if the key is missing.
 */
uint32_t list_lookup_iterative(const Node *node, uint32_t key,
                               uint32_t fallback) {
  for (; node != NULL; node = node->next) {
    if (node->pair.key == key) {
      return node->pair.value;
    }
  }

  return fallback;
}

/*
 * Finds the value for a key by walking the list with recursion.
 * Returns the value, or fallback if the key is missing.
 */
uint32_t list_lookup_tail_recursive(const Node *node, uint32_t key,
                                    uint32_t fallback) {
  if (node == NULL) {
    return fallback;
  }

  if (node->pair.key == key) {
    return node->pair.value;
  }

  return list_lookup_tail_recursive(node->next, key, fallback);
}

/*
 * Adds the values of every node that matches the key, using recursion.
 * Returns the sum of matching values, or 0 if none match.
 */
uint32_t list_sum_matches_recursive(const Node *node, uint32_t key) {
  if (node == NULL) {
    return 0;
  }

  uint32_t rest_sum = list_sum_matches_recursive(node->next, key);

  return node->pair.key == key ? node->pair.value + rest_sum : rest_sum;
}

/*
 * Finds the value for a key in a list sorted by key, stopping early once keys
 * are too large. Returns the value, or fallback if the key is missing.
 */
uint32_t list_lookup_sorted(const Node *node, uint32_t key, uint32_t fallback) {
  while (node != NULL && node->pair.key < key) {
    node = node->next;
  }

  if (node != NULL && node->pair.key == key) {
    return node->pair.value;
  }

  return fallback;
}

/*
 * Finds the value for a key and moves its node to the front of the list.
 * Returns the value, or fallback if the key is missing.
 */
uint32_t list_lookup_move_to_front(Node **head, uint32_t key,
                                   uint32_t fallback) {
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;

    if (node->pair.key == key) {
      *link = node->next;
      node->next = *head;
      *head = node;
      return node->pair.value;
    }
  }

  return fallback;
}

/*
 * Removes the first node with the key and frees it.
 * Returns true if a node was removed, otherwise false.
 */
bool list_remove_first(Node **head, uint32_t key) {
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;

    if (node->pair.key == key) {
      *link = node->next;
      free(node);
      return true;
    }
  }

  return false;
}

/*
 * Scans an array from the front for the first pair with the key.
 * Returns the value, or fallback if the key is missing.
 */
uint32_t array_lookup_first(const Pair *pairs, size_t count, uint32_t key,
                            uint32_t fallback) {
  for (size_t i = 0; i < count; ++i) {
    if (pairs[i].key == key) {
      return pairs[i].value;
    }
  }

  return fallback;
}

/*
 * Scans an array from the back for the last pair with the key.
 * Returns the value, or fallback if the key is missing.
 */
uint32_t array_lookup_latest(const Pair *pairs, size_t count, uint32_t key,
                             uint32_t fallback) {
  while (count > 0) {
    --count;

    if (pairs[count].key == key) {
      return pairs[count].value;
    }
  }

  return fallback;
}

/*
 * Scans the whole array and selects the value of the last matching pair without
 * branching. Returns the selected value, or fallback if no pair matches.
 */
uint32_t array_lookup_full_scan_select(const Pair *pairs, size_t count,
                                       uint32_t key, uint32_t fallback) {
  uint32_t result = fallback;

  for (size_t i = 0; i < count; ++i) {
    uint32_t mask = 0u - (uint32_t)(pairs[i].key == key);

    result = (pairs[i].value & mask) | (result & ~mask);
  }

  return result;
}

/*
 * Frees every node in the list.
 */
void list_free(Node *node) {
  while (node != NULL) {
    Node *next = node->next;

    free(node);
    node = next;
  }
}

/*
 * Runs every association list and array lookup on the same generated pairs.
 * Returns an exit code derived from the lookup results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  Pair pairs[PAIR_COUNT];
  Node *recent_head = NULL;
  Node *sorted_head = NULL;
  Node *unique_head = NULL;
  bool ok = true;

  for (size_t i = 0; i < PAIR_COUNT && ok; ++i) {
    pairs[i].key = ((uint32_t)i * 7u + seed) % 23u;
    pairs[i].value = (uint32_t)i * 13u + seed;
    ok = list_push_front(&recent_head, pairs[i].key, pairs[i].value) &&
         list_insert_sorted(&sorted_head, pairs[i].key, pairs[i].value) &&
         list_upsert(&unique_head, pairs[i].key, pairs[i].value);
  }

  uint32_t result = 1;

  if (ok) {
    uint32_t key = seed % 29u;

    result = list_lookup_iterative(recent_head, key, seed);
    result += list_lookup_tail_recursive(unique_head, (key + 1u) % 23u, 3u);
    result += list_sum_matches_recursive(recent_head, key);
    result += list_lookup_sorted(sorted_head, (key + 2u) % 29u, 5u);
    result += list_lookup_move_to_front(&unique_head, (key + 3u) % 23u, 7u);
    result += unique_head->pair.key;
    result += (uint32_t)list_remove_first(&recent_head, key);
    result += list_lookup_iterative(recent_head, key, 11u);
    result += array_lookup_first(pairs, PAIR_COUNT, key, 13u);
    result += array_lookup_latest(pairs, PAIR_COUNT, (key + 4u) % 29u, 17u);
    result +=
        array_lookup_full_scan_select(pairs, PAIR_COUNT, (key + 5u) % 29u, 19u);
  }

  list_free(recent_head);
  list_free(sorted_head);
  list_free(unique_head);

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
