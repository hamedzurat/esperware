// @esw loop signed array char libc struct
#include <stdint.h>
#include <stdlib.h>

#define QUEUE_CAPACITY 64u
#define POOL_CAPACITY 32u

typedef struct LeftChildRightSiblingNode {
  int32_t value;
  struct LeftChildRightSiblingNode *first_child;
  struct LeftChildRightSiblingNode *next_sibling;
} LeftChildRightSiblingNode;

/*
 * Allocates a node holding the value, with no child and no sibling.
 * Returns the new node, or NULL if allocation fails.
 */
static LeftChildRightSiblingNode *create_node(int32_t value) {
  LeftChildRightSiblingNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->value = value;
  node->first_child = NULL;
  node->next_sibling = NULL;
  return node;
}

/*
 * Adds a new first child to the parent. The child is freed if the parent is
 * NULL. Returns the new child, or NULL on failure.
 */
LeftChildRightSiblingNode *add_child(LeftChildRightSiblingNode *parent,
                                     int32_t value) {
  LeftChildRightSiblingNode *child = create_node(value);
  if (child == NULL || parent == NULL) {
    free(child);
    return NULL;
  }

  child->next_sibling = parent->first_child;
  parent->first_child = child;
  return child;
}

/*
 * Sums the values of the node, its descendants and its siblings by recursion.
 * Returns the sum.
 */
uint64_t sum_values_recursively(const LeftChildRightSiblingNode *node) {
  if (node == NULL) {
    return 0u;
  }

  return (uint32_t)node->value + sum_values_recursively(node->first_child) +
         sum_values_recursively(node->next_sibling);
}

/*
 * Sums the values breadth-first with a queue of at most QUEUE_CAPACITY nodes.
 * Returns the sum of the values that were queued.
 */
uint64_t sum_values_breadth_first(const LeftChildRightSiblingNode *root) {
  if (root == NULL) {
    return 0u;
  }

  const LeftChildRightSiblingNode *queue[QUEUE_CAPACITY];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  queue[tail++] = root;
  uint64_t sum = 0u;
  while (head < tail) {
    const LeftChildRightSiblingNode *current_node = queue[head++];
    sum += (uint32_t)current_node->value;
    for (const LeftChildRightSiblingNode *child_node =
             current_node->first_child;
         child_node != NULL && tail < QUEUE_CAPACITY;
         child_node = child_node->next_sibling) {
      queue[tail++] = child_node;
    }
  }

  return sum;
}

/*
 * Finds the largest number of children of any node in the tree.
 * Returns the maximum degree.
 */
uint32_t compute_max_degree(const LeftChildRightSiblingNode *node) {
  if (node == NULL) {
    return 0u;
  }

  uint32_t degree = 0u;
  for (const LeftChildRightSiblingNode *child_node = node->first_child;
       child_node != NULL; child_node = child_node->next_sibling) {
    degree += 1u;
  }

  uint32_t child_max = compute_max_degree(node->first_child);
  uint32_t sibling_max = compute_max_degree(node->next_sibling);
  if (child_max > degree) {
    degree = child_max;
  }

  return sibling_max > degree ? sibling_max : degree;
}

/*
 * Computes the number of levels in the tree by recursion.
 * Returns the height, or 0 for an empty tree.
 */
uint32_t compute_tree_height(const LeftChildRightSiblingNode *node) {
  if (node == NULL) {
    return 0u;
  }

  uint32_t child_subtree_height = 1u + compute_tree_height(node->first_child);
  uint32_t sibling_subtree_height = compute_tree_height(node->next_sibling);
  return child_subtree_height > sibling_subtree_height ? child_subtree_height
                                                       : sibling_subtree_height;
}

/*
 * Finds the depth of the first node in pre-order that holds the value. The
 * starting node is at the given depth. Returns the depth, or -1 if no node in
 * the tree holds the value.
 */
int find_depth_of_value(const LeftChildRightSiblingNode *node, int32_t value,
                        int depth) {
  for (const LeftChildRightSiblingNode *current_node = node;
       current_node != NULL; current_node = current_node->next_sibling) {
    if (current_node->value == value) {
      return depth;
    }

    int found_depth =
        find_depth_of_value(current_node->first_child, value, depth + 1);
    if (found_depth >= 0) {
      return found_depth;
    }
  }

  return -1;
}

/*
 * Frees every node in the tree, children and siblings before the node itself.
 * Returns nothing.
 */
void free_tree(LeftChildRightSiblingNode *node) {
  if (node == NULL) {
    return;
  }

  free_tree(node->first_child);
  free_tree(node->next_sibling);
  free(node);
}

/*
 * Builds a tree from generated values, then checks its sums, degree and height.
 * Returns an exit code derived from those results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  LeftChildRightSiblingNode *root = create_node((int32_t)(seed & 0xffu));
  LeftChildRightSiblingNode *pool[POOL_CAPACITY];
  uint32_t count = 0u;
  if (root != NULL) {
    pool[count++] = root;
  }

  for (uint32_t i = 1u; i < POOL_CAPACITY && count > 0u; ++i) {
    LeftChildRightSiblingNode *parent = pool[(i * 7u + seed) % count];
    LeftChildRightSiblingNode *child =
        add_child(parent, (int32_t)(i + (seed & 0x1fu)));
    if (child != NULL) {
      pool[count++] = child;
    }
  }

  uint64_t recursive_sum = sum_values_recursively(root);
  uint64_t breadth_first_sum = sum_values_breadth_first(root);
  uint32_t max_degree = compute_max_degree(root);
  uint32_t height = compute_tree_height(root);
  uint64_t checksum = recursive_sum + breadth_first_sum + max_degree + height;

  int32_t probe_value = (int32_t)(seed & 0x3fu) + 10;
  int probe_depth = find_depth_of_value(root, probe_value, 0);
  checksum += (uint64_t)(probe_depth + 1);

  free_tree(root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
