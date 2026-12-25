// @esw loop signed libc char struct
#include <stdint.h>
#include <stdlib.h>

#define INSERT_COUNT 32u
#define POP_COUNT 8u
#define FIRST_VALUE_STRIDE 31u
#define SECOND_VALUE_STRIDE 19u
#define SECOND_SEED_MULTIPLIER 3u
#define VALUE_MODULUS 97u
#define EXIT_CODE_MASK 0x7fu

typedef struct LeftistNode {
  int32_t key;
  uint32_t null_path_length;
  struct LeftistNode *left;
  struct LeftistNode *right;
} LeftistNode;

/*
 * Returns the null path length of a node, or 0 for a NULL node.
 */
static uint32_t get_null_path_length(const LeftistNode *node) {
  return node == NULL ? 0u : node->null_path_length;
}

/*
 * Allocates a leaf node holding the key. Returns NULL if allocation fails.
 */
static LeftistNode *create_leftist_node(int32_t key) {
  LeftistNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->null_path_length = 1u;
  node->left = NULL;
  node->right = NULL;

  return node;
}

/*
 * Merges two leftist heaps and returns the root of the merged heap.
 */
LeftistNode *merge_leftist_heaps(LeftistNode *first_root,
                                 LeftistNode *second_root) {
  if (first_root == NULL) {
    return second_root;
  }

  if (second_root == NULL) {
    return first_root;
  }

  if (second_root->key < first_root->key) {
    LeftistNode *swapped_root = first_root;

    first_root = second_root;
    second_root = swapped_root;
  }

  first_root->right = merge_leftist_heaps(first_root->right, second_root);

  if (get_null_path_length(first_root->left) <
      get_null_path_length(first_root->right)) {
    LeftistNode *swapped_child = first_root->left;

    first_root->left = first_root->right;
    first_root->right = swapped_child;
  }

  first_root->null_path_length = get_null_path_length(first_root->right) + 1u;

  return first_root;
}

/*
 * Inserts a key into the heap and returns the root of the resulting heap.
 */
LeftistNode *insert_leftist_key(LeftistNode *heap_root, int32_t key) {
  LeftistNode *new_node = create_leftist_node(key);

  return merge_leftist_heaps(heap_root, new_node);
}

/*
 * Removes the minimum key, stores it in out_min_key, and returns the new root.
 */
LeftistNode *pop_min_leftist_heap(LeftistNode *heap_root,
                                  int32_t *out_min_key) {
  if (heap_root == NULL) {
    return NULL;
  }

  *out_min_key = heap_root->key;

  LeftistNode *merged_root =
      merge_leftist_heaps(heap_root->left, heap_root->right);

  free(heap_root);

  return merged_root;
}

/*
 * Returns 1 if the heap satisfies both min-heap order and the leftist property,
 * otherwise 0.
 */
int is_leftist_heap_valid(const LeftistNode *node) {
  if (node == NULL) {
    return 1;
  }

  if (get_null_path_length(node->left) < get_null_path_length(node->right)) {
    return 0;
  }

  if (node->left != NULL && node->left->key < node->key) {
    return 0;
  }

  if (node->right != NULL && node->right->key < node->key) {
    return 0;
  }

  return is_leftist_heap_valid(node->left) &&
         is_leftist_heap_valid(node->right);
}

/*
 * Frees every node of the heap.
 */
void free_leftist_heap(LeftistNode *node) {
  if (node == NULL) {
    return;
  }

  free_leftist_heap(node->left);
  free_leftist_heap(node->right);
  free(node);
}

/*
 * Removes the first node holding the key in pre-order, merging its children in
 * its place. Sets is_removed to 1 when a node is removed. Returns the root of
 * the resulting heap.
 */
LeftistNode *remove_first_matching_leftist_key(LeftistNode *node, int32_t key,
                                               int *is_removed) {
  if (node == NULL || node->key > key || *is_removed) {
    return node;
  }

  if (node->key == key) {
    LeftistNode *merged_root = merge_leftist_heaps(node->left, node->right);

    free(node);
    *is_removed = 1;

    return merged_root;
  }

  node->left = remove_first_matching_leftist_key(node->left, key, is_removed);
  node->right = remove_first_matching_leftist_key(node->right, key, is_removed);

  if (get_null_path_length(node->left) < get_null_path_length(node->right)) {
    LeftistNode *swapped_child = node->left;

    node->left = node->right;
    node->right = swapped_child;
  }

  node->null_path_length = get_null_path_length(node->right) + 1u;

  return node;
}

/*
 * Builds two heaps from generated keys, merges and pops some keys, and returns
 * an exit code.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  LeftistNode *first_heap = NULL;
  LeftistNode *second_heap = NULL;

  for (uint32_t i = 0u; i < INSERT_COUNT; ++i) {
    first_heap = insert_leftist_key(
        first_heap, (int32_t)((i * FIRST_VALUE_STRIDE + seed) % VALUE_MODULUS));
    second_heap = insert_leftist_key(
        second_heap,
        (int32_t)((i * SECOND_VALUE_STRIDE + seed * SECOND_SEED_MULTIPLIER) %
                  VALUE_MODULUS));
  }

  LeftistNode *merged_root = merge_leftist_heaps(first_heap, second_heap);
  int is_valid = is_leftist_heap_valid(merged_root);
  int32_t min_key_sum = 0;

  for (uint32_t i = 0u; i < POP_COUNT; ++i) {
    int32_t min_key = 0;

    merged_root = pop_min_leftist_heap(merged_root, &min_key);
    min_key_sum += min_key;
  }

  uint32_t checksum = (uint32_t)min_key_sum + (uint32_t)is_valid +
                      get_null_path_length(merged_root);

  free_leftist_heap(merged_root);

  LeftistNode *scheduled_heap = NULL;
  int32_t cancelled_key = (int32_t)(seed % VALUE_MODULUS);
  int is_key_removed = 0;

  scheduled_heap = insert_leftist_key(scheduled_heap, cancelled_key);
  scheduled_heap = insert_leftist_key(scheduled_heap, cancelled_key + 5);
  scheduled_heap = insert_leftist_key(scheduled_heap, cancelled_key - 5);

  LeftistNode *remaining_heap = remove_first_matching_leftist_key(
      scheduled_heap, cancelled_key, &is_key_removed);
  uint32_t removed_mix =
      (uint32_t)is_key_removed ^
      (remaining_heap != NULL ? (uint32_t)remaining_heap->key : 0u);

  free_leftist_heap(remaining_heap);

  return (int)((checksum ^ removed_mix) & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
