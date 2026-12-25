// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define KEY_COUNT 16
#define QUERY_COUNT 64
#define QUERY_KEY_RANGE 20u
#define EXIT_CODE_MASK 0x7fu

typedef struct Node {
  uint32_t key;
  uint32_t hits;
  struct Node *next;
} Node;

/*
 * Adds a key to the front of the list with zero hits.
 * Returns 1 on success, or 0 if memory allocation fails.
 */
int list_push_front(Node **head, uint32_t key) {
  Node *node = malloc(sizeof(*node));

  if (node == NULL) {
    return 0;
  }

  node->key = key;
  node->hits = 0;
  node->next = *head;
  *head = node;

  return 1;
}

/*
 * Frees every node in the list.
 */
void list_free(Node *head) {
  while (head != NULL) {
    Node *next = head->next;

    free(head);
    head = next;
  }
}

/*
 * Searches the list and moves the matching node to the front.
 * Returns the 1-based position before reordering, or 0 if the key is missing.
 */
size_t list_find_move_to_front(Node **head, uint32_t key) {
  size_t position = 1;

  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;

    if (node->key == key) {
      *link = node->next;
      node->next = *head;
      *head = node;
      return position;
    }

    ++position;
  }

  return 0;
}

/*
 * Searches the list and swaps the matching node with its predecessor.
 * Returns the 1-based position before reordering, or 0 if the key is missing.
 */
size_t list_find_transpose(Node **head, uint32_t key) {
  Node **previous_link = NULL;
  size_t position = 1;

  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;

    if (node->key == key) {
      if (previous_link != NULL) {
        Node *previous = *previous_link;

        previous->next = node->next;
        node->next = previous;
        *previous_link = node;
      }

      return position;
    }

    previous_link = link;
    ++position;
  }

  return 0;
}

/*
 * Searches the list, adds a hit to the matching node, and moves it before nodes
 * with fewer hits. Returns the 1-based position before reordering, or 0 if the
 * key is missing.
 */
size_t list_find_frequency_count(Node **head, uint32_t key) {
  size_t position = 1;

  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;

    if (node->key == key) {
      ++node->hits;
      *link = node->next;

      Node **insert_link = head;

      while (*insert_link != NULL && (*insert_link)->hits >= node->hits) {
        insert_link = &(*insert_link)->next;
      }

      node->next = *insert_link;
      *insert_link = node;
      return position;
    }

    ++position;
  }

  return 0;
}

/*
 * Searches an array and moves the matching key to the front by shifting the
 * earlier keys back. Returns the 1-based position before reordering, or 0 if
 * the key is missing.
 */
size_t array_find_move_to_front(uint32_t *keys, size_t count, uint32_t key) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == key) {
      for (size_t j = i; j > 0; --j) {
        keys[j] = keys[j - 1];
      }

      keys[0] = key;
      return i + 1;
    }
  }

  return 0;
}

/*
 * Searches an array and swaps the matching key with its predecessor.
 * Returns the 1-based position before reordering, or 0 if the key is missing.
 */
size_t array_find_transpose(uint32_t *keys, size_t count, uint32_t key) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == key) {
      if (i > 0) {
        keys[i] = keys[i - 1];
        keys[i - 1] = key;
      }

      return i + 1;
    }
  }

  return 0;
}

/*
 * Runs every self-organizing list and array search on the same generated
 * queries. Returns an exit code derived from the search positions.
 */
int main(int argc, char **argv) {
  Node *front_list = NULL;
  Node *transpose_list = NULL;
  Node *frequency_list = NULL;
  uint32_t front_array[KEY_COUNT];
  uint32_t transpose_array[KEY_COUNT];

  for (size_t i = 0; i < KEY_COUNT; ++i) {
    uint32_t key = (uint32_t)i + (uint32_t)argc;

    front_array[i] = key;
    transpose_array[i] = key;

    if (!list_push_front(&front_list, key) ||
        !list_push_front(&transpose_list, key) ||
        !list_push_front(&frequency_list, key)) {
      list_free(front_list);
      list_free(transpose_list);
      list_free(frequency_list);
      return 1;
    }
  }

  uint64_t total = 0;
  size_t seed = argv[0][0] != '\0';

  for (size_t i = 0; i < QUERY_COUNT; ++i) {
    uint32_t query =
        (uint32_t)((i * i + seed) % QUERY_KEY_RANGE) + (uint32_t)argc;

    total += list_find_move_to_front(&front_list, query);
    total += list_find_transpose(&transpose_list, query);
    total += list_find_frequency_count(&frequency_list, query);
    total += array_find_move_to_front(front_array, KEY_COUNT, query);
    total += array_find_transpose(transpose_array, KEY_COUNT, query);
  }

  total += front_list->key + transpose_list->key + frequency_list->key;
  total += front_array[0] + transpose_array[0];

  list_free(front_list);
  list_free(transpose_list);
  list_free(frequency_list);

  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
