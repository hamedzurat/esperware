// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define MAX_MATRIX_COUNT 24u
#define MAX_TRIANGLE_SIZE (MAX_MATRIX_COUNT * (MAX_MATRIX_COUNT + 1u) / 2u)
#define FOLD_LEFT_MULTIPLIER 31u
#define FOLD_RIGHT_MULTIPLIER 17u
#define SEED_ARGC_MULTIPLIER 41u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define TEST_DIMENSION_COUNT 21u
#define TEST_MATRIX_COUNT 20u
#define TEST_DIMENSION_MINIMUM 2u
#define TEST_DIMENSION_RANGE 25u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the position of the cell (start_index, end_index) in a packed
 * upper-triangle table. Returns the flat index of the cell.
 */
static size_t triangle_index(size_t start_index, size_t end_index,
                             size_t matrix_count) {
  return start_index * (2u * matrix_count - start_index + 1u) / 2u +
         (end_index - start_index);
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain, filling
 * by chain length. Returns the minimum cost for the whole chain.
 */
uint64_t matrix_chain_bottom_up_length(const uint32_t *dimensions,
                                       size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t best_cost = UINT64_MAX;

      for (size_t k = i; k < j; ++k) {
        uint64_t cost =
            cost_table[i * matrix_count + k] +
            cost_table[(k + 1u) * matrix_count + j] +
            (uint64_t)dimensions[i] * dimensions[k + 1u] * dimensions[j + 1u];

        if (cost < best_cost) {
          best_cost = cost;
        }
      }

      cost_table[i * matrix_count + j] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain, filling
 * rows from the last to the first. Returns the minimum cost for the whole
 * chain.
 */
uint64_t matrix_chain_bottom_up_reverse_index(const uint32_t *dimensions,
                                              size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t i = matrix_count; i > 0u; --i) {
    size_t row_index = i - 1u;

    for (size_t j = row_index + 1u; j < matrix_count; ++j) {
      uint64_t best_cost = UINT64_MAX;

      for (size_t k = row_index; k < j; ++k) {
        uint64_t cost = cost_table[row_index * matrix_count + k] +
                        cost_table[(k + 1u) * matrix_count + j] +
                        (uint64_t)dimensions[row_index] * dimensions[k + 1u] *
                            dimensions[j + 1u];

        if (cost < best_cost) {
          best_cost = cost;
        }
      }

      cost_table[row_index * matrix_count + j] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain using a
 * packed upper-triangle table. Returns the minimum cost for the whole chain.
 */
uint64_t matrix_chain_upper_triangle_packed(const uint32_t *dimensions,
                                            size_t matrix_count) {
  uint64_t cost_table[MAX_TRIANGLE_SIZE];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[triangle_index(i, i, matrix_count)] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t best_cost = UINT64_MAX;

      for (size_t k = i; k < j; ++k) {
        uint64_t cost =
            cost_table[triangle_index(i, k, matrix_count)] +
            cost_table[triangle_index(k + 1u, j, matrix_count)] +
            (uint64_t)dimensions[i] * dimensions[k + 1u] * dimensions[j + 1u];

        if (cost < best_cost) {
          best_cost = cost;
        }
      }

      cost_table[triangle_index(i, j, matrix_count)] = best_cost;
    }
  }

  return cost_table[triangle_index(0u, matrix_count - 1u, matrix_count)];
}

/*
 * Folds the recorded split points of the range [start_index, end_index] into
 * one hash. Returns the hash of the split tree.
 */
static uint64_t matrix_chain_fold_splits(const size_t *split_table,
                                         size_t start_index, size_t end_index,
                                         size_t matrix_count) {
  if (start_index == end_index) {
    return (uint64_t)(start_index + 1u);
  }

  size_t split_index = split_table[start_index * matrix_count + end_index];
  uint64_t left_hash = matrix_chain_fold_splits(split_table, start_index,
                                                split_index, matrix_count);
  uint64_t right_hash = matrix_chain_fold_splits(split_table, split_index + 1u,
                                                 end_index, matrix_count);

  return (left_hash * FOLD_LEFT_MULTIPLIER +
          right_hash * FOLD_RIGHT_MULTIPLIER + (uint64_t)(split_index + 1u));
}

/*
 * Computes the minimum cost while recording the best split of each range, then
 * hashes the split tree. Returns the minimum cost XOR the hash of the split
 * tree.
 */
uint64_t matrix_chain_split_reconstruct_hash(const uint32_t *dimensions,
                                             size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];
  size_t split_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
    split_table[i * matrix_count + i] = i;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t best_cost = UINT64_MAX;
      size_t best_split = i;

      for (size_t k = i; k < j; ++k) {
        uint64_t cost =
            cost_table[i * matrix_count + k] +
            cost_table[(k + 1u) * matrix_count + j] +
            (uint64_t)dimensions[i] * dimensions[k + 1u] * dimensions[j + 1u];

        if (cost < best_cost) {
          best_cost = cost;
          best_split = k;
        }
      }

      cost_table[i * matrix_count + j] = best_cost;
      split_table[i * matrix_count + j] = best_split;
    }
  }

  return cost_table[matrix_count - 1u] ^
         matrix_chain_fold_splits(split_table, 0u, matrix_count - 1u,
                                  matrix_count);
}

/*
 * Returns the minimum cost of the range [start_index, end_index] by recursion,
 * using memo for earlier results. Returns the minimum scalar multiplication
 * cost for that range.
 */
static uint64_t matrix_chain_memo_step(const uint32_t *dimensions,
                                       size_t start_index, size_t end_index,
                                       size_t matrix_count, uint64_t *memo) {
  if (start_index == end_index) {
    return 0u;
  }

  uint64_t *memo_cell = &memo[start_index * matrix_count + end_index];

  if (*memo_cell != UINT64_MAX) {
    return *memo_cell;
  }

  uint64_t best_cost = UINT64_MAX;

  for (size_t k = start_index; k < end_index; ++k) {
    uint64_t cost =
        matrix_chain_memo_step(dimensions, start_index, k, matrix_count, memo) +
        matrix_chain_memo_step(dimensions, k + 1u, end_index, matrix_count,
                               memo) +
        (uint64_t)dimensions[start_index] * dimensions[k + 1u] *
            dimensions[end_index + 1u];

    if (cost < best_cost) {
      best_cost = cost;
    }
  }

  *memo_cell = best_cost;

  return best_cost;
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain by
 * recursion with a memo table. Returns the minimum cost for the whole chain.
 */
uint64_t matrix_chain_memo_recursive(const uint32_t *dimensions,
                                     size_t matrix_count) {
  uint64_t memo[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count * matrix_count; ++i) {
    memo[i] = UINT64_MAX;
  }

  return matrix_chain_memo_step(dimensions, 0u, matrix_count - 1u, matrix_count,
                                memo);
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain,
 * selecting the smaller cost without a branch. Returns the minimum cost for the
 * whole chain.
 */
uint64_t matrix_chain_branchless_minimum(const uint32_t *dimensions,
                                         size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t best_cost = UINT64_MAX;
      uint64_t outer_product = (uint64_t)dimensions[i] * dimensions[j + 1u];

      for (size_t k = i; k < j; ++k) {
        uint64_t cost = cost_table[i * matrix_count + k] +
                        cost_table[(k + 1u) * matrix_count + j] +
                        outer_product * dimensions[k + 1u];
        uint64_t less_mask = UINT64_C(0) - (uint64_t)(cost < best_cost);
        best_cost ^= (best_cost ^ cost) & less_mask;
      }

      cost_table[i * matrix_count + j] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain with a
 * second, transposed table. Returns the minimum cost for the whole chain.
 */
uint64_t matrix_chain_transposed_split_layout(const uint32_t *dimensions,
                                              size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];
  uint64_t transposed_cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
    transposed_cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t best_cost = UINT64_MAX;
      const uint64_t *row_costs = cost_table + i * matrix_count;
      const uint64_t *column_costs = transposed_cost_table + j * matrix_count;

      for (size_t k = i; k < j; ++k) {
        uint64_t cost =
            row_costs[k] + column_costs[k + 1u] +
            (uint64_t)dimensions[i] * dimensions[k + 1u] * dimensions[j + 1u];

        if (cost < best_cost) {
          best_cost = cost;
        }
      }

      cost_table[i * matrix_count + j] = best_cost;
      transposed_cost_table[j * matrix_count + i] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain, starting
 * each range at its first split. Returns the minimum cost for the whole chain.
 */
uint64_t matrix_chain_first_split_initialization(const uint32_t *dimensions,
                                                 size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t outer_product = (uint64_t)dimensions[i] * dimensions[j + 1u];
      uint64_t best_cost = cost_table[(i + 1u) * matrix_count + j] +
                           outer_product * dimensions[i + 1u];

      for (size_t k = i + 1u; k < j; ++k) {
        uint64_t cost = cost_table[i * matrix_count + k] +
                        cost_table[(k + 1u) * matrix_count + j] +
                        outer_product * dimensions[k + 1u];

        if (cost < best_cost) {
          best_cost = cost;
        }
      }

      cost_table[i * matrix_count + j] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain, walking
 * the splits through pointers. Returns the minimum cost for the whole chain.
 */
uint64_t matrix_chain_pointer_walk_splits(const uint32_t *dimensions,
                                          size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t best_cost = UINT64_MAX;
      const uint64_t *left_pointer = cost_table + i * matrix_count + i;
      const uint64_t *right_pointer = cost_table + (i + 1u) * matrix_count + j;
      const uint32_t *dimension_pointer = dimensions + i + 1u;
      const uint64_t outer_product =
          (uint64_t)dimensions[i] * dimensions[j + 1u];

      for (size_t k = i; k < j; ++k) {
        uint64_t cost = *left_pointer + *right_pointer +
                        outer_product * (*dimension_pointer);

        if (cost < best_cost) {
          best_cost = cost;
        }

        ++left_pointer;
        right_pointer += matrix_count;
        ++dimension_pointer;
      }

      cost_table[i * matrix_count + j] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Computes the minimum scalar multiplication cost of the matrix chain with the
 * outer product hoisted out of the loop. Returns the minimum cost for the whole
 * chain.
 */
uint64_t matrix_chain_scalar_hoisted_dimension(const uint32_t *dimensions,
                                               size_t matrix_count) {
  uint64_t cost_table[MAX_MATRIX_COUNT * MAX_MATRIX_COUNT];

  for (size_t i = 0; i < matrix_count; ++i) {
    cost_table[i * matrix_count + i] = 0u;
  }

  for (size_t chain_length = 2u; chain_length <= matrix_count; ++chain_length) {
    for (size_t i = 0; i + chain_length <= matrix_count; ++i) {
      size_t j = i + chain_length - 1u;
      uint64_t end_product = (uint64_t)dimensions[i] * dimensions[j + 1u];
      uint64_t best_cost = UINT64_MAX;

      for (size_t k = i; k < j; ++k) {
        uint64_t cost = cost_table[i * matrix_count + k] +
                        cost_table[(k + 1u) * matrix_count + j] +
                        end_product * dimensions[k + 1u];

        if (cost < best_cost) {
          best_cost = cost;
        }
      }

      cost_table[i * matrix_count + j] = best_cost;
    }
  }

  return cost_table[matrix_count - 1u];
}

/*
 * Generates the matrix dimensions from the program arguments, runs every
 * variant, and sums the results. Returns an exit code derived from the sum of
 * the results.
 */
int main(int argc, char **argv) {
  uint32_t dimensions[TEST_DIMENSION_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEST_DIMENSION_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    dimensions[i] =
        TEST_DIMENSION_MINIMUM + ((seed >> 16u) % TEST_DIMENSION_RANGE);
  }

  uint64_t accumulated_sum = 0u;
  accumulated_sum +=
      matrix_chain_bottom_up_length(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_bottom_up_reverse_index(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_upper_triangle_packed(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_split_reconstruct_hash(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum += matrix_chain_memo_recursive(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_branchless_minimum(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_transposed_split_layout(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_first_split_initialization(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_pointer_walk_splits(dimensions, TEST_MATRIX_COUNT);
  accumulated_sum +=
      matrix_chain_scalar_hoisted_dimension(dimensions, TEST_MATRIX_COUNT);

  return (int)((accumulated_sum + (uint64_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
