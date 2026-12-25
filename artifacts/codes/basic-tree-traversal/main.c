// @esw loop array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define MAX_NODE_COUNT 64
#define NODE_COUNT 40
#define KEY_STEP 29u
#define SEED_MULTIPLIER 7u
#define KEY_MODULUS 97u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu
#define RANGE_WIDTH 30

typedef struct TreeNode {
  int32_t key;
  struct TreeNode *left;
  struct TreeNode *right;
} TreeNode;

/*
 * Allocates a leaf node holding key. Aborts if allocation fails.
 * Returns the new node.
 */
static TreeNode *create_node(int32_t key) {
  TreeNode *node = malloc(sizeof *node);

  if (node == NULL) {
    abort();
  }

  node->key = key;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Inserts key into the binary search tree rooted at node, placing equal keys on
 * the right. Returns the root of the updated subtree.
 */
TreeNode *insert_key(TreeNode *node, int32_t key) {
  if (node == NULL) {
    return create_node(key);
  }

  if (key < node->key) {
    node->left = insert_key(node->left, key);
  } else {
    node->right = insert_key(node->right, key);
  }

  return node;
}

/*
 * Frees every node in the tree rooted at node.
 */
void free_tree(TreeNode *node) {
  if (node == NULL) {
    return;
  }

  free_tree(node->left);
  free_tree(node->right);
  free(node);
}

/*
 * Writes the keys of the subtree rooted at node to output in preorder, starting
 * at output_index. Returns the index just past the last key written.
 */
size_t collect_preorder_recursive(const TreeNode *node, int32_t *output,
                                  size_t output_index) {
  if (node == NULL) {
    return output_index;
  }

  output[output_index++] = node->key;
  output_index = collect_preorder_recursive(node->left, output, output_index);
  return collect_preorder_recursive(node->right, output, output_index);
}

/*
 * Writes the keys of the subtree rooted at node to output in in-order, starting
 * at output_index. Returns the index just past the last key written.
 */
size_t collect_inorder_recursive(const TreeNode *node, int32_t *output,
                                 size_t output_index) {
  if (node == NULL) {
    return output_index;
  }

  output_index = collect_inorder_recursive(node->left, output, output_index);
  output[output_index++] = node->key;
  return collect_inorder_recursive(node->right, output, output_index);
}

/*
 * Writes the keys of the subtree rooted at node to output in postorder,
 * starting at output_index. Returns the index just past the last key written.
 */
size_t collect_postorder_recursive(const TreeNode *node, int32_t *output,
                                   size_t output_index) {
  if (node == NULL) {
    return output_index;
  }

  output_index = collect_postorder_recursive(node->left, output, output_index);
  output_index = collect_postorder_recursive(node->right, output, output_index);
  output[output_index++] = node->key;
  return output_index;
}

/*
 * Writes the keys of the tree rooted at root to output in in-order, using an
 * explicit stack. Returns the number of keys written.
 */
size_t collect_inorder_iterative(const TreeNode *root, int32_t *output) {
  // Stack depth never exceeds the node count, which is at most MAX_NODE_COUNT
  // in main.
  const TreeNode *node_stack[MAX_NODE_COUNT];
  size_t stack_size = 0;
  size_t output_index = 0;
  const TreeNode *current_node = root;

  while (current_node != NULL || stack_size > 0) {
    while (current_node != NULL) {
      node_stack[stack_size++] = current_node;
      current_node = current_node->left;
    }

    current_node = node_stack[--stack_size];
    output[output_index++] = current_node->key;
    current_node = current_node->right;
  }

  return output_index;
}

/*
 * Writes the keys of the tree rooted at root to output in breadth-first order.
 * Returns the number of keys written.
 */
size_t collect_level_order(const TreeNode *root, int32_t *output) {
  // Each node is enqueued exactly once, so the queue never exceeds
  // MAX_NODE_COUNT entries.
  const TreeNode *node_queue[MAX_NODE_COUNT];
  size_t queue_head = 0;
  size_t queue_tail = 0;
  size_t output_index = 0;

  if (root != NULL) {
    node_queue[queue_tail++] = root;
  }

  while (queue_head < queue_tail) {
    const TreeNode *current_node = node_queue[queue_head++];

    output[output_index++] = current_node->key;

    if (current_node->left != NULL) {
      node_queue[queue_tail++] = current_node->left;
    }

    if (current_node->right != NULL) {
      node_queue[queue_tail++] = current_node->right;
    }
  }

  return output_index;
}

/*
 * Writes the keys from low_key to high_key, inclusive, to output in ascending
 * order, starting at output_index. Skips subtrees that cannot hold such keys.
 * Returns the index just past the last key written.
 */
size_t collect_keys_in_range(const TreeNode *node, int32_t low_key,
                             int32_t high_key, int32_t *output,
                             size_t output_index) {
  if (node == NULL) {
    return output_index;
  }

  if (node->key > low_key) {
    output_index = collect_keys_in_range(node->left, low_key, high_key, output,
                                         output_index);
  }

  if (node->key >= low_key && node->key <= high_key) {
    output[output_index++] = node->key;
  }

  if (node->key <= high_key) {
    output_index = collect_keys_in_range(node->right, low_key, high_key, output,
                                         output_index);
  }

  return output_index;
}

/*
 * Returns the height of the subtree rooted at node, where an empty subtree has
 * height 0.
 */
size_t compute_tree_height(const TreeNode *node) {
  if (node == NULL) {
    return 0;
  }

  size_t left_height = compute_tree_height(node->left);
  size_t right_height = compute_tree_height(node->right);

  return 1 + (left_height > right_height ? left_height : right_height);
}

/*
 * Folds count keys into a 32-bit digest, multiplying by DIGEST_MULTIPLIER at
 * each step. Returns the digest.
 */
uint32_t fold_values(const int32_t *values, size_t count) {
  uint32_t digest = 0;

  for (size_t i = 0; i < count; ++i) {
    digest = digest * DIGEST_MULTIPLIER + (uint32_t)values[i];
  }

  return digest;
}

/*
 * Builds a tree from generated keys, collects it in five orders, folds each
 * order into a mixed digest, and returns an exit code derived from the digest
 * and the tree height.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  TreeNode *root = NULL;

  for (size_t i = 0; i < NODE_COUNT; ++i) {
    uint32_t raw_key = (uint32_t)i * KEY_STEP + seed * SEED_MULTIPLIER;

    root = insert_key(root, (int32_t)(raw_key % KEY_MODULUS));
  }

  int32_t output_keys[MAX_NODE_COUNT];
  uint32_t mixed_digest = 0;

  size_t output_count = collect_preorder_recursive(root, output_keys, 0);
  mixed_digest += fold_values(output_keys, output_count);

  output_count = collect_inorder_recursive(root, output_keys, 0);
  mixed_digest = mixed_digest * 3u + fold_values(output_keys, output_count);

  output_count = collect_postorder_recursive(root, output_keys, 0);
  mixed_digest = mixed_digest * 5u + fold_values(output_keys, output_count);

  output_count = collect_inorder_iterative(root, output_keys);
  mixed_digest = mixed_digest * 7u + fold_values(output_keys, output_count);

  output_count = collect_level_order(root, output_keys);
  mixed_digest = mixed_digest * 11u + fold_values(output_keys, output_count);

  int32_t low_key = (int32_t)(seed % KEY_MODULUS);
  int32_t high_key = low_key + RANGE_WIDTH;
  size_t range_count =
      collect_keys_in_range(root, low_key, high_key, output_keys, 0);
  uint32_t range_digest = fold_values(output_keys, range_count);

  size_t height = compute_tree_height(root);

  free_tree(root);
  return (int)((mixed_digest + (uint32_t)height + seed + range_digest) &
               EXIT_CODE_MASK);
}
