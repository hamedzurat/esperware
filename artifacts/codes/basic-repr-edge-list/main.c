// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define EDGE_LIST_MAX_VERTICES 32u
#define EDGE_LIST_MAX_EDGES 64u
#define EDGE_LIST_INFINITY UINT32_MAX
#define EDGE_LIST_SOURCE_STRIDE 7u
#define EDGE_LIST_DESTINATION_OFFSET_MODULUS 5u
#define EDGE_LIST_WEIGHT_STRIDE 11u
#define EDGE_LIST_WEIGHT_MODULUS 23u
#define EDGE_LIST_MIN_WEIGHT_THRESHOLD 10u
#define EDGE_LIST_REVERSE_MASK 0x7u
#define EDGE_LIST_EXIT_CODE_MASK 0x7fu

struct EdgeArrayOfStructs {
  uint32_t source;
  uint32_t destination;
  uint32_t weight;
};

struct EdgeStructOfArrays {
  const uint32_t *sources;
  const uint32_t *destinations;
  const uint32_t *weights;
  uint32_t count;
};

/*
 * Returns 1 if an edge from source_vertex to destination_vertex exists,
 * otherwise 0.
 */
static uint32_t
edge_list_has_edge_array_of_structs(const struct EdgeArrayOfStructs *edges,
                                    uint32_t edge_count, uint32_t source_vertex,
                                    uint32_t destination_vertex) {
  for (uint32_t i = 0u; i < edge_count; ++i) {
    if (edges[i].source == source_vertex &&
        edges[i].destination == destination_vertex) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Returns 1 if an edge from source_vertex to destination_vertex exists,
 * otherwise 0.
 */
static uint32_t
edge_list_has_edge_struct_of_arrays(const struct EdgeStructOfArrays *graph,
                                    uint32_t source_vertex,
                                    uint32_t destination_vertex) {
  for (uint32_t i = 0u; i < graph->count; ++i) {
    if (graph->sources[i] == source_vertex &&
        graph->destinations[i] == destination_vertex) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Returns the sum of all edge weights in the array of structs.
 */
static uint32_t
edge_list_total_weight_array_of_structs(const struct EdgeArrayOfStructs *edges,
                                        uint32_t edge_count) {
  uint32_t weight_sum = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    weight_sum += edges[i].weight;
  }

  return weight_sum;
}

/*
 * Returns the sum of all edge weights in the struct of arrays.
 */
static uint32_t edge_list_total_weight_struct_of_arrays(
    const struct EdgeStructOfArrays *graph) {
  uint32_t weight_sum = 0u;

  for (uint32_t i = 0u; i < graph->count; ++i) {
    weight_sum += graph->weights[i];
  }

  return weight_sum;
}

/*
 * Stores the undirected degree of each vertex in degrees and returns the
 * maximum degree.
 */
static uint32_t
edge_list_fill_undirected_degrees(const struct EdgeArrayOfStructs *edges,
                                  uint32_t edge_count, uint32_t vertex_count,
                                  uint32_t *degrees) {
  uint32_t max_degree = 0u;

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    degrees[i] = 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t source_vertex = edges[i].source;
    uint32_t destination_vertex = edges[i].destination;

    if (source_vertex < vertex_count) {
      degrees[source_vertex] += 1u;
      if (degrees[source_vertex] > max_degree) {
        max_degree = degrees[source_vertex];
      }
    }

    if (destination_vertex < vertex_count) {
      degrees[destination_vertex] += 1u;
      if (degrees[destination_vertex] > max_degree) {
        max_degree = degrees[destination_vertex];
      }
    }
  }

  return max_degree;
}

/*
 * Returns the smallest edge weight plus the index of that edge, or 0 if there
 * are no edges.
 */
static uint32_t
edge_list_min_weight_plus_index(const struct EdgeArrayOfStructs *edges,
                                uint32_t edge_count) {
  uint32_t best_weight = EDGE_LIST_INFINITY;
  uint32_t best_index = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    if (edges[i].weight < best_weight) {
      best_weight = edges[i].weight;
      best_index = i;
    }
  }

  return best_weight == EDGE_LIST_INFINITY ? 0u : best_weight + best_index;
}

/*
 * Insertion sorts the edges by source, then destination, and returns the number
 * of shifts made.
 */
static uint32_t
edge_list_insertion_sort_by_source_destination(struct EdgeArrayOfStructs *edges,
                                               uint32_t edge_count) {
  uint32_t shift_count = 0u;

  for (uint32_t i = 1u; i < edge_count; ++i) {
    struct EdgeArrayOfStructs key_edge = edges[i];
    uint32_t insert_index = i;

    while (insert_index > 0u &&
           (edges[insert_index - 1u].source > key_edge.source ||
            (edges[insert_index - 1u].source == key_edge.source &&
             edges[insert_index - 1u].destination > key_edge.destination))) {
      edges[insert_index] = edges[insert_index - 1u];
      --insert_index;
      ++shift_count;
    }

    edges[insert_index] = key_edge;
  }

  return shift_count;
}

/*
 * Binary searches the sorted edges for an edge and returns its weight, or 0 if
 * it is absent.
 */
static uint32_t
edge_list_binary_search_weight(const struct EdgeArrayOfStructs *edges,
                               uint32_t edge_count, uint32_t source_vertex,
                               uint32_t destination_vertex) {
  uint32_t low_index = 0u;
  uint32_t high_index = edge_count;

  while (low_index < high_index) {
    uint32_t middle_index = low_index + (high_index - low_index) / 2u;

    if (edges[middle_index].source < source_vertex ||
        (edges[middle_index].source == source_vertex &&
         edges[middle_index].destination < destination_vertex)) {
      low_index = middle_index + 1u;
    } else if (edges[middle_index].source > source_vertex ||
               edges[middle_index].destination > destination_vertex) {
      high_index = middle_index;
    } else {
      return edges[middle_index].weight;
    }
  }

  return 0u;
}

/*
 * Merges adjacent duplicate edges in sorted order, keeping the lowest weight.
 * Returns the number of unique edges.
 */
static uint32_t edge_list_deduplicate_sorted(struct EdgeArrayOfStructs *edges,
                                             uint32_t edge_count) {
  if (edge_count == 0u) {
    return 0u;
  }

  uint32_t last_unique_index = 0u;

  for (uint32_t i = 1u; i < edge_count; ++i) {
    if (edges[i].source == edges[last_unique_index].source &&
        edges[i].destination == edges[last_unique_index].destination) {
      if (edges[i].weight < edges[last_unique_index].weight) {
        edges[last_unique_index].weight = edges[i].weight;
      }
    } else {
      ++last_unique_index;
      edges[last_unique_index] = edges[i];
    }
  }

  return last_unique_index + 1u;
}

/*
 * Swaps the source and destination of every edge and returns a checksum of the
 * swapped edges.
 */
static uint32_t
edge_list_reverse_direction_with_checksum(struct EdgeArrayOfStructs *edges,
                                          uint32_t edge_count) {
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t original_source = edges[i].source;

    edges[i].source = edges[i].destination;
    edges[i].destination = original_source;
    checksum += edges[i].source ^ (edges[i].destination << 1u);
  }

  return checksum;
}

/*
 * Copies the edges whose weight is at least minimum_weight into output_edges.
 * Returns the number of edges copied.
 */
static uint32_t
edge_list_filter_by_min_weight(const struct EdgeArrayOfStructs *edges,
                               uint32_t edge_count, uint32_t minimum_weight,
                               struct EdgeArrayOfStructs *output_edges) {
  uint32_t kept_count = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    if (edges[i].weight >= minimum_weight) {
      output_edges[kept_count] = edges[i];
      ++kept_count;
    }
  }

  return kept_count;
}

/*
 * Fills row_offsets with the prefix sums of out-edge counts per source vertex.
 * Returns the total number of edges counted.
 */
static uint32_t
edge_list_build_row_offsets(const struct EdgeArrayOfStructs *sorted_edges,
                            uint32_t edge_count, uint32_t vertex_count,
                            uint32_t *row_offsets) {
  for (uint32_t i = 0u; i <= vertex_count; ++i) {
    row_offsets[i] = 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    if (sorted_edges[i].source < vertex_count) {
      row_offsets[sorted_edges[i].source + 1u] += 1u;
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    row_offsets[i + 1u] += row_offsets[i];
  }

  return row_offsets[vertex_count];
}

/*
 * Counts the connected components of the undirected graph made by the first
 * edge_count edges. Returns the number of components, or 0 if vertex_count
 * exceeds EDGE_LIST_MAX_VERTICES.
 */
uint32_t
edge_list_count_connected_components(const struct EdgeArrayOfStructs *edges,
                                     uint32_t edge_count,
                                     uint32_t vertex_count) {
  uint32_t parents[EDGE_LIST_MAX_VERTICES];
  uint32_t component_count = vertex_count;

  if (vertex_count > EDGE_LIST_MAX_VERTICES) {
    return 0u;
  }
  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parents[i] = i;
  }
  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t source_root = edges[i].source;
    uint32_t destination_root = edges[i].destination;

    if (source_root >= vertex_count || destination_root >= vertex_count) {
      continue;
    }
    // Path halving keeps the trees shallow as roots are merged.
    while (parents[source_root] != source_root) {
      parents[source_root] = parents[parents[source_root]];
      source_root = parents[source_root];
    }
    while (parents[destination_root] != destination_root) {
      parents[destination_root] = parents[parents[destination_root]];
      destination_root = parents[destination_root];
    }
    if (source_root != destination_root) {
      parents[destination_root] = source_root;
      --component_count;
    }
  }
  return component_count;
}

/*
 * Runs every edge list operation on the same generated graph.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  const uint32_t vertex_count = 16u;
  const uint32_t edge_count = 48u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct EdgeArrayOfStructs edges[EDGE_LIST_MAX_EDGES];
  uint32_t sources[EDGE_LIST_MAX_EDGES];
  uint32_t destinations[EDGE_LIST_MAX_EDGES];
  uint32_t weights[EDGE_LIST_MAX_EDGES];

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t source_vertex =
        (i * EDGE_LIST_SOURCE_STRIDE + seed) % vertex_count;
    uint32_t destination_vertex =
        (source_vertex + 1u + (i % EDGE_LIST_DESTINATION_OFFSET_MODULUS)) %
        vertex_count;
    uint32_t weight =
        (i * EDGE_LIST_WEIGHT_STRIDE + seed) % EDGE_LIST_WEIGHT_MODULUS + 1u;

    edges[i].source = source_vertex;
    edges[i].destination = destination_vertex;
    edges[i].weight = weight;
    sources[i] = source_vertex;
    destinations[i] = destination_vertex;
    weights[i] = weight;
  }

  struct EdgeStructOfArrays struct_of_arrays_edges;

  struct_of_arrays_edges.sources = sources;
  struct_of_arrays_edges.destinations = destinations;
  struct_of_arrays_edges.weights = weights;
  struct_of_arrays_edges.count = edge_count;

  uint32_t probe_source_vertex = edges[seed % edge_count].source;
  uint32_t probe_destination_vertex = edges[seed % edge_count].destination;
  uint32_t accumulator = 0u;

  accumulator += edge_list_has_edge_array_of_structs(
      edges, edge_count, probe_source_vertex, probe_destination_vertex);
  accumulator += edge_list_has_edge_struct_of_arrays(
      &struct_of_arrays_edges, probe_source_vertex, probe_destination_vertex);
  accumulator += edge_list_total_weight_array_of_structs(edges, edge_count);
  accumulator +=
      edge_list_total_weight_struct_of_arrays(&struct_of_arrays_edges);

  uint32_t degrees[EDGE_LIST_MAX_VERTICES];

  accumulator += edge_list_fill_undirected_degrees(edges, edge_count,
                                                   vertex_count, degrees);
  accumulator += edge_list_min_weight_plus_index(edges, edge_count);
  accumulator +=
      edge_list_insertion_sort_by_source_destination(edges, edge_count);
  accumulator += edge_list_binary_search_weight(
      edges, edge_count, probe_source_vertex, probe_destination_vertex);

  uint32_t unique_count = edge_list_deduplicate_sorted(edges, edge_count);

  accumulator += unique_count;

  uint32_t row_offsets[EDGE_LIST_MAX_VERTICES + 1u];

  accumulator += edge_list_build_row_offsets(edges, unique_count, vertex_count,
                                             row_offsets);

  struct EdgeArrayOfStructs filtered[EDGE_LIST_MAX_EDGES];

  accumulator += edge_list_filter_by_min_weight(
      edges, unique_count, EDGE_LIST_MIN_WEIGHT_THRESHOLD, filtered);
  accumulator += edge_list_reverse_direction_with_checksum(
      filtered,
      unique_count > 0u ? (unique_count & EDGE_LIST_REVERSE_MASK) : 0u);

  accumulator +=
      edge_list_count_connected_components(edges, unique_count, vertex_count);

  return (int)(accumulator & EDGE_LIST_EXIT_CODE_MASK) + (argv[0][0] == 0);
}
