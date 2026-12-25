// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VERTEX_COUNT 12
#define MAX_VERTEX_COUNT 64
#define EDGE_CAPACITY 48
#define HEAP_CAPACITY 256
#define INFINITE_DISTANCE (INT64_MAX / 4)
#define OUT_EDGES_PER_VERTEX 3
#define VERTEX_WEIGHT_STRIDE 3u
#define NEIGHBOR_WEIGHT_STRIDE 5u
#define WEIGHT_VARIATION_COUNT 9u
#define SAMPLE_ROW_STRIDE 2u

typedef struct {
  uint32_t from;
  uint32_t to;
  int64_t weight;
} Edge;

typedef struct {
  size_t vertex_count;
  const size_t *row_starts;
  const uint32_t *column_indices;
  const int64_t *weights;
} SignedCompressedSparseRow;

typedef struct {
  uint32_t node;
  uint32_t distance;
} HeapItem;

/*
 * Computes Johnson potentials with Bellman-Ford over all edges, always running
 * every round. Returns the sum of the potentials.
 */
static int64_t johnson_super_source_potentials(size_t vertex_count,
                                               const Edge *edges,
                                               size_t edge_count,
                                               int64_t *potentials) {
  for (size_t i = 0; i < vertex_count; ++i) {
    potentials[i] = 0;
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_vertex = edges[edge_index].from;
      uint32_t to_vertex = edges[edge_index].to;

      if (potentials[from_vertex] + edges[edge_index].weight <
          potentials[to_vertex]) {
        potentials[to_vertex] =
            potentials[from_vertex] + edges[edge_index].weight;
      }
    }
  }

  int64_t potential_sum = 0;

  for (size_t i = 0; i < vertex_count; ++i) {
    potential_sum += potentials[i];
  }

  return potential_sum;
}

/*
 * Computes Johnson potentials with Bellman-Ford, stopping after a round with no
 * change. Returns the sum of the potentials.
 */
static int64_t johnson_potentials_early_exit(size_t vertex_count,
                                             const Edge *edges,
                                             size_t edge_count,
                                             int64_t *potentials) {
  for (size_t i = 0; i < vertex_count; ++i) {
    potentials[i] = 0;
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    uint8_t has_changed = 0u;

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_vertex = edges[edge_index].from;
      uint32_t to_vertex = edges[edge_index].to;

      if (potentials[from_vertex] + edges[edge_index].weight <
          potentials[to_vertex]) {
        potentials[to_vertex] =
            potentials[from_vertex] + edges[edge_index].weight;
        has_changed = 1u;
      }
    }

    if (!has_changed) {
      break;
    }
  }

  int64_t potential_sum = 0;

  for (size_t i = 0; i < vertex_count; ++i) {
    potential_sum += potentials[i];
  }

  return potential_sum;
}

/*
 * Reweights every edge with the potentials, clamping negative results to 0.
 * Returns the sum of the reweighted edge weights.
 */
static uint32_t johnson_reweight_edge_list(const Edge *edges, size_t edge_count,
                                           const int64_t *potentials,
                                           uint32_t *reweighted_output) {
  uint32_t weight_sum = 0u;

  for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
    int64_t reweighted_weight = edges[edge_index].weight +
                                potentials[edges[edge_index].from] -
                                potentials[edges[edge_index].to];

    reweighted_output[edge_index] =
        (reweighted_weight >= 0) ? (uint32_t)reweighted_weight : 0u;
    weight_sum += reweighted_output[edge_index];
  }

  return weight_sum;
}

/*
 * Reweights every compressed sparse row edge with the potentials, clamping
 * negative results to 0. Returns the sum of the reweighted edge weights.
 */
static uint32_t
johnson_reweight_compressed_sparse_row(const SignedCompressedSparseRow *graph,
                                       const int64_t *potentials,
                                       uint32_t *reweighted_output) {
  uint32_t weight_sum = 0u;

  for (size_t vertex = 0; vertex < graph->vertex_count; ++vertex) {
    for (size_t edge_index = graph->row_starts[vertex];
         edge_index < graph->row_starts[vertex + 1]; ++edge_index) {
      int64_t reweighted_weight = graph->weights[edge_index] +
                                  potentials[vertex] -
                                  potentials[graph->column_indices[edge_index]];

      reweighted_output[edge_index] =
          (reweighted_weight >= 0) ? (uint32_t)reweighted_weight : 0u;
      weight_sum += reweighted_output[edge_index];
    }
  }

  return weight_sum;
}

/*
 * Counts edges whose potential-adjusted weight is still negative.
 * Returns the number of violating edges.
 */
static uint32_t johnson_verify_nonnegative_weights(const Edge *edges,
                                                   size_t edge_count,
                                                   const int64_t *potentials) {
  uint32_t violation_count = 0u;

  for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
    if (edges[edge_index].weight + potentials[edges[edge_index].from] -
            potentials[edges[edge_index].to] <
        0) {
      ++violation_count;
    }
  }

  return violation_count;
}

/*
 * Restores the true distances of one source row from reweighted distances.
 * Writes INFINITE_DISTANCE for unreachable vertices and returns the sum of
 * reachable distances.
 */
static int64_t
johnson_restore_row_distances(size_t vertex_count, size_t source_vertex,
                              const uint32_t *reweighted_distances,
                              const int64_t *potentials,
                              int64_t *restored_distances) {
  int64_t distance_sum = 0;

  for (size_t vertex = 0; vertex < vertex_count; ++vertex) {
    if (reweighted_distances[vertex] == UINT32_MAX) {
      restored_distances[vertex] = INFINITE_DISTANCE;
    } else {
      restored_distances[vertex] = (int64_t)reweighted_distances[vertex] +
                                   potentials[vertex] -
                                   potentials[source_vertex];
      distance_sum += restored_distances[vertex];
    }
  }

  return distance_sum;
}

/*
 * Runs Dijkstra from one source over the compressed sparse row graph using a
 * linear scan. Returns the sum of the restored distances.
 */
static int64_t johnson_single_source_dijkstra(
    const SignedCompressedSparseRow *graph, const uint32_t *reweighted_weights,
    const int64_t *potentials, size_t source_vertex) {
  uint32_t distance[MAX_VERTEX_COUNT];
  uint8_t visited_flags[MAX_VERTEX_COUNT] = {0};

  for (size_t i = 0; i < graph->vertex_count; ++i) {
    distance[i] = UINT32_MAX;
  }

  distance[source_vertex] = 0u;

  for (size_t step_index = 0; step_index < graph->vertex_count; ++step_index) {
    size_t closest_vertex = graph->vertex_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < graph->vertex_count; ++i) {
      if (!visited_flags[i] && distance[i] < best_distance) {
        best_distance = distance[i];
        closest_vertex = i;
      }
    }

    if (closest_vertex == graph->vertex_count) {
      break;
    }

    visited_flags[closest_vertex] = 1u;

    for (size_t edge_index = graph->row_starts[closest_vertex];
         edge_index < graph->row_starts[closest_vertex + 1]; ++edge_index) {
      uint32_t to_vertex = graph->column_indices[edge_index];
      uint32_t edge_weight = reweighted_weights[edge_index];

      if (best_distance <= UINT32_MAX - edge_weight &&
          best_distance + edge_weight < distance[to_vertex]) {
        distance[to_vertex] = best_distance + edge_weight;
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t vertex = 0; vertex < graph->vertex_count; ++vertex) {
    if (distance[vertex] != UINT32_MAX) {
      distance_sum += (int64_t)distance[vertex] + potentials[vertex] -
                      potentials[source_vertex];
    }
  }

  return distance_sum;
}

/*
 * Runs Dijkstra from every source over the dense weight matrix, skipping
 * infinite entries. Returns the sum of all restored distances.
 */
static int64_t johnson_full_matrix_reweighted(size_t vertex_count,
                                              const int64_t *weight_matrix,
                                              const int64_t *potentials) {
  int64_t total_distance_sum = 0;

  for (size_t source_vertex = 0; source_vertex < vertex_count;
       ++source_vertex) {
    uint32_t distance[MAX_VERTEX_COUNT];
    uint8_t visited_flags[MAX_VERTEX_COUNT] = {0};

    for (size_t i = 0; i < vertex_count; ++i) {
      distance[i] = UINT32_MAX;
    }

    distance[source_vertex] = 0u;

    for (size_t step_index = 0; step_index < vertex_count; ++step_index) {
      size_t closest_vertex = vertex_count;
      uint32_t best_distance = UINT32_MAX;

      for (size_t i = 0; i < vertex_count; ++i) {
        if (!visited_flags[i] && distance[i] < best_distance) {
          best_distance = distance[i];
          closest_vertex = i;
        }
      }

      if (closest_vertex == vertex_count) {
        break;
      }

      visited_flags[closest_vertex] = 1u;

      for (size_t to_vertex = 0; to_vertex < vertex_count; ++to_vertex) {
        if (weight_matrix[closest_vertex * vertex_count + to_vertex] >=
            INFINITE_DISTANCE) {
          continue;
        }

        uint32_t edge_weight =
            (uint32_t)(weight_matrix[closest_vertex * vertex_count +
                                     to_vertex] +
                       potentials[closest_vertex] - potentials[to_vertex]);

        if (best_distance <= UINT32_MAX - edge_weight &&
            best_distance + edge_weight < distance[to_vertex]) {
          distance[to_vertex] = best_distance + edge_weight;
        }
      }
    }

    for (size_t vertex = 0; vertex < vertex_count; ++vertex) {
      if (distance[vertex] != UINT32_MAX) {
        total_distance_sum += (int64_t)distance[vertex] + potentials[vertex] -
                              potentials[source_vertex];
      }
    }
  }

  return total_distance_sum;
}

/*
 * Runs Dijkstra from every source over the compressed sparse row graph using a
 * linear scan. Returns the sum of all restored distances.
 */
static int64_t johnson_full_compressed_sparse_row_linear(
    const SignedCompressedSparseRow *graph, const uint32_t *reweighted_weights,
    const int64_t *potentials) {
  int64_t total_distance_sum = 0;

  for (size_t source_vertex = 0; source_vertex < graph->vertex_count;
       ++source_vertex) {
    uint32_t distance[MAX_VERTEX_COUNT];
    uint8_t visited_flags[MAX_VERTEX_COUNT] = {0};

    for (size_t i = 0; i < graph->vertex_count; ++i) {
      distance[i] = UINT32_MAX;
    }

    distance[source_vertex] = 0u;

    for (size_t step_index = 0; step_index < graph->vertex_count;
         ++step_index) {
      size_t closest_vertex = graph->vertex_count;
      uint32_t best_distance = UINT32_MAX;

      for (size_t i = 0; i < graph->vertex_count; ++i) {
        if (!visited_flags[i] && distance[i] < best_distance) {
          best_distance = distance[i];
          closest_vertex = i;
        }
      }

      if (closest_vertex == graph->vertex_count) {
        break;
      }

      visited_flags[closest_vertex] = 1u;

      for (size_t edge_index = graph->row_starts[closest_vertex];
           edge_index < graph->row_starts[closest_vertex + 1]; ++edge_index) {
        uint32_t to_vertex = graph->column_indices[edge_index];
        uint32_t edge_weight = reweighted_weights[edge_index];

        if (best_distance <= UINT32_MAX - edge_weight &&
            best_distance + edge_weight < distance[to_vertex]) {
          distance[to_vertex] = best_distance + edge_weight;
        }
      }
    }

    for (size_t vertex = 0; vertex < graph->vertex_count; ++vertex) {
      if (distance[vertex] != UINT32_MAX) {
        total_distance_sum += (int64_t)distance[vertex] + potentials[vertex] -
                              potentials[source_vertex];
      }
    }
  }

  return total_distance_sum;
}

/*
 * Runs Dijkstra from every source over the compressed sparse row graph using a
 * binary heap. Returns the sum of all restored distances.
 */
static int64_t
johnson_full_compressed_sparse_row_heap(const SignedCompressedSparseRow *graph,
                                        const uint32_t *reweighted_weights,
                                        const int64_t *potentials) {
  int64_t total_distance_sum = 0;
  HeapItem heap[HEAP_CAPACITY];

  for (size_t source_vertex = 0; source_vertex < graph->vertex_count;
       ++source_vertex) {
    uint32_t distance[MAX_VERTEX_COUNT];
    size_t heap_size = 0;

    for (size_t i = 0; i < graph->vertex_count; ++i) {
      distance[i] = UINT32_MAX;
    }

    distance[source_vertex] = 0u;
    heap[heap_size++] = (HeapItem){(uint32_t)source_vertex, 0u};

    while (heap_size > 0) {
      HeapItem top_item = heap[0];

      --heap_size;
      heap[0] = heap[heap_size];

      // Sift the moved item down until the heap order holds again.
      size_t sift_index = 0;

      while (1) {
        size_t left_child = 2 * sift_index + 1;
        size_t right_child = 2 * sift_index + 2;
        size_t smallest_index = sift_index;

        if (left_child < heap_size &&
            heap[left_child].distance < heap[smallest_index].distance) {
          smallest_index = left_child;
        }

        if (right_child < heap_size &&
            heap[right_child].distance < heap[smallest_index].distance) {
          smallest_index = right_child;
        }

        if (smallest_index == sift_index) {
          break;
        }

        HeapItem swapped_item = heap[sift_index];

        heap[sift_index] = heap[smallest_index];
        heap[smallest_index] = swapped_item;
        sift_index = smallest_index;
      }

      // A stale heap entry carries a distance that has since been improved.
      if (top_item.distance != distance[top_item.node]) {
        continue;
      }

      for (size_t edge_index = graph->row_starts[top_item.node];
           edge_index < graph->row_starts[top_item.node + 1]; ++edge_index) {
        uint32_t to_vertex = graph->column_indices[edge_index];
        uint32_t edge_weight = reweighted_weights[edge_index];

        if (top_item.distance <= UINT32_MAX - edge_weight &&
            top_item.distance + edge_weight < distance[to_vertex] &&
            heap_size < HEAP_CAPACITY) {
          distance[to_vertex] = top_item.distance + edge_weight;

          size_t insert_index = heap_size++;

          heap[insert_index] = (HeapItem){to_vertex, distance[to_vertex]};

          while (insert_index > 0 &&
                 heap[insert_index].distance <
                     heap[(insert_index - 1) / 2].distance) {
            HeapItem swapped_item = heap[insert_index];

            heap[insert_index] = heap[(insert_index - 1) / 2];
            heap[(insert_index - 1) / 2] = swapped_item;
            insert_index = (insert_index - 1) / 2;
          }
        }
      }
    }

    for (size_t vertex = 0; vertex < graph->vertex_count; ++vertex) {
      if (distance[vertex] != UINT32_MAX) {
        total_distance_sum += (int64_t)distance[vertex] + potentials[vertex] -
                              potentials[source_vertex];
      }
    }
  }

  return total_distance_sum;
}

/*
 * Runs Bellman-Ford style relaxation to detect a negative cycle, stopping early
 * when nothing changes. Returns UINT32_MAX if a negative cycle exists,
 * otherwise 0.
 */
static uint32_t johnson_negative_cycle_abort(size_t vertex_count,
                                             const Edge *edges,
                                             size_t edge_count) {
  int64_t potentials[MAX_VERTEX_COUNT] = {0};

  for (size_t k = 0; k < vertex_count; ++k) {
    uint8_t has_changed = 0u;

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_vertex = edges[edge_index].from;
      uint32_t to_vertex = edges[edge_index].to;

      if (potentials[from_vertex] + edges[edge_index].weight <
          potentials[to_vertex]) {
        potentials[to_vertex] =
            potentials[from_vertex] + edges[edge_index].weight;
        has_changed = 1u;
      }
    }

    if (!has_changed) {
      return 0u;
    }
  }

  for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
    if (potentials[edges[edge_index].from] + edges[edge_index].weight <
        potentials[edges[edge_index].to]) {
      return UINT32_MAX;
    }
  }

  return 0u;
}

/*
 * Runs Dijkstra from every source and finds the largest restored distance.
 * Returns the diameter of the graph.
 */
static int64_t
johnson_diameter_eccentricity(const SignedCompressedSparseRow *graph,
                              const uint32_t *reweighted_weights,
                              const int64_t *potentials) {
  int64_t diameter = 0;

  for (size_t source_vertex = 0; source_vertex < graph->vertex_count;
       ++source_vertex) {
    uint32_t distance[MAX_VERTEX_COUNT];
    uint8_t visited_flags[MAX_VERTEX_COUNT] = {0};

    for (size_t i = 0; i < graph->vertex_count; ++i) {
      distance[i] = UINT32_MAX;
    }

    distance[source_vertex] = 0u;

    for (size_t step_index = 0; step_index < graph->vertex_count;
         ++step_index) {
      size_t closest_vertex = graph->vertex_count;
      uint32_t best_distance = UINT32_MAX;

      for (size_t i = 0; i < graph->vertex_count; ++i) {
        if (!visited_flags[i] && distance[i] < best_distance) {
          best_distance = distance[i];
          closest_vertex = i;
        }
      }

      if (closest_vertex == graph->vertex_count) {
        break;
      }

      visited_flags[closest_vertex] = 1u;

      for (size_t edge_index = graph->row_starts[closest_vertex];
           edge_index < graph->row_starts[closest_vertex + 1]; ++edge_index) {
        uint32_t to_vertex = graph->column_indices[edge_index];
        uint32_t edge_weight = reweighted_weights[edge_index];

        if (best_distance <= UINT32_MAX - edge_weight &&
            best_distance + edge_weight < distance[to_vertex]) {
          distance[to_vertex] = best_distance + edge_weight;
        }
      }
    }

    for (size_t vertex = 0; vertex < graph->vertex_count; ++vertex) {
      if (distance[vertex] != UINT32_MAX) {
        int64_t real_distance = (int64_t)distance[vertex] + potentials[vertex] -
                                potentials[source_vertex];

        if (real_distance > diameter) {
          diameter = real_distance;
        }
      }
    }
  }

  return diameter;
}

/*
 * Costs a hop path by reweighting each hop with the potentials, then restoring
 * the true cost from the endpoints. Returns INFINITE_DISTANCE if a hop has no
 * edge, otherwise the true cost of the path.
 */
int64_t johnson_path_true_cost(size_t vertex_count,
                               const int64_t *weight_matrix,
                               const int64_t *potentials,
                               const uint32_t *path_vertices,
                               size_t path_length) {
  if (path_length == 0) {
    return 0;
  }

  int64_t reweighted_cost = 0;

  for (size_t hop_index = 0; hop_index + 1 < path_length; ++hop_index) {
    size_t from_vertex = path_vertices[hop_index];
    size_t to_vertex = path_vertices[hop_index + 1];
    int64_t hop_weight = weight_matrix[from_vertex * vertex_count + to_vertex];

    if (hop_weight >= INFINITE_DISTANCE) {
      return INFINITE_DISTANCE;
    }

    reweighted_cost +=
        hop_weight + potentials[from_vertex] - potentials[to_vertex];
  }

  // The potentials telescope along the path, leaving only the endpoint terms.
  return reweighted_cost - potentials[path_vertices[0]] +
         potentials[path_vertices[path_length - 1]];
}

/*
 * Builds a fixed weighted graph, runs every Johnson variant on it, and returns
 * an exit code from the results.
 */
int main(int argc, char **argv) {
  const size_t vertex_count = VERTEX_COUNT;
  uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL)
                                        ? (uint32_t)(unsigned char)argv[0][0]
                                        : 0u);
  Edge edges[EDGE_CAPACITY];
  int64_t weight_matrix[VERTEX_COUNT * VERTEX_COUNT];
  int64_t potentials[VERTEX_COUNT];
  int64_t early_exit_potentials[VERTEX_COUNT];
  int64_t restored_distances[VERTEX_COUNT];
  size_t row_starts[VERTEX_COUNT + 1];
  size_t edge_count = 0;
  uint32_t column_indices[EDGE_CAPACITY];
  uint32_t reweighted_edge_weights[EDGE_CAPACITY];
  uint32_t reweighted_csr_weights[EDGE_CAPACITY];
  uint32_t sample_row[VERTEX_COUNT];
  int64_t weights[EDGE_CAPACITY];

  for (size_t i = 0; i < vertex_count * vertex_count; ++i) {
    weight_matrix[i] = INFINITE_DISTANCE;
  }

  for (size_t from_vertex = 0; from_vertex < vertex_count; ++from_vertex) {
    row_starts[from_vertex] = edge_count;
    weight_matrix[from_vertex * vertex_count + from_vertex] = 0;

    for (size_t k = 1; k <= OUT_EDGES_PER_VERTEX; ++k) {
      size_t to_vertex = (from_vertex + k) % vertex_count;
      uint32_t weight_offset = (uint32_t)(from_vertex * VERTEX_WEIGHT_STRIDE +
                                          k * NEIGHBOR_WEIGHT_STRIDE);
      int64_t weight =
          (int64_t)(1u + ((seed + weight_offset) % WEIGHT_VARIATION_COUNT));

      edges[edge_count] =
          (Edge){(uint32_t)from_vertex, (uint32_t)to_vertex, weight};
      column_indices[edge_count] = (uint32_t)to_vertex;
      weights[edge_count] = weight;
      weight_matrix[from_vertex * vertex_count + to_vertex] = weight;
      ++edge_count;
    }

    sample_row[from_vertex] = (uint32_t)(from_vertex * SAMPLE_ROW_STRIDE);
  }

  row_starts[vertex_count] = edge_count;

  SignedCompressedSparseRow graph = {vertex_count, row_starts, column_indices,
                                     weights};
  uint64_t checksum = 0u;

  checksum ^= (uint64_t)johnson_super_source_potentials(vertex_count, edges,
                                                        edge_count, potentials);
  checksum ^= (uint64_t)johnson_potentials_early_exit(
      vertex_count, edges, edge_count, early_exit_potentials);
  checksum ^= (uint64_t)johnson_reweight_edge_list(
      edges, edge_count, potentials, reweighted_edge_weights);
  checksum ^= (uint64_t)johnson_reweight_compressed_sparse_row(
      &graph, potentials, reweighted_csr_weights);
  checksum ^= (uint64_t)johnson_verify_nonnegative_weights(edges, edge_count,
                                                           potentials);
  checksum ^= (uint64_t)johnson_restore_row_distances(
      vertex_count, 0, sample_row, potentials, restored_distances);
  checksum ^= (uint64_t)johnson_single_source_dijkstra(
      &graph, reweighted_csr_weights, potentials, 0);
  checksum ^= (uint64_t)johnson_full_matrix_reweighted(
      vertex_count, weight_matrix, potentials);
  checksum ^= (uint64_t)johnson_full_compressed_sparse_row_linear(
      &graph, reweighted_csr_weights, potentials);
  checksum ^= (uint64_t)johnson_full_compressed_sparse_row_heap(
      &graph, reweighted_csr_weights, potentials);
  checksum ^=
      (uint64_t)johnson_negative_cycle_abort(vertex_count, edges, edge_count);
  checksum ^= (uint64_t)johnson_diameter_eccentricity(
      &graph, reweighted_csr_weights, potentials);
  checksum ^=
      (uint64_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);

  uint32_t sample_path[4] = {0u, 1u, 2u, 3u};
  int64_t path_true_cost = johnson_path_true_cost(
      vertex_count, weight_matrix, potentials, sample_path,
      sizeof(sample_path) / sizeof(sample_path[0]));

  return (int)((checksum ^ (uint64_t)path_true_cost) & 0x7fu);
}
