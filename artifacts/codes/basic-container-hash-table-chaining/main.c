// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define BUCKET_COUNT 16u
#define HASH_MULTIPLIER UINT32_C(0x9E3779B9)

typedef struct Node {
  uint32_t key;
  uint32_t value;
  struct Node *next_node;
} Node;

typedef struct {
  Node *buckets[BUCKET_COUNT];
} HashTable;

/*
 * Selects the bucket for a key by taking the key modulo a prime.
 * Returns the bucket index.
 */
size_t select_bucket_with_modulo_prime(uint32_t key) {
  const uint32_t prime_count = 13u;
  uint32_t remainder = key % prime_count;
  return (size_t)remainder;
}

/*
 * Selects the bucket for a key by masking its low bits.
 * Returns the bucket index.
 */
size_t select_bucket_with_power_of_two_mask(uint32_t key) {
  const uint32_t mask = BUCKET_COUNT - 1u;
  uint32_t low_bits = key & mask;
  return (size_t)low_bits;
}

/*
 * Selects the bucket for a key by multiplicative hashing, using the top four
 * bits of the product. Returns the bucket index.
 */
size_t select_bucket_with_multiply_shift(uint32_t key) {
  uint32_t product = (uint32_t)(key * HASH_MULTIPLIER);
  return (size_t)(product >> 28);
}

/*
 * Allocates a node holding the key, value and next node.
 * Returns the new node, or NULL if the allocation fails.
 */
Node *create_node(uint32_t key, uint32_t value, Node *next_node) {
  Node *node = malloc(sizeof(*node));
  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->value = value;
  node->next_node = next_node;
  return node;
}

/*
 * Inserts a new node at the front of the key's bucket, without checking for
 * duplicates. Returns 1 on success, or 0 if the allocation fails.
 */
int insert_front_into_hash_table(HashTable *table, uint32_t key,
                                 uint32_t value) {
  size_t bucket = select_bucket_with_multiply_shift(key);
  Node *node = create_node(key, value, table->buckets[bucket]);
  if (node == NULL) {
    return 0;
  }

  table->buckets[bucket] = node;
  return 1;
}

/*
 * Updates the value of an existing key, or appends a new node at the tail of
 * its bucket. Returns 1 on success, or 0 if the allocation fails.
 */
int upsert_into_hash_table_tail(HashTable *table, uint32_t key,
                                uint32_t value) {
  Node **link = &table->buckets[select_bucket_with_multiply_shift(key)];
  while (*link != NULL) {
    if ((*link)->key == key) {
      (*link)->value = value;
      return 1;
    }

    link = &(*link)->next_node;
  }

  *link = create_node(key, value, NULL);
  return *link != NULL;
}

/*
 * Finds the value for a key by walking its bucket with a loop.
 * Returns the value, or missing if the key is not present.
 */
uint32_t find_in_hash_table_iterative(const HashTable *table, uint32_t key,
                                      uint32_t missing) {
  const Node *node = table->buckets[select_bucket_with_multiply_shift(key)];
  while (node != NULL) {
    if (node->key == key) {
      return node->value;
    }

    node = node->next_node;
  }

  return missing;
}

/*
 * Finds the value for a key by walking a chain with recursion.
 * Returns the value, or missing if the key is not present.
 */
uint32_t find_in_chain_recursive(const Node *node, uint32_t key,
                                 uint32_t missing) {
  if (node == NULL) {
    return missing;
  }

  if (node->key == key) {
    return node->value;
  }

  return find_in_chain_recursive(node->next_node, key, missing);
}

/*
 * Finds the value for a key and moves its node to the front of the bucket.
 * Returns the value, or missing if the key is not present.
 */
uint32_t find_in_hash_table_with_move_to_front(HashTable *table, uint32_t key,
                                               uint32_t missing) {
  Node **head_link = &table->buckets[select_bucket_with_multiply_shift(key)];
  for (Node **link = head_link; *link != NULL; link = &(*link)->next_node) {
    Node *node = *link;
    if (node->key == key) {
      *link = node->next_node;
      node->next_node = *head_link;
      *head_link = node;
      return node->value;
    }
  }

  return missing;
}

/*
 * Removes the first node with the key from its bucket and frees it.
 * Returns 1 if a node was removed, or 0 if the key is not present.
 */
int remove_from_hash_table_by_link(HashTable *table, uint32_t key) {
  Node **link = &table->buckets[select_bucket_with_multiply_shift(key)];
  while (*link != NULL) {
    Node *node = *link;
    if (node->key == key) {
      *link = node->next_node;
      free(node);
      return 1;
    }

    link = &node->next_node;
  }

  return 0;
}

/*
 * Measures the longest chain across all buckets.
 * Returns the number of nodes in the longest chain.
 */
uint32_t measure_longest_chain_length(const HashTable *table) {
  uint32_t longest_length = 0;
  for (size_t i = 0; i < BUCKET_COUNT; ++i) {
    uint32_t chain_length = 0;
    for (const Node *node = table->buckets[i]; node != NULL;
         node = node->next_node) {
      ++chain_length;
    }

    if (chain_length > longest_length) {
      longest_length = chain_length;
    }
  }

  return longest_length;
}

/*
 * Frees every node in the table and clears all buckets.
 * Returns nothing.
 */
void destroy_hash_table(HashTable *table) {
  for (size_t i = 0; i < BUCKET_COUNT; ++i) {
    Node *node = table->buckets[i];
    while (node != NULL) {
      Node *next_node = node->next_node;
      free(node);
      node = next_node;
    }

    table->buckets[i] = NULL;
  }
}

/*
 * Runs every hash table operation on generated keys.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  HashTable table = {{NULL}};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t key = seed + i * 7u;
    int is_inserted = (i & 0x1u) != 0u
                          ? insert_front_into_hash_table(&table, key, i + seed)
                          : upsert_into_hash_table_tail(&table, key, i ^ seed);
    if (!is_inserted) {
      destroy_hash_table(&table);
      return 1;
    }
  }

  if (!upsert_into_hash_table_tail(&table, seed, seed * 3u)) {
    destroy_hash_table(&table);
    return 1;
  }

  uint32_t probe_key = seed + (uint32_t)argc * 14u;
  size_t probe_bucket = select_bucket_with_multiply_shift(probe_key);
  uint32_t result = (uint32_t)select_bucket_with_modulo_prime(probe_key);
  result += (uint32_t)select_bucket_with_power_of_two_mask(probe_key);
  result += find_in_hash_table_iterative(&table, seed, 1u);
  result += find_in_chain_recursive(table.buckets[probe_bucket], probe_key, 2u);
  result += find_in_hash_table_with_move_to_front(&table, seed + 21u, 3u);
  result += (uint32_t)remove_from_hash_table_by_link(&table, probe_key);
  result += find_in_hash_table_iterative(&table, probe_key, 5u);
  result += measure_longest_chain_length(&table);

  destroy_hash_table(&table);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
