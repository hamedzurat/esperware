// @esw loop array char enum struct
#include <stddef.h>
#include <stdint.h>

#define TRAVERSAL_STACK_CAPACITY 64

typedef struct {
  uint64_t sum;
  uint64_t lazy;
} LazySegmentNode;

/*
 * Builds a bottom-up sum tree where leaf i is stored at index element_count +
 * i. Writes the tree and returns nothing.
 */
void segment_tree_build_iterative(const uint32_t *values, size_t element_count,
                                  uint64_t *tree) {
  for (size_t i = 0; i < element_count; ++i) {
    tree[element_count + i] = values[i];
  }

  for (size_t i = element_count; i-- > 1;) {
    tree[i] = tree[i << 1] + tree[(i << 1) | 0x1u];
  }
}

/*
 * Builds a top-down sum tree over the closed range [low, high].
 * Writes the tree and returns nothing.
 */
void segment_tree_build_recursive(const uint32_t *values, size_t node_index,
                                  size_t low, size_t high, uint64_t *tree) {
  if (low == high) {
    tree[node_index] = values[low];
    return;
  }

  size_t middle = low + ((high - low) >> 1);

  segment_tree_build_recursive(values, node_index << 1, low, middle, tree);
  segment_tree_build_recursive(values, (node_index << 1) | 0x1u, middle + 1,
                               high, tree);

  tree[node_index] = tree[node_index << 1] + tree[(node_index << 1) | 0x1u];
}

/*
 * Sets the value at position and recomputes the sums on the path to the root.
 * Writes the tree and returns nothing.
 */
void segment_tree_update_iterative(uint64_t *tree, size_t element_count,
                                   size_t position, uint32_t value) {
  if (position >= element_count) {
    return;
  }

  size_t leaf_index = element_count + position;

  tree[leaf_index] = value;

  for (leaf_index >>= 1; leaf_index >= 1; leaf_index >>= 1) {
    tree[leaf_index] = tree[leaf_index << 1] + tree[(leaf_index << 1) | 0x1u];
  }
}

/*
 * Adds delta to the value at position in the top-down sum tree over the closed
 * range [low, high]. Writes the tree and returns nothing.
 */
void segment_tree_update_recursive(uint64_t *tree, size_t node_index,
                                   size_t low, size_t high, size_t position,
                                   uint32_t delta) {
  if (low == high) {
    tree[node_index] += delta;
    return;
  }

  size_t middle = low + ((high - low) >> 1);

  if (position <= middle) {
    segment_tree_update_recursive(tree, node_index << 1, low, middle, position,
                                  delta);
  } else {
    segment_tree_update_recursive(tree, (node_index << 1) | 0x1u, middle + 1,
                                  high, position, delta);
  }

  tree[node_index] = tree[node_index << 1] + tree[(node_index << 1) | 0x1u];
}

/*
 * Sums the half-open range [query_left, query_right) on a bottom-up tree.
 * Returns the sum, or 0 if the range is empty or out of bounds.
 */
uint64_t segment_tree_query_sum_iterative(const uint64_t *tree,
                                          size_t element_count,
                                          size_t query_left,
                                          size_t query_right) {
  if (query_left >= query_right || query_right > element_count) {
    return 0;
  }

  uint64_t accumulated_sum = 0;

  for (query_left += element_count, query_right += element_count;
       query_left < query_right; query_left >>= 1, query_right >>= 1) {
    if (query_left & 0x1u) {
      accumulated_sum += tree[query_left++];
    }

    if (query_right & 0x1u) {
      accumulated_sum += tree[--query_right];
    }
  }

  return accumulated_sum;
}

/*
 * Sums the closed range [query_left, query_right] on a top-down tree by
 * recursion. Returns the sum over the query range within the node's range.
 */
uint64_t segment_tree_query_sum_recursive(const uint64_t *tree,
                                          size_t node_index, size_t low,
                                          size_t high, size_t query_left,
                                          size_t query_right) {
  if (query_right < low || high < query_left) {
    return 0;
  }

  if (query_left <= low && high <= query_right) {
    return tree[node_index];
  }

  size_t middle = low + ((high - low) >> 1);

  return segment_tree_query_sum_recursive(tree, node_index << 1, low, middle,
                                          query_left, query_right) +
         segment_tree_query_sum_recursive(tree, (node_index << 1) | 0x1u,
                                          middle + 1, high, query_left,
                                          query_right);
}

/*
 * Sums the closed range [query_left, query_right] on a top-down tree using an
 * explicit stack. Returns the sum, or 0 if the range is invalid.
 */
uint64_t segment_tree_query_sum_stack(const uint64_t *tree,
                                      size_t element_count, size_t query_left,
                                      size_t query_right) {
  if (element_count == 0 || query_left > query_right ||
      query_right >= element_count) {
    return 0;
  }

  size_t pending_nodes[TRAVERSAL_STACK_CAPACITY];
  size_t pending_lows[TRAVERSAL_STACK_CAPACITY];
  size_t pending_highs[TRAVERSAL_STACK_CAPACITY];
  size_t pending_count = 0;

  pending_nodes[pending_count] = 1;
  pending_lows[pending_count] = 0;
  pending_highs[pending_count] = element_count - 1;
  ++pending_count;

  uint64_t accumulated_sum = 0;

  while (pending_count > 0) {
    --pending_count;

    size_t node_index = pending_nodes[pending_count];
    size_t low = pending_lows[pending_count];
    size_t high = pending_highs[pending_count];

    if (query_right < low || high < query_left) {
      continue;
    }

    if (query_left <= low && high <= query_right) {
      accumulated_sum += tree[node_index];
      continue;
    }

    size_t middle = low + ((high - low) >> 1);

    if (pending_count + 2 <= TRAVERSAL_STACK_CAPACITY) {
      pending_nodes[pending_count] = node_index << 1;
      pending_lows[pending_count] = low;
      pending_highs[pending_count] = middle;
      ++pending_count;

      pending_nodes[pending_count] = (node_index << 1) | 0x1u;
      pending_lows[pending_count] = middle + 1;
      pending_highs[pending_count] = high;
      ++pending_count;
    }
  }

  return accumulated_sum;
}

/*
 * Builds a bottom-up minimum tree where leaf i is stored at index element_count
 * + i. Writes the tree and returns nothing.
 */
void segment_tree_build_min_iterative(const uint32_t *values,
                                      size_t element_count, uint32_t *tree) {
  for (size_t i = 0; i < element_count; ++i) {
    tree[element_count + i] = values[i];
  }

  for (size_t i = element_count; i-- > 1;) {
    uint32_t left_value = tree[i << 1];
    uint32_t right_value = tree[(i << 1) | 0x1u];

    tree[i] = left_value < right_value ? left_value : right_value;
  }
}

/*
 * Finds the minimum over the half-open range [query_left, query_right) on a
 * bottom-up tree. Returns the minimum, or UINT32_MAX if the range is empty or
 * out of bounds.
 */
uint32_t segment_tree_query_min_branchless(const uint32_t *tree,
                                           size_t element_count,
                                           size_t query_left,
                                           size_t query_right) {
  if (query_left >= query_right || query_right > element_count) {
    return UINT32_MAX;
  }

  uint32_t minimum_value = UINT32_MAX;

  for (query_left += element_count, query_right += element_count;
       query_left < query_right; query_left >>= 1, query_right >>= 1) {
    if (query_left & 0x1u) {
      uint32_t value = tree[query_left++];

      minimum_value = value < minimum_value ? value : minimum_value;
    }

    if (query_right & 0x1u) {
      uint32_t value = tree[--query_right];

      minimum_value = value < minimum_value ? value : minimum_value;
    }
  }

  return minimum_value;
}

/*
 * Computes the XOR over the half-open range [query_left, query_right) on a
 * bottom-up tree. Rebuilds the tree from values and returns the XOR, or 0 if
 * the range is empty or out of bounds.
 */
uint32_t segment_tree_query_xor_iterative(const uint32_t *values,
                                          size_t element_count,
                                          size_t query_left, size_t query_right,
                                          uint32_t *tree) {
  if (query_left >= query_right || query_right > element_count) {
    return 0;
  }

  for (size_t i = 0; i < element_count; ++i) {
    tree[element_count + i] = values[i];
  }

  for (size_t i = element_count; i-- > 1;) {
    tree[i] = tree[i << 1] ^ tree[(i << 1) | 0x1u];
  }

  uint32_t accumulated_xor = 0;

  for (query_left += element_count, query_right += element_count;
       query_left < query_right; query_left >>= 1, query_right >>= 1) {
    if (query_left & 0x1u) {
      accumulated_xor ^= tree[query_left++];
    }

    if (query_right & 0x1u) {
      accumulated_xor ^= tree[--query_right];
    }
  }

  return accumulated_xor;
}

/*
 * Pushes a pending lazy add from the node down to its two children.
 * Updates the tree and returns nothing.
 */
void segment_tree_push_lazy_range_add(LazySegmentNode *tree, size_t node_index,
                                      size_t low, size_t high) {
  uint64_t pending_lazy = tree[node_index].lazy;

  if (pending_lazy == 0 || low == high) {
    return;
  }

  size_t middle = low + ((high - low) >> 1);
  size_t left_child = node_index << 1;
  size_t right_child = left_child | 0x1u;

  tree[left_child].sum += pending_lazy * (uint64_t)(middle - low + 1);
  tree[left_child].lazy += pending_lazy;
  tree[right_child].sum += pending_lazy * (uint64_t)(high - middle);
  tree[right_child].lazy += pending_lazy;
  tree[node_index].lazy = 0;
}

/*
 * Adds delta to the closed range [query_left, query_right] and returns the sum
 * of the updated nodes. Updates the tree in place.
 */
uint64_t segment_tree_range_add_query_lazy(LazySegmentNode *tree,
                                           size_t node_index, size_t low,
                                           size_t high, size_t query_left,
                                           size_t query_right, uint64_t delta) {
  if (query_right < low || high < query_left) {
    return 0;
  }

  if (query_left <= low && high <= query_right) {
    tree[node_index].sum += delta * (uint64_t)(high - low + 1);
    tree[node_index].lazy += delta;

    return tree[node_index].sum;
  }

  segment_tree_push_lazy_range_add(tree, node_index, low, high);

  size_t middle = low + ((high - low) >> 1);
  uint64_t left_sum = segment_tree_range_add_query_lazy(
      tree, node_index << 1, low, middle, query_left, query_right, delta);
  uint64_t right_sum = segment_tree_range_add_query_lazy(
      tree, (node_index << 1) | 0x1u, middle + 1, high, query_left, query_right,
      delta);

  tree[node_index].sum =
      tree[node_index << 1].sum + tree[(node_index << 1) | 0x1u].sum;

  return left_sum + right_sum;
}

/*
 * Finds the first position where the prefix sum reaches target_sum, descending
 * the tree. Returns the position, or element_count if no prefix reaches it.
 */
size_t segment_tree_first_prefix_at_least(const uint64_t *tree,
                                          size_t element_count,
                                          uint64_t target_sum) {
  if (element_count == 0 || tree[1] < target_sum) {
    return element_count;
  }

  size_t node_index = 1;
  size_t low = 0;
  size_t high = element_count - 1;

  while (low < high) {
    size_t middle = low + ((high - low) >> 1);
    size_t left_child = node_index << 1;

    if (tree[left_child] >= target_sum) {
      node_index = left_child;
      high = middle;
    } else {
      target_sum -= tree[left_child];
      node_index = left_child | 0x1u;
      low = middle + 1;
    }
  }

  return low;
}

/*
 * Runs every segment tree variant on values derived from the arguments and
 * folds the results into an exit code. Returns the checksum masked to 7 bits,
 * plus 1 if the first argument byte is zero.
 */
int main(int argc, char **argv) {
  enum { ELEMENT_COUNT = 32 };

  uint32_t values[ELEMENT_COUNT];
  uint64_t iterative_sum_tree[2 * ELEMENT_COUNT];
  uint64_t recursive_sum_tree[4 * ELEMENT_COUNT];
  uint32_t minimum_tree[2 * ELEMENT_COUNT];
  uint32_t xor_tree[2 * ELEMENT_COUNT];
  LazySegmentNode lazy_tree[4 * ELEMENT_COUNT];

  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1);

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  for (size_t i = 0; i < ELEMENT_COUNT; ++i) {
    values[i] = ((seed * 37u + (uint32_t)i * 19u) & 0xffu) + 1u;
  }

  for (size_t i = 0; i < 4 * ELEMENT_COUNT; ++i) {
    recursive_sum_tree[i] = 0;
    lazy_tree[i].sum = 0;
    lazy_tree[i].lazy = 0;
  }

  segment_tree_build_iterative(values, ELEMENT_COUNT, iterative_sum_tree);
  segment_tree_build_recursive(values, 1, 0, ELEMENT_COUNT - 1,
                               recursive_sum_tree);
  segment_tree_update_iterative(iterative_sum_tree, ELEMENT_COUNT,
                                seed % ELEMENT_COUNT, (seed & 0x3fu) + 5u);
  segment_tree_update_recursive(recursive_sum_tree, 1, 0, ELEMENT_COUNT - 1,
                                (seed + 7u) % ELEMENT_COUNT, 13u);

  size_t query_left = (size_t)(seed % 11u);
  size_t query_right = query_left + 10u;
  uint64_t checksum = segment_tree_query_sum_iterative(
      iterative_sum_tree, ELEMENT_COUNT, query_left, query_right);

  checksum += segment_tree_query_sum_recursive(
      recursive_sum_tree, 1, 0, ELEMENT_COUNT - 1, query_left, query_right - 1);
  checksum += segment_tree_query_sum_stack(recursive_sum_tree, ELEMENT_COUNT,
                                           query_left, query_right - 1);

  segment_tree_build_min_iterative(values, ELEMENT_COUNT, minimum_tree);
  checksum += segment_tree_query_min_branchless(minimum_tree, ELEMENT_COUNT,
                                                query_left, query_right);
  checksum += segment_tree_query_xor_iterative(
      values, ELEMENT_COUNT, query_left, query_right, xor_tree);

  for (size_t i = 0; i < ELEMENT_COUNT; ++i) {
    checksum += segment_tree_range_add_query_lazy(
        lazy_tree, 1, 0, ELEMENT_COUNT - 1, i, i, values[i]);
  }

  checksum += segment_tree_range_add_query_lazy(
      lazy_tree, 1, 0, ELEMENT_COUNT - 1, query_left, query_right - 1, 9u);
  checksum += segment_tree_first_prefix_at_least(
      recursive_sum_tree, ELEMENT_COUNT, (seed & 0x7fu) * 5u + 1u);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
