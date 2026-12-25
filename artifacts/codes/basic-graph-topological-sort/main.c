// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_VERTEX_COUNT 64u
#define VERTEX_COUNT 16u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t vertex_count;
  const uint32_t *offsets;
  const uint32_t *targets;
} CompressedSparseRowGraph;

/*
 * Sorts vertices with Kahn's algorithm using a FIFO queue on an adjacency
 * matrix. Writes the order to topological_order and returns the number of
 * vertices sorted.
 */
uint32_t topo_kahn_queue_adjacency_matrix(const uint8_t *adjacency_matrix,
                                          uint32_t vertex_count,
                                          uint32_t *topological_order) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u) {
        ++in_degree[target_vertex];
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      queue[tail++] = i;
    }
  }

  while (head < tail) {
    uint32_t current_vertex = queue[head++];

    topological_order[count++] = current_vertex;

    for (uint32_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
         ++neighbor_vertex) {
      if (adjacency_matrix[(size_t)current_vertex * vertex_count +
                           neighbor_vertex] != 0u &&
          --in_degree[neighbor_vertex] == 0u) {
        queue[tail++] = neighbor_vertex;
      }
    }
  }

  return count;
}

/*
 * Sorts vertices with Kahn's algorithm using a LIFO stack on an adjacency
 * matrix. Writes the order to topological_order and returns the number of
 * vertices sorted.
 */
uint32_t topo_kahn_stack_adjacency_matrix(const uint8_t *adjacency_matrix,
                                          uint32_t vertex_count,
                                          uint32_t *topological_order) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t stack[MAX_VERTEX_COUNT];
  uint32_t stack_top = 0u;
  uint32_t count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u) {
        ++in_degree[target_vertex];
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      stack[stack_top++] = i;
    }
  }

  while (stack_top > 0u) {
    uint32_t current_vertex = stack[--stack_top];

    topological_order[count++] = current_vertex;

    for (uint32_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
         ++neighbor_vertex) {
      if (adjacency_matrix[(size_t)current_vertex * vertex_count +
                           neighbor_vertex] != 0u &&
          --in_degree[neighbor_vertex] == 0u) {
        stack[stack_top++] = neighbor_vertex;
      }
    }
  }

  return count;
}

/*
 * Sorts vertices with Kahn's algorithm using a binary min-heap on an adjacency
 * matrix. Writes the smallest available vertex first to topological_order and
 * returns the number of vertices sorted.
 */
uint32_t topo_kahn_min_heap_adjacency_matrix(const uint8_t *adjacency_matrix,
                                             uint32_t vertex_count,
                                             uint32_t *topological_order) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t heap[MAX_VERTEX_COUNT];
  uint32_t heap_size = 0u;
  uint32_t count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u) {
        ++in_degree[target_vertex];
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      uint32_t insert_index = heap_size++;

      heap[insert_index] = i;

      while (insert_index > 0u &&
             heap[insert_index] < heap[(insert_index - 1u) / 2u]) {
        uint32_t swapped_vertex = heap[insert_index];

        heap[insert_index] = heap[(insert_index - 1u) / 2u];
        heap[(insert_index - 1u) / 2u] = swapped_vertex;
        insert_index = (insert_index - 1u) / 2u;
      }
    }
  }

  while (heap_size > 0u) {
    uint32_t current_vertex = heap[0];

    heap[0] = heap[--heap_size];

    uint32_t hole_index = 0u;

    while (2u * hole_index + 1u < heap_size) {
      uint32_t child_index = 2u * hole_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u] < heap[child_index]) {
        ++child_index;
      }

      if (heap[hole_index] <= heap[child_index]) {
        break;
      }

      uint32_t swapped_vertex = heap[hole_index];

      heap[hole_index] = heap[child_index];
      heap[child_index] = swapped_vertex;
      hole_index = child_index;
    }

    topological_order[count++] = current_vertex;

    for (uint32_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
         ++neighbor_vertex) {
      if (adjacency_matrix[(size_t)current_vertex * vertex_count +
                           neighbor_vertex] != 0u &&
          --in_degree[neighbor_vertex] == 0u) {
        uint32_t insert_index = heap_size++;

        heap[insert_index] = neighbor_vertex;

        while (insert_index > 0u &&
               heap[insert_index] < heap[(insert_index - 1u) / 2u]) {
          uint32_t swapped_vertex = heap[insert_index];

          heap[insert_index] = heap[(insert_index - 1u) / 2u];
          heap[(insert_index - 1u) / 2u] = swapped_vertex;
          insert_index = (insert_index - 1u) / 2u;
        }
      }
    }
  }

  return count;
}

/*
 * Sorts vertices with Kahn's algorithm using a binary max-heap on an adjacency
 * matrix. Writes the largest available vertex first to topological_order and
 * returns the number of vertices sorted.
 */
uint32_t topo_kahn_max_heap_adjacency_matrix(const uint8_t *adjacency_matrix,
                                             uint32_t vertex_count,
                                             uint32_t *topological_order) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t heap[MAX_VERTEX_COUNT];
  uint32_t heap_size = 0u;
  uint32_t count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u) {
        ++in_degree[target_vertex];
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      uint32_t insert_index = heap_size++;

      heap[insert_index] = i;

      while (insert_index > 0u &&
             heap[insert_index] > heap[(insert_index - 1u) / 2u]) {
        uint32_t swapped_vertex = heap[insert_index];

        heap[insert_index] = heap[(insert_index - 1u) / 2u];
        heap[(insert_index - 1u) / 2u] = swapped_vertex;
        insert_index = (insert_index - 1u) / 2u;
      }
    }
  }

  while (heap_size > 0u) {
    uint32_t current_vertex = heap[0];

    heap[0] = heap[--heap_size];

    uint32_t hole_index = 0u;

    while (2u * hole_index + 1u < heap_size) {
      uint32_t child_index = 2u * hole_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u] > heap[child_index]) {
        ++child_index;
      }

      if (heap[hole_index] >= heap[child_index]) {
        break;
      }

      uint32_t swapped_vertex = heap[hole_index];

      heap[hole_index] = heap[child_index];
      heap[child_index] = swapped_vertex;
      hole_index = child_index;
    }

    topological_order[count++] = current_vertex;

    for (uint32_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
         ++neighbor_vertex) {
      if (adjacency_matrix[(size_t)current_vertex * vertex_count +
                           neighbor_vertex] != 0u &&
          --in_degree[neighbor_vertex] == 0u) {
        uint32_t insert_index = heap_size++;

        heap[insert_index] = neighbor_vertex;

        while (insert_index > 0u &&
               heap[insert_index] > heap[(insert_index - 1u) / 2u]) {
          uint32_t swapped_vertex = heap[insert_index];

          heap[insert_index] = heap[(insert_index - 1u) / 2u];
          heap[(insert_index - 1u) / 2u] = swapped_vertex;
          insert_index = (insert_index - 1u) / 2u;
        }
      }
    }
  }

  return count;
}

/*
 * Sorts vertices with Kahn's algorithm using a FIFO queue on a compressed
 * sparse row graph. Writes the order to topological_order and returns the
 * number of vertices sorted.
 */
uint32_t
topo_kahn_queue_compressed_sparse_row(const CompressedSparseRowGraph *graph,
                                      uint32_t *topological_order) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < graph->vertex_count;
       ++source_vertex) {
    for (uint32_t edge_index = graph->offsets[source_vertex];
         edge_index < graph->offsets[source_vertex + 1u]; ++edge_index) {
      ++in_degree[graph->targets[edge_index]];
    }
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      queue[tail++] = i;
    }
  }

  while (head < tail) {
    uint32_t current_vertex = queue[head++];

    topological_order[count++] = current_vertex;

    for (uint32_t edge_index = graph->offsets[current_vertex];
         edge_index < graph->offsets[current_vertex + 1u]; ++edge_index) {
      uint32_t neighbor_vertex = graph->targets[edge_index];

      if (--in_degree[neighbor_vertex] == 0u) {
        queue[tail++] = neighbor_vertex;
      }
    }
  }

  return count;
}

/*
 * Sorts vertices with Kahn's algorithm on bit rows, emitting every ready vertex
 * in each round. Returns the number of vertices sorted.
 */
uint32_t topo_kahn_bitset_adjacency_matrix(const uint64_t *adjacency_rows,
                                           uint32_t vertex_count,
                                           uint32_t *topological_order) {
  uint64_t remaining_mask = (vertex_count >= MAX_VERTEX_COUNT)
                                ? ~UINT64_C(0)
                                : ((UINT64_C(1) << vertex_count) - 1u);
  uint32_t count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  while (remaining_mask != 0u) {
    uint64_t has_incoming_mask = 0u;
    uint64_t remaining_snapshot = remaining_mask;

    for (uint32_t current_vertex = 0u; current_vertex < vertex_count;
         ++current_vertex) {
      if (((remaining_snapshot >> current_vertex) & 1u) != 0u) {
        has_incoming_mask |= adjacency_rows[current_vertex];
      }
    }

    uint64_t ready_mask = remaining_mask & ~has_incoming_mask;

    if (ready_mask == 0u) {
      return count;
    }

    for (uint32_t current_vertex = 0u; current_vertex < vertex_count;
         ++current_vertex) {
      if (((ready_mask >> current_vertex) & 1u) != 0u) {
        topological_order[count++] = current_vertex;
        remaining_mask &= ~(UINT64_C(1) << current_vertex);
      }
    }
  }

  return count;
}

/*
 * Sorts vertices by iterative depth-first search postorder on an adjacency
 * matrix, reversed. Returns vertex_count, or 0 if the graph has a cycle or is
 * too large.
 */
uint32_t
topo_dfs_postorder_iterative_adjacency_matrix(const uint8_t *adjacency_matrix,
                                              uint32_t vertex_count,
                                              uint32_t *topological_order) {
  uint8_t vertex_color[MAX_VERTEX_COUNT] = {0};
  uint32_t stack[MAX_VERTEX_COUNT];
  uint32_t next_candidate_index[MAX_VERTEX_COUNT] = {0};
  uint32_t reverse_position = vertex_count;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < vertex_count;
       ++start_vertex) {
    if (vertex_color[start_vertex] != 0u) {
      continue;
    }

    uint32_t stack_top = 0u;

    vertex_color[start_vertex] = 1u;
    next_candidate_index[start_vertex] = 0u;
    stack[stack_top++] = start_vertex;

    while (stack_top > 0u) {
      uint32_t current_vertex = stack[stack_top - 1u];
      uint32_t neighbor_vertex = next_candidate_index[current_vertex];

      while (neighbor_vertex < vertex_count &&
             adjacency_matrix[(size_t)current_vertex * vertex_count +
                              neighbor_vertex] == 0u) {
        ++neighbor_vertex;
      }

      if (neighbor_vertex == vertex_count) {
        vertex_color[current_vertex] = 2u;
        topological_order[--reverse_position] = current_vertex;
        --stack_top;
      } else {
        next_candidate_index[current_vertex] = neighbor_vertex + 1u;

        if (vertex_color[neighbor_vertex] == 1u) {
          return 0u;
        }

        if (vertex_color[neighbor_vertex] == 0u) {
          vertex_color[neighbor_vertex] = 1u;
          next_candidate_index[neighbor_vertex] = 0u;
          stack[stack_top++] = neighbor_vertex;
        }
      }
    }
  }

  return vertex_count;
}

/*
 * Sorts vertices by iterative depth-first search postorder on a compressed
 * sparse row graph, reversed. Returns vertex_count, or 0 if the graph has a
 * cycle or is too large.
 */
uint32_t topo_dfs_postorder_iterative_compressed_sparse_row(
    const CompressedSparseRowGraph *graph, uint32_t *topological_order) {
  uint8_t vertex_color[MAX_VERTEX_COUNT] = {0};
  uint32_t stack[MAX_VERTEX_COUNT];
  uint32_t next_edge_index[MAX_VERTEX_COUNT];
  uint32_t reverse_position = graph->vertex_count;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < graph->vertex_count;
       ++start_vertex) {
    if (vertex_color[start_vertex] != 0u) {
      continue;
    }

    uint32_t stack_top = 0u;

    vertex_color[start_vertex] = 1u;
    next_edge_index[start_vertex] = graph->offsets[start_vertex];
    stack[stack_top++] = start_vertex;

    while (stack_top > 0u) {
      uint32_t current_vertex = stack[stack_top - 1u];

      if (next_edge_index[current_vertex] ==
          graph->offsets[current_vertex + 1u]) {
        vertex_color[current_vertex] = 2u;
        topological_order[--reverse_position] = current_vertex;
        --stack_top;
      } else {
        uint32_t neighbor_vertex =
            graph->targets[next_edge_index[current_vertex]++];

        if (vertex_color[neighbor_vertex] == 1u) {
          return 0u;
        }

        if (vertex_color[neighbor_vertex] == 0u) {
          vertex_color[neighbor_vertex] = 1u;
          next_edge_index[neighbor_vertex] = graph->offsets[neighbor_vertex];
          stack[stack_top++] = neighbor_vertex;
        }
      }
    }
  }

  return graph->vertex_count;
}

/*
 * Sorts vertices by depth-first search postorder on bit rows, using a bitmask
 * of remaining edges per vertex. Returns vertex_count, or 0 if the graph has a
 * cycle or is too large.
 */
uint32_t topo_dfs_postorder_bitset(const uint64_t *adjacency_rows,
                                   uint32_t vertex_count,
                                   uint32_t *topological_order) {
  uint64_t visiting_mask = 0u;
  uint64_t visited_mask = 0u;
  uint32_t stack[MAX_VERTEX_COUNT];
  uint64_t remaining_edge_masks[MAX_VERTEX_COUNT];
  uint32_t reverse_position = vertex_count;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < vertex_count;
       ++start_vertex) {
    if (((visited_mask >> start_vertex) & 1u) != 0u) {
      continue;
    }

    uint32_t stack_top = 0u;

    visiting_mask |= UINT64_C(1) << start_vertex;
    remaining_edge_masks[start_vertex] = adjacency_rows[start_vertex];
    stack[stack_top++] = start_vertex;

    while (stack_top > 0u) {
      uint32_t current_vertex = stack[stack_top - 1u];
      uint64_t remaining_edges = remaining_edge_masks[current_vertex];

      if (remaining_edges == 0u) {
        visiting_mask &= ~(UINT64_C(1) << current_vertex);
        visited_mask |= UINT64_C(1) << current_vertex;
        topological_order[--reverse_position] = current_vertex;
        --stack_top;
      } else {
        uint32_t neighbor_vertex = 0u;

        while (((remaining_edges >> neighbor_vertex) & 1u) == 0u) {
          ++neighbor_vertex;
        }

        remaining_edge_masks[current_vertex] &=
            ~(UINT64_C(1) << neighbor_vertex);

        if (((visiting_mask >> neighbor_vertex) & 1u) != 0u) {
          return 0u;
        }

        if (((visited_mask >> neighbor_vertex) & 1u) == 0u) {
          visiting_mask |= UINT64_C(1) << neighbor_vertex;
          remaining_edge_masks[neighbor_vertex] =
              adjacency_rows[neighbor_vertex];
          stack[stack_top++] = neighbor_vertex;
        }
      }
    }
  }

  return vertex_count;
}

/*
 * Computes the longest-path depth of each vertex with Kahn's algorithm on a
 * compressed sparse row graph. Writes each vertex's depth and returns the
 * number of levels, or 0 if the graph has a cycle.
 */
uint32_t topo_kahn_level_depths(const CompressedSparseRowGraph *graph,
                                uint32_t *depth) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t count = 0u;
  uint32_t max_depth = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < graph->vertex_count;
       ++source_vertex) {
    depth[source_vertex] = 0u;

    for (uint32_t edge_index = graph->offsets[source_vertex];
         edge_index < graph->offsets[source_vertex + 1u]; ++edge_index) {
      ++in_degree[graph->targets[edge_index]];
    }
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      queue[tail++] = i;
    }
  }

  while (head < tail) {
    uint32_t current_vertex = queue[head++];

    ++count;

    if (depth[current_vertex] > max_depth) {
      max_depth = depth[current_vertex];
    }

    for (uint32_t edge_index = graph->offsets[current_vertex];
         edge_index < graph->offsets[current_vertex + 1u]; ++edge_index) {
      uint32_t neighbor_vertex = graph->targets[edge_index];

      if (depth[current_vertex] + 1u > depth[neighbor_vertex]) {
        depth[neighbor_vertex] = depth[current_vertex] + 1u;
      }

      if (--in_degree[neighbor_vertex] == 0u) {
        queue[tail++] = neighbor_vertex;
      }
    }
  }

  return (count == graph->vertex_count) ? (max_depth + 1u) : 0u;
}

/*
 * Checks that order is a permutation of the vertices and that every edge points
 * forward in it. Returns 1 if the order is a valid topological order, otherwise
 * 0.
 */
uint32_t topo_verify_order_adjacency_matrix(const uint8_t *adjacency_matrix,
                                            uint32_t vertex_count,
                                            const uint32_t *order) {
  uint32_t vertex_position[MAX_VERTEX_COUNT];
  uint64_t seen_mask = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    uint32_t vertex = order[i];

    if (vertex >= vertex_count || ((seen_mask >> vertex) & 1u) != 0u) {
      return 0u;
    }

    seen_mask |= UINT64_C(1) << vertex;
    vertex_position[vertex] = i;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u &&
          vertex_position[source_vertex] >= vertex_position[target_vertex]) {
        return 0u;
      }
    }
  }

  return 1u;
}

/*
 * Counts the layers of Kahn's algorithm on a compressed sparse row graph,
 * processing each layer as a batch. Returns the number of layers, or 0 if the
 * graph has a cycle.
 */
uint32_t
topo_count_layers_compressed_sparse_row(const CompressedSparseRowGraph *graph) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t current_layer[MAX_VERTEX_COUNT];
  uint32_t next_layer[MAX_VERTEX_COUNT];
  uint32_t current_layer_count = 0u;
  uint32_t layer_count = 0u;
  uint32_t processed_count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < graph->vertex_count;
       ++source_vertex) {
    for (uint32_t edge_index = graph->offsets[source_vertex];
         edge_index < graph->offsets[source_vertex + 1u]; ++edge_index) {
      ++in_degree[graph->targets[edge_index]];
    }
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      current_layer[current_layer_count++] = i;
    }
  }

  while (current_layer_count > 0u) {
    uint32_t next_layer_count = 0u;

    ++layer_count;

    for (uint32_t i = 0u; i < current_layer_count; ++i) {
      uint32_t current_vertex = current_layer[i];

      ++processed_count;

      for (uint32_t edge_index = graph->offsets[current_vertex];
           edge_index < graph->offsets[current_vertex + 1u]; ++edge_index) {
        uint32_t neighbor_vertex = graph->targets[edge_index];

        if (--in_degree[neighbor_vertex] == 0u) {
          next_layer[next_layer_count++] = neighbor_vertex;
        }
      }
    }

    for (uint32_t i = 0u; i < next_layer_count; ++i) {
      current_layer[i] = next_layer[i];
    }

    current_layer_count = next_layer_count;
  }

  return (processed_count == graph->vertex_count) ? layer_count : 0u;
}

/*
 * Sorts vertices with Kahn's algorithm on a compressed sparse row graph,
 * filling the order from the back. Returns the number of vertices sorted.
 */
uint32_t
topo_reverse_order_compressed_sparse_row(const CompressedSparseRowGraph *graph,
                                         uint32_t *topological_order) {
  uint32_t in_degree[MAX_VERTEX_COUNT] = {0};
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < graph->vertex_count;
       ++source_vertex) {
    for (uint32_t edge_index = graph->offsets[source_vertex];
         edge_index < graph->offsets[source_vertex + 1u]; ++edge_index) {
      ++in_degree[graph->targets[edge_index]];
    }
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    if (in_degree[i] == 0u) {
      queue[tail++] = i;
    }
  }

  while (head < tail) {
    uint32_t current_vertex = queue[head++];

    topological_order[graph->vertex_count - 1u - count++] = current_vertex;

    for (uint32_t edge_index = graph->offsets[current_vertex];
         edge_index < graph->offsets[current_vertex + 1u]; ++edge_index) {
      uint32_t neighbor_vertex = graph->targets[edge_index];

      if (--in_degree[neighbor_vertex] == 0u) {
        queue[tail++] = neighbor_vertex;
      }
    }
  }

  return count;
}

/*
 * Runs every topological sort variant on the same generated DAG.
 * Returns an exit code derived from the weighted sum of the results.
 */
int main(int argc, char **argv) {
  const uint32_t vertex_count = VERTEX_COUNT;
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
  seed ^= (uint32_t)argc * 13u;

  uint8_t adjacency_matrix[VERTEX_COUNT * VERTEX_COUNT] = {0};
  uint64_t adjacency_rows[VERTEX_COUNT] = {0};
  uint32_t offsets[VERTEX_COUNT + 1u] = {0};
  uint32_t targets[VERTEX_COUNT * VERTEX_COUNT];
  uint32_t edge_count = 0u;

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    offsets[source_vertex] = edge_count;

    for (uint32_t target_vertex = source_vertex + 1u;
         target_vertex < vertex_count; ++target_vertex) {
      uint32_t edge_hash =
          (source_vertex * 31u + target_vertex * 17u + seed) % 7u;

      if (edge_hash == 0u || edge_hash == 3u) {
        adjacency_matrix[(size_t)source_vertex * vertex_count + target_vertex] =
            1u;
        adjacency_rows[source_vertex] |= UINT64_C(1) << target_vertex;
        targets[edge_count++] = target_vertex;
      }
    }
  }

  offsets[vertex_count] = edge_count;

  CompressedSparseRowGraph compressed_graph = {vertex_count, offsets, targets};

  uint32_t order_buffer[VERTEX_COUNT] = {0};
  uint32_t depth[VERTEX_COUNT] = {0};
  uint32_t weighted_sum = 0u;

  weighted_sum += topo_kahn_queue_adjacency_matrix(adjacency_matrix,
                                                   vertex_count, order_buffer) *
                      3u +
                  order_buffer[0] + order_buffer[vertex_count - 1u];
  weighted_sum += topo_verify_order_adjacency_matrix(
                      adjacency_matrix, vertex_count, order_buffer) *
                  5u;
  weighted_sum += topo_kahn_stack_adjacency_matrix(adjacency_matrix,
                                                   vertex_count, order_buffer) *
                      7u +
                  order_buffer[1];
  weighted_sum += topo_kahn_min_heap_adjacency_matrix(
                      adjacency_matrix, vertex_count, order_buffer) *
                      11u +
                  order_buffer[2];
  weighted_sum += topo_kahn_max_heap_adjacency_matrix(
                      adjacency_matrix, vertex_count, order_buffer) *
                      13u +
                  order_buffer[3];
  weighted_sum +=
      topo_kahn_queue_compressed_sparse_row(&compressed_graph, order_buffer) *
          17u +
      order_buffer[4];
  weighted_sum += topo_kahn_bitset_adjacency_matrix(
                      adjacency_rows, vertex_count, order_buffer) *
                      19u +
                  order_buffer[5];
  weighted_sum += topo_dfs_postorder_iterative_adjacency_matrix(
                      adjacency_matrix, vertex_count, order_buffer) *
                      23u +
                  order_buffer[6];
  weighted_sum += topo_dfs_postorder_iterative_compressed_sparse_row(
                      &compressed_graph, order_buffer) *
                      29u +
                  order_buffer[7];
  weighted_sum +=
      topo_dfs_postorder_bitset(adjacency_rows, vertex_count, order_buffer) *
          31u +
      order_buffer[8];
  weighted_sum += topo_kahn_level_depths(&compressed_graph, depth) * 37u +
                  depth[vertex_count - 1u];
  weighted_sum +=
      topo_count_layers_compressed_sparse_row(&compressed_graph) * 41u;
  weighted_sum += topo_reverse_order_compressed_sparse_row(&compressed_graph,
                                                           order_buffer) *
                      43u +
                  order_buffer[0];
  weighted_sum += (uint32_t)(argv[0][0] == 0);

  return (int)(weighted_sum & EXIT_CODE_MASK);
}
