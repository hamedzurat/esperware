// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define NULL_RANK (-1)
#define MIN_RANK_DIFFERENCE 1
#define MAX_RANK_DIFFERENCE 2
#define NODE_COUNT 64u
#define KEY_MULTIPLIER 37u
#define KEY_MODULUS 101
#define LOOKUP_STRIDE 5
#define EXIT_CODE_MASK 0x7fu

typedef struct WavlNode {
  int32_t key;
  int32_t rank;
  struct WavlNode *left;
  struct WavlNode *right;
} WavlNode;

/*
 * Returns the rank of node, or NULL_RANK if node is NULL.
 */
static int32_t get_rank(const WavlNode *node) {
  return node == NULL ? NULL_RANK : node->rank;
}

/*
 * Allocates a leaf node holding key with rank 0.
 * Returns the new node, or NULL if allocation fails.
 */
static WavlNode *create_node(int32_t key) {
  WavlNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->rank = 0;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Restores the rank rules at node after a key was inserted into its left
 * subtree. Returns the root of the rebalanced subtree.
 */
static WavlNode *rebalance_after_left_insert(WavlNode *node) {
  WavlNode *child_node = node->left;

  if (node->rank - get_rank(child_node) != 0) {
    return node;
  }

  if (node->rank - get_rank(node->right) == 1) {
    node->rank += 1;
    return node;
  }

  if (child_node->rank - get_rank(child_node->left) == 1) {
    node->left = child_node->right;
    child_node->right = node;
    node->rank -= 1;
    return child_node;
  }

  WavlNode *grandchild_node = child_node->right;

  child_node->right = grandchild_node->left;
  grandchild_node->left = child_node;
  node->left = grandchild_node->right;
  grandchild_node->right = node;
  grandchild_node->rank += 1;
  child_node->rank -= 1;
  node->rank -= 1;
  return grandchild_node;
}

/*
 * Restores the rank rules at node after a key was inserted into its right
 * subtree. Returns the root of the rebalanced subtree.
 */
static WavlNode *rebalance_after_right_insert(WavlNode *node) {
  WavlNode *child_node = node->right;

  if (node->rank - get_rank(child_node) != 0) {
    return node;
  }

  if (node->rank - get_rank(node->left) == 1) {
    node->rank += 1;
    return node;
  }

  if (child_node->rank - get_rank(child_node->right) == 1) {
    node->right = child_node->left;
    child_node->left = node;
    node->rank -= 1;
    return child_node;
  }

  WavlNode *grandchild_node = child_node->left;

  child_node->left = grandchild_node->right;
  grandchild_node->right = child_node;
  node->right = grandchild_node->left;
  grandchild_node->left = node;
  grandchild_node->rank += 1;
  child_node->rank -= 1;
  node->rank -= 1;
  return grandchild_node;
}

/*
 * Inserts key into the WAVL tree rooted at node, ignoring keys already present.
 * Returns the root of the updated tree, or NULL if allocation fails in the
 * new-node case.
 */
WavlNode *insert_key(WavlNode *node, int32_t key) {
  if (node == NULL) {
    return create_node(key);
  }

  if (key < node->key) {
    WavlNode *child = insert_key(node->left, key);

    if (child == NULL) {
      return node;
    }

    node->left = child;
    return rebalance_after_left_insert(node);
  }

  if (key > node->key) {
    WavlNode *child = insert_key(node->right, key);

    if (child == NULL) {
      return node;
    }

    node->right = child;
    return rebalance_after_right_insert(node);
  }

  return node;
}

/*
 * Returns 1 if key is in the tree rooted at node, otherwise 0.
 */
int contains_key(const WavlNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Returns 1 if the subtree rooted at node satisfies the WAVL rank rules,
 * otherwise 0.
 */
int is_valid_subtree(const WavlNode *node) {
  if (node == NULL) {
    return 1;
  }

  if (node->left == NULL && node->right == NULL && node->rank != 0) {
    return 0;
  }

  int32_t left_rank_difference = node->rank - get_rank(node->left);
  int32_t right_rank_difference = node->rank - get_rank(node->right);

  if (left_rank_difference < MIN_RANK_DIFFERENCE ||
      left_rank_difference > MAX_RANK_DIFFERENCE) {
    return 0;
  }

  if (right_rank_difference < MIN_RANK_DIFFERENCE ||
      right_rank_difference > MAX_RANK_DIFFERENCE) {
    return 0;
  }

  return is_valid_subtree(node->left) && is_valid_subtree(node->right);
}

/*
 * Frees every node in the tree rooted at node.
 */
void free_tree(WavlNode *node) {
  if (node == NULL) {
    return;
  }

  free_tree(node->left);
  free_tree(node->right);
  free(node);
}

/*
 * Inserts generated keys, looks up every fifth key, checks the rank rules, and
 * returns an exit code derived from those results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  WavlNode *root = NULL;

  for (uint32_t i = 0u; i < NODE_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_MULTIPLIER + seed) % KEY_MODULUS);

    root = insert_key(root, key);
  }

  int hit_count = 0;

  for (int32_t k = 0; k < KEY_MODULUS; k += LOOKUP_STRIDE) {
    hit_count += contains_key(root, k);
  }

  int is_valid = is_valid_subtree(root);
  int32_t root_rank = get_rank(root);
  uint32_t result =
      (uint32_t)hit_count + (uint32_t)is_valid + (uint32_t)(root_rank + 1);

  free_tree(root);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
