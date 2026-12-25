// @esw loop signed array char libc struct
#include <stdint.h>
#include <stdlib.h>

#define KEY_COUNT 64
#define KEY_STRIDE 37u
#define KEY_RANGE 101u

typedef struct AvlNode {
  int32_t key;
  int height;
  struct AvlNode *left;
  struct AvlNode *right;
} AvlNode;

/*
 * Returns the height of a node, or 0 for NULL.
 */
static int get_node_height(const AvlNode *node) {
  return node == NULL ? 0 : node->height;
}

/*
 * Returns the larger of two integers.
 */
static int max_int(int first, int second) {
  return first > second ? first : second;
}

/*
 * Recomputes a node's height from its children.
 * Returns nothing.
 */
static void update_height(AvlNode *node) {
  node->height =
      max_int(get_node_height(node->left), get_node_height(node->right)) + 1;
}

/*
 * Returns the left height minus the right height of a node.
 */
static int compute_balance_factor(const AvlNode *node) {
  return get_node_height(node->left) - get_node_height(node->right);
}

/*
 * Allocates a leaf node holding the key, with height 1.
 * Returns the new node, or NULL if allocation fails.
 */
static AvlNode *create_avl_node(int32_t key) {
  AvlNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->height = 1;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Rotates a subtree right around its root.
 * Returns the new subtree root.
 */
static AvlNode *rotate_right(AvlNode *old_root) {
  AvlNode *new_root = old_root->left;
  old_root->left = new_root->right;
  new_root->right = old_root;
  update_height(old_root);
  update_height(new_root);
  return new_root;
}

/*
 * Rotates a subtree left around its root.
 * Returns the new subtree root.
 */
static AvlNode *rotate_left(AvlNode *old_root) {
  AvlNode *new_root = old_root->right;
  old_root->right = new_root->left;
  new_root->left = old_root;
  update_height(old_root);
  update_height(new_root);
  return new_root;
}

/*
 * Updates the height of a node and applies the rotations needed to restore
 * balance. Returns the new subtree root.
 */
static AvlNode *rebalance(AvlNode *node) {
  update_height(node);
  int balance = compute_balance_factor(node);
  if (balance > 1 && compute_balance_factor(node->left) >= 0) {
    return rotate_right(node);
  }

  if (balance > 1) {
    node->left = rotate_left(node->left);
    return rotate_right(node);
  }

  if (balance < -1 && compute_balance_factor(node->right) <= 0) {
    return rotate_left(node);
  }

  if (balance < -1) {
    node->right = rotate_right(node->right);
    return rotate_left(node);
  }

  return node;
}

/*
 * Inserts a key recursively and rebalances on the way back up.
 * Returns the new subtree root. A duplicate key leaves the tree unchanged.
 */
AvlNode *insert_key_into_avl_tree(AvlNode *node, int32_t key) {
  if (node == NULL) {
    return create_avl_node(key);
  }

  if (key < node->key) {
    node->left = insert_key_into_avl_tree(node->left, key);
  } else if (key > node->key) {
    node->right = insert_key_into_avl_tree(node->right, key);
  } else {
    return node;
  }

  return rebalance(node);
}

/*
 * Searches for a key with a loop.
 * Returns 1 if the key is in the tree, otherwise 0.
 */
int contains_key_in_avl_tree(const AvlNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Checks heights and balance bottom-up for a subtree.
 * Returns the subtree height, or -1 if any node is invalid.
 */
static int check_subtree_height(const AvlNode *node) {
  if (node == NULL) {
    return 0;
  }

  int left_height = check_subtree_height(node->left);
  int right_height = check_subtree_height(node->right);
  if (left_height < 0 || right_height < 0) {
    return -1;
  }

  int height_difference = left_height - right_height;
  if (height_difference < -1 || height_difference > 1) {
    return -1;
  }

  int expected_height = max_int(left_height, right_height) + 1;
  if (node->height != expected_height) {
    return -1;
  }

  return expected_height;
}

/*
 * Checks whether a tree has correct heights and balance everywhere.
 * Returns 1 if the tree is valid, otherwise 0.
 */
int is_avl_tree_valid(const AvlNode *node) {
  return check_subtree_height(node) >= 0;
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_avl_tree(AvlNode *node) {
  if (node == NULL) {
    return;
  }

  free_avl_tree(node->left);
  free_avl_tree(node->right);
  free(node);
}

/*
 * Builds ascending, descending and scattered AVL trees, then checks them.
 * Returns an exit code derived from the heights, hits and validity.
 */
int main(int argc, char **argv) {
  unsigned seed = (unsigned)argc;
  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  AvlNode *ascending = NULL;
  AvlNode *descending = NULL;
  AvlNode *scattered = NULL;
  for (int32_t i = 0; i < KEY_COUNT; ++i) {
    ascending = insert_key_into_avl_tree(ascending, i);
    descending = insert_key_into_avl_tree(descending, KEY_COUNT - 1 - i);
    scattered = insert_key_into_avl_tree(
        scattered, (int32_t)(((unsigned)i * KEY_STRIDE + seed) % KEY_RANGE));
  }

  int is_valid = is_avl_tree_valid(ascending) &&
                 is_avl_tree_valid(descending) && is_avl_tree_valid(scattered);
  int hit_count =
      contains_key_in_avl_tree(scattered, (int32_t)(seed % KEY_RANGE)) +
      contains_key_in_avl_tree(ascending, 40) +
      contains_key_in_avl_tree(descending, 70);
  int exit_code = (ascending->height + descending->height + scattered->height +
                   hit_count + is_valid) &
                  0x7f;

  free_avl_tree(ascending);
  free_avl_tree(descending);
  free_avl_tree(scattered);
  return exit_code + (argv[0][0] == 0);
}
