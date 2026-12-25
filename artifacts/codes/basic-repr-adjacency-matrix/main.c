// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define ADJACENCY_MATRIX_MAX_NODES 64u
#define ADJACENCY_MATRIX_INFINITY UINT32_MAX

/*
 * Checks whether the edge from source_node to target_node is present in the
 * byte matrix. Returns 1 if the edge is present, otherwise 0.
 */
static uint8_t adjacency_matrix_has_edge_byte(const uint8_t *matrix,
                                              uint32_t node_count,
                                              uint32_t source_node,
                                              uint32_t target_node) {
  return matrix[(size_t)source_node * (size_t)node_count +
                (size_t)target_node] != 0u
             ? 1u
             : 0u;
}

/*
 * Sets the edge between two nodes in both directions and returns a value
 * derived from the inputs. Writes the matrix and returns the edge value plus
 * the XOR of the nodes.
 */
static uint32_t adjacency_matrix_set_edge_undirected(uint8_t *matrix,
                                                     uint32_t node_count,
                                                     uint32_t first_node,
                                                     uint32_t second_node,
                                                     uint8_t edge_value) {
  matrix[(size_t)first_node * (size_t)node_count + (size_t)second_node] =
      edge_value;
  matrix[(size_t)second_node * (size_t)node_count + (size_t)first_node] =
      edge_value;

  return (uint32_t)edge_value + (first_node ^ second_node);
}

/*
 * Counts the edges leaving source_node by scanning its row.
 * Returns the out-degree of source_node.
 */
static uint32_t adjacency_matrix_out_degree_row(const uint8_t *matrix,
                                                uint32_t node_count,
                                                uint32_t source_node) {
  size_t row_offset = (size_t)source_node * (size_t)node_count;
  uint32_t degree = 0u;

  for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
    degree += matrix[row_offset + (size_t)target_node] != 0u ? 1u : 0u;
  }

  return degree;
}

/*
 * Counts the edges entering target_node by scanning its column.
 * Returns the in-degree of target_node.
 */
static uint32_t adjacency_matrix_in_degree_column(const uint8_t *matrix,
                                                  uint32_t node_count,
                                                  uint32_t target_node) {
  uint32_t degree = 0u;

  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    degree += matrix[(size_t)source_node * (size_t)node_count +
                     (size_t)target_node] != 0u
                  ? 1u
                  : 0u;
  }

  return degree;
}

/*
 * Counts the nonzero entries across the whole matrix.
 * Returns the number of edges.
 */
static uint32_t adjacency_matrix_count_edges_full_scan(const uint8_t *matrix,
                                                       uint32_t node_count) {
  uint32_t edge_count = 0u;
  size_t total_cell_count = (size_t)node_count * (size_t)node_count;

  for (size_t cell_index = 0u; cell_index < total_cell_count; ++cell_index) {
    edge_count += matrix[cell_index] != 0u ? 1u : 0u;
  }

  return edge_count;
}

/*
 * Counts the nonzero entries above the diagonal of the matrix.
 * Returns the number of edges in the upper triangle.
 */
static uint32_t
adjacency_matrix_count_edges_in_upper_triangle(const uint8_t *matrix,
                                               uint32_t node_count) {
  uint32_t edge_count = 0u;

  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    size_t row_offset = (size_t)source_node * (size_t)node_count;

    for (uint32_t target_node = source_node + 1u; target_node < node_count;
         ++target_node) {
      edge_count += matrix[row_offset + (size_t)target_node] != 0u ? 1u : 0u;
    }
  }

  return edge_count;
}

/*
 * Checks whether the matrix equals its transpose.
 * Returns 1 if the matrix is symmetric, otherwise 0.
 */
static uint32_t adjacency_matrix_is_symmetric(const uint8_t *matrix,
                                              uint32_t node_count) {
  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    size_t row_offset = (size_t)source_node * (size_t)node_count;

    for (uint32_t target_node = source_node + 1u; target_node < node_count;
         ++target_node) {
      uint8_t forward_edge =
          matrix[row_offset + (size_t)target_node] != 0u ? 1u : 0u;
      uint8_t backward_edge = matrix[(size_t)target_node * (size_t)node_count +
                                     (size_t)source_node] != 0u
                                  ? 1u
                                  : 0u;

      if (forward_edge != backward_edge) {
        return 0u;
      }
    }
  }

  return 1u;
}

/*
 * Writes the transpose of the source matrix into the destination matrix.
 * Returns the trace of the transposed matrix, counting diagonal edges.
 */
static uint32_t adjacency_matrix_transpose_square(const uint8_t *source_matrix,
                                                  uint8_t *destination_matrix,
                                                  uint32_t node_count) {
  uint32_t trace = 0u;

  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    size_t row_offset = (size_t)source_node * (size_t)node_count;

    for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
      destination_matrix[(size_t)target_node * (size_t)node_count +
                         (size_t)source_node] =
          source_matrix[row_offset + (size_t)target_node];
    }

    trace +=
        destination_matrix[row_offset + (size_t)source_node] != 0u ? 1u : 0u;
  }

  return trace;
}

/*
 * Checks whether the edge from source_node to target_node is set in the
 * bit-packed rows. Returns 1 if the edge is set, otherwise 0.
 */
static uint32_t adjacency_matrix_bitpacked_has_edge(const uint64_t *bit_rows,
                                                    uint32_t source_node,
                                                    uint32_t target_node) {
  return (uint32_t)((bit_rows[source_node] >> (target_node & 0x3fu)) & 0x1u);
}

/*
 * Counts the set bits in the bit-packed row of source_node.
 * Returns the out-degree of source_node.
 */
static uint32_t adjacency_matrix_bitpacked_out_degree(const uint64_t *bit_rows,
                                                      uint32_t source_node) {
  uint64_t remaining_bits = bit_rows[source_node];
  uint32_t degree = 0u;

  while (remaining_bits != 0u) {
    remaining_bits &= (remaining_bits - 1u);
    ++degree;
  }

  return degree;
}

/*
 * Finds the neighbor of source_node with the smallest positive weight.
 * Returns the minimum weight plus the neighbor index, or 0 if there is no
 * neighbor.
 */
static uint32_t adjacency_matrix_weighted_min_neighbor(const uint32_t *weights,
                                                       uint32_t node_count,
                                                       uint32_t source_node) {
  size_t row_offset = (size_t)source_node * (size_t)node_count;
  uint32_t minimum_weight = ADJACENCY_MATRIX_INFINITY;
  uint32_t minimum_neighbor = node_count;

  for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
    uint32_t weight = weights[row_offset + (size_t)target_node];

    if (weight > 0u && weight < minimum_weight) {
      minimum_weight = weight;
      minimum_neighbor = target_node;
    }
  }

  return minimum_neighbor == node_count ? 0u
                                        : minimum_weight + minimum_neighbor;
}

/*
 * Counts the two-edge walks from source_node to destination_node through any
 * middle node. Returns the number of such walks.
 */
static uint32_t adjacency_matrix_two_hop_count(const uint8_t *matrix,
                                               uint32_t node_count,
                                               uint32_t source_node,
                                               uint32_t destination_node) {
  size_t row_offset = (size_t)source_node * (size_t)node_count;
  uint32_t walk_count = 0u;

  for (uint32_t k = 0u; k < node_count; ++k) {
    uint32_t first_edge = matrix[row_offset + (size_t)k] != 0u ? 1u : 0u;
    uint32_t second_edge =
        matrix[(size_t)k * (size_t)node_count + (size_t)destination_node] != 0u
            ? 1u
            : 0u;

    walk_count += first_edge * second_edge;
  }

  return walk_count;
}

/*
 * Computes all-pairs shortest distances with Floyd-Warshall, treating zero
 * weights as missing edges. Writes node_count by node_count distances, using
 * UINT32_MAX for unreachable pairs. Returns the largest finite distance.
 */
uint32_t adjacency_matrix_all_pairs_distances(const uint32_t *weights,
                                              uint32_t node_count,
                                              uint32_t *distances) {
  uint32_t largest_distance = 0u;

  for (uint32_t row_index = 0u; row_index < node_count; ++row_index) {
    for (uint32_t column_index = 0u; column_index < node_count;
         ++column_index) {
      size_t cell_index =
          (size_t)row_index * (size_t)node_count + (size_t)column_index;

      if (row_index == column_index) {
        distances[cell_index] = 0u;
      } else if (weights[cell_index] == 0u) {
        distances[cell_index] = ADJACENCY_MATRIX_INFINITY;
      } else {
        distances[cell_index] = weights[cell_index];
      }
    }
  }

  for (uint32_t via_node = 0u; via_node < node_count; ++via_node) {
    for (uint32_t from_node = 0u; from_node < node_count; ++from_node) {
      uint32_t from_via =
          distances[(size_t)from_node * (size_t)node_count + (size_t)via_node];

      if (from_via == ADJACENCY_MATRIX_INFINITY) {
        continue;
      }

      for (uint32_t to_node = 0u; to_node < node_count; ++to_node) {
        uint32_t via_to =
            distances[(size_t)via_node * (size_t)node_count + (size_t)to_node];
        size_t direct_index =
            (size_t)from_node * (size_t)node_count + (size_t)to_node;

        if (via_to == ADJACENCY_MATRIX_INFINITY ||
            via_to > ADJACENCY_MATRIX_INFINITY - from_via) {
          continue;
        }

        if (from_via + via_to < distances[direct_index]) {
          distances[direct_index] = from_via + via_to;
        }
      }
    }
  }

  for (size_t cell_index = 0u;
       cell_index < (size_t)node_count * (size_t)node_count; ++cell_index) {
    if (distances[cell_index] != ADJACENCY_MATRIX_INFINITY &&
        distances[cell_index] > largest_distance) {
      largest_distance = distances[cell_index];
    }
  }

  return largest_distance;
}

/*
 * Builds every matrix representation from generated edges, runs every query,
 * and folds the results into an exit code. Returns the checksum masked to 7
 * bits, plus 1 if the first argument byte is zero.
 */
int main(int argc, char **argv) {
  const uint32_t node_count = 16u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint8_t matrix[16u * 16u];
  uint8_t transposed_matrix[16u * 16u];
  uint64_t bit_rows[16u];
  uint32_t weights[16u * 16u];

  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    bit_rows[source_node] = 0u;

    for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
      uint32_t hash_value =
          (source_node * 7u + target_node * 13u + seed) & 0x7u;
      uint8_t edge_present =
          (source_node != target_node && hash_value < 3u) ? 1u : 0u;

      matrix[(size_t)source_node * (size_t)node_count + (size_t)target_node] =
          edge_present;
      weights[(size_t)source_node * (size_t)node_count + (size_t)target_node] =
          edge_present ? (hash_value * 5u + source_node + 1u) : 0u;

      if (edge_present) {
        bit_rows[source_node] |= UINT64_C(1) << target_node;
      }
    }
  }

  uint32_t checksum = 0u;
  uint32_t start_node = seed % node_count;
  uint32_t end_node = (seed + 5u) % node_count;

  if (start_node == end_node) {
    end_node = (end_node + 1u) % node_count;
  }

  checksum +=
      adjacency_matrix_has_edge_byte(matrix, node_count, start_node, end_node);
  checksum += adjacency_matrix_is_symmetric(matrix, node_count);
  checksum += adjacency_matrix_set_edge_undirected(matrix, node_count,
                                                   start_node, end_node, 1u);
  checksum += adjacency_matrix_out_degree_row(matrix, node_count, start_node);
  checksum += adjacency_matrix_in_degree_column(matrix, node_count, end_node);
  checksum += adjacency_matrix_count_edges_full_scan(matrix, node_count);
  checksum +=
      adjacency_matrix_count_edges_in_upper_triangle(matrix, node_count);
  checksum +=
      adjacency_matrix_transpose_square(matrix, transposed_matrix, node_count);
  checksum +=
      adjacency_matrix_bitpacked_has_edge(bit_rows, start_node, end_node);
  checksum += adjacency_matrix_bitpacked_out_degree(bit_rows, start_node);
  checksum +=
      adjacency_matrix_weighted_min_neighbor(weights, node_count, start_node);
  uint32_t all_pairs_distances[16u * 16u];

  checksum += adjacency_matrix_all_pairs_distances(weights, node_count,
                                                   all_pairs_distances);
  checksum += all_pairs_distances[(size_t)start_node * (size_t)node_count +
                                  (size_t)end_node];
  checksum +=
      adjacency_matrix_two_hop_count(matrix, node_count, start_node, end_node);
  checksum += transposed_matrix[(size_t)end_node * (size_t)node_count +
                                (size_t)start_node];

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
