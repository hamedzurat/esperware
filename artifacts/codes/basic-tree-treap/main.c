// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define PRIORITY_FIRST_MULTIPLIER 2654435761u
#define PRIORITY_SECOND_MULTIPLIER 2246822519u
#define KEY_COUNT 48
#define KEY_STEP 37u
#define KEY_MODULUS 101u
#define PROBE_MULTIPLIER 3u
#define EXIT_CODE_MASK 0x7fu

struct TreapNode {
  uint32_t key;
  uint32_t priority;
  struct TreapNode *left;
  struct TreapNode *right;
};

/*
 * Returns a pseudo-random heap priority derived from key.
 */
uint32_t compute_priority(uint32_t key) {
  uint32_t mixed_value = key * PRIORITY_FIRST_MULTIPLIER;

  mixed_value ^= mixed_value >> 15;
  return mixed_value * PRIORITY_SECOND_MULTIPLIER;
}

/*
 * Allocates a leaf node holding key and its priority.
 * Returns the new node, or NULL if allocation fails.
 */
struct TreapNode *create_node(uint32_t key) {
  struct TreapNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->priority = compute_priority(key);
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Rotates root right and returns the new subtree root, which was its left
 * child.
 */
struct TreapNode *rotate_right(struct TreapNode *root) {
  struct TreapNode *pivot = root->left;

  root->left = pivot->right;
  pivot->right = root;
  return pivot;
}

/*
 * Rotates root left and returns the new subtree root, which was its right
 * child.
 */
struct TreapNode *rotate_left(struct TreapNode *root) {
  struct TreapNode *pivot = root->right;

  root->right = pivot->left;
  pivot->left = root;
  return pivot;
}

/*
 * Returns 1 if key is in the treap that node belongs to, otherwise 0.
 */
int contains_key(const struct TreapNode *node, uint32_t key) {
  while (node != NULL) {
    if (key == node->key) {
      return 1;
    }

    node = key < node->key ? node->left : node->right;
  }

  return 0;
}

/*
 * Inserts key by recursing down and rotating each node up while its priority
 * beats its parent. Returns the root of the updated treap, or the unchanged
 * root if key exists or allocation fails.
 */
struct TreapNode *insert_key_with_rotations(struct TreapNode *root,
                                            uint32_t key) {
  if (root == NULL) {
    return create_node(key);
  }

  if (key == root->key) {
    return root;
  }

  if (key < root->key) {
    struct TreapNode *child = insert_key_with_rotations(root->left, key);

    if (child == NULL) {
      return root;
    }

    root->left = child;

    if (root->left->priority > root->priority) {
      return rotate_right(root);
    }

    return root;
  }

  struct TreapNode *child = insert_key_with_rotations(root->right, key);

  if (child == NULL) {
    return root;
  }

  root->right = child;

  if (root->right->priority > root->priority) {
    return rotate_left(root);
  }

  return root;
}

/*
 * Splits the treap rooted at root into keys below key and keys at or above key.
 * Stores the two resulting roots in less_root and greater_or_equal_root.
 */
void split_treap(struct TreapNode *root, uint32_t key,
                 struct TreapNode **less_root,
                 struct TreapNode **greater_or_equal_root) {
  if (root == NULL) {
    *less_root = NULL;
    *greater_or_equal_root = NULL;
    return;
  }

  if (root->key < key) {
    struct TreapNode *split_less_root = NULL;
    struct TreapNode *split_greater_or_equal_root = NULL;

    split_treap(root->right, key, &split_less_root,
                &split_greater_or_equal_root);
    root->right = split_less_root;
    *less_root = root;
    *greater_or_equal_root = split_greater_or_equal_root;
  } else {
    struct TreapNode *split_less_root = NULL;
    struct TreapNode *split_greater_or_equal_root = NULL;

    split_treap(root->left, key, &split_less_root,
                &split_greater_or_equal_root);
    root->left = split_greater_or_equal_root;
    *less_root = split_less_root;
    *greater_or_equal_root = root;
  }
}

/*
 * Merges two treaps whose keys are ordered, with every key in left_treap below
 * every key in right_treap. Returns the root of the merged treap.
 */
struct TreapNode *merge_treaps(struct TreapNode *left_treap,
                               struct TreapNode *right_treap) {
  if (left_treap == NULL) {
    return right_treap;
  }

  if (right_treap == NULL) {
    return left_treap;
  }

  if (left_treap->priority > right_treap->priority) {
    left_treap->right = merge_treaps(left_treap->right, right_treap);
    return left_treap;
  }

  right_treap->left = merge_treaps(left_treap, right_treap->left);
  return right_treap;
}

/*
 * Inserts key by splitting the treap around it and merging the new node between
 * the halves. Returns the root of the updated treap, or the unchanged root if
 * key exists or allocation fails.
 */
struct TreapNode *insert_key_with_split(struct TreapNode *root, uint32_t key) {
  if (contains_key(root, key)) {
    return root;
  }

  struct TreapNode *new_node = create_node(key);

  if (new_node == NULL) {
    return root;
  }

  struct TreapNode *less_part = NULL;
  struct TreapNode *greater_or_equal_part = NULL;

  split_treap(root, key, &less_part, &greater_or_equal_part);
  return merge_treaps(merge_treaps(less_part, new_node), greater_or_equal_part);
}

/*
 * Removes key from the treap rooted at root, if present.
 * Returns the root of the updated treap.
 */
struct TreapNode *erase_key(struct TreapNode *root, uint32_t key) {
  if (root == NULL) {
    return NULL;
  }

  if (key < root->key) {
    root->left = erase_key(root->left, key);
    return root;
  }

  if (key > root->key) {
    root->right = erase_key(root->right, key);
    return root;
  }

  struct TreapNode *merged_root = merge_treaps(root->left, root->right);

  free(root);
  return merged_root;
}

/*
 * Returns the sum of every key in the treap rooted at node.
 */
uint64_t compute_key_sum(const struct TreapNode *node) {
  if (node == NULL) {
    return 0;
  }

  return compute_key_sum(node->left) + node->key + compute_key_sum(node->right);
}

/*
 * Frees every node in the treap rooted at node.
 */
void free_treap(struct TreapNode *node) {
  if (node == NULL) {
    return;
  }

  free_treap(node->left);
  free_treap(node->right);
  free(node);
}

/*
 * Builds two treaps from the same keys with different insert methods, erases
 * one key from each, checks membership, and returns an exit code derived from
 * the key sums and hit count.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  struct TreapNode *rotated_root = NULL;
  struct TreapNode *split_root = NULL;

  for (uint32_t i = 0; i < KEY_COUNT; ++i) {
    uint32_t key = (i * KEY_STEP + seed) % KEY_MODULUS;

    rotated_root = insert_key_with_rotations(rotated_root, key);
    split_root = insert_key_with_split(split_root, key);
  }

  uint64_t sum_before =
      compute_key_sum(rotated_root) + compute_key_sum(split_root);

  rotated_root = erase_key(rotated_root, seed % KEY_MODULUS);
  split_root = erase_key(split_root, seed % KEY_MODULUS);

  uint64_t sum_after =
      compute_key_sum(rotated_root) + compute_key_sum(split_root);
  uint32_t probe_key = (seed * PROBE_MULTIPLIER) % KEY_MODULUS;
  int hit_count = contains_key(rotated_root, probe_key) +
                  contains_key(split_root, probe_key);

  free_treap(rotated_root);
  free_treap(split_root);
  return (int)((sum_before + sum_after + (uint64_t)hit_count) &
               EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
