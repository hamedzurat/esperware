// @esw loop array bits
#include <stddef.h>
#include <stdint.h>

#define VERTEX_COUNT 16
#define EXIT_CODE_MASK 0x7fu

/*
 * Computes the transitive closure with Warshall's algorithm, looping k
 * outermost and branching on each edge. Returns the number of reachable pairs.
 */
static uint32_t
transitive_closure_warshall_k_i_j_branch(const uint8_t *adjacency_matrix,
                                         uint8_t *closure_matrix,
                                         size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = adjacency_matrix[i] ? 1u : 0u;
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    for (size_t i = 0u; i < vertex_count; ++i) {
      if (closure_matrix[i * vertex_count + k]) {
        for (size_t j = 0u; j < vertex_count; ++j) {
          if (closure_matrix[k * vertex_count + j]) {
            closure_matrix[i * vertex_count + j] = 1u;
          }
        }
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    reachable_count += closure_matrix[i];
  }

  return reachable_count;
}

/*
 * Computes the transitive closure with Warshall's algorithm, looping k
 * outermost and using no branches. Returns the number of reachable pairs.
 */
static uint32_t
transitive_closure_warshall_k_i_j_branchless(const uint8_t *adjacency_matrix,
                                             uint8_t *closure_matrix,
                                             size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = adjacency_matrix[i] ? 1u : 0u;
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    for (size_t i = 0u; i < vertex_count; ++i) {
      uint8_t reachable_through_k = closure_matrix[i * vertex_count + k];

      for (size_t j = 0u; j < vertex_count; ++j) {
        closure_matrix[i * vertex_count + j] |=
            (uint8_t)(reachable_through_k &
                      closure_matrix[k * vertex_count + j]);
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    reachable_count += closure_matrix[i];
  }

  return reachable_count;
}

/*
 * Computes the transitive closure by repeating i, k, j sweeps until no entry
 * changes. Returns the number of reachable pairs.
 */
static uint32_t
transitive_closure_fixed_point_i_k_j_order(const uint8_t *adjacency_matrix,
                                           uint8_t *closure_matrix,
                                           size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = adjacency_matrix[i] ? 1u : 0u;
  }

  uint32_t changed = 1u;

  while (changed) {
    changed = 0u;

    for (size_t i = 0u; i < vertex_count; ++i) {
      for (size_t k = 0u; k < vertex_count; ++k) {
        if (closure_matrix[i * vertex_count + k]) {
          for (size_t j = 0u; j < vertex_count; ++j) {
            uint8_t next_value =
                (uint8_t)(closure_matrix[i * vertex_count + j] |
                          closure_matrix[k * vertex_count + j]);

            changed |=
                (uint32_t)(next_value ^ closure_matrix[i * vertex_count + j]);
            closure_matrix[i * vertex_count + j] = next_value;
          }
        }
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    reachable_count += closure_matrix[i];
  }

  return reachable_count;
}

/*
 * Computes the reflexive transitive closure with Warshall's algorithm, where
 * every vertex reaches itself. Returns the number of reachable pairs.
 */
static uint32_t
transitive_closure_warshall_reflexive(const uint8_t *adjacency_matrix,
                                      uint8_t *closure_matrix,
                                      size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = adjacency_matrix[i] ? 1u : 0u;
  }

  for (size_t i = 0u; i < vertex_count; ++i) {
    closure_matrix[i * vertex_count + i] = 1u;
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    for (size_t i = 0u; i < vertex_count; ++i) {
      if (closure_matrix[i * vertex_count + k]) {
        for (size_t j = 0u; j < vertex_count; ++j) {
          closure_matrix[i * vertex_count + j] |=
              closure_matrix[k * vertex_count + j];
        }
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    reachable_count += closure_matrix[i];
  }

  return reachable_count;
}

/*
 * Computes the strict transitive closure with Warshall's algorithm, clearing
 * the diagonal before and after. Returns the number of reachable pairs.
 */
static uint32_t
transitive_closure_warshall_irreflexive_strict(const uint8_t *adjacency_matrix,
                                               uint8_t *closure_matrix,
                                               size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = adjacency_matrix[i] ? 1u : 0u;
  }

  for (size_t i = 0u; i < vertex_count; ++i) {
    closure_matrix[i * vertex_count + i] = 0u;
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    for (size_t i = 0u; i < vertex_count; ++i) {
      uint8_t reachable_through_k = closure_matrix[i * vertex_count + k];

      for (size_t j = 0u; j < vertex_count; ++j) {
        closure_matrix[i * vertex_count + j] |=
            (uint8_t)(reachable_through_k &
                      closure_matrix[k * vertex_count + j]);
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    reachable_count += closure_matrix[i];
  }

  return reachable_count;
}

/*
 * Computes the transitive closure on 32-bit row bitsets with Warshall's
 * algorithm. Returns the number of set bits across all rows.
 */
static uint32_t
transitive_closure_bitset_32_row_or(const uint32_t *adjacency_rows,
                                    uint32_t *closure_rows,
                                    size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    closure_rows[i] = adjacency_rows[i];
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    uint32_t column_bit = 1u << (uint32_t)k;

    for (size_t i = 0u; i < vertex_count; ++i) {
      if (closure_rows[i] & column_bit) {
        closure_rows[i] |= closure_rows[k];
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    uint32_t remaining_bits = closure_rows[i];

    while (remaining_bits != 0u) {
      remaining_bits &= remaining_bits - 1u;
      reachable_count += 1u;
    }
  }

  return reachable_count;
}

/*
 * Computes the transitive closure on 64-bit row bitsets with Warshall's
 * algorithm. Returns the number of set bits across all rows.
 */
static uint32_t
transitive_closure_bitset_64_row_or(const uint64_t *adjacency_rows,
                                    uint64_t *closure_rows,
                                    size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    closure_rows[i] = adjacency_rows[i];
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    uint64_t column_bit = 1ull << (uint32_t)k;

    for (size_t i = 0u; i < vertex_count; ++i) {
      if (closure_rows[i] & column_bit) {
        closure_rows[i] |= closure_rows[k];
      }
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    uint64_t remaining_bits = closure_rows[i];

    while (remaining_bits != 0ull) {
      remaining_bits &= remaining_bits - 1ull;
      reachable_count += 1u;
    }
  }

  return reachable_count;
}

/*
 * Computes the transitive closure on 64-bit row bitsets, selecting each row
 * with an all-ones or zero mask. Returns the number of set bits across all
 * rows.
 */
static uint32_t
transitive_closure_bitset_64_branchless(const uint64_t *adjacency_rows,
                                        uint64_t *closure_rows,
                                        size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    closure_rows[i] = adjacency_rows[i];
  }

  for (size_t k = 0u; k < vertex_count; ++k) {
    uint64_t row_k = closure_rows[k];

    for (size_t i = 0u; i < vertex_count; ++i) {
      uint64_t copy_mask = 0ull - ((closure_rows[i] >> (uint32_t)k) & 1ull);

      closure_rows[i] |= row_k & copy_mask;
    }
  }

  uint32_t reachable_count = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    uint64_t remaining_bits = closure_rows[i];

    while (remaining_bits != 0ull) {
      remaining_bits &= remaining_bits - 1ull;
      reachable_count += 1u;
    }
  }

  return reachable_count;
}

/*
 * Computes the transitive closure by a breadth-first search from every source
 * vertex. Returns the number of newly reached pairs.
 */
static uint32_t transitive_closure_bfs(const uint8_t *adjacency_matrix,
                                       uint8_t *closure_matrix,
                                       size_t vertex_count, uint32_t *queue) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = 0u;
  }

  uint32_t reachable_count = 0u;

  for (size_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    size_t head = 0u;
    size_t tail = 0u;

    queue[tail++] = (uint32_t)source_vertex;

    while (head < tail) {
      uint32_t current_vertex = queue[head++];

      for (size_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
           ++neighbor_vertex) {
        if (adjacency_matrix[(size_t)current_vertex * vertex_count +
                             neighbor_vertex] &&
            !closure_matrix[source_vertex * vertex_count + neighbor_vertex]) {
          closure_matrix[source_vertex * vertex_count + neighbor_vertex] = 1u;
          queue[tail++] = (uint32_t)neighbor_vertex;
          reachable_count += 1u;
        }
      }
    }
  }

  return reachable_count;
}

/*
 * Computes the transitive closure by an iterative depth-first search from every
 * source vertex. Returns the number of newly reached pairs.
 */
static uint32_t
transitive_closure_dfs_iterative(const uint8_t *adjacency_matrix,
                                 uint8_t *closure_matrix, size_t vertex_count,
                                 uint32_t *stack) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = 0u;
  }

  uint32_t reachable_count = 0u;

  for (size_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    size_t stack_top = 0u;

    stack[stack_top++] = (uint32_t)source_vertex;

    while (stack_top > 0u) {
      uint32_t current_vertex = stack[--stack_top];

      for (size_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
           ++neighbor_vertex) {
        if (adjacency_matrix[(size_t)current_vertex * vertex_count +
                             neighbor_vertex] &&
            !closure_matrix[source_vertex * vertex_count + neighbor_vertex]) {
          closure_matrix[source_vertex * vertex_count + neighbor_vertex] = 1u;
          stack[stack_top++] = (uint32_t)neighbor_vertex;
          reachable_count += 1u;
        }
      }
    }
  }

  return reachable_count;
}

/*
 * Multiplies two boolean matrices, writing the product to product_matrix.
 * Returns the number of ones in the product.
 */
static uint32_t transitive_closure_boolean_matmul_step(
    const uint8_t *left_matrix, const uint8_t *right_matrix,
    uint8_t *product_matrix, size_t vertex_count) {
  uint32_t one_count = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    for (size_t j = 0u; j < vertex_count; ++j) {
      uint8_t path_exists = 0u;

      for (size_t k = 0u; k < vertex_count; ++k) {
        path_exists |= (uint8_t)(left_matrix[i * vertex_count + k] &
                                 right_matrix[k * vertex_count + j]);
      }

      product_matrix[i * vertex_count + j] = path_exists ? 1u : 0u;
      one_count += product_matrix[i * vertex_count + j];
    }
  }

  return one_count;
}

/*
 * Computes the transitive closure by repeatedly squaring the boolean matrix.
 * Returns the number of ones in the last squaring step.
 */
static uint32_t transitive_closure_repeated_squaring(
    const uint8_t *adjacency_matrix, uint8_t *closure_matrix,
    uint8_t *scratch_matrix, size_t vertex_count) {
  for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
    closure_matrix[i] = adjacency_matrix[i] ? 1u : 0u;
  }

  for (size_t i = 0u; i < vertex_count; ++i) {
    closure_matrix[i * vertex_count + i] = 1u;
  }

  uint32_t one_count = 0u;

  for (size_t power = 1u; power < vertex_count; power <<= 1u) {
    one_count = transitive_closure_boolean_matmul_step(
        closure_matrix, closure_matrix, scratch_matrix, vertex_count);

    for (size_t i = 0u; i < vertex_count * vertex_count; ++i) {
      closure_matrix[i] = scratch_matrix[i];
    }
  }

  return one_count;
}

/*
 * Computes hop distances from source_vertex by repeated relaxation rounds, as a
 * distance-vector router does. Writes UINT32_MAX for unreachable vertices and
 * returns the number of vertices reached.
 */
uint32_t transitive_closure_distance_vector_hops(
    const uint8_t *adjacency_matrix, size_t vertex_count, size_t source_vertex,
    uint32_t *hop_distances) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    hop_distances[i] = UINT32_MAX;
  }

  hop_distances[source_vertex] = 0u;

  uint32_t any_distance_changed = 1u;

  while (any_distance_changed) {
    any_distance_changed = 0u;

    for (size_t from_vertex = 0u; from_vertex < vertex_count; ++from_vertex) {
      if (hop_distances[from_vertex] == UINT32_MAX) {
        continue;
      }

      for (size_t to_vertex = 0u; to_vertex < vertex_count; ++to_vertex) {
        uint32_t candidate_distance = hop_distances[from_vertex] + 1u;

        if (adjacency_matrix[from_vertex * vertex_count + to_vertex] &&
            candidate_distance < hop_distances[to_vertex]) {
          hop_distances[to_vertex] = candidate_distance;
          any_distance_changed = 1u;
        }
      }
    }
  }

  uint32_t reached_count = 0u;

  for (size_t i = 0u; i < vertex_count; ++i) {
    if (hop_distances[i] != UINT32_MAX) {
      reached_count += 1u;
    }
  }

  return reached_count;
}

/*
 * Runs every transitive closure variant on the same generated graph.
 * Returns an exit code derived from the weighted sum of the results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  uint32_t first_char = (argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u;
  uint8_t adjacency_matrix[VERTEX_COUNT * VERTEX_COUNT];
  uint8_t closure_matrix[VERTEX_COUNT * VERTEX_COUNT];
  uint8_t scratch_matrix[VERTEX_COUNT * VERTEX_COUNT];
  uint32_t adjacency_rows_32[VERTEX_COUNT];
  uint32_t closure_rows_32[VERTEX_COUNT];
  uint64_t adjacency_rows_64[VERTEX_COUNT];
  uint64_t closure_rows_64[VERTEX_COUNT];
  uint32_t vertex_buffer[VERTEX_COUNT];

  for (size_t i = 0u; i < VERTEX_COUNT; ++i) {
    adjacency_rows_32[i] = 0u;
    adjacency_rows_64[i] = 0ull;

    for (size_t j = 0u; j < VERTEX_COUNT; ++j) {
      uint8_t has_edge =
          (uint8_t)(((i + 1u == j) ||
                     (((i * 5u + j * 3u + seed + first_char) % 13u) == 0u))
                        ? 1u
                        : 0u);

      adjacency_matrix[i * VERTEX_COUNT + j] = has_edge;

      if (has_edge) {
        adjacency_rows_32[i] |= 1u << (uint32_t)j;
        adjacency_rows_64[i] |= 1ull << (uint32_t)j;
      }
    }
  }

  uint32_t weighted_sum = 0u;

  weighted_sum += transitive_closure_warshall_k_i_j_branch(
      adjacency_matrix, closure_matrix, VERTEX_COUNT);
  weighted_sum += transitive_closure_warshall_k_i_j_branchless(
      adjacency_matrix, closure_matrix, VERTEX_COUNT);
  weighted_sum += transitive_closure_fixed_point_i_k_j_order(
      adjacency_matrix, closure_matrix, VERTEX_COUNT);
  weighted_sum += transitive_closure_warshall_reflexive(
      adjacency_matrix, closure_matrix, VERTEX_COUNT);
  weighted_sum += transitive_closure_warshall_irreflexive_strict(
      adjacency_matrix, closure_matrix, VERTEX_COUNT);
  weighted_sum += transitive_closure_bitset_32_row_or(
      adjacency_rows_32, closure_rows_32, VERTEX_COUNT);
  weighted_sum += transitive_closure_bitset_64_row_or(
      adjacency_rows_64, closure_rows_64, VERTEX_COUNT);
  weighted_sum += transitive_closure_bitset_64_branchless(
      adjacency_rows_64, closure_rows_64, VERTEX_COUNT);
  weighted_sum += transitive_closure_bfs(adjacency_matrix, closure_matrix,
                                         VERTEX_COUNT, vertex_buffer);
  weighted_sum += transitive_closure_dfs_iterative(
      adjacency_matrix, closure_matrix, VERTEX_COUNT, vertex_buffer);
  weighted_sum += transitive_closure_boolean_matmul_step(
      adjacency_matrix, adjacency_matrix, scratch_matrix, VERTEX_COUNT);
  weighted_sum += transitive_closure_repeated_squaring(
      adjacency_matrix, closure_matrix, scratch_matrix, VERTEX_COUNT);
  weighted_sum += (first_char == 0u) ? 1u : 0u;

  uint32_t hop_distances[VERTEX_COUNT];
  uint32_t reached_from_first_vertex = transitive_closure_distance_vector_hops(
      adjacency_matrix, VERTEX_COUNT, 0u, hop_distances);

  return (int)((weighted_sum ^ reached_from_first_vertex) & EXIT_CODE_MASK);
}
