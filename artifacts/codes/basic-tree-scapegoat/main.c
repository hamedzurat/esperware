// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define MAX_PATH_LENGTH 64u
#define MAX_BALANCED_DEPTH 38u
#define BALANCE_NUMERATOR 2u
#define BALANCE_DENOMINATOR 3u
#define KEY_COUNT 48u
#define KEY_MULTIPLIER 29u
#define KEY_MODULUS 89
#define KEY_LOOKUP_STRIDE 5
#define EXIT_CODE_MASK 0x7fu

typedef struct ScapegoatNode {
  int32_t key;
  struct ScapegoatNode *left;
  struct ScapegoatNode *right;
} ScapegoatNode;

typedef struct ScapegoatTree {
  ScapegoatNode *root;
  uint32_t node_count;
} ScapegoatTree;

/*
 * Allocates a leaf node holding key.
 * Returns the new node, or NULL if allocation fails.
 */
static ScapegoatNode *create_node(int32_t key) {
  ScapegoatNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Returns the number of nodes in the subtree rooted at node.
 */
static uint32_t compute_subtree_size(const ScapegoatNode *node) {
  if (node == NULL) {
    return 0u;
  }

  return 1u + compute_subtree_size(node->left) +
         compute_subtree_size(node->right);
}

/*
 * Returns 1 if a node at depth is too deep for a subtree of node_count nodes,
 * otherwise 0.
 */
static int is_depth_too_deep(uint32_t depth, uint32_t node_count) {
  if (depth > MAX_BALANCED_DEPTH) {
    return 1;
  }

  uint64_t three_power_depth = 1u;
  uint64_t scaled_node_count = (uint64_t)node_count;

  for (uint32_t i = 0u; i < depth; ++i) {
    three_power_depth *= BALANCE_DENOMINATOR;
    scaled_node_count *= BALANCE_NUMERATOR;
  }

  return three_power_depth > scaled_node_count;
}

/*
 * Writes the nodes of the subtree rooted at node into output in key order,
 * starting at output_index. Returns the index just past the last node written.
 */
static uint32_t flatten_subtree_inorder(ScapegoatNode *node,
                                        ScapegoatNode **output,
                                        uint32_t output_index) {
  if (node == NULL) {
    return output_index;
  }

  output_index = flatten_subtree_inorder(node->left, output, output_index);
  output[output_index++] = node;
  return flatten_subtree_inorder(node->right, output, output_index);
}

/*
 * Links the sorted nodes in [low_index, high_index) into a balanced subtree.
 * Returns the root of the subtree, or NULL if the range is empty.
 */
static ScapegoatNode *build_balanced_subtree(ScapegoatNode **sorted_nodes,
                                             uint32_t low_index,
                                             uint32_t high_index) {
  if (low_index >= high_index) {
    return NULL;
  }

  uint32_t middle_index = low_index + (high_index - low_index) / 2u;
  ScapegoatNode *root = sorted_nodes[middle_index];

  root->left = build_balanced_subtree(sorted_nodes, low_index, middle_index);
  root->right =
      build_balanced_subtree(sorted_nodes, middle_index + 1u, high_index);
  return root;
}

/*
 * Rebuilds the subtree rooted at node as a perfectly balanced subtree of
 * node_count nodes. Returns the new subtree root, or node if the scratch buffer
 * cannot be allocated.
 */
static ScapegoatNode *rebuild_subtree(ScapegoatNode *node,
                                      uint32_t node_count) {
  ScapegoatNode **node_buffer =
      malloc((size_t)node_count * sizeof *node_buffer);

  if (node_buffer == NULL) {
    return node;
  }

  uint32_t filled_count = flatten_subtree_inorder(node, node_buffer, 0u);
  ScapegoatNode *rebuilt_node =
      build_balanced_subtree(node_buffer, 0u, filled_count);

  free(node_buffer);
  return rebuilt_node;
}

/*
 * Walks the insert path from the bottom up and rebuilds the first subtree that
 * is too unbalanced.
 */
static void rebalance_insert_path(ScapegoatTree *tree, ScapegoatNode **path,
                                  uint32_t depth) {
  uint32_t child_subtree_size = 1u;

  for (uint32_t i = depth; i > 0u; --i) {
    ScapegoatNode *parent_node = path[i - 1u];
    ScapegoatNode *child_node = path[i];
    ScapegoatNode *sibling_node = parent_node->left == child_node
                                      ? parent_node->right
                                      : parent_node->left;
    uint32_t parent_subtree_size =
        1u + child_subtree_size + compute_subtree_size(sibling_node);

    if (BALANCE_DENOMINATOR * child_subtree_size >
        BALANCE_NUMERATOR * parent_subtree_size) {
      ScapegoatNode *rebuilt_node =
          rebuild_subtree(parent_node, parent_subtree_size);

      if (i == 1u) {
        tree->root = rebuilt_node;
      } else {
        ScapegoatNode *grandparent_node = path[i - 2u];

        if (grandparent_node->left == parent_node) {
          grandparent_node->left = rebuilt_node;
        } else {
          grandparent_node->right = rebuilt_node;
        }
      }

      return;
    }

    child_subtree_size = parent_subtree_size;
  }
}

/*
 * Inserts key into the tree and rebuilds a subtree if the insert path is too
 * deep. Does nothing if key is already present, the path is full, or allocation
 * fails.
 */
void insert_key(ScapegoatTree *tree, int32_t key) {
  ScapegoatNode *path[MAX_PATH_LENGTH];
  uint32_t depth = 0u;
  ScapegoatNode *current_node = tree->root;
  ScapegoatNode *parent_node = NULL;

  while (current_node != NULL && depth < MAX_PATH_LENGTH - 1u) {
    path[depth++] = current_node;
    parent_node = current_node;

    if (key < current_node->key) {
      current_node = current_node->left;
    } else if (key > current_node->key) {
      current_node = current_node->right;
    } else {
      return;
    }
  }

  if (current_node != NULL) {
    return;
  }

  ScapegoatNode *added_node = create_node(key);

  if (added_node == NULL) {
    return;
  }

  if (parent_node == NULL) {
    tree->root = added_node;
    tree->node_count = 1u;
    return;
  }

  if (key < parent_node->key) {
    parent_node->left = added_node;
  } else {
    parent_node->right = added_node;
  }

  path[depth] = added_node;
  tree->node_count += 1u;

  if (is_depth_too_deep(depth, tree->node_count)) {
    rebalance_insert_path(tree, path, depth);
  }
}

/*
 * Returns 1 if key is in the tree rooted at node, otherwise 0.
 */
int contains_key_iterative(const ScapegoatNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Returns the height of the subtree rooted at node, where an empty subtree has
 * height 0.
 */
uint32_t compute_height(const ScapegoatNode *node) {
  if (node == NULL) {
    return 0u;
  }

  uint32_t left_height = compute_height(node->left);
  uint32_t right_height = compute_height(node->right);

  return 1u + (left_height > right_height ? left_height : right_height);
}

/*
 * Frees every node in the tree rooted at node.
 */
void free_tree(ScapegoatNode *node) {
  if (node == NULL) {
    return;
  }

  free_tree(node->left);
  free_tree(node->right);
  free(node);
}

/*
 * Inserts generated keys, looks up every fifth key, and returns an exit code
 * derived from the node count, the height and the hit count.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  ScapegoatTree tree = {NULL, 0u};

  for (uint32_t i = 0u; i < KEY_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_MULTIPLIER + seed) % KEY_MODULUS);

    insert_key(&tree, key);
  }

  int hit_count = 0;

  for (int32_t k = 0; k < KEY_MODULUS; k += KEY_LOOKUP_STRIDE) {
    hit_count += contains_key_iterative(tree.root, k);
  }

  uint32_t height = compute_height(tree.root);
  uint32_t result = tree.node_count + height + (uint32_t)hit_count;

  free_tree(tree.root);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
