// @esw loop signed libc char struct
#include <stdint.h>
#include <stdlib.h>

#define NODE_INSERT_COUNT 32u
#define EXTRACT_COUNT 8u

typedef struct BinomialHeapNode {
  int32_t key;
  uint32_t degree;
  struct BinomialHeapNode *child;
  struct BinomialHeapNode *sibling;
} BinomialHeapNode;

/*
 * Allocates a node with the given key and no children or siblings.
 * Returns the new node, or NULL if allocation fails.
 */
static BinomialHeapNode *binomial_heap_node_new(int32_t key) {
  BinomialHeapNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  node->key = key;
  node->degree = 0u;
  node->child = NULL;
  node->sibling = NULL;

  return node;
}

/*
 * Makes subtree the first child of parent and increases the parent degree.
 */
static void binomial_heap_link(BinomialHeapNode *subtree,
                               BinomialHeapNode *parent) {
  subtree->sibling = parent->child;
  parent->child = subtree;
  parent->degree += 1u;
}

/*
 * Merges two root lists in increasing degree order without linking any trees.
 * Returns the head of the merged list.
 */
static BinomialHeapNode *
binomial_heap_merge_roots(BinomialHeapNode *first_root,
                          BinomialHeapNode *second_root) {
  BinomialHeapNode dummy_head;

  dummy_head.sibling = NULL;

  BinomialHeapNode *tail = &dummy_head;

  while (first_root != NULL && second_root != NULL) {
    if (first_root->degree <= second_root->degree) {
      tail->sibling = first_root;
      first_root = first_root->sibling;
    } else {
      tail->sibling = second_root;
      second_root = second_root->sibling;
    }

    tail = tail->sibling;
  }

  tail->sibling = first_root != NULL ? first_root : second_root;

  return dummy_head.sibling;
}

/*
 * Merges two binomial heaps into one, linking equal-degree trees as it goes.
 * Returns the head of the merged heap, or NULL if both heaps are empty.
 */
BinomialHeapNode *binomial_heap_union(BinomialHeapNode *first_heap,
                                      BinomialHeapNode *second_heap) {
  BinomialHeapNode *head = binomial_heap_merge_roots(first_heap, second_heap);

  if (head == NULL) {
    return NULL;
  }

  BinomialHeapNode *previous_node = NULL;
  BinomialHeapNode *current_node = head;
  BinomialHeapNode *next_node = current_node->sibling;

  while (next_node != NULL) {
    if (current_node->degree != next_node->degree ||
        (next_node->sibling != NULL &&
         next_node->sibling->degree == current_node->degree)) {
      previous_node = current_node;
      current_node = next_node;
    } else if (current_node->key <= next_node->key) {
      current_node->sibling = next_node->sibling;
      binomial_heap_link(next_node, current_node);
    } else {
      if (previous_node == NULL) {
        head = next_node;
      } else {
        previous_node->sibling = next_node;
      }

      binomial_heap_link(current_node, next_node);
      current_node = next_node;
    }

    next_node = current_node->sibling;
  }

  return head;
}

/*
 * Inserts a key into the heap by unioning it with a new single-node heap.
 * Returns the new head, or the old head if allocation fails.
 */
BinomialHeapNode *binomial_heap_insert(BinomialHeapNode *head, int32_t key) {
  BinomialHeapNode *node = binomial_heap_node_new(key);

  if (node == NULL) {
    return head;
  }

  return binomial_heap_union(head, node);
}

/*
 * Reverses a sibling list in place.
 * Returns the new first node of the list.
 */
static BinomialHeapNode *
binomial_heap_reverse_siblings(BinomialHeapNode *node) {
  BinomialHeapNode *previous_node = NULL;

  while (node != NULL) {
    BinomialHeapNode *next_node = node->sibling;

    node->sibling = previous_node;
    previous_node = node;
    node = next_node;
  }

  return previous_node;
}

/*
 * Removes the node with the smallest key, writes that key to out_minimum, and
 * frees the node. Returns the new head of the heap.
 */
BinomialHeapNode *binomial_heap_extract_min(BinomialHeapNode *head,
                                            int32_t *out_minimum) {
  if (head == NULL) {
    return NULL;
  }

  BinomialHeapNode *minimum_previous_node = NULL;
  BinomialHeapNode *minimum_node = head;
  BinomialHeapNode *previous_node = head;

  for (BinomialHeapNode *current_node = head->sibling; current_node != NULL;
       current_node = current_node->sibling) {
    if (current_node->key < minimum_node->key) {
      minimum_node = current_node;
      minimum_previous_node = previous_node;
    }

    previous_node = current_node;
  }

  if (minimum_previous_node == NULL) {
    head = minimum_node->sibling;
  } else {
    minimum_previous_node->sibling = minimum_node->sibling;
  }

  *out_minimum = minimum_node->key;

  BinomialHeapNode *reversed_children =
      binomial_heap_reverse_siblings(minimum_node->child);

  free(minimum_node);

  return binomial_heap_union(head, reversed_children);
}

/*
 * Frees every node reachable from node, including its children and siblings.
 */
void binomial_heap_free(BinomialHeapNode *node) {
  if (node == NULL) {
    return;
  }

  binomial_heap_free(node->child);
  binomial_heap_free(node->sibling);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  BinomialHeapNode *first_heap = NULL;
  BinomialHeapNode *second_heap = NULL;

  for (uint32_t i = 0u; i < NODE_INSERT_COUNT; ++i) {
    first_heap =
        binomial_heap_insert(first_heap, (int32_t)((i * 37u + seed) % 101u));
    second_heap = binomial_heap_insert(second_heap,
                                       (int32_t)((i * 23u + seed * 5u) % 101u));
  }

  BinomialHeapNode *merged = binomial_heap_union(first_heap, second_heap);
  int32_t minimum_sum = 0;

  for (uint32_t i = 0u; i < EXTRACT_COUNT; ++i) {
    int32_t extracted_value = 0;

    merged = binomial_heap_extract_min(merged, &extracted_value);
    minimum_sum += extracted_value;
  }

  uint32_t root_degree = merged != NULL ? merged->degree : 0u;
  uint32_t combined_result = (uint32_t)minimum_sum + root_degree;

  binomial_heap_free(merged);

  return (int)(combined_result & 0x7fu) + (argv[0][0] == 0);
}
