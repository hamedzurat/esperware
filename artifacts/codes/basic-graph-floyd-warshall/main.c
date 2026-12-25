// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define MATRIX_CELL_CAPACITY 256
#define BITSET_VERTEX_CAPACITY 64
#define INFINITE_DISTANCE (INT64_MAX / 4)
#define VERTEX_COUNT 12
#define PATH_TARGET_VERTEX 9
#define ADJACENCY_BAND_WIDTH 2
#define ROW_WEIGHT_STRIDE 7u
#define COLUMN_WEIGHT_STRIDE 3u
#define WEIGHT_VARIATION_COUNT 9u

/*
 * Runs Floyd-Warshall in place with the k, i, j loop order.
 * Returns the sum of the finite distances.
 */
static int64_t floyd_warshall_inplace_k_i_j(const int64_t *initial_matrix,
                                            size_t vertex_count,
                                            int64_t *distance_matrix) {
  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];

        if (distance_i_to_k < INFINITE_DISTANCE &&
            distance_k_to_j < INFINITE_DISTANCE &&
            distance_i_to_k + distance_k_to_j <
                distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] =
              distance_i_to_k + distance_k_to_j;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (distance_matrix[cell_index] < INFINITE_DISTANCE)
                        ? distance_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs Floyd-Warshall in place with the i, k, j loop order, skipping infinite i
 * to k distances. Returns the sum of the finite distances.
 */
static int64_t floyd_warshall_inplace_i_k_j(const int64_t *initial_matrix,
                                            size_t vertex_count,
                                            int64_t *distance_matrix) {
  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t i = 0; i < vertex_count; ++i) {
    for (size_t k = 0; k < vertex_count; ++k) {
      int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];

      if (distance_i_to_k >= INFINITE_DISTANCE) {
        continue;
      }

      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];

        if (distance_k_to_j < INFINITE_DISTANCE &&
            distance_i_to_k + distance_k_to_j <
                distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] =
              distance_i_to_k + distance_k_to_j;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (distance_matrix[cell_index] < INFINITE_DISTANCE)
                        ? distance_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs Floyd-Warshall in place with the k, j, i loop order, skipping infinite k
 * to j distances. Returns the sum of the finite distances.
 */
static int64_t floyd_warshall_inplace_k_j_i(const int64_t *initial_matrix,
                                            size_t vertex_count,
                                            int64_t *distance_matrix) {
  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t j = 0; j < vertex_count; ++j) {
      int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];

      if (distance_k_to_j >= INFINITE_DISTANCE) {
        continue;
      }

      for (size_t i = 0; i < vertex_count; ++i) {
        int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];

        if (distance_i_to_k < INFINITE_DISTANCE &&
            distance_i_to_k + distance_k_to_j <
                distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] =
              distance_i_to_k + distance_k_to_j;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (distance_matrix[cell_index] < INFINITE_DISTANCE)
                        ? distance_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs Floyd-Warshall in place, choosing the smaller distance with a bit mask
 * instead of a branch. Returns the sum of the finite distances.
 */
static int64_t floyd_warshall_branchless_k_i_j(const int64_t *initial_matrix,
                                               size_t vertex_count,
                                               int64_t *distance_matrix) {
  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];

      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];
        int64_t candidate_distance = (distance_i_to_k < INFINITE_DISTANCE &&
                                      distance_k_to_j < INFINITE_DISTANCE)
                                         ? (distance_i_to_k + distance_k_to_j)
                                         : INFINITE_DISTANCE;
        int64_t current_distance = distance_matrix[i * vertex_count + j];

        // The mask is all ones when the candidate is smaller and all zeros
        // otherwise.
        uint64_t select_mask =
            0u - (uint64_t)(candidate_distance < current_distance);

        distance_matrix[i * vertex_count + j] =
            (int64_t)(((uint64_t)candidate_distance & select_mask) |
                      ((uint64_t)current_distance & ~select_mask));
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (distance_matrix[cell_index] < INFINITE_DISTANCE)
                        ? distance_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs Floyd-Warshall with two matrices, reading the previous one and writing
 * the current one for each k. Returns the sum of the finite distances.
 */
static int64_t floyd_warshall_double_buffered(const int64_t *initial_matrix,
                                              size_t vertex_count) {
  int64_t first_matrix[MATRIX_CELL_CAPACITY];
  int64_t second_matrix[MATRIX_CELL_CAPACITY];
  int64_t *previous_matrix = first_matrix;
  int64_t *current_matrix = second_matrix;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    previous_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      int64_t distance_i_to_k = previous_matrix[i * vertex_count + k];

      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t current_distance = previous_matrix[i * vertex_count + j];
        int64_t distance_k_to_j = previous_matrix[k * vertex_count + j];

        current_matrix[i * vertex_count + j] =
            (distance_i_to_k < INFINITE_DISTANCE &&
             distance_k_to_j < INFINITE_DISTANCE &&
             distance_i_to_k + distance_k_to_j < current_distance)
                ? (distance_i_to_k + distance_k_to_j)
                : current_distance;
      }
    }

    int64_t *swapped_matrix = previous_matrix;

    previous_matrix = current_matrix;
    current_matrix = swapped_matrix;
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (previous_matrix[cell_index] < INFINITE_DISTANCE)
                        ? previous_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs Floyd-Warshall in place, skipping infinite distances as early as
 * possible. Returns the sum of the finite distances.
 */
static int64_t
floyd_warshall_sparse_skip_infinity(const int64_t *initial_matrix,
                                    size_t vertex_count,
                                    int64_t *distance_matrix) {
  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];

      if (distance_i_to_k >= INFINITE_DISTANCE) {
        continue;
      }

      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];

        if (distance_k_to_j >= INFINITE_DISTANCE) {
          continue;
        }

        int64_t candidate_distance = distance_i_to_k + distance_k_to_j;

        if (candidate_distance < distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] = candidate_distance;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (distance_matrix[cell_index] < INFINITE_DISTANCE)
                        ? distance_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs Floyd-Warshall while tracking next hops, then walks them from source to
 * target. Returns the number of hops taken.
 */
static uint32_t floyd_warshall_parent_next_hop(const int64_t *initial_matrix,
                                               size_t vertex_count,
                                               size_t source_vertex,
                                               size_t target_vertex) {
  int64_t distance_matrix[MATRIX_CELL_CAPACITY];
  uint32_t next_hop_matrix[MATRIX_CELL_CAPACITY];

  for (size_t i = 0; i < vertex_count; ++i) {
    for (size_t j = 0; j < vertex_count; ++j) {
      distance_matrix[i * vertex_count + j] =
          initial_matrix[i * vertex_count + j];
      next_hop_matrix[i * vertex_count + j] =
          (initial_matrix[i * vertex_count + j] < INFINITE_DISTANCE)
              ? (uint32_t)j
              : (uint32_t)vertex_count;
    }
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];

        if (distance_i_to_k < INFINITE_DISTANCE &&
            distance_k_to_j < INFINITE_DISTANCE &&
            distance_i_to_k + distance_k_to_j <
                distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] =
              distance_i_to_k + distance_k_to_j;
          next_hop_matrix[i * vertex_count + j] =
              next_hop_matrix[i * vertex_count + k];
        }
      }
    }
  }

  size_t current_vertex = source_vertex;
  uint32_t hop_count = 0u;

  while (current_vertex != target_vertex && hop_count < vertex_count) {
    uint32_t next_hop =
        next_hop_matrix[current_vertex * vertex_count + target_vertex];

    if (next_hop >= vertex_count) {
      break;
    }

    ++hop_count;
    current_vertex = next_hop;
  }

  return hop_count;
}

/*
 * Runs Floyd-Warshall and detects a negative cycle through any vertex.
 * Returns 1 if a negative cycle exists, otherwise 0.
 */
static uint32_t
floyd_warshall_detect_negative_cycle(const int64_t *initial_matrix,
                                     size_t vertex_count) {
  int64_t distance_matrix[MATRIX_CELL_CAPACITY];

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];

        if (distance_i_to_k < INFINITE_DISTANCE &&
            distance_k_to_j < INFINITE_DISTANCE &&
            distance_i_to_k + distance_k_to_j <
                distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] =
              distance_i_to_k + distance_k_to_j;
        }
      }
    }
  }

  for (size_t i = 0; i < vertex_count; ++i) {
    if (distance_matrix[i * vertex_count + i] < 0) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Computes transitive reachability with one byte per cell.
 * Returns the number of reachable pairs.
 */
static uint32_t
floyd_warshall_transitive_reach_bool(const int64_t *initial_matrix,
                                     size_t vertex_count) {
  uint8_t reachability[MATRIX_CELL_CAPACITY];

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    reachability[cell_index] =
        (uint8_t)(initial_matrix[cell_index] < INFINITE_DISTANCE);
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      if (!reachability[i * vertex_count + k]) {
        continue;
      }

      for (size_t j = 0; j < vertex_count; ++j) {
        reachability[i * vertex_count + j] |=
            reachability[k * vertex_count + j];
      }
    }
  }

  uint32_t reachable_pair_count = 0u;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    reachable_pair_count += reachability[cell_index];
  }

  return reachable_pair_count;
}

/*
 * Computes transitive reachability with one bitset per row.
 * Returns the number of reachable pairs.
 */
static uint32_t
floyd_warshall_transitive_reach_bitset(const int64_t *initial_matrix,
                                       size_t vertex_count) {
  uint64_t row_bitsets[BITSET_VERTEX_CAPACITY] = {0};

  for (size_t i = 0; i < vertex_count; ++i) {
    for (size_t j = 0; j < vertex_count; ++j) {
      if (initial_matrix[i * vertex_count + j] < INFINITE_DISTANCE) {
        row_bitsets[i] |= (UINT64_C(1) << j);
      }
    }
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      if (((row_bitsets[i] >> k) & 1u) != 0u) {
        row_bitsets[i] |= row_bitsets[k];
      }
    }
  }

  uint32_t reachable_pair_count = 0u;

  for (size_t i = 0; i < vertex_count; ++i) {
    // Clearing the lowest set bit on each step visits one set bit per
    // iteration.
    for (uint64_t remaining_bits = row_bitsets[i]; remaining_bits != 0u;
         remaining_bits &= (remaining_bits - 1u)) {
      ++reachable_pair_count;
    }
  }

  return reachable_pair_count;
}

/*
 * Runs the minimax Floyd-Warshall variant, which minimizes the largest edge on
 * each path. Returns the sum of the finite bottleneck values.
 */
static int64_t floyd_warshall_minimax_bottleneck(const int64_t *initial_matrix,
                                                 size_t vertex_count) {
  int64_t distance_matrix[MATRIX_CELL_CAPACITY];

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_matrix[cell_index] = initial_matrix[cell_index];
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t distance_i_to_k = distance_matrix[i * vertex_count + k];
        int64_t distance_k_to_j = distance_matrix[k * vertex_count + j];
        int64_t bottleneck = (distance_i_to_k > distance_k_to_j)
                                 ? distance_i_to_k
                                 : distance_k_to_j;

        if (bottleneck < distance_matrix[i * vertex_count + j]) {
          distance_matrix[i * vertex_count + j] = bottleneck;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (distance_matrix[cell_index] < INFINITE_DISTANCE)
                        ? distance_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs the widest-path Floyd-Warshall variant over edge capacities.
 * Returns the sum of all capacities after the run.
 */
static int64_t floyd_warshall_max_capacity_widest(const int64_t *initial_matrix,
                                                  size_t vertex_count) {
  int64_t capacity_matrix[MATRIX_CELL_CAPACITY];

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    capacity_matrix[cell_index] =
        (initial_matrix[cell_index] < INFINITE_DISTANCE)
            ? initial_matrix[cell_index]
            : 0;
  }

  for (size_t k = 0; k < vertex_count; ++k) {
    for (size_t i = 0; i < vertex_count; ++i) {
      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t i_to_k_capacity = capacity_matrix[i * vertex_count + k];
        int64_t k_to_j_capacity = capacity_matrix[k * vertex_count + j];
        int64_t narrower_capacity = (i_to_k_capacity < k_to_j_capacity)
                                        ? i_to_k_capacity
                                        : k_to_j_capacity;

        if (narrower_capacity > capacity_matrix[i * vertex_count + j]) {
          capacity_matrix[i * vertex_count + j] = narrower_capacity;
        }
      }
    }
  }

  int64_t capacity_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    capacity_sum += capacity_matrix[cell_index];
  }

  return capacity_sum;
}

/*
 * Computes all-pairs distances by squaring the min-plus matrix until paths of
 * vertex_count edges are covered. Returns the sum of the finite distances.
 */
int64_t
floyd_warshall_min_plus_squaring_distance_sum(const int64_t *initial_matrix,
                                              size_t vertex_count) {
  int64_t first_matrix[MATRIX_CELL_CAPACITY];
  int64_t second_matrix[MATRIX_CELL_CAPACITY];
  int64_t *source_matrix = first_matrix;
  int64_t *target_matrix = second_matrix;
  size_t path_edge_limit = 1;
  int64_t distance_sum = 0;

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    source_matrix[cell_index] = initial_matrix[cell_index];
  }

  while (path_edge_limit < vertex_count) {
    for (size_t i = 0; i < vertex_count; ++i) {
      for (size_t j = 0; j < vertex_count; ++j) {
        int64_t best_distance = source_matrix[i * vertex_count + j];

        for (size_t k = 0; k < vertex_count; ++k) {
          int64_t distance_i_to_k = source_matrix[i * vertex_count + k];
          int64_t distance_k_to_j = source_matrix[k * vertex_count + j];

          if (distance_i_to_k < INFINITE_DISTANCE &&
              distance_k_to_j < INFINITE_DISTANCE &&
              distance_i_to_k + distance_k_to_j < best_distance) {
            best_distance = distance_i_to_k + distance_k_to_j;
          }
        }

        target_matrix[i * vertex_count + j] = best_distance;
      }
    }

    int64_t *swapped_matrix = source_matrix;

    source_matrix = target_matrix;
    target_matrix = swapped_matrix;
    path_edge_limit *= 2;
  }

  for (size_t cell_index = 0; cell_index < vertex_count * vertex_count;
       ++cell_index) {
    distance_sum += (source_matrix[cell_index] < INFINITE_DISTANCE)
                        ? source_matrix[cell_index]
                        : 0;
  }

  return distance_sum;
}

/*
 * Runs every Floyd-Warshall variant on the same generated graph.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const size_t vertex_count = VERTEX_COUNT;
  uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL)
                                        ? (uint32_t)(unsigned char)argv[0][0]
                                        : 0u);
  int64_t adjacency_matrix[MATRIX_CELL_CAPACITY];
  int64_t distance_output[MATRIX_CELL_CAPACITY];

  for (size_t i = 0; i < vertex_count; ++i) {
    for (size_t j = 0; j < vertex_count; ++j) {
      if (i == j) {
        adjacency_matrix[i * vertex_count + j] = 0;
      } else if ((j + vertex_count - i) % vertex_count <=
                 ADJACENCY_BAND_WIDTH) {
        uint32_t weight_offset =
            (uint32_t)(i * ROW_WEIGHT_STRIDE + j * COLUMN_WEIGHT_STRIDE);
        uint32_t edge_weight =
            1u + ((seed + weight_offset) % WEIGHT_VARIATION_COUNT);

        adjacency_matrix[i * vertex_count + j] = (int64_t)edge_weight;
      } else {
        adjacency_matrix[i * vertex_count + j] = INFINITE_DISTANCE;
      }
    }
  }

  uint64_t checksum = 0u;

  checksum ^= (uint64_t)floyd_warshall_inplace_k_i_j(
      adjacency_matrix, vertex_count, distance_output);
  checksum ^= (uint64_t)floyd_warshall_inplace_i_k_j(
      adjacency_matrix, vertex_count, distance_output);
  checksum ^= (uint64_t)floyd_warshall_inplace_k_j_i(
      adjacency_matrix, vertex_count, distance_output);
  checksum ^= (uint64_t)floyd_warshall_branchless_k_i_j(
      adjacency_matrix, vertex_count, distance_output);
  checksum ^=
      (uint64_t)floyd_warshall_double_buffered(adjacency_matrix, vertex_count);
  checksum ^= (uint64_t)floyd_warshall_sparse_skip_infinity(
      adjacency_matrix, vertex_count, distance_output);
  checksum ^= (uint64_t)floyd_warshall_parent_next_hop(
      adjacency_matrix, vertex_count, 0, PATH_TARGET_VERTEX);
  checksum ^= (uint64_t)floyd_warshall_detect_negative_cycle(adjacency_matrix,
                                                             vertex_count);
  checksum ^= (uint64_t)floyd_warshall_transitive_reach_bool(adjacency_matrix,
                                                             vertex_count);
  checksum ^= (uint64_t)floyd_warshall_transitive_reach_bitset(adjacency_matrix,
                                                               vertex_count);
  checksum ^= (uint64_t)floyd_warshall_minimax_bottleneck(adjacency_matrix,
                                                          vertex_count);
  checksum ^= (uint64_t)floyd_warshall_max_capacity_widest(adjacency_matrix,
                                                           vertex_count);
  checksum ^=
      (uint64_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);

  int64_t min_plus_squaring_distance_sum =
      floyd_warshall_min_plus_squaring_distance_sum(adjacency_matrix,
                                                    vertex_count);

  return (int)((checksum ^ (uint64_t)min_plus_squaring_distance_sum) & 0x7fu);
}
