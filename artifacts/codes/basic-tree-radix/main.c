// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define KEY_BIT_COUNT 32u
#define KEY_COUNT 48u
#define KEY_STRIDE 3u
#define KEY_STEP_MULTIPLIER 0x01010101u
#define SEED_MULTIPLIER 0x9e3779b1u
#define EXIT_CODE_MASK 0x7fu

typedef struct RadixNode {
  uint32_t prefix;
  uint8_t prefix_length;
  uint8_t has_value;
  struct RadixNode *children[2];
} RadixNode;

/*
 * Returns the bit of key at position, counting from the most significant bit.
 */
static uint8_t get_key_bit(uint32_t key, uint8_t position) {
  return (uint8_t)((key >> (KEY_BIT_COUNT - 1u - position)) & 1u);
}

/*
 * Returns the number of leading bits that the two keys share, up to max_length.
 */
static uint8_t get_common_prefix_length(uint32_t first_key, uint32_t second_key,
                                        uint8_t max_length) {
  uint32_t differing_bits = first_key ^ second_key;
  uint8_t common_length = 0u;

  while (common_length < max_length) {
    uint32_t differing_bit =
        (differing_bits >> (KEY_BIT_COUNT - 1u - common_length)) & 1u;

    if (differing_bit != 0u) {
      break;
    }

    common_length += 1u;
  }

  return common_length;
}

/*
 * Allocates a node with the given prefix, prefix length and value flag.
 * Returns the new node, or NULL if allocation fails.
 */
static RadixNode *create_radix_node(uint32_t prefix, uint8_t prefix_length,
                                    uint8_t has_value) {
  RadixNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->prefix = prefix;
  node->prefix_length = prefix_length;
  node->has_value = has_value;
  node->children[0] = NULL;
  node->children[1] = NULL;
  return node;
}

/*
 * Inserts key into the tree rooted at node, splitting a node where the prefixes
 * differ. Returns the root of the updated subtree.
 */
RadixNode *insert_radix_key(RadixNode *node, uint32_t key) {
  if (node == NULL) {
    return create_radix_node(key, KEY_BIT_COUNT, 1u);
  }

  uint8_t common_length =
      get_common_prefix_length(node->prefix, key, node->prefix_length);

  if (common_length < node->prefix_length) {
    RadixNode *branch_node = create_radix_node(key, common_length, 0u);
    RadixNode *leaf_node = create_radix_node(key, KEY_BIT_COUNT, 1u);

    if (branch_node == NULL || leaf_node == NULL) {
      free(branch_node);
      free(leaf_node);
      return node;
    }

    uint8_t old_child_bit = get_key_bit(node->prefix, common_length);

    branch_node->children[old_child_bit] = node;
    branch_node->children[old_child_bit ^ 1u] = leaf_node;
    return branch_node;
  }

  if (node->prefix_length == KEY_BIT_COUNT) {
    node->has_value = 1u;
    return node;
  }

  uint8_t child_bit = get_key_bit(key, node->prefix_length);

  node->children[child_bit] = insert_radix_key(node->children[child_bit], key);
  return node;
}

/*
 * Returns 1 if key is stored in the tree rooted at node, otherwise 0.
 */
int contains_key_iterative(const RadixNode *node, uint32_t key) {
  while (node != NULL) {
    if (get_common_prefix_length(node->prefix, key, node->prefix_length) <
        node->prefix_length) {
      return 0;
    }

    if (node->prefix_length == KEY_BIT_COUNT) {
      return node->has_value != 0u;
    }

    node = node->children[get_key_bit(key, node->prefix_length)];
  }

  return 0;
}

/*
 * Returns the number of leading bits that query_key shares with the stored key
 * that shares the most of them. Returns 0 for an empty tree.
 */
uint8_t find_longest_shared_prefix_length(const RadixNode *node,
                                          uint32_t query_key) {
  uint8_t best_length = 0u;

  while (node != NULL) {
    uint8_t common_length =
        get_common_prefix_length(node->prefix, query_key, node->prefix_length);

    if (common_length < node->prefix_length) {
      return common_length;
    }

    best_length = node->prefix_length;

    if (node->prefix_length == KEY_BIT_COUNT) {
      break;
    }

    node = node->children[get_key_bit(query_key, node->prefix_length)];
  }

  return best_length;
}

/*
 * Returns the number of nodes in the tree rooted at node.
 */
uint32_t count_radix_nodes(const RadixNode *node) {
  if (node == NULL) {
    return 0u;
  }

  return 1u + count_radix_nodes(node->children[0]) +
         count_radix_nodes(node->children[1]);
}

/*
 * Frees every node in the tree rooted at node.
 */
void free_radix_tree(RadixNode *node) {
  if (node == NULL) {
    return;
  }

  free_radix_tree(node->children[0]);
  free_radix_tree(node->children[1]);
  free(node);
}

/*
 * Inserts generated keys, looks up every third key, and returns an exit code
 * derived from the hit count and the node count.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  RadixNode *root = NULL;

  for (uint32_t i = 0u; i < KEY_COUNT; ++i) {
    uint32_t key = (i * KEY_STEP_MULTIPLIER) ^ (seed * SEED_MULTIPLIER);
    root = insert_radix_key(root, key);
  }

  int hit_count = 0;

  for (uint32_t i = 0u; i < KEY_COUNT; i += KEY_STRIDE) {
    uint32_t key = (i * KEY_STEP_MULTIPLIER) ^ (seed * SEED_MULTIPLIER);
    hit_count += contains_key_iterative(root, key);
  }

  uint32_t node_count = count_radix_nodes(root);
  uint32_t result_value = (uint32_t)hit_count + node_count;
  uint32_t shared_prefix_length =
      find_longest_shared_prefix_length(root, seed * SEED_MULTIPLIER);

  free_radix_tree(root);
  return (int)((result_value + shared_prefix_length) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
