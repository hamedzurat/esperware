// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 63
#define EYTZINGER_MAX_STACK_DEPTH 64

/*
 * Recursively places sorted values into a 1-indexed Eytzinger layout in order.
 * Returns the next unused index into sorted.
 */
size_t eytzinger_build_recursive(const int32_t *sorted, size_t count,
                                 int32_t *layout, size_t node_index,
                                 size_t sorted_index) {
  if (node_index <= count) {
    sorted_index = eytzinger_build_recursive(sorted, count, layout,
                                             node_index << 1, sorted_index);
    layout[node_index] = sorted[sorted_index++];
    sorted_index = eytzinger_build_recursive(
        sorted, count, layout, (node_index << 1) | 1u, sorted_index);
  }

  return sorted_index;
}

/*
 * Builds the same Eytzinger layout as the recursive version, using an explicit
 * stack. Returns the number of values placed.
 */
size_t eytzinger_build_iterative(const int32_t *sorted, size_t count,
                                 int32_t *layout) {
  size_t stack[EYTZINGER_MAX_STACK_DEPTH];
  size_t stack_count = 0;
  size_t node_index = 1u;
  size_t sorted_index = 0;

  while (node_index <= count || stack_count > 0) {
    while (node_index <= count) {
      stack[stack_count] = node_index;
      ++stack_count;
      node_index <<= 1;
    }

    --stack_count;
    node_index = stack[stack_count];
    layout[node_index] = sorted[sorted_index];
    ++sorted_index;
    node_index = (node_index << 1) | 1u;
  }

  return sorted_index;
}

/*
 * Searches the layout with a branch on every comparison.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_branched(const int32_t *layout, size_t count,
                                 int32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    int32_t value = layout[node_index];

    if (value == target) {
      return node_index;
    }

    if (value < target) {
      node_index = 2u * node_index + 1u;
    } else {
      node_index = 2u * node_index;
    }
  }

  return 0;
}

/*
 * Searches the layout with a branchless child choice.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_branchless(const int32_t *layout, size_t count,
                                   int32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    node_index = 2u * node_index + (layout[node_index] < target ? 1u : 0u);
  }

  // Strip trailing right-turn bits to recover the last left-turn ancestor.
  while ((node_index & 1u) != 0u) {
    node_index >>= 1;
  }

  node_index >>= 1;

  return (node_index > 0 && layout[node_index] == target) ? node_index : 0;
}

/*
 * Searches the layout by building the child index with bit operations.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_bitshift_child(const int32_t *layout, size_t count,
                                       int32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    node_index = (node_index << 1) | (size_t)(layout[node_index] < target);
  }

  while ((node_index & 1u) != 0u) {
    node_index >>= 1;
  }

  node_index >>= 1;

  return (node_index > 0 && layout[node_index] == target) ? node_index : 0;
}

/*
 * Searches the layout through pointer offsets from the base address.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_pointer_offset(const int32_t *layout, size_t count,
                                       int32_t target) {
  const int32_t *base_pointer = layout;
  size_t node_index = 1u;

  while (node_index <= count) {
    int32_t value = *(base_pointer + node_index);

    if (value == target) {
      return node_index;
    }

    node_index = value < target ? (node_index << 1) + 1u : (node_index << 1);
  }

  return 0;
}

/*
 * Searches the layout with two levels of descent per loop iteration.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_unrolled_two(const int32_t *layout, size_t count,
                                     int32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    node_index = (node_index << 1) | (size_t)(layout[node_index] < target);

    if (node_index <= count) {
      node_index = (node_index << 1) | (size_t)(layout[node_index] < target);
    }
  }

  while ((node_index & 1u) != 0u) {
    node_index >>= 1;
  }

  node_index >>= 1;

  return (node_index > 0 && layout[node_index] == target) ? node_index : 0;
}

/*
 * Searches the layout as a full binary tree, stopping on an exact match.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_full_tree(const int32_t *layout, size_t count,
                                  int32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    int32_t value = layout[node_index];

    if (target < value) {
      node_index <<= 1;
    } else if (target > value) {
      node_index = (node_index << 1) + 1u;
    } else {
      return node_index;
    }
  }

  return 0;
}

/*
 * Finds the first value not less than target in the layout.
 * Returns its node index, or 0 if every value is less than target.
 */
size_t eytzinger_search_lower_bound(const int32_t *layout, size_t count,
                                    int32_t target) {
  size_t node_index = 1u;
  size_t best_node_index = 0;

  while (node_index <= count) {
    if (layout[node_index] < target) {
      node_index = (node_index << 1) | 1u;
    } else {
      best_node_index = node_index;
      node_index <<= 1;
    }
  }

  return best_node_index;
}

/*
 * Finds the first value greater than target in the layout.
 * Returns its node index, or 0 if no value is greater than target.
 */
size_t eytzinger_search_upper_bound(const int32_t *layout, size_t count,
                                    int32_t target) {
  size_t node_index = 1u;
  size_t best_node_index = 0;

  while (node_index <= count) {
    if (layout[node_index] <= target) {
      node_index = (node_index << 1) | 1u;
    } else {
      best_node_index = node_index;
      node_index <<= 1;
    }
  }

  return best_node_index;
}

/*
 * Searches a layout built from a descending array.
 * Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_descending(const int32_t *layout, size_t count,
                                   int32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    int32_t value = layout[node_index];

    if (value == target) {
      return node_index;
    }

    node_index = value > target ? (node_index << 1) | 1u : (node_index << 1);
  }

  return 0;
}

/*
 * Searches a layout of unsigned values using bit operations for the child
 * choice. Returns the node index of target, or 0 if it is absent.
 */
size_t eytzinger_search_unsigned_keys(const uint32_t *layout, size_t count,
                                      uint32_t target) {
  size_t node_index = 1u;

  while (node_index <= count) {
    node_index = (node_index << 1) | (size_t)(layout[node_index] < target);
  }

  while ((node_index & 1u) != 0u) {
    node_index >>= 1;
  }

  node_index >>= 1;

  return (node_index > 0 && layout[node_index] == target) ? node_index : 0;
}

/*
 * Runs every Eytzinger build and search variant on the same generated values.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int32_t sorted[VALUE_COUNT];
  int32_t descending_values[VALUE_COUNT];
  int32_t layout_recursive[VALUE_COUNT + 1];
  int32_t layout_iterative[VALUE_COUNT + 1];
  int32_t layout_descending[VALUE_COUNT + 1];
  uint32_t layout_unsigned[VALUE_COUNT + 1];

  layout_recursive[0] = 0;
  layout_iterative[0] = 0;
  layout_descending[0] = 0;
  layout_unsigned[0] = 0;

  int32_t value_base = (int32_t)((unsigned)argc & 0x1fu);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value = value_base + (int32_t)(i * 2u);

    sorted[i] = value;
    descending_values[VALUE_COUNT - 1u - i] = value;
  }

  size_t accumulator = 0;

  accumulator +=
      eytzinger_build_recursive(sorted, VALUE_COUNT, layout_recursive, 1u, 0);
  accumulator +=
      eytzinger_build_iterative(sorted, VALUE_COUNT, layout_iterative);
  accumulator += eytzinger_build_iterative(descending_values, VALUE_COUNT,
                                           layout_descending);

  for (size_t i = 1u; i <= VALUE_COUNT; ++i) {
    layout_unsigned[i] = (uint32_t)layout_recursive[i];
  }

  int32_t target = sorted[(size_t)argc % VALUE_COUNT];
  uint32_t unsigned_target =
      (uint32_t)sorted[((size_t)argc + 11u) % VALUE_COUNT];

  accumulator +=
      eytzinger_search_branched(layout_recursive, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_branchless(layout_iterative, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_bitshift_child(layout_recursive, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_pointer_offset(layout_iterative, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_unrolled_two(layout_recursive, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_full_tree(layout_iterative, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_lower_bound(layout_recursive, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_upper_bound(layout_iterative, VALUE_COUNT, target);
  accumulator +=
      eytzinger_search_descending(layout_descending, VALUE_COUNT, target);
  accumulator += eytzinger_search_unsigned_keys(layout_unsigned, VALUE_COUNT,
                                                unsigned_target);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
