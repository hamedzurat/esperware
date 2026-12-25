// @esw loop signed array libc char enum struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define MAX_PATH_DEPTH 64
#define KEY_COUNT 48
#define KEY_MULTIPLIER 37u
#define KEY_MODULUS 61u
#define EXIT_CODE_MASK 0x7f

enum NodeColor { NODE_COLOR_RED, NODE_COLOR_BLACK };

struct RedBlackNode {
  int32_t key;
  enum NodeColor color;
  struct RedBlackNode *left;
  struct RedBlackNode *right;
};

/*
 * Allocates a red node with the given key and no children.
 * Returns the new node, or NULL if allocation fails.
 */
static struct RedBlackNode *create_red_black_node(int32_t key) {
  struct RedBlackNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->color = NODE_COLOR_RED;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Returns 1 if node is non-NULL and red, otherwise 0.
 */
static int is_node_red(const struct RedBlackNode *node) {
  return node != NULL && node->color == NODE_COLOR_RED;
}

/*
 * Rotates away a red-red violation below a black node, if there is one.
 * Returns the root of the rebalanced subtree.
 */
static struct RedBlackNode *rebalance_node(struct RedBlackNode *node) {
  if (node->color != NODE_COLOR_BLACK) {
    return node;
  }

  if (is_node_red(node->left) && is_node_red(node->left->left)) {
    struct RedBlackNode *child_node = node->left;

    node->left = child_node->right;
    child_node->right = node;
    child_node->left->color = NODE_COLOR_BLACK;
    child_node->color = NODE_COLOR_RED;
    node->color = NODE_COLOR_BLACK;
    return child_node;
  }

  if (is_node_red(node->left) && is_node_red(node->left->right)) {
    struct RedBlackNode *child_node = node->left;
    struct RedBlackNode *grandchild_node = child_node->right;

    child_node->right = grandchild_node->left;
    node->left = grandchild_node->right;
    grandchild_node->left = child_node;
    grandchild_node->right = node;
    grandchild_node->color = NODE_COLOR_RED;
    child_node->color = NODE_COLOR_BLACK;
    node->color = NODE_COLOR_BLACK;
    return grandchild_node;
  }

  if (is_node_red(node->right) && is_node_red(node->right->right)) {
    struct RedBlackNode *child_node = node->right;

    node->right = child_node->left;
    child_node->left = node;
    child_node->right->color = NODE_COLOR_BLACK;
    child_node->color = NODE_COLOR_RED;
    node->color = NODE_COLOR_BLACK;
    return child_node;
  }

  if (is_node_red(node->right) && is_node_red(node->right->left)) {
    struct RedBlackNode *child_node = node->right;
    struct RedBlackNode *grandchild_node = child_node->left;

    child_node->left = grandchild_node->right;
    node->right = grandchild_node->left;
    grandchild_node->left = node;
    grandchild_node->right = child_node;
    grandchild_node->color = NODE_COLOR_RED;
    child_node->color = NODE_COLOR_BLACK;
    node->color = NODE_COLOR_BLACK;
    return grandchild_node;
  }

  return node;
}

/*
 * Inserts key recursively below node and rebalances on the way back up.
 * Returns the root of the updated subtree, or NULL if allocation fails.
 */
static struct RedBlackNode *insert_into_subtree(struct RedBlackNode *node,
                                                int32_t key) {
  if (node == NULL) {
    return create_red_black_node(key);
  }

  if (key == node->key) {
    return node;
  }

  if (key < node->key) {
    struct RedBlackNode *child = insert_into_subtree(node->left, key);

    if (child == NULL) {
      return NULL;
    }

    node->left = child;
  } else {
    struct RedBlackNode *child = insert_into_subtree(node->right, key);

    if (child == NULL) {
      return NULL;
    }

    node->right = child;
  }

  return rebalance_node(node);
}

/*
 * Inserts key recursively and colors the new root black.
 * Returns the new root, or NULL if allocation fails.
 */
struct RedBlackNode *insert_key_recursive(struct RedBlackNode *root,
                                          int32_t key) {
  struct RedBlackNode *next_root = insert_into_subtree(root, key);

  if (next_root != NULL) {
    next_root->color = NODE_COLOR_BLACK;
  }

  return next_root;
}

/*
 * Inserts key without recursion, rebalancing along the recorded path.
 * Returns the new root, the unchanged root if key already exists, or NULL if
 * allocation fails.
 */
struct RedBlackNode *insert_key_iterative(struct RedBlackNode *root,
                                          int32_t key) {
  struct RedBlackNode *path[MAX_PATH_DEPTH];
  size_t path_depth = 0;
  struct RedBlackNode *current_node = root;

  // The path is bounded by the node count; MAX_PATH_DEPTH covers the keys main
  // inserts.
  while (current_node != NULL && current_node->key != key) {
    path[path_depth++] = current_node;
    current_node =
        key < current_node->key ? current_node->left : current_node->right;
  }

  if (current_node != NULL) {
    return root;
  }

  struct RedBlackNode *subtree_root = create_red_black_node(key);

  if (subtree_root == NULL) {
    return NULL;
  }

  while (path_depth > 0) {
    struct RedBlackNode *parent_node = path[--path_depth];

    if (key < parent_node->key) {
      parent_node->left = subtree_root;
    } else {
      parent_node->right = subtree_root;
    }

    subtree_root = rebalance_node(parent_node);
  }

  subtree_root->color = NODE_COLOR_BLACK;
  return subtree_root;
}

/*
 * Returns the node holding key in the tree rooted at node, or NULL if it is
 * absent.
 */
static const struct RedBlackNode *
find_node_recursive(const struct RedBlackNode *node, int32_t key) {
  if (node == NULL || node->key == key) {
    return node;
  }

  if (key < node->key) {
    return find_node_recursive(node->left, key);
  }

  return find_node_recursive(node->right, key);
}

/*
 * Returns the node holding key in the tree rooted at node, or NULL if it is
 * absent.
 */
static const struct RedBlackNode *
find_node_iterative(const struct RedBlackNode *node, int32_t key) {
  while (node != NULL && node->key != key) {
    node = key < node->key ? node->left : node->right;
  }

  return node;
}

/*
 * Returns the black height of the subtree at node, or -1 if a red-black rule is
 * broken.
 */
static int32_t compute_black_height(const struct RedBlackNode *node) {
  if (node == NULL) {
    return 1;
  }

  if (node->color == NODE_COLOR_RED &&
      (is_node_red(node->left) || is_node_red(node->right))) {
    return -1;
  }

  int32_t left_height = compute_black_height(node->left);
  int32_t right_height = compute_black_height(node->right);

  if (left_height < 0 || right_height < 0 || left_height != right_height) {
    return -1;
  }

  return left_height + (node->color == NODE_COLOR_BLACK ? 1 : 0);
}

/*
 * Frees every node in the tree rooted at node.
 */
static void free_red_black_tree(struct RedBlackNode *node) {
  if (node == NULL) {
    return;
  }

  free_red_black_tree(node->left);
  free_red_black_tree(node->right);
  free(node);
}

/*
 * Builds one tree recursively and one iteratively from the same keys, checks
 * both, and returns an exit code derived from the results.
 */
int main(int argc, char **argv) {
  unsigned key_base = (unsigned)argc;

  if (argv[0][0]) {
    key_base += (unsigned char)argv[0][0];
  }

  struct RedBlackNode *recursive_root = NULL;
  struct RedBlackNode *iterative_root = NULL;

  for (size_t i = 0; i < KEY_COUNT; ++i) {
    int32_t key =
        (int32_t)(((unsigned)i * KEY_MULTIPLIER + key_base) % KEY_MODULUS);
    struct RedBlackNode *next_root = insert_key_recursive(recursive_root, key);

    if (next_root == NULL) {
      break;
    }

    recursive_root = next_root;
    next_root = insert_key_iterative(iterative_root, key);

    if (next_root == NULL) {
      break;
    }

    iterative_root = next_root;
  }

  int32_t probe_key = (int32_t)(key_base % KEY_MODULUS);
  const struct RedBlackNode *recursive_found_node =
      find_node_recursive(recursive_root, probe_key);
  const struct RedBlackNode *iterative_found_node =
      find_node_iterative(iterative_root, probe_key + 1);
  int32_t recursive_black_height = compute_black_height(recursive_root);
  int32_t iterative_black_height = compute_black_height(iterative_root);

  int32_t recursive_found_key =
      recursive_found_node != NULL ? recursive_found_node->key : 0;
  int32_t iterative_found_key =
      iterative_found_node != NULL ? iterative_found_node->key : 0;
  int result = recursive_found_key + iterative_found_key;

  result += (recursive_black_height > 0) + (iterative_black_height > 0) +
            (argv[0][0] == 0);

  free_red_black_tree(recursive_root);
  free_red_black_tree(iterative_root);
  return result & EXIT_CODE_MASK;
}
