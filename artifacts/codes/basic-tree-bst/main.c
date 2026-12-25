// @esw loop signed array char libc struct
#include <stdint.h>
#include <stdlib.h>

#define KEY_COUNT 64
#define KEY_STRIDE 37
#define KEY_RANGE 101
#define KEY_BIAS 50

typedef struct BinarySearchTreeNode {
  int32_t key;
  struct BinarySearchTreeNode *left;
  struct BinarySearchTreeNode *right;
} BinarySearchTreeNode;

/*
 * Allocates a leaf node holding the key.
 * Returns the new node, or NULL if allocation fails.
 */
BinarySearchTreeNode *create_node(int32_t key) {
  BinarySearchTreeNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Inserts a key by recursion. A duplicate key leaves the tree unchanged.
 * Returns the subtree root.
 */
BinarySearchTreeNode *insert_key_recursively(BinarySearchTreeNode *node,
                                             int32_t key) {
  if (node == NULL) {
    return create_node(key);
  }

  if (key < node->key) {
    node->left = insert_key_recursively(node->left, key);
  } else if (key > node->key) {
    node->right = insert_key_recursively(node->right, key);
  }

  return node;
}

/*
 * Inserts a key with a loop that walks to the empty child slot. A duplicate key
 * leaves the tree unchanged. Returns the tree root.
 */
BinarySearchTreeNode *insert_key_iteratively(BinarySearchTreeNode *root,
                                             int32_t key) {
  if (root == NULL) {
    return create_node(key);
  }

  BinarySearchTreeNode *current_node = root;
  while (1) {
    if (key == current_node->key) {
      return root;
    }

    BinarySearchTreeNode **child_slot =
        key < current_node->key ? &current_node->left : &current_node->right;
    if (*child_slot == NULL) {
      *child_slot = create_node(key);
      return root;
    }

    current_node = *child_slot;
  }
}

/*
 * Searches for a key by recursion.
 * Returns 1 if the key is in the tree, otherwise 0.
 */
int contains_key_recursively(const BinarySearchTreeNode *node, int32_t key) {
  if (node == NULL) {
    return 0;
  }

  if (key == node->key) {
    return 1;
  }

  return key < node->key ? contains_key_recursively(node->left, key)
                         : contains_key_recursively(node->right, key);
}

/*
 * Searches for a key with a loop.
 * Returns 1 if the key is in the tree, otherwise 0.
 */
int contains_key_iteratively(const BinarySearchTreeNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Finds the smallest key by walking left.
 * Returns the smallest key, or 0 for an empty tree.
 */
int32_t find_min_key_iteratively(const BinarySearchTreeNode *node) {
  if (node == NULL) {
    return 0;
  }

  while (node->left != NULL) {
    node = node->left;
  }

  return node->key;
}

/*
 * Computes the height of the tree by recursion.
 * Returns the number of levels, or 0 for an empty tree.
 */
size_t compute_tree_height(const BinarySearchTreeNode *node) {
  if (node == NULL) {
    return 0;
  }

  size_t left_height = compute_tree_height(node->left);
  size_t right_height = compute_tree_height(node->right);
  return 1 + (left_height > right_height ? left_height : right_height);
}

/*
 * Sums the keys of the subtree by in-order recursion, treating each key as
 * unsigned 32-bit. Returns the sum.
 */
uint64_t sum_keys_in_order(const BinarySearchTreeNode *node) {
  if (node == NULL) {
    return 0;
  }

  return sum_keys_in_order(node->left) + (uint64_t)(uint32_t)node->key +
         sum_keys_in_order(node->right);
}

/*
 * Counts the keys from low_key to high_key inclusive, skipping subtrees that
 * cannot hold them. Returns the number of keys in the range.
 */
size_t count_keys_in_range(const BinarySearchTreeNode *node, int32_t low_key,
                           int32_t high_key) {
  if (node == NULL) {
    return 0;
  }

  size_t count = 0;
  if (node->key > low_key) {
    count += count_keys_in_range(node->left, low_key, high_key);
  }

  if (node->key >= low_key && node->key <= high_key) {
    count += 1;
  }

  if (node->key < high_key) {
    count += count_keys_in_range(node->right, low_key, high_key);
  }

  return count;
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_tree(BinarySearchTreeNode *node) {
  if (node == NULL) {
    return;
  }

  free_tree(node->left);
  free_tree(node->right);
  free(node);
}

/*
 * Builds two trees from the same generated keys, one by recursion and one by
 * iteration. Returns an exit code derived from the sums, height, minimum key
 * and hit count.
 */
int main(int argc, char **argv) {
  BinarySearchTreeNode *recursive_root = NULL;
  BinarySearchTreeNode *iterative_root = NULL;
  for (int i = 0; i < KEY_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_STRIDE + argc) % KEY_RANGE) - KEY_BIAS;
    recursive_root = insert_key_recursively(recursive_root, key);
    iterative_root = insert_key_iteratively(iterative_root, key);
  }

  int32_t probe_key = (int32_t)(unsigned char)argv[0][0] - KEY_BIAS;
  int hit_count = contains_key_recursively(recursive_root, probe_key) +
                  contains_key_iteratively(iterative_root, probe_key) +
                  contains_key_recursively(recursive_root, probe_key + 1) +
                  contains_key_iteratively(iterative_root, probe_key + 1);

  uint64_t checksum =
      sum_keys_in_order(recursive_root) + sum_keys_in_order(iterative_root) +
      (uint64_t)compute_tree_height(recursive_root) +
      (uint64_t)(uint32_t)find_min_key_iteratively(iterative_root) +
      (uint64_t)hit_count;

  checksum +=
      (uint64_t)count_keys_in_range(recursive_root, probe_key, probe_key + 10);
  free_tree(recursive_root);
  free_tree(iterative_root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
