// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define NIL_INDEX 0xffffffffu
#define NODE_CAPACITY 32u
#define SATURATING_MAX_COUNT 15u
#define OPERATION_COUNT 16u
#define PAYLOAD_MASK 0x1fu
#define CHAIN_STEP_LIMIT 8u
#define CHAIN_DEPTH_LIMIT 6u
#define EXIT_CODE_MASK 0x7fu

struct ReferenceNode {
  uint32_t reference_count;
  uint32_t child_index;
  uint32_t payload;
  uint8_t is_alive;
};

struct ReferenceBinaryNode {
  uint32_t reference_count;
  uint32_t left_index;
  uint32_t right_index;
  uint32_t payload;
  uint8_t is_alive;
};

struct ReferenceDelta {
  uint32_t index;
  int32_t delta;
};

/*
 * Adds a reference to a live node, unless the index is out of range or the
 * count is at its maximum. Returns the new count, the unchanged maximum count,
 * or 0 if the node is missing or dead.
 */
uint32_t reference_count_retain_checked(struct ReferenceNode *nodes,
                                        size_t node_count, uint32_t index) {
  if (index >= node_count || nodes[index].is_alive == 0) {
    return 0;
  }

  if (nodes[index].reference_count == UINT32_MAX) {
    return nodes[index].reference_count;
  }

  nodes[index].reference_count += 1u;
  return nodes[index].reference_count;
}

/*
 * Adds a reference to a counter, clamping it at SATURATING_MAX_COUNT.
 * Returns the new counter value, or 0 if the index is out of range.
 */
uint32_t reference_count_retain_saturating(uint32_t *counters,
                                           size_t counter_count,
                                           uint32_t index) {
  if (index >= counter_count) {
    return 0;
  }

  uint32_t current_count = counters[index];
  uint32_t next_count = current_count < SATURATING_MAX_COUNT
                            ? current_count + 1u
                            : SATURATING_MAX_COUNT;

  counters[index] = next_count;
  return next_count;
}

/*
 * Drops a reference from a live node and frees the node when its count reaches
 * zero. Returns the freed payload plus one if the node was freed, otherwise 0.
 */
uint32_t reference_count_release_eager(struct ReferenceNode *nodes,
                                       size_t node_count, uint32_t index) {
  if (index >= node_count || nodes[index].is_alive == 0 ||
      nodes[index].reference_count == 0) {
    return 0;
  }

  nodes[index].reference_count -= 1u;
  if (nodes[index].reference_count == 0) {
    nodes[index].is_alive = 0;
    uint32_t freed_payload = nodes[index].payload;

    nodes[index].payload = 0;
    return freed_payload + 1u;
  }

  return 0;
}

/*
 * Drops a reference from a node using arithmetic masks instead of branches.
 * Returns the freed payload plus one if the node was freed, otherwise 0.
 */
uint32_t reference_count_release_branchless(struct ReferenceNode *nodes,
                                            size_t node_count, uint32_t index) {
  if (index >= node_count) {
    return 0;
  }

  uint32_t active_flag = (uint32_t)(nodes[index].is_alive != 0 &&
                                    nodes[index].reference_count > 0);
  uint32_t next_count = nodes[index].reference_count - active_flag;
  uint32_t newly_dead_flag = active_flag & (uint32_t)(next_count == 0);
  uint32_t survives_flag = newly_dead_flag ^ 1u;
  uint32_t keep_mask = (uint32_t)0 - survives_flag;

  nodes[index].reference_count = next_count;
  nodes[index].is_alive =
      (uint8_t)((uint32_t)nodes[index].is_alive & survives_flag);

  uint32_t freed_payload =
      nodes[index].payload & ((uint32_t)0 - newly_dead_flag);

  nodes[index].payload &= keep_mask;
  return freed_payload + newly_dead_flag;
}

/*
 * Drops a reference from a chain of nodes, following child links for at most
 * step_limit steps. Returns the total freed payload plus one for each node
 * freed.
 */
uint32_t reference_count_release_chain_iterative(struct ReferenceNode *nodes,
                                                 size_t node_count,
                                                 uint32_t root_index,
                                                 uint32_t step_limit) {
  uint32_t freed_total = 0;
  uint32_t current_index = root_index;
  uint32_t step_count = 0;

  while (current_index < node_count && step_count < step_limit &&
         nodes[current_index].is_alive != 0 &&
         nodes[current_index].reference_count > 0) {
    nodes[current_index].reference_count -= 1u;
    if (nodes[current_index].reference_count != 0) {
      break;
    }

    nodes[current_index].is_alive = 0;
    freed_total += nodes[current_index].payload + 1u;
    current_index = nodes[current_index].child_index;
    step_count += 1u;
  }

  return freed_total;
}

/*
 * Drops a reference from a node and, if it is freed, recurses into its child up
 * to depth levels. Returns the total freed payload plus one for each node
 * freed.
 */
uint32_t reference_count_release_chain_recursive(struct ReferenceNode *nodes,
                                                 size_t node_count,
                                                 uint32_t index,
                                                 uint32_t depth) {
  if (depth == 0 || index >= node_count || nodes[index].is_alive == 0 ||
      nodes[index].reference_count == 0) {
    return 0;
  }

  nodes[index].reference_count -= 1u;
  if (nodes[index].reference_count != 0) {
    return 0;
  }

  nodes[index].is_alive = 0;
  uint32_t freed_total = nodes[index].payload + 1u;
  uint32_t child_freed_total = reference_count_release_chain_recursive(
      nodes, node_count, nodes[index].child_index, depth - 1u);

  return freed_total + child_freed_total;
}

/*
 * Drops a reference from a binary tree using an explicit stack, freeing nodes
 * whose count reaches zero. Returns the total freed payload plus one for each
 * node freed.
 */
uint32_t reference_count_release_tree_with_stack(
    struct ReferenceBinaryNode *nodes, size_t node_count, uint32_t root_index) {
  uint32_t stack[NODE_CAPACITY];
  size_t top = 0;
  uint32_t freed_total = 0;

  if (root_index < node_count) {
    stack[top++] = root_index;
  }

  while (top > 0) {
    uint32_t index = stack[--top];
    if (index >= node_count || nodes[index].is_alive == 0 ||
        nodes[index].reference_count == 0) {
      continue;
    }

    nodes[index].reference_count -= 1u;
    if (nodes[index].reference_count == 0) {
      nodes[index].is_alive = 0;
      freed_total += nodes[index].payload + 1u;

      if (nodes[index].left_index < node_count && top < NODE_CAPACITY) {
        stack[top++] = nodes[index].left_index;
      }

      if (nodes[index].right_index < node_count && top < NODE_CAPACITY) {
        stack[top++] = nodes[index].right_index;
      }
    }
  }

  return freed_total;
}

/*
 * Adds a reference to each listed node that is alive and below the maximum
 * count, using separate arrays. Returns the sum of the new counts for the nodes
 * that were updated.
 */
uint32_t reference_count_retain_separate_arrays(uint32_t *reference_counts,
                                                uint8_t *alive_flags,
                                                size_t node_count,
                                                const uint32_t *indices,
                                                size_t index_count) {
  uint32_t sum = 0;

  for (size_t i = 0; i < index_count; ++i) {
    uint32_t index = indices[i];
    if (index < node_count && alive_flags[index] != 0 &&
        reference_counts[index] < UINT32_MAX) {
      reference_counts[index] += 1u;
      sum += reference_counts[index];
    }
  }

  return sum;
}

/*
 * Stores the index of every live node whose count is zero, up to
 * zero_entry_capacity entries. Returns the number of entries stored.
 */
size_t reference_count_collect_zero_entries(const struct ReferenceNode *nodes,
                                            size_t node_count,
                                            uint32_t *zero_entries,
                                            size_t zero_entry_capacity) {
  size_t zero_entry_count = 0;

  for (size_t i = 0; i < node_count && zero_entry_count < zero_entry_capacity;
       ++i) {
    if (nodes[i].is_alive != 0 && nodes[i].reference_count == 0) {
      zero_entries[zero_entry_count++] = (uint32_t)i;
    }
  }

  return zero_entry_count;
}

/*
 * Frees each listed zero-count node that is still alive and still has a zero
 * count. Returns the total freed payload plus one for each node freed.
 */
uint32_t reference_count_reconcile_zero_entries(struct ReferenceNode *nodes,
                                                size_t node_count,
                                                const uint32_t *zero_entries,
                                                size_t zero_entry_count) {
  uint32_t reclaimed_total = 0;

  for (size_t i = 0; i < zero_entry_count; ++i) {
    uint32_t index = zero_entries[i];
    if (index < node_count && nodes[index].is_alive != 0 &&
        nodes[index].reference_count == 0) {
      nodes[index].is_alive = 0;
      reclaimed_total += nodes[index].payload + 1u;
      nodes[index].payload = 0;
    }
  }

  return reclaimed_total;
}

/*
 * Applies each delta to its counter, clamping at zero for negative deltas.
 * Returns the number of counters that are zero after all deltas are applied.
 */
uint32_t reference_count_coalesce_deltas(uint32_t *reference_counts,
                                         size_t node_count,
                                         const struct ReferenceDelta *deltas,
                                         size_t delta_count) {
  uint32_t zero_total = 0;

  for (size_t i = 0; i < delta_count; ++i) {
    uint32_t index = deltas[i].index;
    if (index >= node_count) {
      continue;
    }

    int32_t delta = deltas[i].delta;
    if (delta > 0 && reference_counts[index] < UINT32_MAX - (uint32_t)delta) {
      reference_counts[index] += (uint32_t)delta;
    } else if (delta < 0) {
      uint32_t subtrahend = (uint32_t)(-(int64_t)delta);
      reference_counts[index] = reference_counts[index] > subtrahend
                                    ? reference_counts[index] - subtrahend
                                    : 0u;
    }
  }

  for (size_t i = 0; i < node_count; ++i) {
    zero_total += (uint32_t)(reference_counts[i] == 0);
  }

  return zero_total;
}

/*
 * Frees live nodes that only cyclic references keep alive, scanning from
 * start_index (trial deletion). Returns the number of nodes freed.
 */
uint32_t reference_count_sweep_trial_deletion(struct ReferenceNode *nodes,
                                              size_t node_count,
                                              uint32_t start_index) {
  uint32_t trial_counts[NODE_CAPACITY];

  for (size_t i = 0; i < node_count; ++i) {
    trial_counts[i] = nodes[i].reference_count;
  }

  for (size_t i = 0; i < node_count; ++i) {
    uint32_t child_index = nodes[i].child_index;
    if (nodes[i].is_alive != 0 && child_index < node_count &&
        trial_counts[child_index] > 0) {
      trial_counts[child_index] -= 1u;
    }
  }

  uint32_t cyclic_dead_count = 0;

  for (size_t step = 0; step < node_count; ++step) {
    uint32_t index = (start_index + (uint32_t)step) % (uint32_t)node_count;
    if (nodes[index].is_alive != 0 && trial_counts[index] == 0) {
      nodes[index].is_alive = 0;
      cyclic_dead_count += 1u;
    }
  }

  return cyclic_dead_count;
}

/*
 * Runs every reference count routine on generated data.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct ReferenceNode nodes[NODE_CAPACITY];
  struct ReferenceBinaryNode tree[NODE_CAPACITY];
  uint32_t saturating_counts[NODE_CAPACITY];
  uint32_t separate_reference_counts[NODE_CAPACITY];
  uint8_t separate_alive_flags[NODE_CAPACITY];
  uint32_t zero_entries[NODE_CAPACITY];
  uint32_t retain_indices[OPERATION_COUNT];
  struct ReferenceDelta deltas[OPERATION_COUNT];

  for (size_t i = 0; i < NODE_CAPACITY; ++i) {
    nodes[i].reference_count = (uint32_t)((i + seed) % 4u);
    nodes[i].child_index = i + 1u < NODE_CAPACITY ? (uint32_t)(i + 1u) : 0u;
    nodes[i].payload = (uint32_t)((i * 3u + seed) & PAYLOAD_MASK);
    nodes[i].is_alive = 1u;

    tree[i].reference_count = 1u + (uint32_t)((i + seed) & 1u);
    tree[i].left_index =
        (2u * i + 1u < NODE_CAPACITY) ? (uint32_t)(2u * i + 1u) : NIL_INDEX;
    tree[i].right_index =
        (2u * i + 2u < NODE_CAPACITY) ? (uint32_t)(2u * i + 2u) : NIL_INDEX;
    tree[i].payload = (uint32_t)(i + (seed & 7u));
    tree[i].is_alive = 1u;

    saturating_counts[i] = (uint32_t)(SATURATING_MAX_COUNT - (i % 5u));
    separate_reference_counts[i] = (uint32_t)((i + seed) % 3u);
    separate_alive_flags[i] = (uint8_t)(i % 7u != 0u);
  }

  for (size_t i = 0; i < OPERATION_COUNT; ++i) {
    retain_indices[i] = (uint32_t)((i * 3u + seed) % NODE_CAPACITY);
    deltas[i].index = (uint32_t)((i * 5u + seed) % NODE_CAPACITY);
    deltas[i].delta = (i & 1u) ? 1 : -1;
  }

  uint32_t total_result = 0;
  uint32_t start_index = seed % NODE_CAPACITY;

  total_result +=
      reference_count_retain_checked(nodes, NODE_CAPACITY, start_index);
  total_result += reference_count_retain_saturating(saturating_counts,
                                                    NODE_CAPACITY, start_index);
  total_result += reference_count_release_eager(
      nodes, NODE_CAPACITY, (start_index + 1u) % NODE_CAPACITY);
  total_result += reference_count_release_branchless(
      nodes, NODE_CAPACITY, (start_index + 2u) % NODE_CAPACITY);
  total_result += reference_count_release_chain_iterative(
      nodes, NODE_CAPACITY, (start_index + 3u) % NODE_CAPACITY,
      CHAIN_STEP_LIMIT);
  total_result += reference_count_release_chain_recursive(
      nodes, NODE_CAPACITY, (start_index + 7u) % NODE_CAPACITY,
      CHAIN_DEPTH_LIMIT);
  total_result +=
      reference_count_release_tree_with_stack(tree, NODE_CAPACITY, 0u);
  total_result += reference_count_retain_separate_arrays(
      separate_reference_counts, separate_alive_flags, NODE_CAPACITY,
      retain_indices, OPERATION_COUNT);

  size_t zero_entry_count = reference_count_collect_zero_entries(
      nodes, NODE_CAPACITY, zero_entries, NODE_CAPACITY);

  total_result += (uint32_t)zero_entry_count;
  total_result += reference_count_reconcile_zero_entries(
      nodes, NODE_CAPACITY, zero_entries, zero_entry_count);
  total_result += reference_count_coalesce_deltas(
      separate_reference_counts, NODE_CAPACITY, deltas, OPERATION_COUNT);
  total_result +=
      reference_count_sweep_trial_deletion(nodes, NODE_CAPACITY, start_index);

  return (int)(total_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
