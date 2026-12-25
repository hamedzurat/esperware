// @esw loop signed array char enum
#include <stddef.h>
#include <stdint.h>

#define MAX_DIMENSION 32
#define INFINITE_COST (INT64_MAX / 8)
#define DEFAULT_SEED 3u
#define ROW_SEED_MULTIPLIER 23u
#define COLUMN_SEED_MULTIPLIER 41u
#define SEED_MULTIPLIER 7u
#define ARGC_SEED_MULTIPLIER 13u
#define WEIGHT_MODULUS 97u
#define SENTINEL_MARGIN 100
#define EXIT_CODE_MASK 0x7fu

/*
 * Subtracts each row's minimum from that row in place and returns the sum of
 * those minimums.
 */
static int64_t hungarian_reduce_rows_lower_bound(int64_t *cost,
                                                 uint32_t dimension) {
  int64_t lower_bound = 0;

  for (uint32_t row = 0u; row < dimension; ++row) {
    size_t row_offset = (size_t)row * dimension;
    int64_t minimum_value = cost[row_offset];

    for (uint32_t column = 1u; column < dimension; ++column) {
      int64_t value = cost[row_offset + column];

      if (value < minimum_value) {
        minimum_value = value;
      }
    }

    for (uint32_t column = 0u; column < dimension; ++column) {
      cost[row_offset + column] -= minimum_value;
    }

    lower_bound += minimum_value;
  }

  return lower_bound;
}

/*
 * Reduces the rows, then subtracts each column's minimum in place and returns
 * the total lower bound.
 */
static int64_t hungarian_reduce_columns_lower_bound(int64_t *cost,
                                                    uint32_t dimension) {
  int64_t lower_bound = hungarian_reduce_rows_lower_bound(cost, dimension);

  for (uint32_t column = 0u; column < dimension; ++column) {
    int64_t minimum_value = cost[column];

    for (uint32_t row = 1u; row < dimension; ++row) {
      int64_t value = cost[(size_t)row * dimension + column];

      if (value < minimum_value) {
        minimum_value = value;
      }
    }

    for (uint32_t row = 0u; row < dimension; ++row) {
      cost[(size_t)row * dimension + column] -= minimum_value;
    }

    lower_bound += minimum_value;
  }

  return lower_bound;
}

/*
 * Returns the unvisited column with the smallest slack and stores that slack in
 * out_delta.
 */
static uint32_t hungarian_find_minimum_slack_column(
    uint32_t dimension, const int64_t *minimum_slack,
    const uint8_t *column_visited, int64_t *out_delta) {
  int64_t delta = INFINITE_COST;
  uint32_t next_column = 0u;

  for (uint32_t j = 1u; j <= dimension; ++j) {
    if (column_visited[j] == 0u && minimum_slack[j] < delta) {
      delta = minimum_slack[j];
      next_column = j;
    }
  }

  *out_delta = delta;
  return next_column;
}

/*
 * Moves delta from the unvisited slacks into the potentials of the visited rows
 * and columns.
 */
static void hungarian_update_potentials(uint32_t dimension, int64_t delta,
                                        const uint8_t *column_visited,
                                        const uint32_t *matched_row,
                                        int64_t *row_potential,
                                        int64_t *column_potential,
                                        int64_t *minimum_slack) {
  for (uint32_t j = 0u; j <= dimension; ++j) {
    if (column_visited[j] != 0u) {
      row_potential[matched_row[j]] += delta;
      column_potential[j] -= delta;
    } else {
      minimum_slack[j] -= delta;
    }
  }
}

/*
 * Flips the matching along the path that ends at current_column.
 */
static void hungarian_augment_path(uint32_t current_column,
                                   const uint32_t *previous_columns,
                                   uint32_t *matched_row) {
  do {
    uint32_t previous_column = previous_columns[current_column];

    matched_row[current_column] = matched_row[previous_column];
    current_column = previous_column;
  } while (current_column != 0u);
}

/*
 * Solves a square minimum assignment with branching, writes the column of each
 * row to out_column, and returns the minimum total cost.
 */
static int64_t hungarian_min_square_with_branch(const int64_t *cost,
                                                uint32_t dimension,
                                                uint32_t *out_column) {
  int64_t row_potential[MAX_DIMENSION + 1] = {0};
  int64_t column_potential[MAX_DIMENSION + 1] = {0};
  uint32_t matched_row[MAX_DIMENSION + 1] = {0};
  uint32_t previous_columns[MAX_DIMENSION + 1] = {0};

  for (uint32_t i = 1u; i <= dimension; ++i) {
    int64_t minimum_slack[MAX_DIMENSION + 1];
    uint8_t column_visited[MAX_DIMENSION + 1] = {0};

    for (uint32_t j = 0u; j <= dimension; ++j) {
      minimum_slack[j] = INFINITE_COST;
    }

    matched_row[0] = i;
    uint32_t current_column = 0u;

    do {
      column_visited[current_column] = 1u;

      uint32_t current_row = matched_row[current_column];
      size_t row_offset = (size_t)(current_row - 1u) * dimension;
      int64_t delta = INFINITE_COST;
      uint32_t next_column = 0u;

      for (uint32_t j = 1u; j <= dimension; ++j) {
        if (column_visited[j] != 0u) {
          continue;
        }

        int64_t reduced_cost = cost[row_offset + (j - 1u)] -
                               row_potential[current_row] - column_potential[j];

        if (reduced_cost < minimum_slack[j]) {
          minimum_slack[j] = reduced_cost;
          previous_columns[j] = current_column;
        }

        if (minimum_slack[j] < delta) {
          delta = minimum_slack[j];
          next_column = j;
        }
      }

      hungarian_update_potentials(dimension, delta, column_visited, matched_row,
                                  row_potential, column_potential,
                                  minimum_slack);
      current_column = next_column;
    } while (matched_row[current_column] != 0u);

    hungarian_augment_path(current_column, previous_columns, matched_row);
  }

  for (uint32_t j = 1u; j <= dimension; ++j) {
    out_column[matched_row[j] - 1u] = j - 1u;
  }

  return -column_potential[0];
}

/*
 * Solves a square minimum assignment without branching in the slack update,
 * writes the column of each row to out_column, and returns the minimum total
 * cost.
 */
static int64_t hungarian_min_square_branchless(const int64_t *cost,
                                               uint32_t dimension,
                                               uint32_t *out_column) {
  int64_t row_potential[MAX_DIMENSION + 1] = {0};
  int64_t column_potential[MAX_DIMENSION + 1] = {0};
  uint32_t matched_row[MAX_DIMENSION + 1] = {0};
  uint32_t previous_columns[MAX_DIMENSION + 1] = {0};

  for (uint32_t i = 1u; i <= dimension; ++i) {
    int64_t minimum_slack[MAX_DIMENSION + 1];
    uint8_t column_visited[MAX_DIMENSION + 1] = {0};

    for (uint32_t j = 0u; j <= dimension; ++j) {
      minimum_slack[j] = INFINITE_COST;
    }

    matched_row[0] = i;
    uint32_t current_column = 0u;

    do {
      column_visited[current_column] = 1u;

      uint32_t current_row = matched_row[current_column];

      for (uint32_t j = 1u; j <= dimension; ++j) {
        int64_t reduced_cost =
            cost[(size_t)(current_row - 1u) * dimension + (j - 1u)] -
            row_potential[current_row] - column_potential[j];
        int64_t update_mask =
            (column_visited[j] == 0u && reduced_cost < minimum_slack[j]) ? 1
                                                                         : 0;

        minimum_slack[j] += update_mask * (reduced_cost - minimum_slack[j]);
        previous_columns[j] +=
            (uint32_t)update_mask * (current_column - previous_columns[j]);
      }

      int64_t delta = 0;
      uint32_t next_column = hungarian_find_minimum_slack_column(
          dimension, minimum_slack, column_visited, &delta);

      hungarian_update_potentials(dimension, delta, column_visited, matched_row,
                                  row_potential, column_potential,
                                  minimum_slack);
      current_column = next_column;
    } while (matched_row[current_column] != 0u);

    hungarian_augment_path(current_column, previous_columns, matched_row);
  }

  for (uint32_t j = 1u; j <= dimension; ++j) {
    out_column[matched_row[j] - 1u] = j - 1u;
  }

  return -column_potential[0];
}

/*
 * Solves a square maximum assignment by negating the costs and returning the
 * maximum total cost.
 */
static int64_t hungarian_max_square_negated(const int64_t *cost,
                                            uint32_t dimension,
                                            uint32_t *out_column) {
  int64_t negated_cost[MAX_DIMENSION * MAX_DIMENSION];

  for (uint32_t k = 0u; k < dimension * dimension; ++k) {
    negated_cost[k] = -cost[k];
  }

  return -hungarian_min_square_with_branch(negated_cost, dimension, out_column);
}

/*
 * Solves a square maximum assignment by shifting the costs below the largest
 * cost and returns the maximum total cost.
 */
static int64_t hungarian_max_square_shifted(const int64_t *cost,
                                            uint32_t dimension,
                                            uint32_t *out_column) {
  int64_t maximum_cost = cost[0];

  for (uint32_t k = 1u; k < dimension * dimension; ++k) {
    if (cost[k] > maximum_cost) {
      maximum_cost = cost[k];
    }
  }

  int64_t shifted_cost[MAX_DIMENSION * MAX_DIMENSION];

  for (uint32_t k = 0u; k < dimension * dimension; ++k) {
    shifted_cost[k] = maximum_cost - cost[k];
  }

  int64_t deficit =
      hungarian_min_square_with_branch(shifted_cost, dimension, out_column);

  return maximum_cost * (int64_t)dimension - deficit;
}

/*
 * Pads a rectangular minimum assignment with zero costs, writes the column of
 * each row to out_column, and returns the total cost of the padded assignment.
 */
static int64_t hungarian_min_rectangular_zero_padded(const int64_t *cost,
                                                     uint32_t rows,
                                                     uint32_t cols,
                                                     uint32_t *out_column) {
  uint32_t dimension = rows > cols ? rows : cols;
  int64_t padded_cost[MAX_DIMENSION * MAX_DIMENSION] = {0};
  uint32_t column_map[MAX_DIMENSION] = {0};

  for (uint32_t row = 0u; row < rows; ++row) {
    for (uint32_t column = 0u; column < cols; ++column) {
      padded_cost[(size_t)row * dimension + column] =
          cost[(size_t)row * cols + column];
    }
  }

  int64_t total_cost =
      hungarian_min_square_with_branch(padded_cost, dimension, column_map);

  for (uint32_t row = 0u; row < rows; ++row) {
    out_column[row] = column_map[row];
  }

  return total_cost;
}

/*
 * Pads a rectangular minimum assignment with a sentinel cost above the largest
 * cost, writes the column of each row to out_column, and returns the cost of
 * the real assignments only.
 */
static int64_t hungarian_min_rectangular_sentinel_padded(const int64_t *cost,
                                                         uint32_t rows,
                                                         uint32_t cols,
                                                         uint32_t *out_column) {
  uint32_t dimension = rows > cols ? rows : cols;
  int64_t maximum_cost = 0;

  for (uint32_t k = 0u; k < rows * cols; ++k) {
    if (cost[k] > maximum_cost) {
      maximum_cost = cost[k];
    }
  }

  int64_t sentinel_cost = maximum_cost + SENTINEL_MARGIN;
  int64_t padded_cost[MAX_DIMENSION * MAX_DIMENSION];
  uint32_t column_map[MAX_DIMENSION] = {0};

  for (uint32_t row = 0u; row < dimension; ++row) {
    for (uint32_t column = 0u; column < dimension; ++column) {
      padded_cost[(size_t)row * dimension + column] =
          (row < rows && column < cols) ? cost[(size_t)row * cols + column]
                                        : sentinel_cost;
    }
  }

  (void)hungarian_min_square_with_branch(padded_cost, dimension, column_map);

  int64_t total_cost = 0;

  for (uint32_t row = 0u; row < rows; ++row) {
    out_column[row] = column_map[row];

    if (column_map[row] < cols) {
      total_cost += cost[(size_t)row * cols + column_map[row]];
    }
  }

  return total_cost;
}

/*
 * Returns the total cost of the assignment, or INT64_MIN if it is not a
 * permutation of the columns.
 */
static int64_t hungarian_assignment_cost(const int64_t *cost,
                                         uint32_t dimension,
                                         const uint32_t *assignment) {
  uint8_t column_seen[MAX_DIMENSION] = {0};
  int64_t total_cost = 0;

  for (uint32_t row = 0u; row < dimension; ++row) {
    uint32_t column = assignment[row];

    if (column >= dimension || column_seen[column] != 0u) {
      return INT64_MIN;
    }

    column_seen[column] = 1u;
    total_cost += cost[(size_t)row * dimension + column];
  }

  return total_cost;
}

/*
 * Gives each row, in order, the cheapest column not yet taken, without
 * revisiting earlier choices. Writes the column of each row to out_column and
 * returns the total cost, which can be above the minimum. The dimension must
 * not exceed MAX_DIMENSION.
 */
int64_t greedy_minimum_cost_assignment(const int64_t *cost, uint32_t dimension,
                                       uint32_t *out_column) {
  if (dimension == 0u || dimension > MAX_DIMENSION) {
    return 0;
  }

  uint8_t column_taken[MAX_DIMENSION] = {0};
  int64_t total_cost = 0;

  for (uint32_t row = 0u; row < dimension; ++row) {
    size_t row_offset = (size_t)row * dimension;
    uint32_t best_column = 0u;
    int64_t best_cost = 0;
    uint8_t has_candidate = 0u;

    for (uint32_t column = 0u; column < dimension; ++column) {
      if (column_taken[column] != 0u) {
        continue;
      }

      if (has_candidate == 0u || cost[row_offset + column] < best_cost) {
        best_cost = cost[row_offset + column];
        best_column = column;
        has_candidate = 1u;
      }
    }

    column_taken[best_column] = 1u;
    out_column[row] = best_column;
    total_cost += best_cost;
  }

  return total_cost;
}

/*
 * Runs every assignment variant on the same generated matrices.
 * Returns an exit code derived from the combined total cost and argv[0].
 */
int main(int argc, char **argv) {
  uint32_t seed = (argc > 0 && argv[0] != NULL)
                      ? (uint32_t)(unsigned char)argv[0][0]
                      : DEFAULT_SEED;

  seed ^= (uint32_t)argc * ARGC_SEED_MULTIPLIER;

  enum { MATRIX_SIZE = 8u, RECT_ROW_COUNT = 5u };

  int64_t square_cost[MATRIX_SIZE * MATRIX_SIZE];
  int64_t reduced_cost[MATRIX_SIZE * MATRIX_SIZE];
  int64_t rectangular_cost[RECT_ROW_COUNT * MATRIX_SIZE];
  uint32_t assignment[MATRIX_SIZE];
  uint32_t greedy_assignment[MATRIX_SIZE];

  for (uint32_t row = 0u; row < MATRIX_SIZE; ++row) {
    for (uint32_t column = 0u; column < MATRIX_SIZE; ++column) {
      int64_t weight =
          (int64_t)((row * ROW_SEED_MULTIPLIER +
                     column * COLUMN_SEED_MULTIPLIER + seed * SEED_MULTIPLIER) %
                    WEIGHT_MODULUS);

      square_cost[(size_t)row * MATRIX_SIZE + column] = weight;
      reduced_cost[(size_t)row * MATRIX_SIZE + column] = weight;

      if (row < RECT_ROW_COUNT) {
        rectangular_cost[(size_t)row * MATRIX_SIZE + column] = weight;
      }
    }
  }

  int64_t total_cost =
      hungarian_reduce_columns_lower_bound(reduced_cost, MATRIX_SIZE);

  total_cost +=
      hungarian_min_square_with_branch(square_cost, MATRIX_SIZE, assignment);
  total_cost += hungarian_assignment_cost(square_cost, MATRIX_SIZE, assignment);
  total_cost +=
      hungarian_min_square_branchless(square_cost, MATRIX_SIZE, assignment);
  total_cost +=
      hungarian_max_square_negated(square_cost, MATRIX_SIZE, assignment);
  total_cost +=
      hungarian_max_square_shifted(square_cost, MATRIX_SIZE, assignment);
  total_cost += hungarian_min_rectangular_zero_padded(
      rectangular_cost, RECT_ROW_COUNT, MATRIX_SIZE, assignment);
  total_cost += hungarian_min_rectangular_sentinel_padded(
      rectangular_cost, RECT_ROW_COUNT, MATRIX_SIZE, assignment);

  int64_t greedy_total_cost = greedy_minimum_cost_assignment(
      square_cost, MATRIX_SIZE, greedy_assignment);

  uint64_t combined_result =
      (uint64_t)total_cost ^
      ((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u);

  return (int)((combined_result ^ (uint64_t)greedy_total_cost) &
               EXIT_CODE_MASK);
}
