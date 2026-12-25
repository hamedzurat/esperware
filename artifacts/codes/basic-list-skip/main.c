// @esw loop signed array libc char struct bits
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define SKIP_MAX_LEVEL 6u
#define HEIGHT_HASH_MULTIPLIER UINT32_C(2654435761)
#define HEIGHT_HASH_SHIFT 16
#define INSERT_KEY_COUNT 64u
#define INSERT_KEY_STRIDE 37u
#define LOOKUP_KEY_COUNT 64u
#define LOOKUP_KEY_STRIDE 13u
#define ERASE_KEY_COUNT 16u
#define ERASE_KEY_STRIDE 11u
#define KEY_MODULUS 101u
#define EXIT_CODE_MASK 0x7fu

struct skip_node {
  uint32_t key;
  size_t height;
  struct skip_node *next[];
};

struct skip_list {
  struct skip_node *head[SKIP_MAX_LEVEL];
};

/*
 * Chooses a node height from the key, counting the trailing one bits of its
 * hash. Returns a height from 1 up to SKIP_MAX_LEVEL.
 */
size_t calculate_node_height_from_key(uint32_t key) {
  uint32_t hashed_bits = (key * HEIGHT_HASH_MULTIPLIER) >> HEIGHT_HASH_SHIFT;
  size_t height = 1;

  while (height < SKIP_MAX_LEVEL && (hashed_bits & 1u) != 0u) {
    ++height;
    hashed_bits >>= 1;
  }

  return height;
}

/*
 * Allocates a node with the given key and height, with every forward link set
 * to NULL. Returns the new node, or NULL if allocation fails.
 */
struct skip_node *create_skip_node(uint32_t key, size_t height) {
  struct skip_node *node = malloc(sizeof *node + height * sizeof node->next[0]);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->height = height;

  for (size_t level = 0; level < height; ++level) {
    node->next[level] = NULL;
  }

  return node;
}

/*
 * Inserts the key unless it is already present, recording the predecessor slot
 * of each level. Returns 1 if inserted, 0 if the key already exists, or -1 if
 * allocation fails.
 */
int insert_with_predecessor_slots(struct skip_list *list, uint32_t key) {
  struct skip_node **slots[SKIP_MAX_LEVEL];
  struct skip_node **links = list->head;

  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < key) {
      links = links[level]->next;
    }

    slots[level] = &links[level];
  }

  if (*slots[0] != NULL && (*slots[0])->key == key) {
    return 0;
  }

  struct skip_node *node =
      create_skip_node(key, calculate_node_height_from_key(key));

  if (node == NULL) {
    return -1;
  }

  for (size_t level = 0; level < node->height; ++level) {
    node->next[level] = *slots[level];
    *slots[level] = node;
  }

  return 1;
}

/*
 * Unlinks the key from each level during the descent, then frees its node.
 * Returns 1 if a node was removed, or 0 if the key was not found.
 */
int erase_during_descent(struct skip_list *list, uint32_t key) {
  struct skip_node **links = list->head;
  struct skip_node *victim = NULL;

  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < key) {
      links = links[level]->next;
    }

    if (links[level] != NULL && links[level]->key == key) {
      victim = links[level];
      links[level] = victim->next[level];
    }
  }

  if (victim == NULL) {
    return 0;
  }

  free(victim);
  return 1;
}

/*
 * Looks up the key by descending from the top level with a loop.
 * Returns 1 if the key is in the list, or 0 otherwise.
 */
int contains_iterative_descent(const struct skip_list *list, uint32_t key) {
  struct skip_node *const *links = list->head;

  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < key) {
      links = links[level]->next;
    }
  }

  return links[0] != NULL && links[0]->key == key;
}

/*
 * Looks up the key by descending from the top level and returning as soon as it
 * is found. Returns 1 if the key is in the list, or 0 otherwise.
 */
int contains_early_exit(const struct skip_list *list, uint32_t key) {
  struct skip_node *const *links = list->head;

  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    const struct skip_node *next = links[level];

    while (next != NULL && next->key < key) {
      links = next->next;
      next = links[level];
    }

    if (next != NULL && next->key == key) {
      return 1;
    }
  }

  return 0;
}

/*
 * Looks up the key by descending one level per recursive call.
 * Returns 1 if the key is in the list, or 0 otherwise.
 */
int contains_tail_recursive(struct skip_node *const *links, size_t level,
                            uint32_t key) {
  if (links[level] != NULL && links[level]->key < key) {
    return contains_tail_recursive(links[level]->next, level, key);
  }

  if (level == 0) {
    return links[0] != NULL && links[0]->key == key;
  }

  return contains_tail_recursive(links, level - 1, key);
}

/*
 * Looks up the key by walking only the bottom level from the first node.
 * Returns 1 if the key is in the list, or 0 otherwise.
 */
int contains_bottom_level_scan(const struct skip_list *list, uint32_t key) {
  const struct skip_node *node = list->head[0];

  while (node != NULL && node->key < key) {
    node = node->next[0];
  }

  return node != NULL && node->key == key;
}

/*
 * Sums the keys from low, inclusive, up to high, exclusive.
 * Returns the sum of the keys in that range.
 */
uint64_t sum_key_range(const struct skip_list *list, uint32_t low,
                       uint32_t high) {
  struct skip_node *const *links = list->head;

  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < low) {
      links = links[level]->next;
    }
  }

  uint64_t sum = 0;

  for (const struct skip_node *node = links[0];
       node != NULL && node->key < high; node = node->next[0]) {
    sum += node->key;
  }

  return sum;
}

/*
 * Removes every key from low, inclusive, up to high, exclusive, and frees its
 * node. Returns the number of nodes removed.
 */
size_t erase_key_range(struct skip_list *list, uint32_t low, uint32_t high) {
  size_t removed_count = 0;

  for (size_t level = SKIP_MAX_LEVEL - 1u; level > 0; --level) {
    struct skip_node **links = &list->head[level];

    while (*links != NULL && (*links)->key < high) {
      if ((*links)->key >= low) {
        *links = (*links)->next[level];
      } else {
        links = &(*links)->next[level];
      }
    }
  }

  struct skip_node **bottom_links = &list->head[0];

  while (*bottom_links != NULL && (*bottom_links)->key < high) {
    if ((*bottom_links)->key >= low) {
      struct skip_node *victim = *bottom_links;

      *bottom_links = victim->next[0];
      free(victim);
      ++removed_count;
    } else {
      bottom_links = &(*bottom_links)->next[0];
    }
  }

  return removed_count;
}

/*
 * Frees every node and clears all head links.
 * Returns nothing.
 */
void destroy_skip_list(struct skip_list *list) {
  struct skip_node *node = list->head[0];

  while (node != NULL) {
    struct skip_node *next = node->next[0];

    free(node);
    node = next;
  }

  for (size_t level = 0; level < SKIP_MAX_LEVEL; ++level) {
    list->head[level] = NULL;
  }
}

/*
 * Builds a skip list from generated keys, runs every lookup and erase, and
 * scores the results. Returns an exit code derived from the score.
 */
int main(int argc, char **argv) {
  struct skip_list list = {{NULL}};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint64_t score = 0;

  for (uint32_t i = 0; i < INSERT_KEY_COUNT; ++i) {
    uint32_t key = (i * INSERT_KEY_STRIDE + seed) % KEY_MODULUS;
    int status = insert_with_predecessor_slots(&list, key);

    if (status < 0) {
      destroy_skip_list(&list);
      return 1;
    }

    score += (uint64_t)status;
  }

  for (uint32_t i = 0; i < LOOKUP_KEY_COUNT; ++i) {
    uint32_t key = (i * LOOKUP_KEY_STRIDE + seed) % KEY_MODULUS;

    score += (uint64_t)contains_iterative_descent(&list, key);
    score += (uint64_t)contains_early_exit(&list, key) * 3u;

    uint64_t tail_recursive_hit =
        (uint64_t)contains_tail_recursive(list.head, SKIP_MAX_LEVEL - 1u, key);

    score += tail_recursive_hit * 5u;
    score += (uint64_t)contains_bottom_level_scan(&list, key) * 7u;
  }

  for (uint32_t i = 0; i < ERASE_KEY_COUNT; ++i) {
    uint32_t key = (i * ERASE_KEY_STRIDE + seed) % KEY_MODULUS;

    score += (uint64_t)erase_during_descent(&list, key);
  }

  uint32_t low_key = seed % 31u;
  uint32_t high_key = 50u + seed % 47u;

  score += sum_key_range(&list, low_key, high_key);
  score += erase_key_range(&list, seed % 13u, 40u + seed % 29u);
  destroy_skip_list(&list);
  return (int)(score & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
