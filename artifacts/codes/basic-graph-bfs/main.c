// @esw loop signed array static_local char struct
#include <stddef.h>
#include <stdint.h>

#define BREADTH_FIRST_MAX_NODES 64u
#define BREADTH_FIRST_INFINITY UINT32_MAX

struct BreadthFirstCompressedSparseRow {
  const uint32_t *row_ptr;
  const uint32_t *column_indices;
  uint32_t node_count;
};

struct BreadthFirstEdgeList {
  const uint32_t *first_edge_indices;
  const uint32_t *target_nodes;
  const uint32_t *next_edge_indices;
  uint32_t node_count;
};

/*
 * Runs breadth-first search over an adjacency matrix.
 * Returns the hop distance to destination_node, or BREADTH_FIRST_INFINITY if it
 * is unreachable.
 */
static uint32_t breadth_first_matrix_distance(const uint8_t *adjacency,
                                              uint32_t node_count,
                                              uint32_t source_node,
                                              uint32_t destination_node) {
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  for (uint32_t i = 0u; i < node_count; ++i) {
    distances[i] = BREADTH_FIRST_INFINITY;
  }

  distances[source_node] = 0u;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];
    size_t row_start_index = (size_t)current_node * (size_t)node_count;

    for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
      if (adjacency[row_start_index + (size_t)target_node] != 0u &&
          distances[target_node] == BREADTH_FIRST_INFINITY) {
        distances[target_node] = distances[current_node] + 1u;
        queue[queue_tail++] = target_node;
      }
    }
  }

  return distances[destination_node];
}

/*
 * Runs breadth-first search over an adjacency matrix and stops as soon as
 * destination_node is reached. Returns the hop distance to destination_node, or
 * BREADTH_FIRST_INFINITY if it is unreachable.
 */
static uint32_t
breadth_first_matrix_with_early_exit(const uint8_t *adjacency,
                                     uint32_t node_count, uint32_t source_node,
                                     uint32_t destination_node) {
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  if (source_node == destination_node) {
    return 0u;
  }

  for (uint32_t i = 0u; i < node_count; ++i) {
    distances[i] = BREADTH_FIRST_INFINITY;
  }

  distances[source_node] = 0u;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];
    size_t row_start_index = (size_t)current_node * (size_t)node_count;

    for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
      if (adjacency[row_start_index + (size_t)target_node] != 0u &&
          distances[target_node] == BREADTH_FIRST_INFINITY) {
        distances[target_node] = distances[current_node] + 1u;

        if (target_node == destination_node) {
          return distances[target_node];
        }

        queue[queue_tail++] = target_node;
      }
    }
  }

  return BREADTH_FIRST_INFINITY;
}

/*
 * Runs breadth-first search over an adjacency matrix, recording parents.
 * Returns the sum of (node + 1) along the parent path from destination_node
 * back to source_node, or 0 if destination_node is unreachable.
 */
static uint32_t
breadth_first_matrix_with_parent_sum(const uint8_t *adjacency,
                                     uint32_t node_count, uint32_t source_node,
                                     uint32_t destination_node) {
  uint32_t parents[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  for (uint32_t i = 0u; i < node_count; ++i) {
    parents[i] = BREADTH_FIRST_INFINITY;
  }

  parents[source_node] = source_node;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];
    size_t row_start_index = (size_t)current_node * (size_t)node_count;

    for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
      if (adjacency[row_start_index + (size_t)target_node] != 0u &&
          parents[target_node] == BREADTH_FIRST_INFINITY) {
        parents[target_node] = current_node;
        queue[queue_tail++] = target_node;
      }
    }
  }

  if (parents[destination_node] == BREADTH_FIRST_INFINITY) {
    return 0u;
  }

  uint32_t path_sum = 0u;

  for (uint32_t current_node = destination_node; current_node != source_node;
       current_node = parents[current_node]) {
    path_sum += current_node + 1u;
  }

  return path_sum;
}

/*
 * Runs breadth-first search over a compressed sparse row graph, folding each
 * new distance into a checksum. Returns the checksum.
 */
static uint32_t breadth_first_compressed_sparse_row_queue(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node) {
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = BREADTH_FIRST_INFINITY;
  }

  distances[source_node] = 0u;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];
    uint32_t edge_begin = graph->row_ptr[current_node];
    uint32_t edge_end = graph->row_ptr[current_node + 1u];

    for (uint32_t edge_index = edge_begin; edge_index < edge_end;
         ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (distances[target_node] == BREADTH_FIRST_INFINITY) {
        distances[target_node] = distances[current_node] + 1u;
        queue[queue_tail++] = target_node;
        checksum += distances[target_node] ^ (target_node + 1u);
      }
    }
  }

  return checksum;
}

/*
 * Runs breadth-first search over a compressed sparse row graph with a
 * power-of-two ring buffer. Returns the number of nodes reached, including the
 * source.
 */
static uint32_t breadth_first_compressed_sparse_row_ring_queue(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node) {
  uint8_t seen[BREADTH_FIRST_MAX_NODES];
  uint32_t ring_buffer[BREADTH_FIRST_MAX_NODES];
  uint32_t ring_head = 0u;
  uint32_t ring_tail = 0u;
  uint32_t reached_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  ring_buffer[ring_tail++ & (BREADTH_FIRST_MAX_NODES - 1u)] = source_node;

  while (ring_head != ring_tail) {
    uint32_t current_node =
        ring_buffer[ring_head++ & (BREADTH_FIRST_MAX_NODES - 1u)];

    ++reached_count;

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (seen[target_node] == 0u) {
        seen[target_node] = 1u;
        ring_buffer[ring_tail++ & (BREADTH_FIRST_MAX_NODES - 1u)] = target_node;
      }
    }
  }

  return reached_count;
}

/*
 * Runs breadth-first search over a compressed sparse row graph, tracking
 * visited nodes in a 64-bit bitset. Returns the bitset folded to 32 bits.
 */
static uint32_t breadth_first_compressed_sparse_row_bitset_visited(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node) {
  uint64_t visited_bits = 1ull << source_node;
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];
      uint64_t bit_mask = 1ull << target_node;

      if ((visited_bits & bit_mask) == 0ull) {
        visited_bits |= bit_mask;
        queue[queue_tail++] = target_node;
      }
    }
  }

  return (uint32_t)(visited_bits ^ (visited_bits >> 32u));
}

/*
 * Runs breadth-first search over a compressed sparse row graph one frontier
 * level at a time. Returns the number of levels that reached at least one new
 * node.
 */
static uint32_t breadth_first_compressed_sparse_row_level_frontier(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node) {
  uint8_t seen[BREADTH_FIRST_MAX_NODES];
  uint32_t current_frontier[BREADTH_FIRST_MAX_NODES];
  uint32_t next_frontier[BREADTH_FIRST_MAX_NODES];
  uint32_t current_frontier_size = 1u;
  uint32_t depth = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  current_frontier[0] = source_node;

  while (current_frontier_size > 0u) {
    uint32_t next_frontier_size = 0u;

    for (uint32_t i = 0u; i < current_frontier_size; ++i) {
      uint32_t current_node = current_frontier[i];

      for (uint32_t edge_index = graph->row_ptr[current_node];
           edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
        uint32_t target_node = graph->column_indices[edge_index];

        if (seen[target_node] == 0u) {
          seen[target_node] = 1u;
          next_frontier[next_frontier_size++] = target_node;
        }
      }
    }

    if (next_frontier_size > 0u) {
      ++depth;
    }

    for (uint32_t i = 0u; i < next_frontier_size; ++i) {
      current_frontier[i] = next_frontier[i];
    }

    current_frontier_size = next_frontier_size;
  }

  return depth;
}

/*
 * Runs breadth-first search over a compressed sparse row graph using raw
 * pointers into the queue and edges. Returns the sum of visit_order times (node
 * + 1) over all dequeued nodes.
 */
static uint32_t breadth_first_compressed_sparse_row_pointer_walk(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node) {
  uint8_t seen[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t *queue_head = queue;
  uint32_t *queue_tail = queue;
  uint32_t visit_order = 0u;
  uint32_t accumulator = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  *queue_tail++ = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = *queue_head++;

    accumulator += (visit_order++) * (current_node + 1u);

    const uint32_t *neighbor_pointer =
        graph->column_indices + graph->row_ptr[current_node];
    const uint32_t *neighbor_end =
        graph->column_indices + graph->row_ptr[current_node + 1u];

    while (neighbor_pointer < neighbor_end) {
      uint32_t target_node = *neighbor_pointer++;

      if (seen[target_node] == 0u) {
        seen[target_node] = 1u;
        *queue_tail++ = target_node;
      }
    }
  }

  return accumulator;
}

/*
 * Runs breadth-first search over a linked edge list.
 * Returns the hop distance to destination_node, or BREADTH_FIRST_INFINITY if it
 * is unreachable.
 */
static uint32_t
breadth_first_edge_list_distance(const struct BreadthFirstEdgeList *graph,
                                 uint32_t source_node,
                                 uint32_t destination_node) {
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = BREADTH_FIRST_INFINITY;
  }

  distances[source_node] = 0u;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];

    for (uint32_t edge_index = graph->first_edge_indices[current_node];
         edge_index != BREADTH_FIRST_INFINITY;
         edge_index = graph->next_edge_indices[edge_index]) {
      uint32_t target_node = graph->target_nodes[edge_index];

      if (distances[target_node] == BREADTH_FIRST_INFINITY) {
        distances[target_node] = distances[current_node] + 1u;
        queue[queue_tail++] = target_node;
      }
    }
  }

  return distances[destination_node];
}

/*
 * Runs breadth-first search over a compressed sparse row graph, counting
 * shortest paths to each node. Returns the number of shortest paths to
 * destination_node.
 */
static uint32_t breadth_first_compressed_sparse_row_count_paths(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t path_counts[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = BREADTH_FIRST_INFINITY;
    path_counts[i] = 0u;
  }

  distances[source_node] = 0u;
  path_counts[source_node] = 1u;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (distances[target_node] == BREADTH_FIRST_INFINITY) {
        distances[target_node] = distances[current_node] + 1u;
        path_counts[target_node] = path_counts[current_node];
        queue[queue_tail++] = target_node;
      } else if (distances[target_node] == distances[current_node] + 1u) {
        path_counts[target_node] += path_counts[current_node];
      }
    }
  }

  return path_counts[destination_node];
}

/*
 * Runs breadth-first search on a grid with four-way moves.
 * Returns the hop distance to destination_node, or BREADTH_FIRST_INFINITY if it
 * is unreachable.
 */
static uint32_t breadth_first_grid_manhattan(const uint8_t *walls,
                                             uint32_t row_count,
                                             uint32_t column_count,
                                             uint32_t source_node,
                                             uint32_t destination_node) {
  static const int32_t row_deltas[4] = {-1, 1, 0, 0};
  static const int32_t column_deltas[4] = {0, 0, -1, 1};
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t cell_count = row_count * column_count;
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;

  for (uint32_t i = 0u; i < cell_count; ++i) {
    distances[i] = BREADTH_FIRST_INFINITY;
  }

  distances[source_node] = 0u;
  queue[queue_tail++] = source_node;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];

    if (current_node == destination_node) {
      return distances[current_node];
    }

    int32_t row = (int32_t)(current_node / column_count);
    int32_t column = (int32_t)(current_node % column_count);

    for (uint32_t direction_index = 0u; direction_index < 4u;
         ++direction_index) {
      int32_t next_row = row + row_deltas[direction_index];
      int32_t next_column = column + column_deltas[direction_index];

      if (next_row >= 0 && next_row < (int32_t)row_count && next_column >= 0 &&
          next_column < (int32_t)column_count) {
        uint32_t neighbor_node =
            (uint32_t)next_row * column_count + (uint32_t)next_column;

        if (walls[neighbor_node] == 0u &&
            distances[neighbor_node] == BREADTH_FIRST_INFINITY) {
          distances[neighbor_node] = distances[current_node] + 1u;
          queue[queue_tail++] = neighbor_node;
        }
      }
    }
  }

  return BREADTH_FIRST_INFINITY;
}

/*
 * Runs breadth-first search from every node set in source_mask at once.
 * Returns the largest distance from any source to a reached node.
 */
static uint32_t breadth_first_compressed_sparse_row_multi_source(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_mask) {
  uint32_t distances[BREADTH_FIRST_MAX_NODES];
  uint32_t queue[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;
  uint32_t max_distance = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    if (i < 32u && ((source_mask & (1u << i)) != 0u)) {
      distances[i] = 0u;
      queue[queue_tail++] = i;
    } else {
      distances[i] = BREADTH_FIRST_INFINITY;
    }
  }

  while (queue_head < queue_tail) {
    uint32_t current_node = queue[queue_head++];

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (distances[target_node] == BREADTH_FIRST_INFINITY) {
        distances[target_node] = distances[current_node] + 1u;

        if (distances[target_node] > max_distance) {
          max_distance = distances[target_node];
        }

        queue[queue_tail++] = target_node;
      }
    }
  }

  return max_distance;
}

/*
 * Floods a message from source_node. Each forwarding hop spends one unit of
 * time-to-live, and a node forwards a message only the first time it receives
 * it. Returns the number of nodes that received the message, including the
 * source.
 */
uint32_t breadth_first_flood_with_time_to_live(
    const struct BreadthFirstCompressedSparseRow *graph, uint32_t source_node,
    uint32_t time_to_live) {
  uint8_t has_received[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_nodes[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_time_to_live[BREADTH_FIRST_MAX_NODES];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;
  uint32_t received_count = 1u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    has_received[i] = 0u;
  }

  has_received[source_node] = 1u;
  queue_nodes[queue_tail] = source_node;
  queue_time_to_live[queue_tail] = time_to_live;
  ++queue_tail;

  while (queue_head < queue_tail) {
    uint32_t current_node = queue_nodes[queue_head];
    uint32_t remaining_time_to_live = queue_time_to_live[queue_head];

    ++queue_head;

    if (remaining_time_to_live == 0u) {
      continue;
    }

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (has_received[target_node] == 0u) {
        has_received[target_node] = 1u;
        ++received_count;
        queue_nodes[queue_tail] = target_node;
        queue_time_to_live[queue_tail] = remaining_time_to_live - 1u;
        ++queue_tail;
      }
    }
  }

  return received_count;
}

int main(int argc, char **argv) {
  uint32_t seed =
      (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u);
  const uint32_t node_count = 16u;
  uint8_t adjacency[16u * 16u];
  uint32_t row_ptr[17u];
  uint32_t column_indices[64u];
  uint32_t first_edge_indices[16u];
  uint32_t target_nodes[64u];
  uint32_t next_edge_indices[64u];
  uint32_t edge_count = 0u;

  for (uint32_t i = 0u; i < node_count * node_count; ++i) {
    adjacency[i] = 0u;
  }

  for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
    first_edge_indices[node_index] = BREADTH_FIRST_INFINITY;
    row_ptr[node_index] = edge_count;

    uint32_t first_neighbor = (node_index + 1u) % node_count;
    uint32_t second_neighbor = (node_index + 3u + (seed & 1u)) % node_count;
    uint32_t third_neighbor = (node_index * 5u + 1u) % node_count;
    uint32_t neighbors[3] = {first_neighbor, second_neighbor, third_neighbor};

    for (uint32_t neighbor_index = 0u; neighbor_index < 3u; ++neighbor_index) {
      uint32_t target_node = neighbors[neighbor_index];

      if (target_node != node_index &&
          adjacency[(size_t)node_index * node_count + target_node] == 0u) {
        adjacency[(size_t)node_index * node_count + target_node] = 1u;
        column_indices[edge_count] = target_node;
        target_nodes[edge_count] = target_node;
        next_edge_indices[edge_count] = first_edge_indices[node_index];
        first_edge_indices[node_index] = edge_count;
        ++edge_count;
      }
    }
  }

  row_ptr[node_count] = edge_count;

  uint8_t walls[16u];

  for (uint32_t i = 0u; i < 16u; ++i) {
    walls[i] =
        (uint8_t)(((i == 5u || i == 9u || i == 10u) && ((seed & 2u) == 0u))
                      ? 1u
                      : 0u);
  }

  walls[0] = 0u;
  walls[15] = 0u;

  struct BreadthFirstCompressedSparseRow compressed_graph = {
      row_ptr, column_indices, node_count};
  struct BreadthFirstEdgeList edge_list_graph = {
      first_edge_indices, target_nodes, next_edge_indices, node_count};
  uint32_t source_node = seed & 3u;
  uint32_t destination_node = 12u | (seed & 3u);

  uint32_t accumulator = 0u;

  accumulator ^= breadth_first_matrix_distance(adjacency, node_count,
                                               source_node, destination_node);
  accumulator ^= breadth_first_matrix_with_early_exit(
                     adjacency, node_count, source_node, destination_node)
                 << 1u;
  accumulator ^= breadth_first_matrix_with_parent_sum(
      adjacency, node_count, source_node, destination_node);
  accumulator ^=
      breadth_first_compressed_sparse_row_queue(&compressed_graph, source_node);
  accumulator ^= breadth_first_compressed_sparse_row_ring_queue(
                     &compressed_graph, source_node)
                 << 2u;
  accumulator ^= breadth_first_compressed_sparse_row_bitset_visited(
      &compressed_graph, source_node);
  accumulator ^= breadth_first_compressed_sparse_row_level_frontier(
                     &compressed_graph, source_node)
                 << 3u;
  accumulator ^= breadth_first_compressed_sparse_row_pointer_walk(
      &compressed_graph, source_node);
  accumulator ^= breadth_first_edge_list_distance(&edge_list_graph, source_node,
                                                  destination_node)
                 << 1u;
  accumulator ^= breadth_first_compressed_sparse_row_count_paths(
      &compressed_graph, source_node, destination_node);
  accumulator ^= breadth_first_grid_manhattan(walls, 4u, 4u, 0u, 15u);
  accumulator ^= breadth_first_compressed_sparse_row_multi_source(
      &compressed_graph, 0x05u | (1u << (seed & 3u)));
  accumulator ^=
      (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u
                                                                       : 0u;

  uint32_t flood_reached_count =
      breadth_first_flood_with_time_to_live(&compressed_graph, source_node, 2u);

  return (int)((accumulator ^ flood_reached_count) & 0x7fu);
}
