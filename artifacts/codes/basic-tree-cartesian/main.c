// @esw loop signed array char libc struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define MAX_VALUE_COUNT 64u
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u

typedef struct CartesianTreeNode {
  int32_t value;
  struct CartesianTreeNode *left;
  struct CartesianTreeNode *right;
} CartesianTreeNode;

/*
 * Allocates a node holding the value, with no children.
 * Returns the new node, or NULL if allocation fails.
 */
static CartesianTreeNode *create_cartesian_node(int32_t value) {
  CartesianTreeNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->value = value;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Builds a Cartesian tree from the values with a stack, in one pass.
 * Returns the root, or NULL if the input is empty or allocation fails.
 */
CartesianTreeNode *build_cartesian_tree_linearly(const int32_t *values,
                                                 size_t count) {
  CartesianTreeNode *stack[MAX_VALUE_COUNT];
  size_t stack_size = 0u;
  for (size_t i = 0u; i < count && i < MAX_VALUE_COUNT; ++i) {
    CartesianTreeNode *node = create_cartesian_node(values[i]);
    if (node == NULL) {
      return stack_size > 0u ? stack[0] : NULL;
    }

    CartesianTreeNode *last_popped_node = NULL;
    while (stack_size > 0u && stack[stack_size - 1u]->value > node->value) {
      last_popped_node = stack[--stack_size];
    }

    node->left = last_popped_node;
    if (stack_size > 0u) {
      stack[stack_size - 1u]->right = node;
    }

    stack[stack_size++] = node;
  }

  return stack_size > 0u ? stack[0] : NULL;
}

/*
 * Checks that every parent is less than or equal to its children.
 * Returns 1 if the min-heap order holds, otherwise 0.
 */
int is_min_heap_ordered(const CartesianTreeNode *node) {
  if (node == NULL) {
    return 1;
  }

  if (node->left != NULL && node->left->value < node->value) {
    return 0;
  }

  if (node->right != NULL && node->right->value < node->value) {
    return 0;
  }

  return is_min_heap_ordered(node->left) && is_min_heap_ordered(node->right);
}

/*
 * Checks that an in-order walk of the tree matches the values, one at a time.
 * Returns 1 if every value matches in order, otherwise 0.
 */
int check_inorder_matches_values(const CartesianTreeNode *node,
                                 const int32_t *values, size_t count,
                                 size_t *index) {
  if (node == NULL) {
    return 1;
  }

  if (!check_inorder_matches_values(node->left, values, count, index)) {
    return 0;
  }

  if (*index >= count || node->value != values[*index]) {
    return 0;
  }

  *index += 1u;
  return check_inorder_matches_values(node->right, values, count, index);
}

/*
 * Computes the height of the tree by recursion.
 * Returns the number of levels, or 0 for an empty tree.
 */
uint32_t compute_cartesian_tree_height(const CartesianTreeNode *node) {
  if (node == NULL) {
    return 0u;
  }

  uint32_t left_height = compute_cartesian_tree_height(node->left);
  uint32_t right_height = compute_cartesian_tree_height(node->right);
  return 1u + (left_height > right_height ? left_height : right_height);
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_cartesian_tree(CartesianTreeNode *node) {
  if (node == NULL) {
    return;
  }

  free_cartesian_tree(node->left);
  free_cartesian_tree(node->right);
  free(node);
}

/*
 * Builds a Cartesian tree from generated values and checks its heap order,
 * order and height. Returns an exit code derived from those checks and the root
 * value.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t values[MAX_VALUE_COUNT];
  for (size_t i = 0u; i < MAX_VALUE_COUNT; ++i) {
    values[i] = (int32_t)(((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS);
  }

  CartesianTreeNode *root =
      build_cartesian_tree_linearly(values, MAX_VALUE_COUNT);
  size_t value_index = 0u;
  int is_heap_ordered = is_min_heap_ordered(root);
  int is_order_preserved =
      check_inorder_matches_values(root, values, MAX_VALUE_COUNT, &value_index);
  uint32_t height = compute_cartesian_tree_height(root);
  int32_t min_value = root != NULL ? root->value : 0;

  uint32_t checksum = (uint32_t)is_heap_ordered + (uint32_t)is_order_preserved +
                      height + (uint32_t)min_value;
  free_cartesian_tree(root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
