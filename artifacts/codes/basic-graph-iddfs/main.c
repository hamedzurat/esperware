// @esw loop signed array static_local char struct
#include <stddef.h>
#include <stdint.h>

#define IDDFS_MAX_NODES 64u
#define IDDFS_NOT_FOUND UINT32_MAX
#define NODE_COUNT 16u
#define EDGE_CAPACITY 64u
#define MAX_SEARCH_DEPTH 8u
#define GRID_SIZE 4u
#define BASE_TARGET_NODE 10u
#define NEIGHBORS_PER_NODE 2u
#define SECOND_NEIGHBOR_OFFSET 4u
#define FIRST_WALL_CELL 5u
#define SECOND_WALL_CELL 9u

struct CompressedSparseRow {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t node_count;
};

struct SearchFrame {
  uint32_t node;
  uint32_t next_edge;
  uint32_t depth;
};

/*
 * Runs a recursive depth-limited search from current_node to target_node.
 * Returns 1 if the target is reachable within remaining_depth, otherwise 0.
 */
static uint32_t iddfs_depth_limited_search_recursive(
    const struct CompressedSparseRow *graph, uint32_t current_node,
    uint32_t target_node, uint32_t remaining_depth) {
  if (current_node == target_node) {
    return 1u;
  }

  if (remaining_depth == 0u) {
    return 0u;
  }

  for (uint32_t edge_index = graph->offsets[current_node];
       edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
    if (iddfs_depth_limited_search_recursive(graph, graph->edges[edge_index],
                                             target_node,
                                             remaining_depth - 1u) != 0u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs iterative deepening over the recursive depth-limited search.
 * Returns the smallest depth limit that reaches the target, or IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_compressed_sparse_row_recursive(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    if (iddfs_depth_limited_search_recursive(graph, source_node, target_node,
                                             depth_limit) != 0u) {
      return depth_limit;
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs a recursive depth-limited search that never revisits a node on the
 * current path. Returns 1 if the target is reachable within remaining_depth,
 * otherwise 0.
 */
static uint32_t iddfs_depth_limited_search_path_mask(
    const struct CompressedSparseRow *graph, uint32_t current_node,
    uint32_t target_node, uint32_t remaining_depth, uint64_t path_mask) {
  if (current_node == target_node) {
    return 1u;
  }

  if (remaining_depth == 0u) {
    return 0u;
  }

  for (uint32_t edge_index = graph->offsets[current_node];
       edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
    uint32_t next_node = graph->edges[edge_index];
    uint64_t next_node_bit = 1ull << next_node;

    if ((path_mask & next_node_bit) == 0ull) {
      if (iddfs_depth_limited_search_path_mask(
              graph, next_node, target_node, remaining_depth - 1u,
              path_mask | next_node_bit) != 0u) {
        return 1u;
      }
    }
  }

  return 0u;
}

/*
 * Runs iterative deepening over the path-mask depth-limited search.
 * Returns the smallest depth limit that reaches the target, or IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_compressed_sparse_row_recursive_visited(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  uint64_t source_mask = 1ull << source_node;

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    if (iddfs_depth_limited_search_path_mask(graph, source_node, target_node,
                                             depth_limit, source_mask) != 0u) {
      return depth_limit;
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs iterative deepening with an explicit stack over the compressed sparse
 * row graph. Returns the depth of the first frame that reaches the target, or
 * IDDFS_NOT_FOUND.
 */
static uint32_t
iddfs_compressed_sparse_row_stack(const struct CompressedSparseRow *graph,
                                  uint32_t source_node, uint32_t target_node,
                                  uint32_t max_depth) {
  struct SearchFrame stack[IDDFS_MAX_NODES];

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    uint32_t frame_count = 0u;

    stack[frame_count].node = source_node;
    stack[frame_count].next_edge = graph->offsets[source_node];
    stack[frame_count].depth = 0u;
    ++frame_count;

    while (frame_count > 0u) {
      struct SearchFrame *current_frame = &stack[frame_count - 1u];

      if (current_frame->node == target_node) {
        return current_frame->depth;
      }

      if (current_frame->depth < depth_limit &&
          current_frame->next_edge < graph->offsets[current_frame->node + 1u]) {
        uint32_t next_node = graph->edges[current_frame->next_edge++];

        stack[frame_count].node = next_node;
        stack[frame_count].next_edge = graph->offsets[next_node];
        stack[frame_count].depth = current_frame->depth + 1u;
        ++frame_count;
      } else {
        --frame_count;
      }
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs iterative deepening with an explicit stack and a path mask that blocks
 * revisits. Returns the depth of the first frame that reaches the target, or
 * IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_compressed_sparse_row_stack_path_mask(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  struct SearchFrame stack[IDDFS_MAX_NODES];

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    uint32_t frame_count = 0u;
    uint64_t path_mask = 1ull << source_node;

    stack[frame_count].node = source_node;
    stack[frame_count].next_edge = graph->offsets[source_node];
    stack[frame_count].depth = 0u;
    ++frame_count;

    while (frame_count > 0u) {
      struct SearchFrame *current_frame = &stack[frame_count - 1u];

      if (current_frame->node == target_node) {
        return current_frame->depth;
      }

      if (current_frame->depth < depth_limit &&
          current_frame->next_edge < graph->offsets[current_frame->node + 1u]) {
        uint32_t next_node = graph->edges[current_frame->next_edge++];

        if ((path_mask & (1ull << next_node)) == 0ull) {
          path_mask |= (1ull << next_node);
          stack[frame_count].node = next_node;
          stack[frame_count].next_edge = graph->offsets[next_node];
          stack[frame_count].depth = current_frame->depth + 1u;
          ++frame_count;
        }
      } else {
        // Popping a frame removes its node from the path, so other branches can
        // reach it again.
        path_mask &= ~(1ull << current_frame->node);
        --frame_count;
      }
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs iterative deepening with an explicit stack over an adjacency matrix.
 * Returns the depth of the first frame that reaches the target, or
 * IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_adjacency_matrix_stack(const uint8_t *adjacency_matrix,
                                             uint32_t node_count,
                                             uint32_t source_node,
                                             uint32_t target_node,
                                             uint32_t max_depth) {
  struct SearchFrame stack[IDDFS_MAX_NODES];

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    uint32_t frame_count = 0u;
    uint64_t path_mask = 1ull << source_node;

    stack[frame_count].node = source_node;
    stack[frame_count].next_edge = 0u;
    stack[frame_count].depth = 0u;
    ++frame_count;

    while (frame_count > 0u) {
      struct SearchFrame *current_frame = &stack[frame_count - 1u];

      if (current_frame->node == target_node) {
        return current_frame->depth;
      }

      if (current_frame->depth < depth_limit &&
          current_frame->next_edge < node_count) {
        uint32_t next_node = current_frame->next_edge++;

        if (adjacency_matrix[(size_t)current_frame->node * (size_t)node_count +
                             (size_t)next_node] != 0u &&
            (path_mask & (1ull << next_node)) == 0ull) {
          path_mask |= (1ull << next_node);
          stack[frame_count].node = next_node;
          stack[frame_count].next_edge = 0u;
          stack[frame_count].depth = current_frame->depth + 1u;
          ++frame_count;
        }
      } else {
        path_mask &= ~(1ull << current_frame->node);
        --frame_count;
      }
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs a recursive depth-limited search and counts every node it expands.
 * Returns 1 if the target is reachable within remaining_depth, otherwise 0.
 */
static uint32_t iddfs_depth_limited_search_count_expansions(
    const struct CompressedSparseRow *graph, uint32_t current_node,
    uint32_t target_node, uint32_t remaining_depth, uint32_t *expansion_count) {
  ++(*expansion_count);

  if (current_node == target_node) {
    return 1u;
  }

  if (remaining_depth == 0u) {
    return 0u;
  }

  for (uint32_t edge_index = graph->offsets[current_node];
       edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
    if (iddfs_depth_limited_search_count_expansions(
            graph, graph->edges[edge_index], target_node, remaining_depth - 1u,
            expansion_count) != 0u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs iterative deepening and counts the node expansions made before the
 * target is found. Returns the total number of expansions.
 */
static uint32_t iddfs_compressed_sparse_row_expansion_count(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  uint32_t expansion_count = 0u;

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    if (iddfs_depth_limited_search_count_expansions(graph, source_node,
                                                    target_node, depth_limit,
                                                    &expansion_count) != 0u) {
      break;
    }
  }

  return expansion_count;
}

/*
 * Runs iterative deepening in steps of two depth limits over the path-mask
 * search. Returns the first even depth limit that reaches the target, or
 * IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_compressed_sparse_row_depth_step_two(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; depth_limit += 2u) {
    if (iddfs_depth_limited_search_path_mask(graph, source_node, target_node,
                                             depth_limit,
                                             1ull << source_node) != 0u) {
      return depth_limit;
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs a recursive depth-limited search that records each node's parent in
 * parent_by_node. Returns 1 if the target is reachable within remaining_depth,
 * otherwise 0.
 */
static uint32_t
iddfs_depth_limited_search_trace(const struct CompressedSparseRow *graph,
                                 uint32_t current_node, uint32_t target_node,
                                 uint32_t remaining_depth,
                                 uint32_t *parent_by_node, uint64_t path_mask) {
  if (current_node == target_node) {
    return 1u;
  }

  if (remaining_depth == 0u) {
    return 0u;
  }

  for (uint32_t edge_index = graph->offsets[current_node];
       edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
    uint32_t next_node = graph->edges[edge_index];

    if ((path_mask & (1ull << next_node)) == 0ull) {
      parent_by_node[next_node] = current_node;

      if (iddfs_depth_limited_search_trace(
              graph, next_node, target_node, remaining_depth - 1u,
              parent_by_node, path_mask | (1ull << next_node)) != 0u) {
        return 1u;
      }
    }
  }

  return 0u;
}

/*
 * Runs iterative deepening with parent tracing and returns a checksum of the
 * path found. Returns the XOR of (node + 1) over the path, or 0 if the target
 * is not found.
 */
static uint32_t iddfs_compressed_sparse_row_parent_trace(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  uint32_t parent_by_node[IDDFS_MAX_NODES];

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    for (uint32_t node_index = 0u; node_index < graph->node_count;
         ++node_index) {
      parent_by_node[node_index] = IDDFS_NOT_FOUND;
    }

    parent_by_node[source_node] = source_node;

    uint64_t source_mask = 1ull << source_node;

    if (iddfs_depth_limited_search_trace(graph, source_node, target_node,
                                         depth_limit, parent_by_node,
                                         source_mask) != 0u) {
      uint32_t path_checksum = source_node;

      for (uint32_t current_node = target_node; current_node != source_node;
           current_node = parent_by_node[current_node]) {
        path_checksum ^= current_node + 1u;
      }

      return path_checksum;
    }
  }

  return 0u;
}

/*
 * Runs a recursive depth-limited search that walks the edge list with a
 * pointer. Returns 1 if the target is reachable within remaining_depth,
 * otherwise 0.
 */
static uint32_t iddfs_depth_limited_search_pointer_walk(
    const struct CompressedSparseRow *graph, uint32_t current_node,
    uint32_t target_node, uint32_t remaining_depth, uint64_t path_mask) {
  if (current_node == target_node) {
    return 1u;
  }

  if (remaining_depth == 0u) {
    return 0u;
  }

  const uint32_t *edge_pointer = graph->edges + graph->offsets[current_node];
  const uint32_t *edge_end = graph->edges + graph->offsets[current_node + 1u];

  while (edge_pointer < edge_end) {
    uint32_t next_node = *edge_pointer++;

    if ((path_mask & (1ull << next_node)) == 0ull &&
        iddfs_depth_limited_search_pointer_walk(
            graph, next_node, target_node, remaining_depth - 1u,
            path_mask | (1ull << next_node)) != 0u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs iterative deepening over the pointer-walk depth-limited search.
 * Returns the smallest depth limit that reaches the target, or IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_compressed_sparse_row_pointer_walk(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    if (iddfs_depth_limited_search_pointer_walk(graph, source_node, target_node,
                                                depth_limit,
                                                1ull << source_node) != 0u) {
      return depth_limit;
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs iterative deepening with an explicit stack and a best-depth table that
 * prunes revisits. Returns the depth of the first frame that reaches the
 * target, or IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_compressed_sparse_row_best_limit(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  uint32_t best_depth_by_node[IDDFS_MAX_NODES];
  struct SearchFrame stack[IDDFS_MAX_NODES];

  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    for (uint32_t node_index = 0u; node_index < graph->node_count;
         ++node_index) {
      best_depth_by_node[node_index] = IDDFS_NOT_FOUND;
    }

    uint32_t frame_count = 0u;

    best_depth_by_node[source_node] = 0u;
    stack[frame_count].node = source_node;
    stack[frame_count].next_edge = graph->offsets[source_node];
    stack[frame_count].depth = 0u;
    ++frame_count;

    while (frame_count > 0u) {
      struct SearchFrame *current_frame = &stack[frame_count - 1u];

      if (current_frame->node == target_node) {
        return current_frame->depth;
      }

      if (current_frame->depth < depth_limit &&
          current_frame->next_edge < graph->offsets[current_frame->node + 1u]) {
        uint32_t next_node = graph->edges[current_frame->next_edge++];

        if (current_frame->depth + 1u < best_depth_by_node[next_node]) {
          best_depth_by_node[next_node] = current_frame->depth + 1u;
          stack[frame_count].node = next_node;
          stack[frame_count].next_edge = graph->offsets[next_node];
          stack[frame_count].depth = current_frame->depth + 1u;
          ++frame_count;
        }
      } else {
        --frame_count;
      }
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs a recursive depth-limited search over a grid with walls, moving in four
 * directions. Returns 1 if the target is reachable within remaining_depth,
 * otherwise 0.
 */
static uint32_t
iddfs_grid_depth_limited_search(const uint8_t *walls, uint32_t row_count,
                                uint32_t column_count, uint32_t current_node,
                                uint32_t target_node, uint32_t remaining_depth,
                                uint64_t path_mask) {
  static const int32_t row_offsets[4] = {-1, 1, 0, 0};
  static const int32_t column_offsets[4] = {0, 0, -1, 1};

  if (current_node == target_node) {
    return 1u;
  }

  if (remaining_depth == 0u) {
    return 0u;
  }

  int32_t row = (int32_t)(current_node / column_count);
  int32_t column = (int32_t)(current_node % column_count);

  for (uint32_t direction_index = 0u; direction_index < 4u; ++direction_index) {
    int32_t next_row = row + row_offsets[direction_index];
    int32_t next_column = column + column_offsets[direction_index];

    if (next_row >= 0 && next_row < (int32_t)row_count && next_column >= 0 &&
        next_column < (int32_t)column_count) {
      uint32_t next_node =
          (uint32_t)next_row * column_count + (uint32_t)next_column;

      if (walls[next_node] == 0u && (path_mask & (1ull << next_node)) == 0ull) {
        if (iddfs_grid_depth_limited_search(
                walls, row_count, column_count, next_node, target_node,
                remaining_depth - 1u, path_mask | (1ull << next_node)) != 0u) {
          return 1u;
        }
      }
    }
  }

  return 0u;
}

/*
 * Runs iterative deepening over the grid depth-limited search.
 * Returns the smallest depth limit that reaches the target, or IDDFS_NOT_FOUND.
 */
static uint32_t iddfs_grid_recursive(const uint8_t *walls, uint32_t row_count,
                                     uint32_t column_count,
                                     uint32_t source_node, uint32_t target_node,
                                     uint32_t max_depth) {
  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    if (iddfs_grid_depth_limited_search(walls, row_count, column_count,
                                        source_node, target_node, depth_limit,
                                        1ull << source_node) != 0u) {
      return depth_limit;
    }
  }

  return IDDFS_NOT_FOUND;
}

/*
 * Runs a depth-limited search that reports three states: 0 no cutoff, 1 cut
 * off, 2 found. Returns the combined state of all branches.
 */
static uint32_t iddfs_depth_limited_search_tristate(
    const struct CompressedSparseRow *graph, uint32_t current_node,
    uint32_t target_node, uint32_t remaining_depth, uint64_t path_mask) {
  if (current_node == target_node) {
    return 2u;
  }

  if (remaining_depth == 0u) {
    return 1u;
  }

  uint32_t cutoff_state = 0u;

  for (uint32_t edge_index = graph->offsets[current_node];
       edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
    uint32_t next_node = graph->edges[edge_index];

    if ((path_mask & (1ull << next_node)) == 0ull) {
      uint32_t child_state = iddfs_depth_limited_search_tristate(
          graph, next_node, target_node, remaining_depth - 1u,
          path_mask | (1ull << next_node));

      if (child_state == 2u) {
        return 2u;
      }

      if (child_state == 1u) {
        cutoff_state = 1u;
      }
    }
  }

  return cutoff_state;
}

/*
 * Runs iterative deepening over the tristate search and reports the first limit
 * that finds the target. Returns the found limit plus one, or 0 when no limit
 * finds the target.
 */
static uint32_t iddfs_compressed_sparse_row_cutoff_flag(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t target_node, uint32_t max_depth) {
  for (uint32_t depth_limit = 0u; depth_limit <= max_depth; ++depth_limit) {
    uint32_t state = iddfs_depth_limited_search_tristate(
        graph, source_node, target_node, depth_limit, 1ull << source_node);

    if (state != 1u) {
      return state == 2u ? depth_limit + 1u : 0u;
    }
  }

  return 0u;
}

/*
 * Builds a small fixed graph and grid, runs every search variant, and returns
 * an exit code from the results.
 */
int main(int argc, char **argv) {
  uint32_t seed =
      (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u);
  const uint32_t node_count = NODE_COUNT;
  uint8_t adjacency_matrix[NODE_COUNT * NODE_COUNT];
  uint32_t offsets[NODE_COUNT + 1u];
  uint32_t edges[EDGE_CAPACITY];
  uint32_t edge_count = 0u;

  for (uint32_t i = 0u; i < node_count * node_count; ++i) {
    adjacency_matrix[i] = 0u;
  }

  for (uint32_t current_node = 0u; current_node < node_count; ++current_node) {
    offsets[current_node] = edge_count;

    uint32_t first_neighbor = (current_node + 1u) % node_count;
    uint32_t second_neighbor =
        (current_node + SECOND_NEIGHBOR_OFFSET + (seed & 1u)) % node_count;
    uint32_t neighbors[NEIGHBORS_PER_NODE] = {first_neighbor, second_neighbor};

    for (uint32_t neighbor_index = 0u; neighbor_index < NEIGHBORS_PER_NODE;
         ++neighbor_index) {
      uint32_t neighbor = neighbors[neighbor_index];

      if (neighbor != current_node &&
          adjacency_matrix[(size_t)current_node * node_count + neighbor] ==
              0u) {
        adjacency_matrix[(size_t)current_node * node_count + neighbor] = 1u;
        edges[edge_count++] = neighbor;
      }
    }
  }

  offsets[node_count] = edge_count;

  uint8_t walls[GRID_SIZE * GRID_SIZE];

  for (uint32_t i = 0u; i < GRID_SIZE * GRID_SIZE; ++i) {
    walls[i] = (uint8_t)(((i == FIRST_WALL_CELL || i == SECOND_WALL_CELL) &&
                          ((seed & 1u) == 0u))
                             ? 1u
                             : 0u);
  }

  walls[0] = 0u;
  walls[GRID_SIZE * GRID_SIZE - 1u] = 0u;

  struct CompressedSparseRow compressed_sparse_row = {offsets, edges,
                                                      node_count};
  uint32_t source_node = seed & 1u;
  uint32_t target_node = BASE_TARGET_NODE | (seed & 1u);
  uint32_t checksum = 0u;

  checksum ^= iddfs_compressed_sparse_row_recursive(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^=
      iddfs_compressed_sparse_row_recursive_visited(
          &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH)
      << 1u;
  checksum ^= iddfs_compressed_sparse_row_stack(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^=
      iddfs_compressed_sparse_row_stack_path_mask(
          &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH)
      << 2u;
  checksum ^= iddfs_adjacency_matrix_stack(
      adjacency_matrix, node_count, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^= iddfs_compressed_sparse_row_expansion_count(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^= iddfs_compressed_sparse_row_depth_step_two(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^= iddfs_compressed_sparse_row_parent_trace(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^= iddfs_compressed_sparse_row_pointer_walk(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^= iddfs_compressed_sparse_row_best_limit(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^=
      iddfs_grid_recursive(walls, GRID_SIZE, GRID_SIZE, 0u,
                           GRID_SIZE * GRID_SIZE - 1u, MAX_SEARCH_DEPTH);
  checksum ^= iddfs_compressed_sparse_row_cutoff_flag(
      &compressed_sparse_row, source_node, target_node, MAX_SEARCH_DEPTH);
  checksum ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0)
                  ? 1u
                  : 0u;

  return (int)(checksum & 0x7fu);
}
