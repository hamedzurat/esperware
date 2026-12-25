// @esw loop signed libc char struct
#include <stdint.h>
#include <stdlib.h>

#define WEIGHT_BALANCE_RATIO 3u
#define DOUBLE_ROTATION_RATIO 2u
#define KEY_COUNT 64u
#define KEY_RANGE 97
#define KEY_MULTIPLIER 31u
#define SEARCH_STEP 4
#define EXIT_CODE_MASK 0x7fu

typedef struct WeightBalancedNode {
  int32_t key;
  uint32_t subtree_count;
  struct WeightBalancedNode *left;
  struct WeightBalancedNode *right;
} WeightBalancedNode;

/*
 * Returns the number of nodes in the subtree rooted at node, or 0 for an empty
 * subtree.
 */
static uint32_t weight_balanced_subtree_count(const WeightBalancedNode *node) {
  return node == NULL ? 0u : node->subtree_count;
}

/*
 * Recomputes the subtree count of node from the counts of its two children.
 */
static void weight_balanced_update_subtree_count(WeightBalancedNode *node) {
  uint32_t left_count = weight_balanced_subtree_count(node->left);
  uint32_t right_count = weight_balanced_subtree_count(node->right);

  node->subtree_count = 1u + left_count + right_count;
}

/*
 * Allocates a leaf node holding key. Returns the new node, or NULL if
 * allocation fails.
 */
static WeightBalancedNode *weight_balanced_create_node(int32_t key) {
  WeightBalancedNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->subtree_count = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Rotates the subtree left around old_root. Returns the new subtree root.
 */
static WeightBalancedNode *
weight_balanced_rotate_left(WeightBalancedNode *old_root) {
  WeightBalancedNode *new_root = old_root->right;

  old_root->right = new_root->left;
  new_root->left = old_root;
  weight_balanced_update_subtree_count(old_root);
  weight_balanced_update_subtree_count(new_root);
  return new_root;
}

/*
 * Rotates the subtree right around old_root. Returns the new subtree root.
 */
static WeightBalancedNode *
weight_balanced_rotate_right(WeightBalancedNode *old_root) {
  WeightBalancedNode *new_root = old_root->left;

  old_root->left = new_root->right;
  new_root->right = old_root;
  weight_balanced_update_subtree_count(old_root);
  weight_balanced_update_subtree_count(new_root);
  return new_root;
}

/*
 * Restores the weight balance at node with a single or double rotation. Returns
 * the new subtree root.
 */
static WeightBalancedNode *weight_balanced_rebalance(WeightBalancedNode *node) {
  weight_balanced_update_subtree_count(node);

  uint32_t left_weight = weight_balanced_subtree_count(node->left) + 1u;
  uint32_t right_weight = weight_balanced_subtree_count(node->right) + 1u;

  if (left_weight * WEIGHT_BALANCE_RATIO < right_weight) {
    WeightBalancedNode *right_child = node->right;
    uint32_t right_child_left_weight =
        weight_balanced_subtree_count(right_child->left) + 1u;
    uint32_t right_child_right_weight =
        weight_balanced_subtree_count(right_child->right) + 1u;

    if (right_child_left_weight >=
        right_child_right_weight * DOUBLE_ROTATION_RATIO) {
      node->right = weight_balanced_rotate_right(right_child);
    }

    return weight_balanced_rotate_left(node);
  }

  if (right_weight * WEIGHT_BALANCE_RATIO < left_weight) {
    WeightBalancedNode *left_child = node->left;
    uint32_t left_child_left_weight =
        weight_balanced_subtree_count(left_child->left) + 1u;
    uint32_t left_child_right_weight =
        weight_balanced_subtree_count(left_child->right) + 1u;

    if (left_child_right_weight >=
        left_child_left_weight * DOUBLE_ROTATION_RATIO) {
      node->left = weight_balanced_rotate_left(left_child);
    }

    return weight_balanced_rotate_right(node);
  }

  return node;
}

/*
 * Inserts key into the tree rooted at node, ignoring duplicates. Returns the
 * new subtree root.
 */
WeightBalancedNode *weight_balanced_insert(WeightBalancedNode *node,
                                           int32_t key) {
  if (node == NULL) {
    return weight_balanced_create_node(key);
  }

  if (key < node->key) {
    node->left = weight_balanced_insert(node->left, key);
  } else if (key > node->key) {
    node->right = weight_balanced_insert(node->right, key);
  } else {
    return node;
  }

  return weight_balanced_rebalance(node);
}

/*
 * Searches the tree for key without recursion. Returns 1 if the key is found,
 * otherwise 0.
 */
int weight_balanced_contains_iterative(const WeightBalancedNode *node,
                                       int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Checks every node for a correct subtree count and weight balance. Returns 1
 * if balanced, otherwise 0.
 */
int weight_balanced_is_balanced(const WeightBalancedNode *node) {
  if (node == NULL) {
    return 1;
  }

  uint32_t left_count = weight_balanced_subtree_count(node->left);
  uint32_t right_count = weight_balanced_subtree_count(node->right);
  uint32_t expected_count = 1u + left_count + right_count;

  if (node->subtree_count != expected_count) {
    return 0;
  }

  uint32_t left_weight = left_count + 1u;
  uint32_t right_weight = right_count + 1u;

  if (left_weight * WEIGHT_BALANCE_RATIO < right_weight ||
      right_weight * WEIGHT_BALANCE_RATIO < left_weight) {
    return 0;
  }

  return weight_balanced_is_balanced(node->left) &&
         weight_balanced_is_balanced(node->right);
}

/*
 * Finds the key at the zero-based sorted position in the tree by descending
 * with subtree counts. Stores the key in key_out and returns 1 if the position
 * exists, otherwise returns 0.
 */
int weight_balanced_select_key_at_position(const WeightBalancedNode *node,
                                           uint32_t position,
                                           int32_t *key_out) {
  while (node != NULL) {
    uint32_t left_count = weight_balanced_subtree_count(node->left);

    if (position < left_count) {
      node = node->left;
    } else if (position == left_count) {
      *key_out = node->key;
      return 1;
    } else {
      position -= left_count + 1u;
      node = node->right;
    }
  }

  return 0;
}

/*
 * Frees every node in the tree rooted at node.
 */
void weight_balanced_free_tree(WeightBalancedNode *node) {
  if (node == NULL) {
    return;
  }

  weight_balanced_free_tree(node->left);
  weight_balanced_free_tree(node->right);
  free(node);
}

/*
 * Builds a weight-balanced tree from generated keys. Returns an exit code
 * derived from the tree.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  WeightBalancedNode *root = NULL;

  for (uint32_t i = 0u; i < KEY_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_MULTIPLIER + seed) % KEY_RANGE);

    root = weight_balanced_insert(root, key);
  }

  int hit_count = 0;

  for (int32_t search_key = 0; search_key < KEY_RANGE;
       search_key += SEARCH_STEP) {
    hit_count += weight_balanced_contains_iterative(root, search_key);
  }

  uint32_t is_tree_balanced = (uint32_t)weight_balanced_is_balanced(root);
  uint32_t result = weight_balanced_subtree_count(root) + (uint32_t)hit_count +
                    is_tree_balanced;

  int32_t selected_key = 0;
  int has_selected_key =
      weight_balanced_select_key_at_position(root, seed & 0x7u, &selected_key);

  result += (uint32_t)selected_key + (uint32_t)has_selected_key;
  weight_balanced_free_tree(root);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
