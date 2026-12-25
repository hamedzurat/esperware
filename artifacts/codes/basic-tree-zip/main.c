// @esw loop signed libc char struct
#include <stdint.h>
#include <stdlib.h>

#define HASH_MULTIPLIER 0x9e3779b1u
#define MAX_RANK 31u
#define KEY_COUNT 64u
#define KEY_RANGE 83
#define KEY_MULTIPLIER 23u
#define DELETE_STEP 7
#define SEARCH_STEP 3
#define EXIT_CODE_MASK 0x7fu

typedef struct ZipTreeNode {
  int32_t key;
  uint32_t rank;
  struct ZipTreeNode *left;
  struct ZipTreeNode *right;
} ZipTreeNode;

/*
 * Returns the rank of key, the number of trailing zero bits in its hash, capped
 * at MAX_RANK.
 */
static uint32_t zip_tree_compute_rank(int32_t key, uint32_t seed) {
  uint32_t hash = ((uint32_t)key * HASH_MULTIPLIER) ^ seed;
  uint32_t rank = 0u;

  while (rank < MAX_RANK && (hash & 1u) == 0u) {
    hash >>= 1u;
    rank += 1u;
  }

  return rank;
}

/*
 * Allocates a node with the given key and rank and no children. Returns the
 * node, or NULL if allocation fails.
 */
static ZipTreeNode *zip_tree_create_node(int32_t key, uint32_t rank) {
  ZipTreeNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->rank = rank;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Inserts new_node into the tree rooted at root, freeing it if its key is
 * already present. Returns the new tree root.
 */
ZipTreeNode *zip_tree_insert(ZipTreeNode *root, ZipTreeNode *new_node) {
  if (root == NULL) {
    return new_node;
  }

  if (new_node == NULL) {
    return root;
  }

  if (new_node->key < root->key) {
    ZipTreeNode *child = zip_tree_insert(root->left, new_node);

    // Unzip: new_node becomes the root of this subtree when the recursion
    // placed it at the top.
    if (child == new_node && new_node->rank >= root->rank) {
      root->left = new_node->right;
      new_node->right = root;
      return new_node;
    }

    root->left = child;
    return root;
  }

  if (new_node->key > root->key) {
    ZipTreeNode *child = zip_tree_insert(root->right, new_node);

    if (child == new_node && new_node->rank > root->rank) {
      root->right = new_node->left;
      new_node->left = root;
      return new_node;
    }

    root->right = child;
    return root;
  }

  free(new_node);
  return root;
}

/*
 * Merges two trees where every key in left comes before every key in right.
 * Returns the merged root.
 */
ZipTreeNode *zip_tree_merge(ZipTreeNode *left, ZipTreeNode *right) {
  if (left == NULL) {
    return right;
  }

  if (right == NULL) {
    return left;
  }

  if (left->rank < right->rank) {
    right->left = zip_tree_merge(left, right->left);
    return right;
  }

  left->right = zip_tree_merge(left->right, right);
  return left;
}

/*
 * Deletes the node holding key from the tree rooted at root. Returns the new
 * tree root.
 */
ZipTreeNode *zip_tree_delete(ZipTreeNode *root, int32_t key) {
  if (root == NULL) {
    return NULL;
  }

  if (key < root->key) {
    root->left = zip_tree_delete(root->left, key);
    return root;
  }

  if (key > root->key) {
    root->right = zip_tree_delete(root->right, key);
    return root;
  }

  ZipTreeNode *merged_subtree = zip_tree_merge(root->left, root->right);

  free(root);
  return merged_subtree;
}

/*
 * Searches the tree for key without recursion. Returns 1 if the key is found,
 * otherwise 0.
 */
int zip_tree_contains(const ZipTreeNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Frees every node in the tree rooted at node.
 */
void zip_tree_free(ZipTreeNode *node) {
  if (node == NULL) {
    return;
  }

  zip_tree_free(node->left);
  zip_tree_free(node->right);
  free(node);
}

/*
 * Inserts generated keys, deletes some of them, and searches for others.
 * Returns an exit code derived from the result.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  ZipTreeNode *root = NULL;

  for (uint32_t i = 0u; i < KEY_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_MULTIPLIER + seed) % KEY_RANGE);
    ZipTreeNode *new_node =
        zip_tree_create_node(key, zip_tree_compute_rank(key, seed));

    root = zip_tree_insert(root, new_node);
  }

  for (int32_t delete_key = 0; delete_key < KEY_RANGE;
       delete_key += DELETE_STEP) {
    root = zip_tree_delete(root, delete_key);
  }

  int hit_count = 0;

  for (int32_t search_key = 0; search_key < KEY_RANGE;
       search_key += SEARCH_STEP) {
    hit_count += zip_tree_contains(root, search_key);
  }

  uint32_t root_rank = root != NULL ? root->rank : 0u;
  uint32_t result = (uint32_t)hit_count + root_rank;

  zip_tree_free(root);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
