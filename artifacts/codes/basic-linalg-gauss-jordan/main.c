// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define MATRIX_SIZE 4u
#define RECTANGULAR_ROWS 3u
#define RECTANGULAR_COLUMNS 5u
#define SEED_MASK 0x7
#define SMALL_VALUE_MASK 0x3u
#define RECTANGULAR_VALUE_MASK 0x7u
#define EXIT_CODE_MASK 0x7fu

static const int64_t GAUSS_JORDAN_SCALE = 1024;

/*
 * Finds the row at or below first_row whose entry in column has the largest
 * absolute value. Returns the index of that row.
 */
size_t gauss_jordan_find_pivot_row(const int64_t *matrix, size_t column_count,
                                   size_t row_count, size_t first_row,
                                   size_t column) {
  size_t best_row = first_row;
  int64_t best_absolute_value = (matrix[first_row * column_count + column] < 0)
                                    ? -matrix[first_row * column_count + column]
                                    : matrix[first_row * column_count + column];

  for (size_t row = first_row + 1u; row < row_count; ++row) {
    int64_t value = matrix[row * column_count + column];
    int64_t absolute_value = (value < 0) ? -value : value;

    if (absolute_value > best_absolute_value) {
      best_absolute_value = absolute_value;
      best_row = row;
    }
  }

  return best_row;
}

/*
 * Swaps two rows of the matrix in place.
 * Does nothing if the row indices are equal.
 */
void gauss_jordan_swap_rows(int64_t *matrix, size_t column_count,
                            size_t first_row, size_t second_row) {
  if (first_row == second_row) {
    return;
  }

  for (size_t column = 0; column < column_count; ++column) {
    int64_t swapped_value = matrix[first_row * column_count + column];

    matrix[first_row * column_count + column] =
        matrix[second_row * column_count + column];
    matrix[second_row * column_count + column] = swapped_value;
  }
}

/*
 * Scales the pivot row so that its pivot entry becomes GAUSS_JORDAN_SCALE.
 * Does nothing if the pivot entry is 0.
 */
void gauss_jordan_scale_pivot_row(int64_t *matrix, size_t column_count,
                                  size_t pivot_row, size_t pivot_column) {
  int64_t pivot_value = matrix[pivot_row * column_count + pivot_column];

  if (pivot_value == 0) {
    return;
  }

  int64_t *row_pointer = matrix + pivot_row * column_count;

  for (size_t column = pivot_column; column < column_count; ++column) {
    row_pointer[column] =
        (row_pointer[column] * GAUSS_JORDAN_SCALE) / pivot_value;
  }
}

/*
 * Clears the pivot column in every other row, using one loop that skips the
 * pivot row. Writes the result into the matrix.
 */
void gauss_jordan_eliminate_single_column_branch(int64_t *matrix,
                                                 size_t column_count,
                                                 size_t row_count,
                                                 size_t pivot_row,
                                                 size_t pivot_column) {
  const int64_t *pivot_row_pointer = matrix + pivot_row * column_count;

  for (size_t row = 0; row < row_count; ++row) {
    if (row == pivot_row) {
      continue;
    }

    int64_t *row_pointer = matrix + row * column_count;
    int64_t factor = row_pointer[pivot_column];

    for (size_t column = pivot_column; column < column_count; ++column) {
      row_pointer[column] -=
          (factor * pivot_row_pointer[column]) / GAUSS_JORDAN_SCALE;
    }
  }
}

/*
 * Clears the pivot column above and below the pivot row, using two separate
 * loops. Writes the result into the matrix.
 */
void gauss_jordan_eliminate_above_and_below(int64_t *matrix,
                                            size_t column_count,
                                            size_t row_count, size_t pivot_row,
                                            size_t pivot_column) {
  const int64_t *pivot_row_pointer = matrix + pivot_row * column_count;

  for (size_t row = 0; row < pivot_row; ++row) {
    int64_t *row_pointer = matrix + row * column_count;
    int64_t factor = row_pointer[pivot_column];

    for (size_t column = pivot_column; column < column_count; ++column) {
      row_pointer[column] -=
          (factor * pivot_row_pointer[column]) / GAUSS_JORDAN_SCALE;
    }
  }

  for (size_t row = pivot_row + 1u; row < row_count; ++row) {
    int64_t *row_pointer = matrix + row * column_count;
    int64_t factor = row_pointer[pivot_column];

    for (size_t column = pivot_column; column < column_count; ++column) {
      row_pointer[column] -=
          (factor * pivot_row_pointer[column]) / GAUSS_JORDAN_SCALE;
    }
  }
}

/*
 * Solves the system stored in the augmented matrix, leaving the solution in the
 * last column. Returns 1 on success, or 0 if a pivot is missing.
 */
int gauss_jordan_solve_augmented(int64_t *augmented_matrix,
                                 size_t unknown_count) {
  size_t column_count = unknown_count + 1u;

  for (size_t k = 0; k < unknown_count; ++k) {
    size_t pivot_row = gauss_jordan_find_pivot_row(
        augmented_matrix, column_count, unknown_count, k, k);

    if (augmented_matrix[pivot_row * column_count + k] == 0) {
      return 0;
    }

    gauss_jordan_swap_rows(augmented_matrix, column_count, pivot_row, k);
    gauss_jordan_scale_pivot_row(augmented_matrix, column_count, k, k);
    gauss_jordan_eliminate_above_and_below(augmented_matrix, column_count,
                                           unknown_count, k, k);
  }

  return 1;
}

/*
 * Solves the system with the coefficients and right-hand side in separate
 * arrays. Returns 1 on success, or 0 if a pivot is missing.
 */
int gauss_jordan_solve_separate_rhs(int64_t *coefficients,
                                    int64_t *right_hand_side, size_t size) {
  for (size_t k = 0; k < size; ++k) {
    size_t pivot_row =
        gauss_jordan_find_pivot_row(coefficients, size, size, k, k);

    if (coefficients[pivot_row * size + k] == 0) {
      return 0;
    }

    if (pivot_row != k) {
      gauss_jordan_swap_rows(coefficients, size, pivot_row, k);

      int64_t swapped_rhs = right_hand_side[pivot_row];

      right_hand_side[pivot_row] = right_hand_side[k];
      right_hand_side[k] = swapped_rhs;
    }

    int64_t pivot_value = coefficients[k * size + k];

    for (size_t column = k; column < size; ++column) {
      coefficients[k * size + column] =
          (coefficients[k * size + column] * GAUSS_JORDAN_SCALE) / pivot_value;
    }

    right_hand_side[k] =
        (right_hand_side[k] * GAUSS_JORDAN_SCALE) / pivot_value;

    for (size_t row = 0; row < size; ++row) {
      if (row == k) {
        continue;
      }

      int64_t factor = coefficients[row * size + k];

      for (size_t column = k; column < size; ++column) {
        coefficients[row * size + column] -=
            (factor * coefficients[k * size + column]) / GAUSS_JORDAN_SCALE;
      }

      right_hand_side[row] -=
          (factor * right_hand_side[k]) / GAUSS_JORDAN_SCALE;
    }
  }

  return 1;
}

/*
 * Reduces the matrix to reduced row echelon form in place.
 * Returns the number of pivot rows found.
 */
size_t gauss_jordan_rref_full(int64_t *matrix, size_t row_count,
                              size_t column_count) {
  size_t pivot_row = 0u;

  for (size_t column = 0; column < column_count && pivot_row < row_count;
       ++column) {
    size_t candidate_row = gauss_jordan_find_pivot_row(
        matrix, column_count, row_count, pivot_row, column);

    if (matrix[candidate_row * column_count + column] == 0) {
      continue;
    }

    gauss_jordan_swap_rows(matrix, column_count, candidate_row, pivot_row);
    gauss_jordan_scale_pivot_row(matrix, column_count, pivot_row, column);
    gauss_jordan_eliminate_single_column_branch(matrix, column_count, row_count,
                                                pivot_row, column);
    pivot_row += 1u;
  }

  return pivot_row;
}

/*
 * Inverts the n by n matrix by reducing it alongside an identity matrix.
 * Returns 1 on success, or 0 if the matrix is singular.
 */
int gauss_jordan_invert_augmented(const int64_t *matrix, size_t size,
                                  int64_t *inverse_matrix) {
  int64_t work_matrix[32];
  size_t column_count = 2u * size;

  for (size_t row = 0; row < size; ++row) {
    for (size_t column = 0; column < size; ++column) {
      work_matrix[row * column_count + column] = matrix[row * size + column];
      work_matrix[row * column_count + size + column] =
          (row == column) ? GAUSS_JORDAN_SCALE : 0;
    }
  }

  for (size_t k = 0; k < size; ++k) {
    size_t pivot_row =
        gauss_jordan_find_pivot_row(work_matrix, column_count, size, k, k);

    if (work_matrix[pivot_row * column_count + k] == 0) {
      return 0;
    }

    gauss_jordan_swap_rows(work_matrix, column_count, pivot_row, k);
    gauss_jordan_scale_pivot_row(work_matrix, column_count, k, k);
    gauss_jordan_eliminate_above_and_below(work_matrix, column_count, size, k,
                                           k);
  }

  for (size_t row = 0; row < size; ++row) {
    for (size_t column = 0; column < size; ++column) {
      inverse_matrix[row * size + column] =
          work_matrix[row * column_count + size + column];
    }
  }

  return 1;
}

/*
 * Counts the rows of a reduced matrix that contain at least one nonzero entry.
 * Returns the rank.
 */
size_t gauss_jordan_rank_from_rref(const int64_t *rref, size_t row_count,
                                   size_t column_count) {
  size_t rank = 0u;

  for (size_t row = 0; row < row_count; ++row) {
    for (size_t column = 0; column < column_count; ++column) {
      if (rref[row * column_count + column] != 0) {
        rank += 1u;
        break;
      }
    }
  }

  return rank;
}

/*
 * Returns the number of columns without a pivot in a reduced matrix.
 * Returns 0 if the rank exceeds the column count.
 */
size_t gauss_jordan_nullity_from_rref(const int64_t *rref, size_t row_count,
                                      size_t column_count) {
  size_t rank = gauss_jordan_rank_from_rref(rref, row_count, column_count);

  return (column_count >= rank) ? (column_count - rank) : 0u;
}

/*
 * Runs every Gauss-Jordan variant on generated matrices.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int64_t matrix[16];
  int64_t separate_matrix[16];
  int64_t separate_rhs[4];
  int64_t augmented_matrix[20];
  int64_t inverse_matrix[16];
  int64_t rectangular_matrix[15];
  int64_t seed = (int64_t)(argc & SEED_MASK);

  for (size_t row = 0; row < MATRIX_SIZE; ++row) {
    for (size_t column = 0; column < MATRIX_SIZE; ++column) {
      int64_t value =
          (row == column)
              ? (7 + seed) * GAUSS_JORDAN_SCALE
              : ((int64_t)((row * 2u + column) & SMALL_VALUE_MASK) - 1) *
                    (GAUSS_JORDAN_SCALE / 4);

      matrix[row * MATRIX_SIZE + column] = value;
      separate_matrix[row * MATRIX_SIZE + column] = value;
      augmented_matrix[row * (MATRIX_SIZE + 1u) + column] = value;
    }

    int64_t right_hand_side =
        (int64_t)(row + 1u) * GAUSS_JORDAN_SCALE + seed * 32;

    separate_rhs[row] = right_hand_side;
    augmented_matrix[row * (MATRIX_SIZE + 1u) + MATRIX_SIZE] = right_hand_side;
  }

  for (size_t row = 0; row < RECTANGULAR_ROWS; ++row) {
    for (size_t column = 0; column < RECTANGULAR_COLUMNS; ++column) {
      rectangular_matrix[row * RECTANGULAR_COLUMNS + column] =
          (int64_t)(((row + 1u) * (column + 1u) + (size_t)seed) &
                    RECTANGULAR_VALUE_MASK) *
          (GAUSS_JORDAN_SCALE / 2);
    }
  }

  int augmented_solved =
      gauss_jordan_solve_augmented(augmented_matrix, MATRIX_SIZE);
  int separate_solved = gauss_jordan_solve_separate_rhs(
      separate_matrix, separate_rhs, MATRIX_SIZE);
  int inverted =
      gauss_jordan_invert_augmented(matrix, MATRIX_SIZE, inverse_matrix);
  size_t pivot_count = gauss_jordan_rref_full(
      rectangular_matrix, RECTANGULAR_ROWS, RECTANGULAR_COLUMNS);
  size_t rank = gauss_jordan_rank_from_rref(
      rectangular_matrix, RECTANGULAR_ROWS, RECTANGULAR_COLUMNS);
  size_t nullity = gauss_jordan_nullity_from_rref(
      rectangular_matrix, RECTANGULAR_ROWS, RECTANGULAR_COLUMNS);
  int64_t accumulated_value =
      (int64_t)(augmented_solved + separate_solved + inverted) +
      (int64_t)(pivot_count + rank + nullity);

  for (size_t i = 0; i < MATRIX_SIZE; ++i) {
    accumulated_value +=
        augmented_matrix[i * (MATRIX_SIZE + 1u) + MATRIX_SIZE] +
        separate_rhs[i] + inverse_matrix[i * MATRIX_SIZE + i];
  }

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & EXIT_CODE_MASK);
}
