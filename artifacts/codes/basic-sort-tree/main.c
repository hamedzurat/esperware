// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define TREE_CAPACITY 64
#define NO_NODE SIZE_MAX
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

typedef struct Node {
  int32_t value;
  struct Node *left;
  struct Node *right;
} Node;

typedef struct {
  int32_t value;
  size_t left;
  size_t right;
  size_t parent;
} PoolNode;

/*
 * Allocates a leaf node holding value.
 * Returns the node, or NULL if allocation fails.
 */
Node *bst_node_create(int32_t value) {
  Node *node = malloc(sizeof *node);
  if (node != NULL) {
    node->value = value;
    node->left = NULL;
    node->right = NULL;
  }

  return node;
}

/*
 * Frees the subtree rooted at node.
 * Returns nothing.
 */
void bst_free(Node *node) {
  if (node == NULL) {
    return;
  }

  bst_free(node->left);
  bst_free(node->right);
  free(node);
}

/*
 * Inserts value into the subtree behind link, allocating a node where the link
 * is empty. Returns 1 on success, or 0 if allocation fails.
 */
int bst_insert_recursive(Node **link, int32_t value) {
  if (*link == NULL) {
    *link = bst_node_create(value);
    return *link != NULL;
  }

  if (value < (*link)->value) {
    return bst_insert_recursive(&(*link)->left, value);
  }

  return bst_insert_recursive(&(*link)->right, value);
}

/*
 * Writes the subtree's values in order into values, starting at index.
 * Returns the index just past the last value written.
 */
size_t bst_emit_recursive(const Node *node, int32_t *values, size_t index) {
  if (node == NULL) {
    return index;
  }

  index = bst_emit_recursive(node->left, values, index);
  values[index++] = node->value;
  return bst_emit_recursive(node->right, values, index);
}

/*
 * Sorts values by inserting them into a recursive binary search tree and
 * emitting it in order. Returns 1 on success, or 0 if a node allocation fails.
 */
int tree_sort_recursive(int32_t *values, size_t value_count) {
  Node *root = NULL;
  for (size_t i = 0; i < value_count; ++i) {
    if (!bst_insert_recursive(&root, values[i])) {
      bst_free(root);
      return 0;
    }
  }

  (void)bst_emit_recursive(root, values, 0);
  bst_free(root);
  return 1;
}

/*
 * Writes the tree's values in order into values with an explicit stack, freeing
 * each node once emitted. Requires at most TREE_CAPACITY nodes. Returns
 * nothing.
 */
void bst_drain_with_stack(Node *node, int32_t *values) {
  Node *stack[TREE_CAPACITY];
  size_t depth = 0;
  size_t index = 0;
  while (node != NULL || depth > 0) {
    while (node != NULL) {
      stack[depth++] = node;
      node = node->left;
    }

    node = stack[--depth];
    values[index++] = node->value;
    Node *right = node->right;
    free(node);
    node = right;
  }
}

/*
 * Sorts values by inserting them iteratively into a binary search tree, then
 * draining it in order. Returns 1 on success, or 0 if the count exceeds
 * TREE_CAPACITY or allocation fails.
 */
int tree_sort_iterative(int32_t *values, size_t value_count) {
  Node *root = NULL;
  if (value_count > TREE_CAPACITY) {
    return 0;
  }

  for (size_t i = 0; i < value_count; ++i) {
    Node **link = &root;
    while (*link != NULL) {
      link = values[i] < (*link)->value ? &(*link)->left : &(*link)->right;
    }

    *link = bst_node_create(values[i]);
    if (*link == NULL) {
      bst_free(root);
      return 0;
    }
  }

  bst_drain_with_stack(root, values);
  return 1;
}

/*
 * Follows left links from node_index in the pool.
 * Returns the index of the leftmost node.
 */
size_t pool_leftmost(const PoolNode *pool, size_t node_index) {
  while (pool[node_index].left != NO_NODE) {
    node_index = pool[node_index].left;
  }

  return node_index;
}

/*
 * Finds the in-order successor of node_index in the pool.
 * Returns the successor index, or NO_NODE when there is none.
 */
size_t pool_successor(const PoolNode *pool, size_t node_index) {
  if (pool[node_index].right != NO_NODE) {
    return pool_leftmost(pool, pool[node_index].right);
  }

  size_t parent_index = pool[node_index].parent;
  while (parent_index != NO_NODE && pool[parent_index].right == node_index) {
    node_index = parent_index;
    parent_index = pool[node_index].parent;
  }

  return parent_index;
}

/*
 * Sorts values by building a binary search tree in an index pool, then writing
 * it out in order. Returns 1 on success or for an empty input, and 0 if the
 * count exceeds TREE_CAPACITY.
 */
int tree_sort_index_pool(int32_t *values, size_t value_count) {
  PoolNode pool[TREE_CAPACITY];
  if (value_count == 0 || value_count > TREE_CAPACITY) {
    return value_count == 0;
  }

  pool[0] = (PoolNode){values[0], NO_NODE, NO_NODE, NO_NODE};
  for (size_t i = 1; i < value_count; ++i) {
    size_t parent_index = 0;
    size_t *child_link = NULL;
    for (;;) {
      child_link = values[i] < pool[parent_index].value
                       ? &pool[parent_index].left
                       : &pool[parent_index].right;
      if (*child_link == NO_NODE) {
        break;
      }

      parent_index = *child_link;
    }

    pool[i] = (PoolNode){values[i], NO_NODE, NO_NODE, parent_index};
    *child_link = i;
  }

  size_t node_index = pool_leftmost(pool, 0);
  for (size_t i = 0; i < value_count; ++i) {
    values[i] = pool[node_index].value;
    node_index = pool_successor(pool, node_index);
  }

  return 1;
}

/*
 * Runs every tree sort variant on generated values and digests the results.
 * Returns an exit code derived from the success count and the digest.
 */
int main(int argc, char **argv) {
  int32_t recursive_values[TREE_CAPACITY];
  int32_t iterative_values[TREE_CAPACITY];
  int32_t pooled_values[TREE_CAPACITY];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < TREE_CAPACITY; ++i) {
    uint32_t mixed_value = ((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS;
    recursive_values[i] = (int32_t)mixed_value - VALUE_BIAS;
    iterative_values[i] = recursive_values[i];
    pooled_values[i] = recursive_values[i];
  }

  int success_count = tree_sort_recursive(recursive_values, TREE_CAPACITY);
  success_count += tree_sort_iterative(iterative_values, TREE_CAPACITY);
  success_count += tree_sort_index_pool(pooled_values, TREE_CAPACITY);

  uint32_t checksum = (uint32_t)success_count;
  for (size_t i = 0; i < TREE_CAPACITY; ++i) {
    checksum = checksum * DIGEST_MULTIPLIER + (uint32_t)recursive_values[i];
    checksum = checksum * DIGEST_MULTIPLIER + (uint32_t)iterative_values[i];
    checksum = checksum * DIGEST_MULTIPLIER + (uint32_t)pooled_values[i];
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
