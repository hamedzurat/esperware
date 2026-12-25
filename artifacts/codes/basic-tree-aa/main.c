// @esw loop signed array char libc struct
#include <stdint.h>
#include <stdlib.h>

#define KEY_COUNT 64u
#define KEY_STRIDE 37u
#define KEY_RANGE 101

typedef struct AaNode {
  int32_t key;
  uint32_t level;
  struct AaNode *left;
  struct AaNode *right;
} AaNode;

/*
 * Allocates a leaf node holding the key, with level 1.
 * Returns the new node, or NULL if allocation fails.
 */
AaNode *create_aa_node(int32_t key) {
  AaNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->level = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Removes a left horizontal link by rotating it right.
 * Returns the new subtree root.
 */
AaNode *skew_aa_node(AaNode *node) {
  if (node == NULL) {
    return NULL;
  }

  AaNode *left = node->left;
  if (left == NULL || left->level != node->level) {
    return node;
  }

  node->left = left->right;
  left->right = node;
  return left;
}

/*
 * Removes two consecutive right horizontal links by rotating left and raising
 * the level. Returns the new subtree root.
 */
AaNode *split_aa_node(AaNode *node) {
  if (node == NULL) {
    return NULL;
  }

  AaNode *right = node->right;
  if (right == NULL || right->right == NULL ||
      right->right->level != node->level) {
    return node;
  }

  node->right = right->left;
  right->left = node;
  right->level += 1u;
  return right;
}

/*
 * Inserts a key recursively, rebalancing each node on the way back up.
 * Returns the new subtree root. A duplicate key leaves the tree unchanged.
 */
AaNode *insert_key_into_aa_tree(AaNode *node, int32_t key) {
  if (node == NULL) {
    return create_aa_node(key);
  }

  if (key < node->key) {
    AaNode *child = insert_key_into_aa_tree(node->left, key);
    if (child != NULL) {
      node->left = child;
    }
  } else if (key > node->key) {
    AaNode *child = insert_key_into_aa_tree(node->right, key);
    if (child != NULL) {
      node->right = child;
    }
  } else {
    return node;
  }

  node = skew_aa_node(node);
  return split_aa_node(node);
}

/*
 * Searches for a key with a loop.
 * Returns 1 if the key is in the tree, otherwise 0.
 */
int contains_key_iteratively(const AaNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Searches for a key by recursion.
 * Returns 1 if the key is in the tree, otherwise 0.
 */
int contains_key_recursively(const AaNode *node, int32_t key) {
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
 * Finds the greatest key that is less than or equal to limit_key by walking
 * down from the root. Stores the key in found_key and returns 1 if one exists,
 * otherwise 0.
 */
int find_greatest_key_at_most(const AaNode *node, int32_t limit_key,
                              int32_t *found_key) {
  int has_candidate = 0;
  while (node != NULL) {
    if (node->key <= limit_key) {
      *found_key = node->key;
      has_candidate = 1;
      node = node->right;
    } else {
      node = node->left;
    }
  }

  return has_candidate;
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_aa_tree_postorder(AaNode *node) {
  if (node == NULL) {
    return;
  }

  free_aa_tree_postorder(node->left);
  free_aa_tree_postorder(node->right);
  free(node);
}

/*
 * Builds an AA tree from generated keys and checks it with both search methods.
 * Returns an exit code derived from the search hits and the root fields.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  AaNode *root = NULL;
  for (uint32_t i = 0; i < KEY_COUNT; ++i) {
    uint32_t key = (i * KEY_STRIDE + seed) % KEY_RANGE;
    root = insert_key_into_aa_tree(root, (int32_t)key);
  }

  root = skew_aa_node(root);
  root = split_aa_node(root);

  int iterative_hit_count = 0;
  int recursive_hit_count = 0;
  for (int32_t probe_key = 0; probe_key < KEY_RANGE; ++probe_key) {
    iterative_hit_count += contains_key_iteratively(root, probe_key);
    recursive_hit_count += contains_key_recursively(root, probe_key);
  }

  uint32_t root_level = root != NULL ? root->level : 0u;
  uint32_t root_key = root != NULL ? (uint32_t)root->key : 0u;
  uint32_t checksum = (uint32_t)iterative_hit_count * 3u +
                      (uint32_t)recursive_hit_count + root_level + root_key;

  int32_t floor_key = -1;
  int has_floor_key =
      find_greatest_key_at_most(root, (int32_t)(seed % KEY_RANGE), &floor_key);
  checksum += (uint32_t)has_floor_key + (uint32_t)floor_key;

  free_aa_tree_postorder(root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
