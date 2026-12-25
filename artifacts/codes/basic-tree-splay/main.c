// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define NODE_COUNT 16
#define KEY_MULTIPLIER 7u
#define KEY_MODULUS 31u
#define PROBE_OFFSET 5u
#define EXIT_CODE_MASK 0x7fu

struct SplayNode {
  int64_t key;
  struct SplayNode *left;
  struct SplayNode *right;
};

/*
 * Allocates a leaf node holding key.
 * Returns the new node, or NULL if allocation fails.
 */
struct SplayNode *create_node(int64_t key) {
  struct SplayNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Inserts key into the binary search tree rooted at root, ignoring keys already
 * present. Returns the root of the updated tree.
 */
struct SplayNode *insert_key_into_bst(struct SplayNode *root, int64_t key) {
  if (root == NULL) {
    return create_node(key);
  }

  if (key < root->key) {
    root->left = insert_key_into_bst(root->left, key);
  } else if (key > root->key) {
    root->right = insert_key_into_bst(root->right, key);
  }

  return root;
}

/*
 * Rotates the subtree at pivot_node to the right.
 * Returns the new subtree root, which is the former left child.
 */
struct SplayNode *rotate_right(struct SplayNode *pivot_node) {
  struct SplayNode *left_child_node = pivot_node->left;

  pivot_node->left = left_child_node->right;
  left_child_node->right = pivot_node;
  return left_child_node;
}

/*
 * Rotates the subtree at pivot_node to the left.
 * Returns the new subtree root, which is the former right child.
 */
struct SplayNode *rotate_left(struct SplayNode *pivot_node) {
  struct SplayNode *right_child_node = pivot_node->right;

  pivot_node->right = right_child_node->left;
  right_child_node->left = pivot_node;
  return right_child_node;
}

/*
 * Splays key toward the root of the tree using recursive rotations.
 * Returns the new root of the tree.
 */
struct SplayNode *splay_recursive(struct SplayNode *root, int64_t key) {
  if (root == NULL || root->key == key) {
    return root;
  }

  if (key < root->key) {
    if (root->left == NULL) {
      return root;
    }

    if (key < root->left->key) {
      root->left->left = splay_recursive(root->left->left, key);
      root = rotate_right(root);
    } else if (key > root->left->key) {
      root->left->right = splay_recursive(root->left->right, key);

      if (root->left->right != NULL) {
        root->left = rotate_left(root->left);
      }
    }

    return root->left == NULL ? root : rotate_right(root);
  }

  if (root->right == NULL) {
    return root;
  }

  if (key > root->right->key) {
    root->right->right = splay_recursive(root->right->right, key);
    root = rotate_left(root);
  } else if (key < root->right->key) {
    root->right->left = splay_recursive(root->right->left, key);

    if (root->right->left != NULL) {
      root->right = rotate_right(root->right);
    }
  }

  return root->right == NULL ? root : rotate_left(root);
}

/*
 * Splays key toward the root of the tree using top-down pointer relinking.
 * Returns the new root of the tree.
 */
struct SplayNode *splay_topdown(struct SplayNode *tree_root, int64_t key) {
  if (tree_root == NULL) {
    return NULL;
  }

  struct SplayNode header_node = {0, NULL, NULL};
  struct SplayNode *left_tree_max = &header_node;
  struct SplayNode *right_tree_min = &header_node;
  struct SplayNode *current_node = tree_root;

  while (key != current_node->key) {
    if (key < current_node->key) {
      if (current_node->left == NULL) {
        break;
      }

      if (key < current_node->left->key) {
        struct SplayNode *left_child_node = current_node->left;

        current_node->left = left_child_node->right;
        left_child_node->right = current_node;
        current_node = left_child_node;

        if (current_node->left == NULL) {
          break;
        }
      }

      right_tree_min->left = current_node;
      right_tree_min = current_node;
      current_node = current_node->left;
    } else {
      if (current_node->right == NULL) {
        break;
      }

      if (key > current_node->right->key) {
        struct SplayNode *right_child_node = current_node->right;

        current_node->right = right_child_node->left;
        right_child_node->left = current_node;
        current_node = right_child_node;

        if (current_node->right == NULL) {
          break;
        }
      }

      left_tree_max->right = current_node;
      left_tree_max = current_node;
      current_node = current_node->right;
    }
  }

  left_tree_max->right = current_node->left;
  right_tree_min->left = current_node->right;
  current_node->left = header_node.right;
  current_node->right = header_node.left;
  return current_node;
}

/*
 * Returns the sum of every key in the tree rooted at node.
 */
int64_t compute_key_sum(const struct SplayNode *node) {
  if (node == NULL) {
    return 0;
  }

  return node->key + compute_key_sum(node->left) + compute_key_sum(node->right);
}

/*
 * Frees every node in the tree rooted at node.
 */
void free_tree(struct SplayNode *node) {
  if (node == NULL) {
    return;
  }

  free_tree(node->left);
  free_tree(node->right);
  free(node);
}

/*
 * Builds two identical trees, splays each with a different method, and returns
 * an exit code derived from the key sums and the root keys.
 */
int main(int argc, char **argv) {
  struct SplayNode *recursive_root = NULL;
  struct SplayNode *topdown_root = NULL;

  for (size_t i = 0; i < NODE_COUNT; ++i) {
    int64_t key = (int64_t)((i * KEY_MULTIPLIER + (size_t)argc) % KEY_MODULUS);

    recursive_root = insert_key_into_bst(recursive_root, key);
    topdown_root = insert_key_into_bst(topdown_root, key);
  }

  int64_t probe_key = (int64_t)(((size_t)argc + PROBE_OFFSET) % KEY_MODULUS);
  int64_t second_probe_key =
      (int64_t)((size_t)(unsigned char)argv[0][0] % KEY_MODULUS);

  recursive_root = splay_recursive(recursive_root, probe_key);
  topdown_root = splay_topdown(topdown_root, probe_key);
  int64_t recursive_key_sum = compute_key_sum(recursive_root);
  int64_t topdown_key_sum = compute_key_sum(topdown_root);

  recursive_root = splay_recursive(recursive_root, second_probe_key);
  topdown_root = splay_topdown(topdown_root, second_probe_key);

  int64_t final_key_sum =
      compute_key_sum(recursive_root) + compute_key_sum(topdown_root);
  int64_t mixed_value = recursive_key_sum + topdown_key_sum + final_key_sum +
                        recursive_root->key - topdown_root->key;
  int result =
      (int)((uint64_t)mixed_value & EXIT_CODE_MASK) + (argv[0][0] == 0);

  free_tree(recursive_root);
  free_tree(topdown_root);
  return result;
}
