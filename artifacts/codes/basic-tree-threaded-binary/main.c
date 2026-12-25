// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define NODE_COUNT 64u
#define KEY_MULTIPLIER 29u
#define KEY_MODULUS 97
#define LOOKUP_STRIDE 6
#define EXIT_CODE_MASK 0x7fu

typedef struct ThreadedNode {
  int32_t key;
  uint8_t is_left_thread;
  uint8_t is_right_thread;
  struct ThreadedNode *left;
  struct ThreadedNode *right;
} ThreadedNode;

/*
 * Allocates a node holding key, with both child links marked as threads.
 * Returns the new node, or NULL if allocation fails.
 */
static ThreadedNode *create_node(int32_t key) {
  ThreadedNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->is_left_thread = 1u;
  node->is_right_thread = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Inserts key into the threaded tree, ignoring keys already present.
 * Returns the root of the updated tree.
 */
ThreadedNode *insert_key(ThreadedNode *root, int32_t key) {
  ThreadedNode *current_node = root;
  ThreadedNode *parent_node = NULL;

  while (current_node != NULL) {
    if (key == current_node->key) {
      return root;
    }

    parent_node = current_node;

    if (key < current_node->key) {
      if (current_node->is_left_thread) {
        break;
      }

      current_node = current_node->left;
    } else {
      if (current_node->is_right_thread) {
        break;
      }

      current_node = current_node->right;
    }
  }

  ThreadedNode *new_node = create_node(key);

  if (new_node == NULL) {
    return root;
  }

  if (parent_node == NULL) {
    return new_node;
  }

  if (key < parent_node->key) {
    new_node->left = parent_node->left;
    new_node->right = parent_node;
    parent_node->is_left_thread = 0u;
    parent_node->left = new_node;
  } else {
    new_node->left = parent_node;
    new_node->right = parent_node->right;
    parent_node->is_right_thread = 0u;
    parent_node->right = new_node;
  }

  return root;
}

/*
 * Returns the sum of the keys visited in in-order, following threads instead of
 * a stack. Returns 0 for an empty tree.
 */
uint64_t compute_inorder_sum(const ThreadedNode *root) {
  if (root == NULL) {
    return 0u;
  }

  const ThreadedNode *current_node = root;

  // The leftmost node is the first one in in-order.
  while (!current_node->is_left_thread) {
    current_node = current_node->left;
  }

  uint64_t key_sum = 0u;

  while (current_node != NULL) {
    key_sum += (uint32_t)current_node->key;

    if (current_node->is_right_thread) {
      current_node = current_node->right;
    } else {
      current_node = current_node->right;

      while (current_node != NULL && !current_node->is_left_thread) {
        current_node = current_node->left;
      }
    }
  }

  return key_sum;
}

/*
 * Returns the sum of the keys visited in reverse in-order, following threads
 * instead of a stack. Returns 0 for an empty tree.
 */
uint64_t compute_reverse_inorder_sum(const ThreadedNode *root) {
  if (root == NULL) {
    return 0u;
  }

  const ThreadedNode *current_node = root;

  // The rightmost node is the first one in reverse in-order.
  while (!current_node->is_right_thread) {
    current_node = current_node->right;
  }

  uint64_t key_sum = 0u;

  while (current_node != NULL) {
    key_sum += (uint32_t)current_node->key;

    if (current_node->is_left_thread) {
      current_node = current_node->left;
    } else {
      current_node = current_node->left;

      while (current_node != NULL && !current_node->is_right_thread) {
        current_node = current_node->right;
      }
    }
  }

  return key_sum;
}

/*
 * Returns 1 if key is in the tree that node belongs to, otherwise 0.
 */
int contains_key(const ThreadedNode *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    if (key < node->key) {
      if (node->is_left_thread) {
        return 0;
      }

      node = node->left;
    } else {
      if (node->is_right_thread) {
        return 0;
      }

      node = node->right;
    }
  }

  return 0;
}

/*
 * Stores the smallest key greater than query_key in next_key.
 * Returns 1 if such a key exists, otherwise 0.
 */
int find_next_key_greater_than(const ThreadedNode *node, int32_t query_key,
                               int32_t *next_key) {
  int has_candidate = 0;

  while (node != NULL) {
    if (node->key > query_key) {
      *next_key = node->key;
      has_candidate = 1;

      if (node->is_left_thread) {
        break;
      }

      node = node->left;
    } else {
      if (node->is_right_thread) {
        break;
      }

      node = node->right;
    }
  }

  return has_candidate;
}

/*
 * Frees every node reachable through real child links, skipping thread links.
 */
void free_tree(ThreadedNode *node) {
  if (node == NULL) {
    return;
  }

  if (!node->is_left_thread) {
    free_tree(node->left);
  }

  if (!node->is_right_thread) {
    free_tree(node->right);
  }

  free(node);
}

/*
 * Inserts generated keys, sums them in both directions, counts lookup hits,
 * and returns an exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  ThreadedNode *root = NULL;

  for (uint32_t i = 0u; i < NODE_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_MULTIPLIER + seed) % KEY_MODULUS);

    root = insert_key(root, key);
  }

  uint64_t forward_sum = compute_inorder_sum(root);
  uint64_t reverse_sum = compute_reverse_inorder_sum(root);
  int hit_count = 0;

  for (int32_t k = 0; k < KEY_MODULUS; k += LOOKUP_STRIDE) {
    hit_count += contains_key(root, k);
  }

  uint64_t result = forward_sum + reverse_sum + (uint64_t)hit_count;
  int32_t query_key = (int32_t)((seed * 3u) % KEY_MODULUS);
  int32_t next_key = 0;
  int has_next_key = find_next_key_greater_than(root, query_key, &next_key);

  free_tree(root);
  return (int)((result + (uint64_t)next_key + (uint64_t)has_next_key) &
               EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
