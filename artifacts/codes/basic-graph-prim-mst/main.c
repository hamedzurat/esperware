// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_VERTEX_COUNT 64u
#define GRAPH_VERTEX_COUNT 16u
#define MAX_HEAP_SIZE 256u
#define HEAP_ARITY 4u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t vertex_count;
  const uint32_t *offsets;
  const uint32_t *targets;
  const uint32_t *weights;
} CompressedSparseRowGraph;

/*
 * Grows the spanning tree from vertex 0 by scanning every vertex for the
 * cheapest connecting edge. Returns the total weight of the tree, or 0 if
 * vertex_count is out of range.
 */
uint32_t prim_matrix_linear_scan(const uint32_t *weight_matrix,
                                 uint32_t vertex_count) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;

  uint32_t total_weight = 0u;

  for (uint32_t iteration = 0u; iteration < vertex_count; ++iteration) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = UINT32_MAX;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      if (is_in_tree[vertex] == 0u && connection_weight[vertex] < best_weight) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;
    total_weight += best_weight;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + vertex];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 and records each vertex's parent in
 * parent_vertices. Returns the total weight of the tree, or 0 if vertex_count
 * is out of range.
 */
uint32_t prim_matrix_with_parent(const uint32_t *weight_matrix,
                                 uint32_t vertex_count,
                                 uint32_t *parent_vertices) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
    parent_vertices[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;

  uint32_t total_weight = 0u;

  for (uint32_t iteration = 0u; iteration < vertex_count; ++iteration) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = UINT32_MAX;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      if (is_in_tree[vertex] == 0u && connection_weight[vertex] < best_weight) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;
    total_weight += best_weight;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + vertex];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
        parent_vertices[vertex] = next_vertex;
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0, scanning two vertices per step with
 * separate candidates. Returns the total weight of the tree, or 0 if
 * vertex_count is out of range.
 */
uint32_t prim_matrix_unrolled_scan(const uint32_t *weight_matrix,
                                   uint32_t vertex_count) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;

  uint32_t total_weight = 0u;

  for (uint32_t iteration = 0u; iteration < vertex_count; ++iteration) {
    uint32_t even_candidate_vertex = UINT32_MAX;
    uint32_t even_candidate_weight = UINT32_MAX;
    uint32_t odd_candidate_vertex = UINT32_MAX;
    uint32_t odd_candidate_weight = UINT32_MAX;
    uint32_t vertex = 0u;

    for (; vertex + 1u < vertex_count; vertex += 2u) {
      if (is_in_tree[vertex] == 0u &&
          connection_weight[vertex] < even_candidate_weight) {
        even_candidate_weight = connection_weight[vertex];
        even_candidate_vertex = vertex;
      }

      if (is_in_tree[vertex + 1u] == 0u &&
          connection_weight[vertex + 1u] < odd_candidate_weight) {
        odd_candidate_weight = connection_weight[vertex + 1u];
        odd_candidate_vertex = vertex + 1u;
      }
    }

    if (vertex < vertex_count && is_in_tree[vertex] == 0u &&
        connection_weight[vertex] < even_candidate_weight) {
      even_candidate_weight = connection_weight[vertex];
      even_candidate_vertex = vertex;
    }

    uint32_t next_vertex = (odd_candidate_weight < even_candidate_weight)
                               ? odd_candidate_vertex
                               : even_candidate_vertex;
    uint32_t best_weight = (odd_candidate_weight < even_candidate_weight)
                               ? odd_candidate_weight
                               : even_candidate_weight;

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;
    total_weight += best_weight;

    for (uint32_t column = 0u; column < vertex_count; ++column) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + column];

      if (is_in_tree[column] == 0u && weight < connection_weight[column]) {
        connection_weight[column] = weight;
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 over the compressed sparse row graph,
 * scanning every vertex. Returns the total weight of the tree, or 0 if the
 * vertex count is out of range.
 */
uint32_t
prim_compressed_sparse_row_linear_scan(const CompressedSparseRowGraph *graph) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (graph->vertex_count == 0u || graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;

  uint32_t total_weight = 0u;

  for (uint32_t iteration = 0u; iteration < graph->vertex_count; ++iteration) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = UINT32_MAX;

    for (uint32_t vertex = 0u; vertex < graph->vertex_count; ++vertex) {
      if (is_in_tree[vertex] == 0u && connection_weight[vertex] < best_weight) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;
    total_weight += best_weight;

    for (uint32_t edge_index = graph->offsets[next_vertex];
         edge_index < graph->offsets[next_vertex + 1u]; ++edge_index) {
      uint32_t vertex = graph->targets[edge_index];
      uint32_t weight = graph->weights[edge_index];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 with a lazy min heap that may hold
 * stale entries. Returns the total weight of the tree, or 0 if the vertex count
 * is out of range.
 */
uint32_t prim_compressed_sparse_row_lazy_min_heap(
    const CompressedSparseRowGraph *graph) {
  uint32_t heap_vertices[MAX_HEAP_SIZE];
  uint32_t heap_weights[MAX_HEAP_SIZE];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};
  uint32_t heap_size = 0u;
  uint32_t total_weight = 0u;

  if (graph->vertex_count == 0u || graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  heap_vertices[heap_size] = 0u;
  heap_weights[heap_size] = 0u;
  ++heap_size;

  while (heap_size > 0u) {
    uint32_t popped_vertex = heap_vertices[0];
    uint32_t popped_weight = heap_weights[0];

    --heap_size;
    heap_vertices[0] = heap_vertices[heap_size];
    heap_weights[0] = heap_weights[heap_size];

    uint32_t sift_index = 0u;

    while (2u * sift_index + 1u < heap_size) {
      uint32_t child_index = 2u * sift_index + 1u;

      if (child_index + 1u < heap_size &&
          heap_weights[child_index + 1u] < heap_weights[child_index]) {
        ++child_index;
      }

      if (heap_weights[sift_index] <= heap_weights[child_index]) {
        break;
      }

      uint32_t saved_vertex = heap_vertices[sift_index];
      uint32_t saved_weight = heap_weights[sift_index];
      heap_vertices[sift_index] = heap_vertices[child_index];
      heap_weights[sift_index] = heap_weights[child_index];
      heap_vertices[child_index] = saved_vertex;
      heap_weights[child_index] = saved_weight;
      sift_index = child_index;
    }

    if (is_in_tree[popped_vertex] != 0u) {
      continue;
    }

    is_in_tree[popped_vertex] = 1u;
    total_weight += popped_weight;

    for (uint32_t edge_index = graph->offsets[popped_vertex];
         edge_index < graph->offsets[popped_vertex + 1u]; ++edge_index) {
      uint32_t vertex = graph->targets[edge_index];
      uint32_t weight = graph->weights[edge_index];

      if (is_in_tree[vertex] == 0u && heap_size < MAX_HEAP_SIZE) {
        uint32_t heap_index = heap_size++;
        heap_vertices[heap_index] = vertex;
        heap_weights[heap_index] = weight;

        while (heap_index > 0u && heap_weights[heap_index] <
                                      heap_weights[(heap_index - 1u) / 2u]) {
          uint32_t parent_index = (heap_index - 1u) / 2u;
          uint32_t saved_vertex = heap_vertices[heap_index];
          uint32_t saved_weight = heap_weights[heap_index];
          heap_vertices[heap_index] = heap_vertices[parent_index];
          heap_weights[heap_index] = heap_weights[parent_index];
          heap_vertices[parent_index] = saved_vertex;
          heap_weights[parent_index] = saved_weight;
          heap_index = parent_index;
        }
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 with an indexed min heap that tracks
 * each vertex's heap position. Returns the total weight of the tree, or 0 if
 * the vertex count is out of range.
 */
uint32_t prim_compressed_sparse_row_indexed_min_heap(
    const CompressedSparseRowGraph *graph) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint32_t heap[MAX_VERTEX_COUNT];
  uint32_t heap_position[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};
  uint32_t heap_size = 0u;
  uint32_t total_weight = 0u;

  if (graph->vertex_count == 0u || graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
    heap_position[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;
  heap[heap_size] = 0u;
  heap_position[0] = heap_size++;

  while (heap_size > 0u) {
    uint32_t next_vertex = heap[0];
    heap_position[next_vertex] = UINT32_MAX;
    is_in_tree[next_vertex] = 1u;
    total_weight += connection_weight[next_vertex];

    --heap_size;
    heap[0] = heap[heap_size];

    if (heap_size > 0u) {
      heap_position[heap[0]] = 0u;
    }

    uint32_t sift_index = 0u;

    while (2u * sift_index + 1u < heap_size) {
      uint32_t child_index = 2u * sift_index + 1u;

      if (child_index + 1u < heap_size &&
          connection_weight[heap[child_index + 1u]] <
              connection_weight[heap[child_index]]) {
        ++child_index;
      }

      if (connection_weight[heap[sift_index]] <=
          connection_weight[heap[child_index]]) {
        break;
      }

      uint32_t saved_vertex = heap[sift_index];
      heap[sift_index] = heap[child_index];
      heap[child_index] = saved_vertex;
      heap_position[heap[sift_index]] = sift_index;
      heap_position[heap[child_index]] = child_index;
      sift_index = child_index;
    }

    for (uint32_t edge_index = graph->offsets[next_vertex];
         edge_index < graph->offsets[next_vertex + 1u]; ++edge_index) {
      uint32_t vertex = graph->targets[edge_index];
      uint32_t weight = graph->weights[edge_index];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
        uint32_t heap_index = (heap_position[vertex] == UINT32_MAX)
                                  ? heap_size++
                                  : heap_position[vertex];
        heap[heap_index] = vertex;
        heap_position[vertex] = heap_index;

        while (heap_index > 0u &&
               connection_weight[heap[heap_index]] <
                   connection_weight[heap[(heap_index - 1u) / 2u]]) {
          uint32_t parent_index = (heap_index - 1u) / 2u;
          uint32_t saved_vertex = heap[heap_index];
          heap[heap_index] = heap[parent_index];
          heap[parent_index] = saved_vertex;
          heap_position[heap[heap_index]] = heap_index;
          heap_position[heap[parent_index]] = parent_index;
          heap_index = parent_index;
        }
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 while tracking the remaining vertices
 * in a 64-bit mask. Returns the total weight of the tree, or 0 if vertex_count
 * is out of range.
 */
uint32_t prim_bitset_frontier(const uint32_t *weight_matrix,
                              uint32_t vertex_count) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint64_t remaining_mask = (vertex_count >= MAX_VERTEX_COUNT)
                                ? ~UINT64_C(0)
                                : ((UINT64_C(1) << vertex_count) - 1u);

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;

  uint32_t total_weight = 0u;

  while (remaining_mask != 0u) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = UINT32_MAX;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      if (((remaining_mask >> vertex) & 1u) != 0u &&
          connection_weight[vertex] < best_weight) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    remaining_mask &= ~(UINT64_C(1) << next_vertex);
    total_weight += best_weight;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + vertex];

      if (((remaining_mask >> vertex) & 1u) != 0u &&
          weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 with a four-ary min heap over the
 * weight matrix. Returns the total weight of the tree, or 0 if vertex_count is
 * out of range.
 */
uint32_t prim_matrix_four_ary_heap(const uint32_t *weight_matrix,
                                   uint32_t vertex_count) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint32_t heap[MAX_VERTEX_COUNT];
  uint32_t heap_position[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};
  uint32_t heap_size = 0u;
  uint32_t total_weight = 0u;

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
    heap_position[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;
  heap[heap_size] = 0u;
  heap_position[0] = heap_size++;

  while (heap_size > 0u) {
    uint32_t next_vertex = heap[0];
    heap_position[next_vertex] = UINT32_MAX;
    is_in_tree[next_vertex] = 1u;
    total_weight += connection_weight[next_vertex];

    --heap_size;
    heap[0] = heap[heap_size];

    if (heap_size > 0u) {
      heap_position[heap[0]] = 0u;
    }

    uint32_t sift_index = 0u;

    while (HEAP_ARITY * sift_index + 1u < heap_size) {
      uint32_t child_index = HEAP_ARITY * sift_index + 1u;

      for (uint32_t child_offset = 2u;
           child_offset <= HEAP_ARITY &&
           HEAP_ARITY * sift_index + child_offset < heap_size;
           ++child_offset) {
        uint32_t candidate_index = HEAP_ARITY * sift_index + child_offset;

        if (connection_weight[heap[candidate_index]] <
            connection_weight[heap[child_index]]) {
          child_index = candidate_index;
        }
      }

      if (connection_weight[heap[sift_index]] <=
          connection_weight[heap[child_index]]) {
        break;
      }

      uint32_t saved_vertex = heap[sift_index];
      heap[sift_index] = heap[child_index];
      heap[child_index] = saved_vertex;
      heap_position[heap[sift_index]] = sift_index;
      heap_position[heap[child_index]] = child_index;
      sift_index = child_index;
    }

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + vertex];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
        uint32_t heap_index = (heap_position[vertex] == UINT32_MAX)
                                  ? heap_size++
                                  : heap_position[vertex];
        heap[heap_index] = vertex;
        heap_position[vertex] = heap_index;

        while (heap_index > 0u &&
               connection_weight[heap[heap_index]] <
                   connection_weight[heap[(heap_index - 1u) / HEAP_ARITY]]) {
          uint32_t parent_index = (heap_index - 1u) / HEAP_ARITY;
          uint32_t saved_vertex = heap[heap_index];
          heap[heap_index] = heap[parent_index];
          heap[parent_index] = saved_vertex;
          heap_position[heap[heap_index]] = heap_index;
          heap_position[heap[parent_index]] = parent_index;
          heap_index = parent_index;
        }
      }
    }
  }

  return total_weight;
}

/*
 * Grows a maximum spanning tree from vertex 0, always taking the heaviest
 * connecting edge. Returns the total weight of the tree.
 */
uint32_t prim_maximum_spanning_tree_matrix(const uint32_t *weight_matrix,
                                           uint32_t vertex_count) {
  uint32_t connection_weight[MAX_VERTEX_COUNT] = {0};
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  uint32_t total_weight = 0u;

  for (uint32_t iteration = 0u; iteration < vertex_count; ++iteration) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = 0u;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      if (is_in_tree[vertex] == 0u &&
          (next_vertex == UINT32_MAX ||
           connection_weight[vertex] > best_weight)) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;
    total_weight += best_weight;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + vertex];

      if (is_in_tree[vertex] == 0u && weight != UINT32_MAX &&
          weight > connection_weight[vertex]) {
        connection_weight[vertex] = weight;
      }
    }
  }

  return total_weight;
}

/*
 * Grows the spanning tree from vertex 0 and returns the heaviest edge it had to
 * add. Returns the bottleneck weight, or 0 if vertex_count is out of range.
 */
uint32_t prim_bottleneck_matrix(const uint32_t *weight_matrix,
                                uint32_t vertex_count) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (vertex_count == 0u || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
  }

  connection_weight[0] = 0u;

  uint32_t bottleneck_weight = 0u;

  for (uint32_t iteration = 0u; iteration < vertex_count; ++iteration) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = UINT32_MAX;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      if (is_in_tree[vertex] == 0u && connection_weight[vertex] < best_weight) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;

    if (best_weight > bottleneck_weight) {
      bottleneck_weight = best_weight;
    }

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t weight =
          weight_matrix[(size_t)next_vertex * vertex_count + vertex];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
      }
    }
  }

  return bottleneck_weight;
}

/*
 * Grows the spanning tree from the given root over the compressed sparse row
 * graph. Returns the total weight of the tree, or 0 if the vertex count or root
 * is out of range.
 */
uint32_t
prim_from_root_compressed_sparse_row(const CompressedSparseRowGraph *graph,
                                     uint32_t root) {
  uint32_t connection_weight[MAX_VERTEX_COUNT];
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};

  if (graph->vertex_count == 0u || graph->vertex_count > MAX_VERTEX_COUNT ||
      root >= graph->vertex_count) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    connection_weight[i] = UINT32_MAX;
  }

  connection_weight[root] = 0u;

  uint32_t total_weight = 0u;

  for (uint32_t iteration = 0u; iteration < graph->vertex_count; ++iteration) {
    uint32_t next_vertex = UINT32_MAX;
    uint32_t best_weight = UINT32_MAX;

    for (uint32_t vertex = 0u; vertex < graph->vertex_count; ++vertex) {
      if (is_in_tree[vertex] == 0u && connection_weight[vertex] < best_weight) {
        best_weight = connection_weight[vertex];
        next_vertex = vertex;
      }
    }

    if (next_vertex == UINT32_MAX) {
      break;
    }

    is_in_tree[next_vertex] = 1u;
    total_weight += best_weight;

    for (uint32_t edge_index = graph->offsets[next_vertex];
         edge_index < graph->offsets[next_vertex + 1u]; ++edge_index) {
      uint32_t vertex = graph->targets[edge_index];
      uint32_t weight = graph->weights[edge_index];

      if (is_in_tree[vertex] == 0u && weight < connection_weight[vertex]) {
        connection_weight[vertex] = weight;
      }
    }
  }

  return total_weight;
}

/*
 * Adds up the weight matrix entries that connect each vertex to its recorded
 * parent. Returns the sum, skipping vertices whose parent is out of range.
 */
uint32_t prim_sum_parent_edges(const uint32_t *weight_matrix,
                               uint32_t vertex_count,
                               const uint32_t *parent_vertices) {
  uint32_t total_weight = 0u;

  for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
    uint32_t parent_vertex = parent_vertices[vertex];

    if (parent_vertex < vertex_count) {
      total_weight +=
          weight_matrix[(size_t)parent_vertex * vertex_count + vertex];
    }
  }

  return total_weight;
}

/*
 * Measures the longest chain of parent links from any vertex up to root, which
 * is the relay depth of the tree. Returns that hop count, or 0 if some vertex
 * cannot reach root within vertex_count links.
 */
uint32_t prim_tree_maximum_hop_depth(const uint32_t *parent_vertices,
                                     uint32_t vertex_count, uint32_t root) {
  uint32_t maximum_hops = 0u;

  for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
    uint32_t current_vertex = vertex;
    uint32_t hop_count = 0u;

    while (current_vertex != root) {
      if (hop_count >= vertex_count || current_vertex >= vertex_count) {
        return 0u;
      }

      current_vertex = parent_vertices[current_vertex];
      ++hop_count;
    }

    if (hop_count > maximum_hops) {
      maximum_hops = hop_count;
    }
  }

  return maximum_hops;
}

/*
 * Builds a seeded weighted graph, runs every Prim variant on it, and combines
 * their results. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const uint32_t vertex_count = GRAPH_VERTEX_COUNT;
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
  seed ^= (uint32_t)argc * 31u;

  uint32_t weight_matrix[GRAPH_VERTEX_COUNT * GRAPH_VERTEX_COUNT];

  for (uint32_t i = 0u; i < vertex_count * vertex_count; ++i) {
    weight_matrix[i] = UINT32_MAX;
  }

  for (uint32_t from_vertex = 0u; from_vertex < vertex_count; ++from_vertex) {
    for (uint32_t to_vertex = from_vertex + 1u; to_vertex < vertex_count;
         ++to_vertex) {
      if (to_vertex == from_vertex + 1u ||
          ((from_vertex * 7u + to_vertex * 11u + seed) % 3u == 0u)) {
        uint32_t weight =
            1u + ((from_vertex * 17u + to_vertex * 5u + seed) % 89u);
        weight_matrix[(size_t)from_vertex * vertex_count + to_vertex] = weight;
        weight_matrix[(size_t)to_vertex * vertex_count + from_vertex] = weight;
      }
    }
  }

  uint32_t offsets[GRAPH_VERTEX_COUNT + 1u] = {0};
  uint32_t targets[GRAPH_VERTEX_COUNT * GRAPH_VERTEX_COUNT];
  uint32_t weights[GRAPH_VERTEX_COUNT * GRAPH_VERTEX_COUNT];
  uint32_t edge_count = 0u;

  for (uint32_t from_vertex = 0u; from_vertex < vertex_count; ++from_vertex) {
    offsets[from_vertex] = edge_count;

    for (uint32_t to_vertex = 0u; to_vertex < vertex_count; ++to_vertex) {
      if (weight_matrix[(size_t)from_vertex * vertex_count + to_vertex] !=
          UINT32_MAX) {
        targets[edge_count] = to_vertex;
        weights[edge_count] =
            weight_matrix[(size_t)from_vertex * vertex_count + to_vertex];
        ++edge_count;
      }
    }
  }

  offsets[vertex_count] = edge_count;

  CompressedSparseRowGraph graph = {vertex_count, offsets, targets, weights};

  uint32_t parent_vertices[GRAPH_VERTEX_COUNT] = {0};
  uint32_t weighted_total = 0u;

  weighted_total += prim_matrix_linear_scan(weight_matrix, vertex_count);
  weighted_total +=
      prim_matrix_with_parent(weight_matrix, vertex_count, parent_vertices) *
      2u;
  weighted_total +=
      prim_sum_parent_edges(weight_matrix, vertex_count, parent_vertices) * 3u;
  weighted_total += prim_matrix_unrolled_scan(weight_matrix, vertex_count) * 5u;
  weighted_total += prim_compressed_sparse_row_linear_scan(&graph) * 7u;
  weighted_total += prim_compressed_sparse_row_lazy_min_heap(&graph) * 11u;
  weighted_total += prim_compressed_sparse_row_indexed_min_heap(&graph) * 13u;
  weighted_total += prim_bitset_frontier(weight_matrix, vertex_count) * 17u;
  weighted_total +=
      prim_matrix_four_ary_heap(weight_matrix, vertex_count) * 19u;
  weighted_total +=
      prim_maximum_spanning_tree_matrix(weight_matrix, vertex_count) * 23u;
  weighted_total += prim_bottleneck_matrix(weight_matrix, vertex_count) * 29u;
  weighted_total += prim_from_root_compressed_sparse_row(&graph, 3u) * 31u;
  uint32_t tree_hop_depth =
      prim_tree_maximum_hop_depth(parent_vertices, vertex_count, 0u);

  weighted_total += (uint32_t)(argv[0][0] == 0);

  return (int)((weighted_total ^ tree_hop_depth) & EXIT_CODE_MASK);
}
