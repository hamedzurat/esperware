// @esw loop signed array char libc struct
#include <stdint.h>
#include <stdlib.h>

#define MIN_DEGREE 3u
#define MAX_KEY_COUNT 5u
#define MAX_CHILD_COUNT 6u
#define KEY_COUNT 64u
#define KEY_STRIDE 37u
#define KEY_RANGE 101

typedef struct BTreeNode {
  int32_t keys[MAX_KEY_COUNT];
  struct BTreeNode *children[MAX_CHILD_COUNT];
  uint32_t count;
  uint8_t is_leaf;
} BTreeNode;

/*
 * Allocates an empty node, marked as a leaf or an internal node.
 * Returns the new node, or NULL if allocation fails.
 */
static BTreeNode *create_b_tree_node(uint8_t is_leaf) {
  BTreeNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->count = 0u;
  node->is_leaf = is_leaf;
  for (uint32_t i = 0u; i < MAX_CHILD_COUNT; ++i) {
    node->children[i] = NULL;
  }

  return node;
}

/*
 * Splits the full child at index, moving its median key up into the parent.
 * Returns nothing.
 */
static void split_full_child(BTreeNode *parent, uint32_t index) {
  BTreeNode *full_child = parent->children[index];
  BTreeNode *new_sibling = create_b_tree_node(full_child->is_leaf);
  if (new_sibling == NULL) {
    return;
  }

  new_sibling->count = 2u;
  new_sibling->keys[0] = full_child->keys[3];
  new_sibling->keys[1] = full_child->keys[4];
  if (!full_child->is_leaf) {
    for (uint32_t j = 0u; j < MIN_DEGREE; ++j) {
      new_sibling->children[j] = full_child->children[j + MIN_DEGREE];
    }
  }

  full_child->count = 2u;
  for (uint32_t j = parent->count; j > index; --j) {
    parent->children[j + 1u] = parent->children[j];
  }

  parent->children[index + 1u] = new_sibling;
  for (uint32_t j = parent->count; j > index; --j) {
    parent->keys[j] = parent->keys[j - 1u];
  }

  parent->keys[index] = full_child->keys[2];
  parent->count += 1u;
}

/*
 * Inserts a key into a node that is known not to be full, splitting full
 * children on the way down. Returns nothing. A duplicate key is ignored.
 */
static void insert_key_into_nonfull_node(BTreeNode *node, int32_t key) {
  while (!node->is_leaf) {
    uint32_t i = node->count;
    while (i > 0u && key < node->keys[i - 1u]) {
      --i;
    }

    if (i > 0u && key == node->keys[i - 1u]) {
      return;
    }

    if (node->children[i]->count == MAX_KEY_COUNT) {
      split_full_child(node, i);
      if (key == node->keys[i]) {
        return;
      }

      if (key > node->keys[i]) {
        ++i;
      }
    }

    node = node->children[i];
  }

  uint32_t i = node->count;
  while (i > 0u && key < node->keys[i - 1u]) {
    --i;
  }

  if (i > 0u && key == node->keys[i - 1u]) {
    return;
  }

  for (uint32_t j = node->count; j > i; --j) {
    node->keys[j] = node->keys[j - 1u];
  }

  node->keys[i] = key;
  node->count += 1u;
}

/*
 * Inserts a key into the tree, growing it at the top when the root is full.
 * Returns the new root, or NULL if allocation fails for an empty tree.
 */
BTreeNode *insert_key_into_b_tree(BTreeNode *root, int32_t key) {
  if (root == NULL) {
    root = create_b_tree_node(1u);
    if (root == NULL) {
      return NULL;
    }

    root->keys[0] = key;
    root->count = 1u;
    return root;
  }

  if (root->count == MAX_KEY_COUNT) {
    BTreeNode *new_root = create_b_tree_node(0u);
    if (new_root == NULL) {
      return root;
    }

    new_root->children[0] = root;
    split_full_child(new_root, 0u);
    insert_key_into_nonfull_node(new_root, key);
    return new_root;
  }

  insert_key_into_nonfull_node(root, key);
  return root;
}

/*
 * Searches for a key with a loop, following one child per level.
 * Returns 1 if the key is in the tree, otherwise 0.
 */
int contains_key_iteratively(const BTreeNode *node, int32_t key) {
  while (node != NULL) {
    uint32_t i = 0u;
    while (i < node->count && key > node->keys[i]) {
      ++i;
    }

    if (i < node->count && key == node->keys[i]) {
      return 1;
    }

    if (node->is_leaf) {
      return 0;
    }

    node = node->children[i];
  }

  return 0;
}

/*
 * Counts the levels from the root down the leftmost path.
 * Returns the tree height, or 0 for an empty tree.
 */
uint32_t compute_b_tree_height(const BTreeNode *node) {
  uint32_t height = 0u;
  while (node != NULL) {
    height += 1u;
    node = node->is_leaf ? NULL : node->children[0];
  }

  return height;
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_b_tree(BTreeNode *node) {
  if (node == NULL) {
    return;
  }

  if (!node->is_leaf) {
    for (uint32_t i = 0u; i <= node->count; ++i) {
      free_b_tree(node->children[i]);
    }
  }

  free(node);
}

/*
 * Builds a B-tree from generated keys and searches it at a fixed stride.
 * Returns an exit code derived from the hit count, height and root key count.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  BTreeNode *root = NULL;
  for (uint32_t i = 0u; i < KEY_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_STRIDE + seed) % KEY_RANGE);
    root = insert_key_into_b_tree(root, key);
  }

  int hit_count = 0;
  for (int32_t probe_key = 0; probe_key < KEY_RANGE; probe_key += 5) {
    hit_count += contains_key_iteratively(root, probe_key);
  }

  uint32_t height = compute_b_tree_height(root);
  uint32_t checksum =
      (uint32_t)hit_count + height + (root != NULL ? root->count : 0u);
  free_b_tree(root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
