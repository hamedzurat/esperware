// @esw loop array struct char enum bits
#include <stddef.h>
#include <stdint.h>

#define MAX_VERTICES 32
#define UNMATCHED UINT32_MAX
#define MAX_DFS_STACK_DEPTH 32u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  const uint32_t *row_offsets;
  const uint32_t *column_indices;
  uint32_t left_count;
  uint32_t right_count;
} BipartiteCsr;

/*
 * Labels each free left vertex with distance 0 and runs BFS over the adjacency
 * matrix. Returns 1 if an augmenting path exists, otherwise 0.
 */
static uint32_t hopcroft_karp_bfs_layers_matrix(
    const uint8_t *adjacency, uint32_t left_count, uint32_t right_count,
    const uint32_t *left_pair, const uint32_t *right_pair, uint32_t *distance) {
  uint32_t queue[MAX_VERTICES];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t unreachable_distance = left_count + right_count + 1u;
  uint32_t shortest_augmenting_length = unreachable_distance;

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    if (left_pair[left_node] == UNMATCHED) {
      distance[left_node] = 0u;
      queue[tail++] = left_node;
    } else {
      distance[left_node] = unreachable_distance;
    }
  }

  while (head < tail) {
    uint32_t left_node = queue[head++];

    if (distance[left_node] >= shortest_augmenting_length) {
      continue;
    }

    for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
      if (adjacency[(size_t)left_node * right_count + right_node] == 0u) {
        continue;
      }

      uint32_t matched_left = right_pair[right_node];

      if (matched_left == UNMATCHED) {
        shortest_augmenting_length = distance[left_node] + 1u;
      } else if (distance[matched_left] == unreachable_distance) {
        distance[matched_left] = distance[left_node] + 1u;
        queue[tail++] = matched_left;
      }
    }
  }

  return shortest_augmenting_length < unreachable_distance ? 1u : 0u;
}

/*
 * Labels each free left vertex with distance 0 and runs BFS over the CSR graph.
 * Returns 1 if an augmenting path exists, otherwise 0.
 */
static uint32_t hopcroft_karp_bfs_layers_csr(const BipartiteCsr *csr,
                                             const uint32_t *left_pair,
                                             const uint32_t *right_pair,
                                             uint32_t *distance) {
  uint32_t queue[MAX_VERTICES];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t unreachable_distance = csr->left_count + csr->right_count + 1u;
  uint32_t found = 0u;

  for (uint32_t left_node = 0u; left_node < csr->left_count; ++left_node) {
    if (left_pair[left_node] == UNMATCHED) {
      distance[left_node] = 0u;
      queue[tail++] = left_node;
    } else {
      distance[left_node] = unreachable_distance;
    }
  }

  while (head < tail) {
    uint32_t left_node = queue[head++];

    for (uint32_t edge_index = csr->row_offsets[left_node];
         edge_index < csr->row_offsets[left_node + 1u]; ++edge_index) {
      uint32_t matched_left = right_pair[csr->column_indices[edge_index]];

      if (matched_left == UNMATCHED) {
        found = 1u;
      } else if (distance[matched_left] == unreachable_distance) {
        distance[matched_left] = distance[left_node] + 1u;
        queue[tail++] = matched_left;
      }
    }
  }

  return found;
}

/*
 * Labels each free left vertex with distance 0 and runs BFS over the row
 * bitsets. Returns 1 if an augmenting path exists, otherwise 0.
 */
static uint32_t hopcroft_karp_bfs_layers_bitset(
    const uint64_t *row_bitsets, uint32_t left_count, uint32_t right_count,
    const uint32_t *left_pair, const uint32_t *right_pair, uint32_t *distance) {
  uint32_t queue[MAX_VERTICES];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t unreachable_distance = left_count + right_count + 1u;
  uint32_t found = 0u;

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    if (left_pair[left_node] == UNMATCHED) {
      distance[left_node] = 0u;
      queue[tail++] = left_node;
    } else {
      distance[left_node] = unreachable_distance;
    }
  }

  while (head < tail) {
    uint32_t left_node = queue[head++];
    uint64_t neighbor_mask = row_bitsets[left_node];

    for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
      if (((neighbor_mask >> right_node) & 1u) == 0u) {
        continue;
      }

      uint32_t matched_left = right_pair[right_node];

      if (matched_left == UNMATCHED) {
        found = 1u;
      } else if (distance[matched_left] == unreachable_distance) {
        distance[matched_left] = distance[left_node] + 1u;
        queue[tail++] = matched_left;
      }
    }
  }

  return found;
}

/*
 * Tries to extend an augmenting path from left_node using recursive DFS over
 * the matrix. Returns 1 if the path was augmented, otherwise 0.
 */
static uint32_t hopcroft_karp_dfs_augment_recursive_matrix(
    const uint8_t *adjacency, uint32_t right_count, uint32_t left_node,
    uint32_t *left_pair, uint32_t *right_pair, uint32_t *distance,
    uint32_t unreachable_distance) {
  for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
    if (adjacency[(size_t)left_node * right_count + right_node] == 0u) {
      continue;
    }

    uint32_t matched_left = right_pair[right_node];

    if (matched_left == UNMATCHED ||
        (distance[matched_left] == distance[left_node] + 1u &&
         hopcroft_karp_dfs_augment_recursive_matrix(
             adjacency, right_count, matched_left, left_pair, right_pair,
             distance, unreachable_distance))) {
      left_pair[left_node] = right_node;
      right_pair[right_node] = left_node;
      return 1u;
    }
  }

  distance[left_node] = unreachable_distance;
  return 0u;
}

/*
 * Tries to extend an augmenting path from left_node using recursive DFS over
 * the CSR graph. Returns 1 if the path was augmented, otherwise 0.
 */
static uint32_t hopcroft_karp_dfs_augment_recursive_csr(
    const BipartiteCsr *csr, uint32_t left_node, uint32_t *left_pair,
    uint32_t *right_pair, uint32_t *distance, uint32_t unreachable_distance) {
  for (uint32_t edge_index = csr->row_offsets[left_node];
       edge_index < csr->row_offsets[left_node + 1u]; ++edge_index) {
    uint32_t right_node = csr->column_indices[edge_index];
    uint32_t matched_left = right_pair[right_node];

    if (matched_left == UNMATCHED ||
        (distance[matched_left] == distance[left_node] + 1u &&
         hopcroft_karp_dfs_augment_recursive_csr(csr, matched_left, left_pair,
                                                 right_pair, distance,
                                                 unreachable_distance))) {
      left_pair[left_node] = right_node;
      right_pair[right_node] = left_node;
      return 1u;
    }
  }

  distance[left_node] = unreachable_distance;
  return 0u;
}

/*
 * Tries to extend an augmenting path from start_left using an explicit stack
 * over the matrix. Returns 1 if the path was augmented, otherwise 0.
 */
static uint32_t hopcroft_karp_dfs_augment_iterative_matrix(
    const uint8_t *adjacency, uint32_t right_count, uint32_t start_left,
    uint32_t *left_pair, uint32_t *right_pair, uint32_t *distance,
    uint32_t unreachable_distance) {
  uint32_t stack_left[MAX_DFS_STACK_DEPTH];
  uint32_t stack_next_right[MAX_DFS_STACK_DEPTH];
  uint32_t stack_top = 1u;

  stack_left[0] = start_left;
  stack_next_right[0] = 0u;

  while (stack_top > 0u) {
    uint32_t left_node = stack_left[stack_top - 1u];
    uint32_t right_node = stack_next_right[stack_top - 1u];

    if (right_node >= right_count) {
      distance[left_node] = unreachable_distance;
      --stack_top;
      continue;
    }

    stack_next_right[stack_top - 1u] = right_node + 1u;

    if (adjacency[(size_t)left_node * right_count + right_node] == 0u) {
      continue;
    }

    uint32_t matched_left = right_pair[right_node];

    if (matched_left == UNMATCHED) {
      left_pair[left_node] = right_node;
      right_pair[right_node] = left_node;

      while (--stack_top > 0u) {
        uint32_t parent_left = stack_left[stack_top - 1u];
        uint32_t parent_right = stack_next_right[stack_top - 1u] - 1u;

        left_pair[parent_left] = parent_right;
        right_pair[parent_right] = parent_left;
      }

      return 1u;
    }

    if (distance[matched_left] == distance[left_node] + 1u &&
        stack_top < MAX_DFS_STACK_DEPTH) {
      stack_left[stack_top] = matched_left;
      stack_next_right[stack_top] = 0u;
      stack_top++;
    }
  }

  return 0u;
}

/*
 * Computes a maximum matching on the adjacency matrix with recursive DFS
 * augmentation. Returns the size of the matching.
 */
static uint32_t hopcroft_karp_match_matrix(const uint8_t *adjacency,
                                           uint32_t left_count,
                                           uint32_t right_count,
                                           uint32_t *left_pair,
                                           uint32_t *right_pair) {
  uint32_t distance[MAX_VERTICES];
  uint32_t matching_size = 0u;
  uint32_t unreachable_distance = left_count + right_count + 1u;

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    left_pair[left_node] = UNMATCHED;
  }

  for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
    right_pair[right_node] = UNMATCHED;
  }

  while (hopcroft_karp_bfs_layers_matrix(adjacency, left_count, right_count,
                                         left_pair, right_pair, distance)) {
    for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
      if (left_pair[left_node] == UNMATCHED &&
          hopcroft_karp_dfs_augment_recursive_matrix(
              adjacency, right_count, left_node, left_pair, right_pair,
              distance, unreachable_distance)) {
        ++matching_size;
      }
    }
  }

  return matching_size;
}

/*
 * Computes a maximum matching on the CSR graph with recursive DFS augmentation.
 * Returns the size of the matching.
 */
static uint32_t hopcroft_karp_match_csr(const BipartiteCsr *csr,
                                        uint32_t *left_pair,
                                        uint32_t *right_pair) {
  uint32_t distance[MAX_VERTICES];
  uint32_t matching_size = 0u;
  uint32_t unreachable_distance = csr->left_count + csr->right_count + 1u;

  for (uint32_t left_node = 0u; left_node < csr->left_count; ++left_node) {
    left_pair[left_node] = UNMATCHED;
  }

  for (uint32_t right_node = 0u; right_node < csr->right_count; ++right_node) {
    right_pair[right_node] = UNMATCHED;
  }

  while (hopcroft_karp_bfs_layers_csr(csr, left_pair, right_pair, distance)) {
    for (uint32_t left_node = 0u; left_node < csr->left_count; ++left_node) {
      if (left_pair[left_node] == UNMATCHED &&
          hopcroft_karp_dfs_augment_recursive_csr(csr, left_node, left_pair,
                                                  right_pair, distance,
                                                  unreachable_distance)) {
        ++matching_size;
      }
    }
  }

  return matching_size;
}

/*
 * Greedily pre-matches vertices, then completes the matching with iterative DFS
 * augmentation. Returns the size of the matching.
 */
static uint32_t hopcroft_karp_greedy_prematch_matrix(const uint8_t *adjacency,
                                                     uint32_t left_count,
                                                     uint32_t right_count,
                                                     uint32_t *left_pair,
                                                     uint32_t *right_pair) {
  uint32_t distance[MAX_VERTICES];
  uint32_t matching_size = 0u;
  uint32_t unreachable_distance = left_count + right_count + 1u;

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    left_pair[left_node] = UNMATCHED;
  }

  for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
    right_pair[right_node] = UNMATCHED;
  }

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
      if (adjacency[(size_t)left_node * right_count + right_node] != 0u &&
          right_pair[right_node] == UNMATCHED) {
        left_pair[left_node] = right_node;
        right_pair[right_node] = left_node;
        ++matching_size;
        break;
      }
    }
  }

  while (hopcroft_karp_bfs_layers_matrix(adjacency, left_count, right_count,
                                         left_pair, right_pair, distance)) {
    for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
      if (left_pair[left_node] == UNMATCHED &&
          hopcroft_karp_dfs_augment_iterative_matrix(
              adjacency, right_count, left_node, left_pair, right_pair,
              distance, unreachable_distance)) {
        ++matching_size;
      }
    }
  }

  return matching_size;
}

/*
 * Tries to find one augmenting path from left_node with Kuhn's algorithm,
 * marking right vertices as seen. Returns 1 if the path was augmented,
 * otherwise 0.
 */
static uint32_t hopcroft_karp_kuhn_augment_matrix(const uint8_t *adjacency,
                                                  uint32_t right_count,
                                                  uint32_t left_node,
                                                  uint32_t *right_pair,
                                                  uint8_t *is_right_seen) {
  for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
    if (adjacency[(size_t)left_node * right_count + right_node] == 0u ||
        is_right_seen[right_node] != 0u) {
      continue;
    }

    is_right_seen[right_node] = 1u;

    if (right_pair[right_node] == UNMATCHED ||
        hopcroft_karp_kuhn_augment_matrix(adjacency, right_count,
                                          right_pair[right_node], right_pair,
                                          is_right_seen)) {
      right_pair[right_node] = left_node;
      return 1u;
    }
  }

  return 0u;
}

/*
 * Computes a maximum matching with Kuhn's algorithm as a baseline.
 * Returns the size of the matching.
 */
static uint32_t hopcroft_karp_match_kuhn_baseline(const uint8_t *adjacency,
                                                  uint32_t left_count,
                                                  uint32_t right_count,
                                                  uint32_t *right_pair) {
  uint32_t matching_size = 0u;

  for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
    right_pair[right_node] = UNMATCHED;
  }

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    uint8_t is_right_seen[MAX_VERTICES] = {0};

    matching_size += hopcroft_karp_kuhn_augment_matrix(
        adjacency, right_count, left_node, right_pair, is_right_seen);
  }

  return matching_size;
}

/*
 * Computes the size of a minimum vertex cover from the maximum matching, via
 * Konig's theorem. Returns the number of vertices in the cover.
 */
static uint32_t hopcroft_karp_konig_vertex_cover_size(
    const uint8_t *adjacency, uint32_t left_count, uint32_t right_count,
    const uint32_t *left_pair, const uint32_t *right_pair) {
  uint8_t is_left_visited[MAX_VERTICES] = {0};
  uint8_t is_right_visited[MAX_VERTICES] = {0};
  uint32_t queue[MAX_VERTICES];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t cover_size = 0u;

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    if (left_pair[left_node] == UNMATCHED) {
      is_left_visited[left_node] = 1u;
      queue[tail++] = left_node;
    }
  }

  while (head < tail) {
    uint32_t left_node = queue[head++];

    for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
      if (adjacency[(size_t)left_node * right_count + right_node] == 0u ||
          is_right_visited[right_node] != 0u) {
        continue;
      }

      if (left_pair[left_node] == right_node) {
        continue;
      }

      is_right_visited[right_node] = 1u;

      if (right_pair[right_node] != UNMATCHED &&
          is_left_visited[right_pair[right_node]] == 0u) {
        is_left_visited[right_pair[right_node]] = 1u;
        queue[tail++] = right_pair[right_node];
      }
    }
  }

  for (uint32_t left_node = 0u; left_node < left_count; ++left_node) {
    cover_size += (uint32_t)(is_left_visited[left_node] == 0u);
  }

  for (uint32_t right_node = 0u; right_node < right_count; ++right_node) {
    cover_size += (uint32_t)(is_right_visited[right_node] != 0u);
  }

  return cover_size;
}

/*
 * Checks Hall's condition: every set of left vertices is adjacent to at least
 * as many right vertices as its size. Returns 1 if every left vertex can be
 * matched, otherwise 0. left_count must be below 64.
 */
uint32_t hopcroft_karp_hall_condition_holds(const uint64_t *row_bitsets,
                                            uint32_t left_count) {
  for (uint64_t subset = 1u; subset < ((uint64_t)1u << left_count); subset++) {
    uint64_t neighbor_mask = 0u;
    uint32_t subset_size = 0u;

    for (uint32_t left_node = 0u; left_node < left_count; left_node++) {
      if (((subset >> left_node) & 1u) != 0u) {
        neighbor_mask |= row_bitsets[left_node];
        subset_size++;
      }
    }

    uint32_t reachable_count = 0u;

    // Clears the lowest set bit on each pass, so the loop runs once per set
    // bit.
    for (uint64_t remaining_mask = neighbor_mask; remaining_mask != 0u;
         remaining_mask &= remaining_mask - 1u) {
      reachable_count++;
    }

    if (reachable_count < subset_size) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Builds a sample bipartite graph, runs every matching variant and returns a
 * checksum-based exit code.
 */
int main(int argc, char **argv) {
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 1u;

  seed ^= (uint32_t)argc * 17u;

  enum { VERTEX_COUNT = 12u };

  uint8_t adjacency[VERTEX_COUNT * VERTEX_COUNT] = {0};
  uint64_t row_bitsets[VERTEX_COUNT] = {0};
  uint32_t row_offsets[VERTEX_COUNT + 1u] = {0};
  uint32_t column_indices[VERTEX_COUNT * VERTEX_COUNT] = {0};
  uint32_t edge_position = 0u;

  for (uint32_t left_node = 0u; left_node < VERTEX_COUNT; ++left_node) {
    row_offsets[left_node] = edge_position;

    for (uint32_t right_node = 0u; right_node < VERTEX_COUNT; ++right_node) {
      uint32_t hash = (left_node * 31u + right_node * 17u + seed) % 11u;

      if (hash < 4u || right_node == left_node ||
          right_node == (left_node + 1u) % VERTEX_COUNT) {
        adjacency[(size_t)left_node * VERTEX_COUNT + right_node] = 1u;
        row_bitsets[left_node] |= (uint64_t)1u << right_node;
        column_indices[edge_position++] = right_node;
      }
    }
  }

  row_offsets[VERTEX_COUNT] = edge_position;

  BipartiteCsr csr = {row_offsets, column_indices, VERTEX_COUNT, VERTEX_COUNT};
  uint32_t left_pair[VERTEX_COUNT];
  uint32_t right_pair[VERTEX_COUNT];
  uint32_t distance[VERTEX_COUNT];
  uint32_t accumulator = 0u;

  accumulator += hopcroft_karp_match_matrix(
      adjacency, VERTEX_COUNT, VERTEX_COUNT, left_pair, right_pair);
  accumulator += hopcroft_karp_konig_vertex_cover_size(adjacency, VERTEX_COUNT,
                                                       VERTEX_COUNT, left_pair,
                                                       right_pair) *
                 3u;
  accumulator +=
      hopcroft_karp_bfs_layers_bitset(row_bitsets, VERTEX_COUNT, VERTEX_COUNT,
                                      left_pair, right_pair, distance) *
      5u;
  accumulator += hopcroft_karp_match_csr(&csr, left_pair, right_pair) * 7u;
  accumulator += hopcroft_karp_greedy_prematch_matrix(adjacency, VERTEX_COUNT,
                                                      VERTEX_COUNT, left_pair,
                                                      right_pair) *
                 11u;
  accumulator += hopcroft_karp_match_kuhn_baseline(adjacency, VERTEX_COUNT,
                                                   VERTEX_COUNT, right_pair) *
                 13u;

  uint32_t every_left_vertex_matchable =
      hopcroft_karp_hall_condition_holds(row_bitsets, VERTEX_COUNT);

  uint32_t empty_argument_bit =
      (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;

  return (
      int)((accumulator ^ every_left_vertex_matchable ^ empty_argument_bit) &
           EXIT_CODE_MASK);
}
