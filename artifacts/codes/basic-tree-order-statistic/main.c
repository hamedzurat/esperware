// @esw loop signed array char libc struct
#include <stdint.h>
#include <stdlib.h>

#define KEY_COUNT 64u
#define KEY_STRIDE 37u
#define KEY_RANGE 101u

typedef struct OrderStatisticNode {
  int32_t key;
  uint32_t size;
  struct OrderStatisticNode *left;
  struct OrderStatisticNode *right;
} OrderStatisticNode;

/*
 * Returns the number of keys in a subtree, or 0 for NULL.
 */
static uint32_t get_subtree_size(const OrderStatisticNode *node) {
  return node == NULL ? 0u : node->size;
}

/*
 * Allocates a leaf node holding the key, with subtree size 1.
 * Returns the new node, or NULL if allocation fails.
 */
static OrderStatisticNode *create_node(int32_t key) {
  OrderStatisticNode *node = malloc(sizeof *node);
  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->size = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

/*
 * Inserts a key by recursion and updates subtree sizes on the way back up. A
 * duplicate key is ignored. Returns the subtree root.
 */
OrderStatisticNode *
insert_key_into_order_statistic_tree(OrderStatisticNode *node, int32_t key) {
  if (node == NULL) {
    return create_node(key);
  }

  if (key < node->key) {
    node->left = insert_key_into_order_statistic_tree(node->left, key);
  } else if (key > node->key) {
    node->right = insert_key_into_order_statistic_tree(node->right, key);
  } else {
    return node;
  }

  node->size =
      1u + get_subtree_size(node->left) + get_subtree_size(node->right);
  return node;
}

/*
 * Finds the key at a zero-based sorted index with a loop.
 * Returns the key, or -1 if the index is out of range.
 */
int32_t select_key_at_index_iteratively(const OrderStatisticNode *node,
                                        uint32_t index) {
  while (node != NULL) {
    uint32_t left_size = get_subtree_size(node->left);
    if (index == left_size) {
      return node->key;
    }

    if (index < left_size) {
      node = node->left;
    } else {
      index -= left_size + 1u;
      node = node->right;
    }
  }

  return -1;
}

/*
 * Finds the key at a zero-based sorted index by recursion.
 * Returns the key, or -1 if the index is out of range.
 */
int32_t select_key_at_index_recursively(const OrderStatisticNode *node,
                                        uint32_t index) {
  if (node == NULL) {
    return -1;
  }

  uint32_t left_size = get_subtree_size(node->left);
  if (index == left_size) {
    return node->key;
  }

  if (index < left_size) {
    return select_key_at_index_recursively(node->left, index);
  }

  return select_key_at_index_recursively(node->right, index - left_size - 1u);
}

/*
 * Counts the keys that sort before or at the given key, using subtree sizes.
 * Returns the rank of the key.
 */
uint32_t compute_rank_of_key_iteratively(const OrderStatisticNode *node,
                                         int32_t key) {
  uint32_t rank = 0u;
  while (node != NULL) {
    if (key <= node->key) {
      node = node->left;
    } else {
      rank += get_subtree_size(node->left) + 1u;
      node = node->right;
    }
  }

  return rank;
}

/*
 * Frees every node in the subtree, children before parent.
 * Returns nothing.
 */
void free_order_statistic_tree(OrderStatisticNode *node) {
  if (node == NULL) {
    return;
  }

  free_order_statistic_tree(node->left);
  free_order_statistic_tree(node->right);
  free(node);
}

/*
 * Builds an order-statistic tree from generated keys and queries it by index
 * and rank. Returns an exit code derived from the size, selected keys and rank.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  OrderStatisticNode *root = NULL;
  for (uint32_t i = 0u; i < KEY_COUNT; ++i) {
    int32_t key = (int32_t)((i * KEY_STRIDE + seed) % KEY_RANGE);
    root = insert_key_into_order_statistic_tree(root, key);
  }

  uint32_t total_count = get_subtree_size(root);
  int32_t iterative_selected_key =
      total_count > 0u ? select_key_at_index_iteratively(root, total_count / 2u)
                       : 0;
  int32_t recursive_selected_key =
      total_count > 0u ? select_key_at_index_recursively(root, total_count / 3u)
                       : 0;
  uint32_t rank = compute_rank_of_key_iteratively(root, iterative_selected_key);

  uint32_t checksum = total_count + (uint32_t)iterative_selected_key +
                      (uint32_t)recursive_selected_key + rank;
  free_order_statistic_tree(root);
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
