// @esw loop signed array char libc enum struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum { LEFT, RIGHT };

enum { TREE_CAPACITY = 64 };

#define KEY_STRIDE 37u
#define KEY_RANGE 97u
#define HASH_MULTIPLIER 31u

typedef struct Node {
  uint32_t key;
  struct Node *child[2];
} Node;

/*
 * Allocates a node with the given key and no children.
 * Returns the new node, or NULL if allocation fails.
 */
Node *create_node(uint32_t key) {
  Node *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->child[LEFT] = NULL;
  node->child[RIGHT] = NULL;
  return node;
}

/*
 * Walks down the child links to the empty slot for the key and inserts a new
 * node there. Returns true if the key is present or was inserted, false if
 * allocation fails.
 */
bool insert_key_by_walking_links(Node **link, uint32_t key) {
  while (*link != NULL) {
    if ((*link)->key == key) {
      return true;
    }

    link = &(*link)->child[key > (*link)->key];
  }

  *link = create_node(key);
  return *link != NULL;
}

/*
 * Searches for a key by tail recursion.
 * Returns true if the key is in the tree, otherwise false.
 */
bool contains_key_tail_recursively(const Node *node, uint32_t key) {
  if (node == NULL) {
    return false;
  }

  if (node->key == key) {
    return true;
  }

  if (key < node->key) {
    return contains_key_tail_recursively(node->child[LEFT], key);
  }

  return contains_key_tail_recursively(node->child[RIGHT], key);
}

/*
 * Searches for a key with a loop that branches on the comparison.
 * Returns true if the key is in the tree, otherwise false.
 */
bool contains_key_iteratively_with_branches(const Node *node, uint32_t key) {
  while (node != NULL) {
    if (key < node->key) {
      node = node->child[LEFT];
    } else if (key > node->key) {
      node = node->child[RIGHT];
    } else {
      return true;
    }
  }

  return false;
}

/*
 * Searches for a key by indexing the child array with the comparison result.
 * Returns true if the key is in the tree, otherwise false.
 */
bool contains_key_with_indexed_child(const Node *node, uint32_t key) {
  while (node != NULL && node->key != key) {
    node = node->child[key > node->key];
  }

  return node != NULL;
}

/*
 * Computes the height of the tree by recursing into both children.
 * Returns the number of levels, or 0 for an empty tree.
 */
uint32_t compute_height_by_double_recursion(const Node *node) {
  if (node == NULL) {
    return 0;
  }

  uint32_t left_height = compute_height_by_double_recursion(node->child[LEFT]);
  uint32_t right_height =
      compute_height_by_double_recursion(node->child[RIGHT]);
  return 1u + (left_height > right_height ? left_height : right_height);
}

/*
 * Hashes the keys in in-order by recursion.
 * Returns the updated hash.
 */
uint32_t hash_keys_inorder_recursively(const Node *node, uint32_t hash) {
  if (node == NULL) {
    return hash;
  }

  hash = hash_keys_inorder_recursively(node->child[LEFT], hash);
  hash = hash * HASH_MULTIPLIER + node->key;
  return hash_keys_inorder_recursively(node->child[RIGHT], hash);
}

/*
 * Hashes the keys in pre-order using an explicit stack. The tree must hold at
 * most TREE_CAPACITY nodes. Returns the hash of the keys.
 */
uint32_t hash_keys_preorder_with_explicit_stack(const Node *root) {
  const Node *stack[TREE_CAPACITY];
  size_t depth = 0;
  uint32_t hash = 0;
  if (root != NULL) {
    stack[depth++] = root;
  }

  while (depth > 0) {
    const Node *node = stack[--depth];
    hash = hash * HASH_MULTIPLIER + node->key;
    if (node->child[RIGHT] != NULL) {
      stack[depth++] = node->child[RIGHT];
    }

    if (node->child[LEFT] != NULL) {
      stack[depth++] = node->child[LEFT];
    }
  }

  return hash;
}

/*
 * Hashes the keys level by level using a queue. The tree must hold at most
 * TREE_CAPACITY nodes. Returns the hash of the keys.
 */
uint32_t hash_keys_level_order_with_queue(const Node *root) {
  const Node *queue[TREE_CAPACITY];
  size_t head = 0;
  size_t tail = 0;
  uint32_t hash = 0;
  if (root != NULL) {
    queue[tail++] = root;
  }

  while (head < tail) {
    const Node *node = queue[head++];
    hash = hash * HASH_MULTIPLIER + node->key;
    if (node->child[LEFT] != NULL) {
      queue[tail++] = node->child[LEFT];
    }

    if (node->child[RIGHT] != NULL) {
      queue[tail++] = node->child[RIGHT];
    }
  }

  return hash;
}

/*
 * Hashes the keys in in-order with Morris traversal, which needs no stack.
 * Returns the hash. Temporary threads are all removed before the function
 * returns.
 */
uint32_t hash_keys_inorder_morris(Node *node) {
  uint32_t hash = 0;
  while (node != NULL) {
    Node *previous = node->child[LEFT];
    if (previous != NULL) {
      while (previous->child[RIGHT] != NULL && previous->child[RIGHT] != node) {
        previous = previous->child[RIGHT];
      }

      if (previous->child[RIGHT] == NULL) {
        previous->child[RIGHT] = node;
        node = node->child[LEFT];
        continue;
      }

      previous->child[RIGHT] = NULL;
    }

    hash = hash * HASH_MULTIPLIER + node->key;
    node = node->child[RIGHT];
  }

  return hash;
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_tree_postorder_recursively(Node *node) {
  if (node == NULL) {
    return;
  }

  free_tree_postorder_recursively(node->child[LEFT]);
  free_tree_postorder_recursively(node->child[RIGHT]);
  free(node);
}

/*
 * Builds a binary search tree from generated keys and runs every traversal and
 * search on it. Returns an exit code derived from the results, or 1 if
 * insertion fails.
 */
int main(int argc, char **argv) {
  Node *root = NULL;
  for (uint32_t i = 0; i < TREE_CAPACITY; ++i) {
    uint32_t key = (i * KEY_STRIDE + (uint32_t)argc) % KEY_RANGE;
    if (!insert_key_by_walking_links(&root, key)) {
      free_tree_postorder_recursively(root);
      return 1;
    }
  }

  uint32_t probe_key = (uint32_t)(unsigned char)argv[0][0] % KEY_RANGE;
  uint32_t checksum = (uint32_t)contains_key_tail_recursively(root, probe_key);
  checksum +=
      (uint32_t)contains_key_iteratively_with_branches(root, probe_key + 1u) *
      2u;
  checksum +=
      (uint32_t)contains_key_with_indexed_child(root, probe_key + 2u) * 4u;
  checksum += compute_height_by_double_recursion(root);
  checksum += hash_keys_inorder_recursively(root, 0);
  checksum += hash_keys_preorder_with_explicit_stack(root);
  checksum += hash_keys_level_order_with_queue(root);
  checksum += hash_keys_inorder_morris(root);

  free_tree_postorder_recursively(root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
