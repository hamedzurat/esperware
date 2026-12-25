// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define ITEM_COUNT 12
#define PREFIX_COUNT (ITEM_COUNT + 1)
#define STACK_CAPACITY 64u
#define QUEUE_CAPACITY 256u
#define HEAP_CAPACITY 256u
#define DP_CAPACITY_LIMIT 256u

struct KnapsackItem {
  uint32_t weight;
  uint32_t value;
};

struct SearchNode {
  uint32_t item_index;
  uint32_t weight;
  uint32_t value;
  uint32_t bound;
};

/*
 * Bounds the remaining value by adding every item value from item_index onward.
 * Returns the current value plus the suffix value sum.
 */
uint32_t bound_suffix_sum(const struct KnapsackItem *items, size_t item_count,
                          size_t item_index, uint32_t value) {
  uint32_t total_value = value;

  for (size_t i = item_index; i < item_count; ++i) {
    total_value += items[i].value;
  }

  return total_value;
}

/*
 * Bounds the remaining value by greedily filling the leftover capacity with
 * fractions of items. Returns an upper bound on the total value reachable from
 * this node.
 */
uint32_t bound_fractional_integer(const struct KnapsackItem *items,
                                  size_t item_count, size_t item_index,
                                  uint32_t capacity, uint32_t weight,
                                  uint32_t value) {
  if (weight >= capacity) {
    return 0u;
  }

  uint32_t bound = value;
  uint32_t remaining_capacity = capacity - weight;

  for (size_t i = item_index; i < item_count; ++i) {
    if (items[i].weight <= remaining_capacity) {
      remaining_capacity -= items[i].weight;
      bound += items[i].value;
    } else {
      uint64_t fraction_value =
          ((uint64_t)items[i].value * (uint64_t)remaining_capacity) /
          (uint64_t)items[i].weight;

      bound += (uint32_t)fraction_value;
      break;
    }
  }

  return bound;
}

/*
 * Bounds the remaining value using prefix sums over the items sorted by ratio.
 * Returns an upper bound on the total value reachable from this node.
 */
uint32_t bound_fractional_prefix_fast(const uint32_t *prefix_weights,
                                      const uint32_t *prefix_values,
                                      const struct KnapsackItem *items,
                                      size_t item_count, size_t item_index,
                                      uint32_t capacity, uint32_t weight,
                                      uint32_t value) {
  if (weight >= capacity) {
    return 0u;
  }

  uint32_t remaining_capacity = capacity - weight;
  uint32_t base_weight = prefix_weights[item_index];
  size_t fitting_end_index = item_index;

  while (fitting_end_index < item_count &&
         prefix_weights[fitting_end_index + 1] - base_weight <=
             remaining_capacity) {
    ++fitting_end_index;
  }

  uint32_t bound =
      value + (prefix_values[fitting_end_index] - prefix_values[item_index]);

  if (fitting_end_index < item_count) {
    uint32_t used_weight = prefix_weights[fitting_end_index] - base_weight;
    uint32_t leftover_capacity = remaining_capacity - used_weight;
    uint64_t fraction_value = ((uint64_t)items[fitting_end_index].value *
                               (uint64_t)leftover_capacity) /
                              (uint64_t)items[fitting_end_index].weight;

    bound += (uint32_t)fraction_value;
  }

  return bound;
}

/*
 * Sorts the items in place by value over weight, highest ratio first.
 * Returns nothing.
 */
void sort_items_by_ratio(struct KnapsackItem *items, size_t item_count) {
  for (size_t i = 1; i < item_count; ++i) {
    struct KnapsackItem key_item = items[i];
    size_t j = i;

    while (j > 0u) {
      uint64_t left_product =
          (uint64_t)key_item.value * (uint64_t)items[j - 1u].weight;
      uint64_t right_product =
          (uint64_t)items[j - 1u].value * (uint64_t)key_item.weight;

      if (left_product <= right_product) {
        break;
      }

      items[j] = items[j - 1u];
      --j;
    }

    items[j] = key_item;
  }
}

/*
 * Sorts the items in place by value, largest first.
 * Returns nothing.
 */
void sort_items_by_value_descending(struct KnapsackItem *items,
                                    size_t item_count) {
  for (size_t i = 1; i < item_count; ++i) {
    struct KnapsackItem key_item = items[i];
    size_t j = i;

    while (j > 0u && items[j - 1u].value < key_item.value) {
      items[j] = items[j - 1u];
      --j;
    }

    items[j] = key_item;
  }
}

/*
 * Builds a feasible solution by taking every item that still fits, in the given
 * order. Returns the total value taken.
 */
uint32_t greedy_lower_bound(const struct KnapsackItem *items, size_t item_count,
                            uint32_t capacity) {
  uint32_t total_weight = 0u;
  uint32_t total_value = 0u;

  for (size_t i = 0; i < item_count; ++i) {
    if (total_weight + items[i].weight <= capacity) {
      total_weight += items[i].weight;
      total_value += items[i].value;
    }
  }

  return total_value;
}

/*
 * Explores take and skip choices recursively, pruning with the suffix sum
 * bound. Updates best_value in place and returns nothing.
 */
void bnb_dfs_recursive_naive(const struct KnapsackItem *items,
                             size_t item_count, size_t item_index,
                             uint32_t capacity, uint32_t current_weight,
                             uint32_t current_value, uint32_t *best_value) {
  if (current_weight <= capacity && current_value > *best_value) {
    *best_value = current_value;
  }

  if (item_index >= item_count || current_weight >= capacity) {
    return;
  }

  if (bound_suffix_sum(items, item_count, item_index, current_value) <=
      *best_value) {
    return;
  }

  if (current_weight + items[item_index].weight <= capacity) {
    bnb_dfs_recursive_naive(items, item_count, item_index + 1u, capacity,
                            current_weight + items[item_index].weight,
                            current_value + items[item_index].value,
                            best_value);
  }

  bnb_dfs_recursive_naive(items, item_count, item_index + 1u, capacity,
                          current_weight, current_value, best_value);
}

/*
 * Explores take and skip choices recursively, pruning with the fractional
 * bound. Updates best_value in place and returns nothing.
 */
void bnb_dfs_recursive_fractional(const struct KnapsackItem *items,
                                  size_t item_count, size_t item_index,
                                  uint32_t capacity, uint32_t current_weight,
                                  uint32_t current_value,
                                  uint32_t *best_value) {
  if (current_weight <= capacity && current_value > *best_value) {
    *best_value = current_value;
  }

  if (item_index >= item_count || current_weight >= capacity) {
    return;
  }

  if (bound_fractional_integer(items, item_count, item_index, capacity,
                               current_weight, current_value) <= *best_value) {
    return;
  }

  if (current_weight + items[item_index].weight <= capacity) {
    bnb_dfs_recursive_fractional(items, item_count, item_index + 1u, capacity,
                                 current_weight + items[item_index].weight,
                                 current_value + items[item_index].value,
                                 best_value);
  }

  if (bound_fractional_integer(items, item_count, item_index + 1u, capacity,
                               current_weight, current_value) > *best_value) {
    bnb_dfs_recursive_fractional(items, item_count, item_index + 1u, capacity,
                                 current_weight, current_value, best_value);
  }
}

/*
 * Explores take and skip choices depth first with an explicit stack.
 * Returns the best total value found.
 */
uint32_t bnb_dfs_iterative_stack(const struct KnapsackItem *items,
                                 size_t item_count, uint32_t capacity) {
  struct SearchNode stack[STACK_CAPACITY];
  size_t stack_top = 0;
  uint32_t best_value = greedy_lower_bound(items, item_count, capacity);

  stack[stack_top] = (struct SearchNode){
      0u, 0u, 0u,
      bound_fractional_integer(items, item_count, 0u, capacity, 0u, 0u)};
  ++stack_top;

  while (stack_top > 0u) {
    --stack_top;

    struct SearchNode current_node = stack[stack_top];

    if (current_node.value > best_value) {
      best_value = current_node.value;
    }

    if (current_node.item_index >= item_count ||
        current_node.bound <= best_value) {
      continue;
    }

    uint32_t exclude_bound = bound_fractional_integer(
        items, item_count, current_node.item_index + 1u, capacity,
        current_node.weight, current_node.value);

    if (exclude_bound > best_value && stack_top < STACK_CAPACITY) {
      stack[stack_top] =
          (struct SearchNode){current_node.item_index + 1u, current_node.weight,
                              current_node.value, exclude_bound};
      ++stack_top;
    }

    uint32_t next_weight =
        current_node.weight + items[current_node.item_index].weight;

    if (next_weight <= capacity && stack_top < STACK_CAPACITY) {
      uint32_t next_value =
          current_node.value + items[current_node.item_index].value;

      if (next_value > best_value) {
        best_value = next_value;
      }

      uint32_t include_bound = bound_fractional_integer(
          items, item_count, current_node.item_index + 1u, capacity,
          next_weight, next_value);

      if (include_bound > best_value) {
        stack[stack_top] =
            (struct SearchNode){current_node.item_index + 1u, next_weight,
                                next_value, include_bound};
        ++stack_top;
      }
    }
  }

  return best_value;
}

/*
 * Explores take and skip choices breadth first with a fixed-size queue.
 * Returns the best total value found.
 */
uint32_t bnb_bfs_queue(const struct KnapsackItem *items, size_t item_count,
                       uint32_t capacity) {
  struct SearchNode queue[QUEUE_CAPACITY];
  size_t queue_head = 0;
  size_t queue_tail = 0;
  uint32_t best_value = greedy_lower_bound(items, item_count, capacity);

  queue[queue_tail] = (struct SearchNode){
      0u, 0u, 0u,
      bound_fractional_integer(items, item_count, 0u, capacity, 0u, 0u)};
  ++queue_tail;

  while (queue_head != queue_tail) {
    struct SearchNode current_node = queue[queue_head];

    queue_head = (queue_head + 1u) & (QUEUE_CAPACITY - 1u);

    if (current_node.item_index >= item_count ||
        current_node.bound <= best_value) {
      continue;
    }

    uint32_t next_weight =
        current_node.weight + items[current_node.item_index].weight;

    if (next_weight <= capacity) {
      uint32_t next_value =
          current_node.value + items[current_node.item_index].value;

      if (next_value > best_value) {
        best_value = next_value;
      }

      uint32_t include_bound = bound_fractional_integer(
          items, item_count, current_node.item_index + 1u, capacity,
          next_weight, next_value);

      if (include_bound > best_value &&
          ((queue_tail + 1u) & (QUEUE_CAPACITY - 1u)) != queue_head) {
        queue[queue_tail] =
            (struct SearchNode){current_node.item_index + 1u, next_weight,
                                next_value, include_bound};
        queue_tail = (queue_tail + 1u) & (QUEUE_CAPACITY - 1u);
      }
    }

    uint32_t exclude_bound = bound_fractional_integer(
        items, item_count, current_node.item_index + 1u, capacity,
        current_node.weight, current_node.value);

    if (exclude_bound > best_value &&
        ((queue_tail + 1u) & (QUEUE_CAPACITY - 1u)) != queue_head) {
      queue[queue_tail] =
          (struct SearchNode){current_node.item_index + 1u, current_node.weight,
                              current_node.value, exclude_bound};
      queue_tail = (queue_tail + 1u) & (QUEUE_CAPACITY - 1u);
    }
  }

  return best_value;
}

/*
 * Explores the search tree best bound first, using a binary max heap ordered by
 * bound. Returns the best total value found.
 */
uint32_t bnb_best_first_heap(const struct KnapsackItem *items,
                             size_t item_count, uint32_t capacity) {
  struct SearchNode heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  uint32_t best_value = greedy_lower_bound(items, item_count, capacity);

  heap[heap_size] = (struct SearchNode){
      0u, 0u, 0u,
      bound_fractional_integer(items, item_count, 0u, capacity, 0u, 0u)};
  ++heap_size;

  while (heap_size > 0u) {
    struct SearchNode current_node = heap[0];

    --heap_size;
    heap[0] = heap[heap_size];

    size_t parent_index = 0;

    while (parent_index * 2u + 1u < heap_size) {
      size_t child_index = parent_index * 2u + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].bound > heap[child_index].bound) {
        ++child_index;
      }

      if (heap[parent_index].bound >= heap[child_index].bound) {
        break;
      }

      struct SearchNode swapped_node = heap[parent_index];

      heap[parent_index] = heap[child_index];
      heap[child_index] = swapped_node;
      parent_index = child_index;
    }

    if (current_node.bound <= best_value ||
        current_node.item_index >= item_count) {
      continue;
    }

    for (uint32_t take_item = 0u; take_item < 2u; ++take_item) {
      uint32_t next_weight =
          current_node.weight +
          (take_item != 0u ? items[current_node.item_index].weight : 0u);
      uint32_t next_value =
          current_node.value +
          (take_item != 0u ? items[current_node.item_index].value : 0u);

      if (next_weight > capacity) {
        continue;
      }

      if (next_value > best_value) {
        best_value = next_value;
      }

      uint32_t node_bound = bound_fractional_integer(
          items, item_count, current_node.item_index + 1u, capacity,
          next_weight, next_value);

      if (node_bound > best_value && heap_size < HEAP_CAPACITY) {
        size_t new_index = heap_size;

        ++heap_size;
        heap[new_index] = (struct SearchNode){
            current_node.item_index + 1u, next_weight, next_value, node_bound};

        while (new_index > 0u &&
               heap[(new_index - 1u) / 2u].bound < heap[new_index].bound) {
          struct SearchNode swapped_node = heap[new_index];

          heap[new_index] = heap[(new_index - 1u) / 2u];
          heap[(new_index - 1u) / 2u] = swapped_node;
          new_index = (new_index - 1u) / 2u;
        }
      }
    }
  }

  return best_value;
}

/*
 * Explores the search tree best bound first, finding the best node by a linear
 * scan of the pool. Returns the best total value found.
 */
uint32_t bnb_best_first_scan(const struct KnapsackItem *items,
                             size_t item_count, uint32_t capacity) {
  struct SearchNode node_pool[HEAP_CAPACITY];
  size_t pool_size = 0;
  uint32_t best_value = greedy_lower_bound(items, item_count, capacity);

  node_pool[pool_size] = (struct SearchNode){
      0u, 0u, 0u,
      bound_fractional_integer(items, item_count, 0u, capacity, 0u, 0u)};
  ++pool_size;

  while (pool_size > 0u) {
    size_t best_node_index = 0;

    for (size_t i = 1; i < pool_size; ++i) {
      if (node_pool[i].bound > node_pool[best_node_index].bound) {
        best_node_index = i;
      }
    }

    struct SearchNode current_node = node_pool[best_node_index];

    --pool_size;
    node_pool[best_node_index] = node_pool[pool_size];

    if (current_node.bound <= best_value ||
        current_node.item_index >= item_count) {
      continue;
    }

    uint32_t next_weight =
        current_node.weight + items[current_node.item_index].weight;
    uint32_t next_value =
        current_node.value + items[current_node.item_index].value;

    if (next_weight <= capacity && next_value > best_value) {
      best_value = next_value;
    }

    if (next_weight <= capacity && pool_size < HEAP_CAPACITY) {
      uint32_t include_bound = bound_fractional_integer(
          items, item_count, current_node.item_index + 1u, capacity,
          next_weight, next_value);

      if (include_bound > best_value) {
        node_pool[pool_size] =
            (struct SearchNode){current_node.item_index + 1u, next_weight,
                                next_value, include_bound};
        ++pool_size;
      }
    }

    if (pool_size < HEAP_CAPACITY) {
      uint32_t exclude_bound = bound_fractional_integer(
          items, item_count, current_node.item_index + 1u, capacity,
          current_node.weight, current_node.value);

      if (exclude_bound > best_value) {
        node_pool[pool_size] = (struct SearchNode){
            current_node.item_index + 1u, current_node.weight,
            current_node.value, exclude_bound};
        ++pool_size;
      }
    }
  }

  return best_value;
}

/*
 * Solves the 0/1 knapsack exactly with a table indexed by capacity, not by
 * search. Returns the best total value, or 0 if capacity exceeds
 * DP_CAPACITY_LIMIT.
 */
uint32_t maximum_value_within_capacity_table(const struct KnapsackItem *items,
                                             size_t item_count,
                                             uint32_t capacity) {
  uint32_t best_by_capacity[DP_CAPACITY_LIMIT + 1u];

  if (capacity > DP_CAPACITY_LIMIT) {
    return 0u;
  }

  for (uint32_t cap_index = 0; cap_index <= capacity; ++cap_index) {
    best_by_capacity[cap_index] = 0u;
  }

  for (size_t item_index = 0; item_index < item_count; ++item_index) {
    uint32_t item_weight = items[item_index].weight;
    uint32_t item_value = items[item_index].value;

    // Walk capacities downwards so each item is used at most once.
    for (uint32_t cap_index = capacity + 1u; cap_index-- > item_weight;) {
      uint32_t with_item =
          best_by_capacity[cap_index - item_weight] + item_value;

      if (with_item > best_by_capacity[cap_index]) {
        best_by_capacity[cap_index] = with_item;
      }
    }
  }

  return best_by_capacity[capacity];
}

/*
 * Runs every branch and bound variant on the same generated items.
 * Returns an exit code derived from the bounds and the best values found.
 */
int main(int argc, char **argv) {
  const size_t item_count = ITEM_COUNT;
  struct KnapsackItem items_by_ratio[ITEM_COUNT];
  struct KnapsackItem items_by_value[ITEM_COUNT];
  uint32_t seed = (uint32_t)argc * 23u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t weight = 3u + ((seed + (uint32_t)i * 7u) % 13u);
    uint32_t value = 5u + ((seed * 3u + (uint32_t)i * 11u) % 29u);

    items_by_ratio[i] = (struct KnapsackItem){weight, value};
    items_by_value[i] = (struct KnapsackItem){weight, value};
  }

  sort_items_by_ratio(items_by_ratio, item_count);
  sort_items_by_value_descending(items_by_value, item_count);

  uint32_t prefix_weights[PREFIX_COUNT];
  uint32_t prefix_values[PREFIX_COUNT];

  prefix_weights[0] = 0u;
  prefix_values[0] = 0u;

  for (size_t i = 0; i < item_count; ++i) {
    prefix_weights[i + 1u] = prefix_weights[i] + items_by_ratio[i].weight;
    prefix_values[i + 1u] = prefix_values[i] + items_by_ratio[i].value;
  }

  uint32_t capacity = 32u + (seed & 0xfu);
  uint32_t suffix_sum_bound =
      bound_suffix_sum(items_by_ratio, item_count, 0u, 0u);
  uint32_t fractional_bound = bound_fractional_integer(
      items_by_ratio, item_count, 0u, capacity, 0u, 0u);
  uint32_t prefix_fast_bound = bound_fractional_prefix_fast(
      prefix_weights, prefix_values, items_by_ratio, item_count, 0u, capacity,
      0u, 0u);
  uint32_t greedy_bound =
      greedy_lower_bound(items_by_ratio, item_count, capacity);
  uint32_t dfs_naive_best = greedy_bound;
  uint32_t dfs_fractional_best = greedy_bound;

  bnb_dfs_recursive_naive(items_by_value, item_count, 0u, capacity, 0u, 0u,
                          &dfs_naive_best);
  bnb_dfs_recursive_fractional(items_by_ratio, item_count, 0u, capacity, 0u, 0u,
                               &dfs_fractional_best);

  uint32_t iterative_stack_best =
      bnb_dfs_iterative_stack(items_by_ratio, item_count, capacity);
  uint32_t queue_best = bnb_bfs_queue(items_by_ratio, item_count, capacity);
  uint32_t heap_best =
      bnb_best_first_heap(items_by_ratio, item_count, capacity);
  uint32_t scan_best =
      bnb_best_first_scan(items_by_ratio, item_count, capacity);
  uint32_t accumulator = suffix_sum_bound + fractional_bound +
                         prefix_fast_bound + greedy_bound + dfs_naive_best +
                         dfs_fractional_best + iterative_stack_best +
                         queue_best + heap_best + scan_best;

  uint32_t table_best_value =
      maximum_value_within_capacity_table(items_by_ratio, item_count, capacity);

  return (int)((accumulator ^ table_best_value) & 0x7fu) + (argv[0][0] == 0);
}
