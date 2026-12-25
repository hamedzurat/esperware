// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define MAX_NODE_COUNT 64
#define TRAVERSAL_STACK_CAPACITY 64

typedef struct {
  int32_t low;
  int32_t high;
  int32_t max_high;
  int32_t left_child;
  int32_t right_child;
} IntervalNode;

typedef struct {
  int32_t low[MAX_NODE_COUNT];
  int32_t high[MAX_NODE_COUNT];
  int32_t max_high[MAX_NODE_COUNT];
  int32_t left_child[MAX_NODE_COUNT];
  int32_t right_child[MAX_NODE_COUNT];
} IntervalStructOfArrays;

/*
 * Checks whether two closed intervals share at least one point.
 * Returns 1 if they overlap, otherwise 0.
 */
int interval_overlap_closed(int32_t first_low, int32_t first_high,
                            int32_t second_low, int32_t second_high) {
  if (first_low > second_high) {
    return 0;
  }

  if (second_low > first_high) {
    return 0;
  }

  return 1;
}

/*
 * Checks whether two half-open intervals share at least one point.
 * Returns 1 if they overlap, otherwise 0.
 */
int interval_overlap_half_open(int32_t first_low, int32_t first_high,
                               int32_t second_low, int32_t second_high) {
  return (first_low < second_high) & (second_low < first_high);
}

/*
 * Inserts a node into the unbalanced binary search tree ordered by low
 * endpoint. Returns the root index.
 */
int32_t interval_insert_iterative(IntervalNode *node_pool, int32_t root_index,
                                  int32_t new_index) {
  node_pool[new_index].max_high = node_pool[new_index].high;
  node_pool[new_index].left_child = -1;
  node_pool[new_index].right_child = -1;

  if (root_index < 0) {
    return new_index;
  }

  int32_t current_index = root_index;

  for (;;) {
    if (node_pool[new_index].high > node_pool[current_index].max_high) {
      node_pool[current_index].max_high = node_pool[new_index].high;
    }

    if (node_pool[new_index].low < node_pool[current_index].low) {
      if (node_pool[current_index].left_child < 0) {
        node_pool[current_index].left_child = new_index;
        return root_index;
      }

      current_index = node_pool[current_index].left_child;
    } else {
      if (node_pool[current_index].right_child < 0) {
        node_pool[current_index].right_child = new_index;
        return root_index;
      }

      current_index = node_pool[current_index].right_child;
    }
  }
}

/*
 * Builds a balanced tree from the sorted node indices in the given position
 * range. Returns the index of the subtree root, or -1 for an empty range.
 */
int32_t interval_build_balanced_recursive(IntervalNode *node_pool,
                                          const int32_t *sorted_indices,
                                          int32_t low_position,
                                          int32_t high_position) {
  if (low_position > high_position) {
    return -1;
  }

  int32_t middle_position =
      low_position + ((high_position - low_position) >> 1);
  int32_t node_index = sorted_indices[middle_position];
  int32_t left_child_index = interval_build_balanced_recursive(
      node_pool, sorted_indices, low_position, middle_position - 1);
  int32_t right_child_index = interval_build_balanced_recursive(
      node_pool, sorted_indices, middle_position + 1, high_position);

  node_pool[node_index].left_child = left_child_index;
  node_pool[node_index].right_child = right_child_index;

  int32_t subtree_max_high = node_pool[node_index].high;

  if (left_child_index >= 0 &&
      node_pool[left_child_index].max_high > subtree_max_high) {
    subtree_max_high = node_pool[left_child_index].max_high;
  }

  if (right_child_index >= 0 &&
      node_pool[right_child_index].max_high > subtree_max_high) {
    subtree_max_high = node_pool[right_child_index].max_high;
  }

  node_pool[node_index].max_high = subtree_max_high;

  return node_index;
}

/*
 * Recomputes the max_high value of every node in the subtree.
 * Returns the max_high value of the subtree, or INT32_MIN for an empty subtree.
 */
int32_t interval_refresh_max_recursive(IntervalNode *node_pool,
                                       int32_t node_index) {
  if (node_index < 0) {
    return INT32_MIN;
  }

  int32_t left_max_high = interval_refresh_max_recursive(
      node_pool, node_pool[node_index].left_child);
  int32_t right_max_high = interval_refresh_max_recursive(
      node_pool, node_pool[node_index].right_child);
  int32_t subtree_max_high = node_pool[node_index].high;

  if (left_max_high > subtree_max_high) {
    subtree_max_high = left_max_high;
  }

  if (right_max_high > subtree_max_high) {
    subtree_max_high = right_max_high;
  }

  node_pool[node_index].max_high = subtree_max_high;

  return subtree_max_high;
}

/*
 * Finds the first node in the subtree whose interval overlaps the query,
 * searching recursively. Returns the node index, or -1 if no node overlaps.
 */
int32_t interval_find_first_recursive(const IntervalNode *node_pool,
                                      int32_t node_index, int32_t query_low,
                                      int32_t query_high) {
  if (node_index < 0 || node_pool[node_index].max_high < query_low) {
    return -1;
  }

  if (interval_overlap_closed(node_pool[node_index].low,
                              node_pool[node_index].high, query_low,
                              query_high)) {
    return node_index;
  }

  int32_t found_index = interval_find_first_recursive(
      node_pool, node_pool[node_index].left_child, query_low, query_high);

  if (found_index >= 0) {
    return found_index;
  }

  return interval_find_first_recursive(
      node_pool, node_pool[node_index].right_child, query_low, query_high);
}

/*
 * Finds the first node whose interval overlaps the query, walking down the tree
 * iteratively. Returns the node index, or -1 if no node overlaps.
 */
int32_t interval_find_first_iterative(const IntervalNode *node_pool,
                                      int32_t root_index, int32_t query_low,
                                      int32_t query_high) {
  int32_t current_index = root_index;

  while (current_index >= 0) {
    if (interval_overlap_closed(node_pool[current_index].low,
                                node_pool[current_index].high, query_low,
                                query_high)) {
      return current_index;
    }

    int32_t left_child_index = node_pool[current_index].left_child;

    if (left_child_index >= 0 &&
        node_pool[left_child_index].max_high >= query_low) {
      current_index = left_child_index;
    } else {
      current_index = node_pool[current_index].right_child;
    }
  }

  return -1;
}

/*
 * Counts the nodes that overlap the query, using an explicit stack.
 * Returns the number of overlapping nodes.
 */
uint32_t interval_count_overlaps_stack(const IntervalNode *node_pool,
                                       int32_t root_index, int32_t query_low,
                                       int32_t query_high) {
  if (root_index < 0) {
    return 0;
  }

  int32_t pending_indices[TRAVERSAL_STACK_CAPACITY];
  size_t pending_count = 0;

  pending_indices[pending_count++] = root_index;

  uint32_t overlap_count = 0;

  while (pending_count > 0) {
    int32_t current_index = pending_indices[--pending_count];

    if (node_pool[current_index].max_high < query_low) {
      continue;
    }

    if (interval_overlap_closed(node_pool[current_index].low,
                                node_pool[current_index].high, query_low,
                                query_high)) {
      ++overlap_count;
    }

    if (node_pool[current_index].left_child >= 0 &&
        node_pool[node_pool[current_index].left_child].max_high >= query_low &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = node_pool[current_index].left_child;
    }

    if (node_pool[current_index].right_child >= 0 &&
        node_pool[current_index].low <= query_high &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = node_pool[current_index].right_child;
    }
  }

  return overlap_count;
}

/*
 * Counts the nodes that overlap the query in the structure-of-arrays layout,
 * using an explicit stack. Returns the number of overlapping nodes.
 */
uint32_t
interval_count_overlaps_struct_of_arrays(const IntervalStructOfArrays *arrays,
                                         int32_t root_index, int32_t query_low,
                                         int32_t query_high) {
  if (root_index < 0) {
    return 0;
  }

  int32_t pending_indices[TRAVERSAL_STACK_CAPACITY];
  size_t pending_count = 0;

  pending_indices[pending_count++] = root_index;

  uint32_t overlap_count = 0;

  while (pending_count > 0) {
    int32_t current_index = pending_indices[--pending_count];

    if (arrays->max_high[current_index] < query_low) {
      continue;
    }

    if (interval_overlap_half_open(arrays->low[current_index],
                                   arrays->high[current_index], query_low,
                                   query_high)) {
      ++overlap_count;
    }

    int32_t left_child_index = arrays->left_child[current_index];
    int32_t right_child_index = arrays->right_child[current_index];

    if (left_child_index >= 0 &&
        arrays->max_high[left_child_index] >= query_low &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = left_child_index;
    }

    if (right_child_index >= 0 && arrays->low[current_index] < query_high &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = right_child_index;
    }
  }

  return overlap_count;
}

/*
 * Counts the nodes whose interval contains the query point, using an explicit
 * stack. Returns the number of matching nodes.
 */
uint32_t interval_stab_point_count(const IntervalNode *node_pool,
                                   int32_t root_index, int32_t query_point) {
  if (root_index < 0) {
    return 0;
  }

  int32_t pending_indices[TRAVERSAL_STACK_CAPACITY];
  size_t pending_count = 0;

  pending_indices[pending_count++] = root_index;

  uint32_t match_count = 0;

  while (pending_count > 0) {
    int32_t current_index = pending_indices[--pending_count];

    if (node_pool[current_index].max_high < query_point) {
      continue;
    }

    if (node_pool[current_index].low <= query_point &&
        query_point <= node_pool[current_index].high) {
      ++match_count;
    }

    if (node_pool[current_index].left_child >= 0 &&
        node_pool[node_pool[current_index].left_child].max_high >=
            query_point &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = node_pool[current_index].left_child;
    }

    if (node_pool[current_index].right_child >= 0 &&
        node_pool[current_index].low <= query_point &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = node_pool[current_index].right_child;
    }
  }

  return match_count;
}

/*
 * Scans every interval for overlap with the query and finds the widest
 * overlapping span. Returns the widest span among the overlapping intervals, or
 * 0 if none overlap.
 */
uint64_t interval_widest_overlap_scan(const int32_t *lows, const int32_t *highs,
                                      size_t interval_count, int32_t query_low,
                                      int32_t query_high) {
  uint64_t widest_span = 0;

  for (size_t i = 0; i < interval_count; ++i) {
    if (interval_overlap_closed(lows[i], highs[i], query_low, query_high)) {
      int64_t span = (int64_t)highs[i] - (int64_t)lows[i];

      if (span >= 0 && (uint64_t)span > widest_span) {
        widest_span = (uint64_t)span;
      }
    }
  }

  return widest_span;
}

/*
 * Finds the smallest high endpoint among the overlapping nodes, using an
 * explicit stack. Returns the smallest high endpoint, or INT32_MAX if none
 * overlap.
 */
int32_t interval_earliest_high_overlap(const IntervalNode *node_pool,
                                       int32_t root_index, int32_t query_low,
                                       int32_t query_high) {
  if (root_index < 0) {
    return INT32_MAX;
  }

  int32_t pending_indices[TRAVERSAL_STACK_CAPACITY];
  size_t pending_count = 0;

  pending_indices[pending_count++] = root_index;

  int32_t earliest_high = INT32_MAX;

  while (pending_count > 0) {
    int32_t current_index = pending_indices[--pending_count];

    if (node_pool[current_index].max_high < query_low) {
      continue;
    }

    if (interval_overlap_closed(node_pool[current_index].low,
                                node_pool[current_index].high, query_low,
                                query_high) &&
        node_pool[current_index].high < earliest_high) {
      earliest_high = node_pool[current_index].high;
    }

    if (node_pool[current_index].left_child >= 0 &&
        node_pool[node_pool[current_index].left_child].max_high >= query_low &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = node_pool[current_index].left_child;
    }

    if (node_pool[current_index].right_child >= 0 &&
        node_pool[current_index].low <= query_high &&
        pending_count < TRAVERSAL_STACK_CAPACITY) {
      pending_indices[pending_count++] = node_pool[current_index].right_child;
    }
  }

  return earliest_high;
}

/*
 * Builds two interval trees from generated intervals, queries them, and folds
 * the results into an exit code. Returns the checksum masked to 7 bits, plus 1
 * if the first argument byte is zero.
 */
int main(int argc, char **argv) {
  enum { INTERVAL_COUNT = 32 };

  IntervalNode iterative_pool[INTERVAL_COUNT];
  IntervalNode balanced_pool[INTERVAL_COUNT];
  IntervalStructOfArrays arrays;
  int32_t sorted_order[INTERVAL_COUNT];
  int32_t raw_lows[INTERVAL_COUNT];
  int32_t raw_highs[INTERVAL_COUNT];

  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1);

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t iterative_root = -1;

  for (int32_t i = 0; i < INTERVAL_COUNT; ++i) {
    int32_t low = (int32_t)(((uint32_t)i * 7u + seed * 3u) & 0x3fu);
    int32_t length = (int32_t)(((uint32_t)i * 5u + seed) & 0x0fu) + 1;

    raw_lows[i] = low;
    raw_highs[i] = low + length;
    iterative_pool[i].low = low;
    iterative_pool[i].high = low + length;
    iterative_root =
        interval_insert_iterative(iterative_pool, iterative_root, i);

    int32_t sorted_low = i * 3 + (int32_t)(seed & 0x3u);

    balanced_pool[i].low = sorted_low;
    balanced_pool[i].high = sorted_low + length;
    sorted_order[i] = i;
  }

  int32_t balanced_root = interval_build_balanced_recursive(
      balanced_pool, sorted_order, 0, INTERVAL_COUNT - 1);
  int32_t refreshed_max_high =
      interval_refresh_max_recursive(balanced_pool, balanced_root);

  for (int32_t i = 0; i < INTERVAL_COUNT; ++i) {
    arrays.low[i] = balanced_pool[i].low;
    arrays.high[i] = balanced_pool[i].high;
    arrays.max_high[i] = balanced_pool[i].max_high;
    arrays.left_child[i] = balanced_pool[i].left_child;
    arrays.right_child[i] = balanced_pool[i].right_child;
  }

  int32_t query_low = (int32_t)(seed & 0x1fu) + 5;
  int32_t query_high = query_low + 14;
  int32_t query_point = query_low + 6;

  uint64_t checksum = (uint64_t)(uint32_t)refreshed_max_high;

  checksum += (uint64_t)(uint32_t)(interval_find_first_recursive(
                                       iterative_pool, iterative_root,
                                       query_low, query_high) +
                                   1);
  checksum += (uint64_t)(uint32_t)(interval_find_first_iterative(
                                       balanced_pool, balanced_root, query_low,
                                       query_high) +
                                   1);
  checksum += interval_count_overlaps_stack(iterative_pool, iterative_root,
                                            query_low, query_high);
  checksum += interval_count_overlaps_struct_of_arrays(&arrays, balanced_root,
                                                       query_low, query_high);
  checksum +=
      interval_stab_point_count(balanced_pool, balanced_root, query_point);
  checksum += interval_widest_overlap_scan(raw_lows, raw_highs, INTERVAL_COUNT,
                                           query_low, query_high);
  checksum += (uint64_t)(uint32_t)(interval_earliest_high_overlap(
                                       balanced_pool, balanced_root, query_low,
                                       query_high) &
                                   0xff);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
