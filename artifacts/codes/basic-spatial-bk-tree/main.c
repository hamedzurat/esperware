// @esw loop signed array char enum struct bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CHILD_TABLE_SIZE 17u
#define MAX_HAMMING_DISTANCE 16u
#define STACK_CAPACITY 64u

typedef struct {
  uint32_t key;
  int32_t first_child;
  int32_t next_sibling;
  uint32_t edge_distance;
} BkNode;

typedef struct {
  uint16_t key;
  int32_t child[CHILD_TABLE_SIZE];
} BkTableNode;

/*
 * Returns the Hamming distance between two keys, counting set bits one bit at a
 * time.
 */
uint32_t hamming_distance_by_bit_loop(uint32_t left_key, uint32_t right_key) {
  uint32_t differing_bits = left_key ^ right_key;
  uint32_t distance = 0u;

  while (differing_bits != 0u) {
    distance += differing_bits & 1u;
    differing_bits >>= 1u;
  }

  return distance;
}

/*
 * Returns the Hamming distance between two keys, clearing the lowest set bit on
 * each step.
 */
uint32_t hamming_distance_by_kernighan(uint32_t left_key, uint32_t right_key) {
  uint32_t differing_bits = left_key ^ right_key;
  uint32_t distance = 0u;

  while (differing_bits != 0u) {
    differing_bits &= differing_bits - 1u;
    ++distance;
  }

  return distance;
}

/*
 * Returns the Hamming distance between two keys, counting set bits in parallel
 * (SWAR).
 */
uint32_t hamming_distance_swar(uint32_t left_key, uint32_t right_key) {
  uint32_t differing_bits = left_key ^ right_key;

  differing_bits -= (differing_bits >> 1u) & 0x55555555u;
  differing_bits =
      (differing_bits & 0x33333333u) + ((differing_bits >> 2u) & 0x33333333u);
  differing_bits = (differing_bits + (differing_bits >> 4u)) & 0x0f0f0f0fu;

  return (differing_bits * 0x01010101u) >> 24u;
}

/*
 * Returns the absolute difference of two keys, capped at clamp_limit.
 */
uint32_t absolute_difference_clamped(uint32_t left_key, uint32_t right_key,
                                     uint32_t clamp_limit) {
  uint32_t difference =
      left_key > right_key ? left_key - right_key : right_key - left_key;

  return difference < clamp_limit ? difference : clamp_limit;
}

/*
 * Inserts the key into a sibling-list BK-tree by walking the child list
 * iteratively. Returns the index of the node holding the key, or -1 if there is
 * no room.
 */
int32_t bk_insert_into_sibling_list(BkNode *nodes, size_t *count,
                                    size_t capacity, uint32_t key) {
  if (*count == 0u) {
    if (capacity == 0u) {
      return -1;
    }

    nodes[0] = (BkNode){key, -1, -1, 0u};
    *count = 1u;
    return 0;
  }

  int32_t current_index = 0;

  while (true) {
    uint32_t distance = hamming_distance_swar(nodes[current_index].key, key);

    if (distance == 0u) {
      return current_index;
    }

    int32_t child_index = nodes[current_index].first_child;

    while (child_index != -1 && nodes[child_index].edge_distance != distance) {
      child_index = nodes[child_index].next_sibling;
    }

    if (child_index != -1) {
      current_index = child_index;
      continue;
    }

    if (*count >= capacity) {
      return -1;
    }

    int32_t new_index = (int32_t)(*count)++;

    nodes[new_index] =
        (BkNode){key, -1, nodes[current_index].first_child, distance};
    nodes[current_index].first_child = new_index;
    return new_index;
  }
}

/*
 * Inserts the key into a sibling-list BK-tree by recursing into the matching
 * child. Returns the index of the node holding the key, or -1 if there is no
 * room.
 */
int32_t bk_insert_recursive(BkNode *nodes, size_t *count, size_t capacity,
                            int32_t node_index, uint32_t key) {
  if (*count == 0u) {
    if (capacity == 0u) {
      return -1;
    }

    nodes[0] = (BkNode){key, -1, -1, 0u};
    *count = 1u;
    return 0;
  }

  uint32_t distance = hamming_distance_by_kernighan(nodes[node_index].key, key);

  if (distance == 0u) {
    return node_index;
  }

  int32_t child_index = nodes[node_index].first_child;

  while (child_index != -1) {
    if (nodes[child_index].edge_distance == distance) {
      return bk_insert_recursive(nodes, count, capacity, child_index, key);
    }

    child_index = nodes[child_index].next_sibling;
  }

  if (*count >= capacity) {
    return -1;
  }

  int32_t new_index = (int32_t)(*count)++;

  nodes[new_index] = (BkNode){key, -1, nodes[node_index].first_child, distance};
  nodes[node_index].first_child = new_index;
  return new_index;
}

/*
 * Inserts the key into a BK-tree whose children are stored in a table indexed
 * by distance. Returns the index of the node holding the key, or -1 if there is
 * no room.
 */
int32_t bk_insert_into_child_table(BkTableNode *nodes, size_t *count,
                                   size_t capacity, uint16_t key) {
  if (*count == 0u) {
    if (capacity == 0u) {
      return -1;
    }

    nodes[0].key = key;

    for (size_t i = 0; i < CHILD_TABLE_SIZE; ++i) {
      nodes[0].child[i] = -1;
    }

    *count = 1u;
    return 0;
  }

  int32_t current_index = 0;

  while (true) {
    uint32_t distance = hamming_distance_swar(nodes[current_index].key, key);

    if (distance == 0u) {
      return current_index;
    }

    int32_t next_index = nodes[current_index].child[distance];

    if (next_index != -1) {
      current_index = next_index;
      continue;
    }

    if (*count >= capacity) {
      return -1;
    }

    int32_t new_index = (int32_t)(*count)++;

    nodes[new_index].key = key;

    for (size_t i = 0; i < CHILD_TABLE_SIZE; ++i) {
      nodes[new_index].child[i] = -1;
    }

    nodes[current_index].child[distance] = new_index;
    return new_index;
  }
}

/*
 * Finds the node whose key equals the given key in a sibling-list BK-tree.
 * Returns the node index, or -1 if the key is not present.
 */
int32_t bk_find_exact_in_sibling_list(const BkNode *nodes, size_t count,
                                      uint32_t key) {
  if (count == 0u) {
    return -1;
  }

  int32_t current_index = 0;

  while (current_index != -1) {
    uint32_t distance =
        hamming_distance_by_bit_loop(nodes[current_index].key, key);

    if (distance == 0u) {
      return current_index;
    }

    int32_t child_index = nodes[current_index].first_child;

    while (child_index != -1 && nodes[child_index].edge_distance != distance) {
      child_index = nodes[child_index].next_sibling;
    }

    current_index = child_index;
  }

  return -1;
}

/*
 * Counts the nodes within radius of the query, visiting candidates with an
 * explicit stack. Returns the number of matching nodes.
 */
uint32_t bk_range_count_with_stack(const BkNode *nodes, size_t count,
                                   uint32_t query, uint32_t radius) {
  if (count == 0u) {
    return 0u;
  }

  int32_t stack[STACK_CAPACITY];
  size_t stack_top = 0u;

  stack[stack_top++] = 0;

  uint32_t hit_count = 0u;

  while (stack_top > 0u) {
    int32_t current_index = stack[--stack_top];
    uint32_t distance = hamming_distance_swar(nodes[current_index].key, query);

    if (distance <= radius) {
      ++hit_count;
    }

    uint32_t lower_bound = distance > radius ? distance - radius : 0u;
    uint32_t upper_bound = distance + radius;

    for (int32_t child_index = nodes[current_index].first_child;
         child_index != -1; child_index = nodes[child_index].next_sibling) {
      uint32_t child_distance = nodes[child_index].edge_distance;
      bool is_in_range =
          child_distance >= lower_bound && child_distance <= upper_bound;

      if (is_in_range && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = child_index;
      }
    }
  }

  return hit_count;
}

/*
 * Counts the nodes within radius of the query by recursing into the matching
 * children. Returns the number of matching nodes in the subtree rooted at
 * node_index.
 */
uint32_t bk_range_count_recursive(const BkNode *nodes, int32_t node_index,
                                  uint32_t query, uint32_t radius) {
  if (node_index < 0) {
    return 0u;
  }

  uint32_t distance =
      hamming_distance_by_kernighan(nodes[node_index].key, query);
  uint32_t hit_count = distance <= radius ? 1u : 0u;
  uint32_t lower_bound = distance > radius ? distance - radius : 0u;
  uint32_t upper_bound = distance + radius;

  for (int32_t child_index = nodes[node_index].first_child; child_index != -1;
       child_index = nodes[child_index].next_sibling) {
    uint32_t child_distance = nodes[child_index].edge_distance;
    bool is_in_range =
        child_distance >= lower_bound && child_distance <= upper_bound;

    if (is_in_range) {
      hit_count += bk_range_count_recursive(nodes, child_index, query, radius);
    }
  }

  return hit_count;
}

/*
 * Counts the nodes within radius of the query, reading child slots directly
 * from each table. Returns the number of matching nodes.
 */
uint32_t bk_range_count_in_child_table(const BkTableNode *nodes, size_t count,
                                       uint16_t query, uint32_t radius) {
  if (count == 0u) {
    return 0u;
  }

  int32_t stack[STACK_CAPACITY];
  size_t stack_top = 0u;

  stack[stack_top++] = 0;

  uint32_t hit_count = 0u;

  while (stack_top > 0u) {
    int32_t current_index = stack[--stack_top];
    uint32_t distance = hamming_distance_swar(nodes[current_index].key, query);

    if (distance <= radius) {
      ++hit_count;
    }

    uint32_t lower_bound = distance > radius ? distance - radius : 1u;

    if (lower_bound == 0u) {
      lower_bound = 1u;
    }

    uint32_t upper_bound = distance + radius;

    if (upper_bound > MAX_HAMMING_DISTANCE) {
      upper_bound = MAX_HAMMING_DISTANCE;
    }

    for (uint32_t edge_distance = lower_bound; edge_distance <= upper_bound;
         ++edge_distance) {
      int32_t child_index = nodes[current_index].child[edge_distance];

      if (child_index != -1 && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = child_index;
      }
    }
  }

  return hit_count;
}

/*
 * Counts the keys within radius of the query by checking every key.
 * Returns the number of matching keys.
 */
uint32_t bk_range_count_by_linear_scan(const uint32_t *keys, size_t count,
                                       uint32_t query, uint32_t radius) {
  uint32_t hit_count = 0u;

  for (size_t i = 0; i < count; ++i) {
    if (hamming_distance_swar(keys[i], query) <= radius) {
      ++hit_count;
    }
  }

  return hit_count;
}

/*
 * Finds the smallest distance from the query to any node, pruning with the best
 * distance so far. Returns max_radius + 1 for an empty tree, otherwise the best
 * distance found, starting from max_radius.
 */
uint32_t bk_nearest_bounded_with_stack(const BkNode *nodes, size_t count,
                                       uint32_t query, uint32_t max_radius) {
  if (count == 0u) {
    return max_radius + 1u;
  }

  int32_t stack[STACK_CAPACITY];
  size_t stack_top = 0u;

  stack[stack_top++] = 0;

  uint32_t best_distance = max_radius;

  while (stack_top > 0u) {
    int32_t current_index = stack[--stack_top];
    uint32_t distance = hamming_distance_swar(nodes[current_index].key, query);

    if (distance < best_distance) {
      best_distance = distance;
    }

    uint32_t lower_bound =
        distance > best_distance ? distance - best_distance : 0u;
    uint32_t upper_bound = distance + best_distance;

    for (int32_t child_index = nodes[current_index].first_child;
         child_index != -1; child_index = nodes[child_index].next_sibling) {
      uint32_t child_distance = nodes[child_index].edge_distance;
      bool is_in_range =
          child_distance >= lower_bound && child_distance <= upper_bound;

      if (is_in_range && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = child_index;
      }
    }
  }

  return best_distance;
}

/*
 * Runs every BK-tree variant on the same generated keys and combines their
 * results. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum { KEY_COUNT = 48 };
  uint32_t keys[KEY_COUNT];
  uint32_t seed =
      (uint32_t)argc * 0x9e3779b1u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < KEY_COUNT; ++i) {
    seed = seed * 1664525u + 1013904223u;
    keys[i] = (seed >> 16u) & 0xffffu;
  }

  BkNode iterative_sibling_nodes[KEY_COUNT];
  BkNode recursive_sibling_nodes[KEY_COUNT];
  BkTableNode table_nodes[KEY_COUNT];
  size_t iterative_node_count = 0u;
  size_t recursive_node_count = 0u;
  size_t table_node_count = 0u;
  uint32_t accumulator = 0u;

  for (size_t i = 0; i < KEY_COUNT; ++i) {
    accumulator += (uint32_t)bk_insert_into_sibling_list(
        iterative_sibling_nodes, &iterative_node_count, KEY_COUNT, keys[i]);
    accumulator += (uint32_t)bk_insert_recursive(
        recursive_sibling_nodes, &recursive_node_count, KEY_COUNT, 0, keys[i]);
    accumulator += (uint32_t)bk_insert_into_child_table(
        table_nodes, &table_node_count, KEY_COUNT, (uint16_t)keys[i]);
  }

  uint32_t query = keys[argc % KEY_COUNT] ^ 0x00f0u;
  uint32_t radius = 4u + ((uint32_t)argc & 3u);

  accumulator += hamming_distance_by_bit_loop(keys[0], query);
  accumulator += hamming_distance_by_kernighan(keys[1], query);
  accumulator += hamming_distance_swar(keys[2], query);
  accumulator += absolute_difference_clamped(keys[3], query, 127u);

  int32_t exact_index = bk_find_exact_in_sibling_list(
      iterative_sibling_nodes, iterative_node_count, keys[KEY_COUNT / 2]);

  accumulator += (uint32_t)(exact_index + 1);
  accumulator += bk_range_count_with_stack(iterative_sibling_nodes,
                                           iterative_node_count, query, radius);
  accumulator +=
      bk_range_count_recursive(recursive_sibling_nodes, 0, query, radius);
  accumulator += bk_range_count_in_child_table(table_nodes, table_node_count,
                                               (uint16_t)query, radius);
  accumulator += bk_range_count_by_linear_scan(keys, KEY_COUNT, query, radius);
  accumulator += bk_nearest_bounded_with_stack(iterative_sibling_nodes,
                                               iterative_node_count, query,
                                               MAX_HAMMING_DISTANCE);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
