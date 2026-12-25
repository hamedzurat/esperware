// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define UNKNOWN_COUNT 4u
#define COLUMN_COUNT 5u
#define SEED_MASK 0x7
#define SMALL_VALUE_MASK 0x3u
#define SWAP_PARITY_MASK 0x1u
#define RHS_SEED_STRIDE 64
#define EXIT_CODE_MASK 0x7fu

static const int64_t GAUSS_SCALE = 1024;

/*
 * Returns the absolute value of v.
 */
int64_t gauss_absolute_value(int64_t value) {
  return (value < 0) ? -value : value;
}

/*
 * Swaps two rows of the matrix by index.
 * Does nothing if the row indices are equal.
 */
void gauss_swap_rows_index(int64_t *matrix, size_t column_count,
                           size_t first_row, size_t second_row) {
  if (first_row == second_row) {
    return;
  }

  for (size_t column = 0; column < column_count; ++column) {
    int64_t temporary_value = matrix[first_row * column_count + column];

    matrix[first_row * column_count + column] =
        matrix[second_row * column_count + column];
    matrix[second_row * column_count + column] = temporary_value;
  }
}

/*
 * Swaps two rows of the matrix by walking both rows with pointers.
 * Does nothing if the row indices are equal.
 */
void gauss_swap_rows_pointer(int64_t *matrix, size_t column_count,
                             size_t first_row, size_t second_row) {
  if (first_row == second_row) {
    return;
  }

  int64_t *first_row_pointer = matrix + first_row * column_count;
  int64_t *second_row_pointer = matrix + second_row * column_count;
  int64_t *row_end_pointer = first_row_pointer + column_count;

  while (first_row_pointer != row_end_pointer) {
    int64_t temporary_value = *first_row_pointer;

    *first_row_pointer++ = *second_row_pointer;
    *second_row_pointer++ = temporary_value;
  }
}

/*
 * Finds the row at or below column with the largest absolute value in that
 * column. Returns the index of that row.
 */
size_t gauss_pivot_partial_absolute(const int64_t *matrix, size_t column_count,
                                    size_t unknown_count, size_t column) {
  size_t best_row = column;
  int64_t best_value =
      gauss_absolute_value(matrix[column * column_count + column]);

  for (size_t row = column + 1u; row < unknown_count; ++row) {
    int64_t value = gauss_absolute_value(matrix[row * column_count + column]);

    if (value > best_value) {
      best_value = value;
      best_row = row;
    }
  }

  return best_row;
}

/*
 * Finds the row at or below column whose pivot is largest relative to its row
 * maximum. Returns the index of that row.
 */
size_t gauss_pivot_scaled(const int64_t *matrix, size_t column_count,
                          size_t unknown_count, size_t column) {
  size_t best_row = column;
  int64_t best_score = -1;

  for (size_t row = column; row < unknown_count; ++row) {
    int64_t row_maximum = 0;

    for (size_t inner_column = column; inner_column < unknown_count;
         ++inner_column) {
      int64_t value =
          gauss_absolute_value(matrix[row * column_count + inner_column]);

      if (value > row_maximum) {
        row_maximum = value;
      }
    }

    if (row_maximum == 0) {
      continue;
    }

    int64_t score = (gauss_absolute_value(matrix[row * column_count + column]) *
                     GAUSS_SCALE) /
                    row_maximum;

    if (score > best_score) {
      best_score = score;
      best_row = row;
    }
  }

  return best_row;
}

/*
 * Reduces the matrix to upper triangular form without pivoting.
 * Returns 1 on success, or 0 if a diagonal entry is 0.
 */
int gauss_elim_none(int64_t *matrix, size_t column_count,
                    size_t unknown_count) {
  for (size_t k = 0; k < unknown_count; ++k) {
    int64_t pivot_value = matrix[k * column_count + k];

    if (pivot_value == 0) {
      return 0;
    }

    for (size_t row = k + 1u; row < unknown_count; ++row) {
      int64_t factor =
          (matrix[row * column_count + k] * GAUSS_SCALE) / pivot_value;

      matrix[row * column_count + k] = 0;

      for (size_t column = k + 1u; column < column_count; ++column) {
        matrix[row * column_count + column] -=
            (factor * matrix[k * column_count + column]) / GAUSS_SCALE;
      }
    }
  }

  return 1;
}

/*
 * Reduces the matrix to upper triangular form with partial pivoting.
 * Returns 1 on success, or 0 if a pivot is 0. Stores the number of row swaps in
 * swap_count.
 */
int gauss_elim_partial_pivot(int64_t *matrix, size_t column_count,
                             size_t unknown_count, uint32_t *swap_count) {
  *swap_count = 0u;

  for (size_t k = 0; k < unknown_count; ++k) {
    size_t pivot_row =
        gauss_pivot_partial_absolute(matrix, column_count, unknown_count, k);

    if (matrix[pivot_row * column_count + k] == 0) {
      return 0;
    }

    if (pivot_row != k) {
      gauss_swap_rows_index(matrix, column_count, pivot_row, k);
      *swap_count += 1u;
    }

    int64_t pivot_value = matrix[k * column_count + k];

    for (size_t row = k + 1u; row < unknown_count; ++row) {
      int64_t factor =
          (matrix[row * column_count + k] * GAUSS_SCALE) / pivot_value;

      matrix[row * column_count + k] = 0;

      for (size_t column = k + 1u; column < column_count; ++column) {
        matrix[row * column_count + column] -=
            (factor * matrix[k * column_count + column]) / GAUSS_SCALE;
      }
    }
  }

  return 1;
}

/*
 * Reduces the matrix to upper triangular form with scaled partial pivoting.
 * Returns 1 on success, or 0 if a pivot is 0.
 */
int gauss_elim_scaled_pivot(int64_t *matrix, size_t column_count,
                            size_t unknown_count) {
  for (size_t k = 0; k < unknown_count; ++k) {
    size_t pivot_row =
        gauss_pivot_scaled(matrix, column_count, unknown_count, k);

    if (matrix[pivot_row * column_count + k] == 0) {
      return 0;
    }

    gauss_swap_rows_pointer(matrix, column_count, pivot_row, k);

    int64_t pivot_value = matrix[k * column_count + k];

    for (size_t row = k + 1u; row < unknown_count; ++row) {
      int64_t factor =
          (matrix[row * column_count + k] * GAUSS_SCALE) / pivot_value;

      matrix[row * column_count + k] = 0;

      for (size_t column = k + 1u; column < column_count; ++column) {
        matrix[row * column_count + column] -=
            (factor * matrix[k * column_count + column]) / GAUSS_SCALE;
      }
    }
  }

  return 1;
}

/*
 * Reduces the square matrix and right-hand side row by row, using the pivot row
 * for each update. Returns 1 on success, or 0 if a pivot is 0.
 */
int gauss_elim_row_axpy(int64_t *matrix, int64_t *right_hand_side,
                        size_t unknown_count) {
  for (size_t k = 0; k < unknown_count; ++k) {
    int64_t pivot_value = matrix[k * unknown_count + k];

    if (pivot_value == 0) {
      return 0;
    }

    const int64_t *pivot_row_pointer = matrix + k * unknown_count;

    for (size_t row = k + 1u; row < unknown_count; ++row) {
      int64_t *row_pointer = matrix + row * unknown_count;
      int64_t factor = (row_pointer[k] * GAUSS_SCALE) / pivot_value;

      row_pointer[k] = 0;

      for (size_t column = k + 1u; column < unknown_count; ++column) {
        row_pointer[column] -=
            (factor * pivot_row_pointer[column]) / GAUSS_SCALE;
      }

      right_hand_side[row] -= (factor * right_hand_side[k]) / GAUSS_SCALE;
    }
  }

  return 1;
}

/*
 * Reduces the square matrix and right-hand side column by column.
 * Returns 1 on success, or 0 if a pivot is 0.
 */
int gauss_elim_column_oriented(int64_t *matrix, int64_t *right_hand_side,
                               size_t unknown_count) {
  for (size_t k = 0; k < unknown_count; ++k) {
    int64_t pivot_value = matrix[k * unknown_count + k];

    if (pivot_value == 0) {
      return 0;
    }

    for (size_t row = k + 1u; row < unknown_count; ++row) {
      matrix[row * unknown_count + k] =
          (matrix[row * unknown_count + k] * GAUSS_SCALE) / pivot_value;
    }

    for (size_t column = k + 1u; column < unknown_count; ++column) {
      int64_t pivot_row_value = matrix[k * unknown_count + column];

      for (size_t row = k + 1u; row < unknown_count; ++row) {
        matrix[row * unknown_count + column] -=
            (matrix[row * unknown_count + k] * pivot_row_value) / GAUSS_SCALE;
      }
    }

    for (size_t row = k + 1u; row < unknown_count; ++row) {
      right_hand_side[row] -=
          (matrix[row * unknown_count + k] * right_hand_side[k]) / GAUSS_SCALE;
      matrix[row * unknown_count + k] = 0;
    }
  }

  return 1;
}

/*
 * Solves the upper triangular system by back substitution, reading each row by
 * index. Writes the solution into x.
 */
void gauss_back_sub_index(const int64_t *upper_matrix,
                          const int64_t *right_hand_side, size_t unknown_count,
                          int64_t *solution) {
  for (size_t index = unknown_count; index > 0u; --index) {
    size_t i = index - 1u;
    int64_t sum = right_hand_side[i];

    for (size_t j = i + 1u; j < unknown_count; ++j) {
      sum -= (upper_matrix[i * unknown_count + j] * solution[j]) / GAUSS_SCALE;
    }

    int64_t diagonal_value = upper_matrix[i * unknown_count + i];

    solution[i] =
        (diagonal_value == 0) ? 0 : (sum * GAUSS_SCALE) / diagonal_value;
  }
}

/*
 * Solves the augmented upper triangular system by back substitution, walking
 * rows with pointers. Writes the solution into x.
 */
void gauss_back_sub_pointer(const int64_t *augmented_matrix,
                            size_t column_count, size_t unknown_count,
                            int64_t *solution) {
  for (size_t index = unknown_count; index > 0u; --index) {
    size_t i = index - 1u;
    const int64_t *row_pointer = augmented_matrix + i * column_count;
    int64_t sum = row_pointer[unknown_count];
    const int64_t *solution_pointer = solution + i + 1u;

    for (const int64_t *coefficient_pointer = row_pointer + i + 1u;
         coefficient_pointer != row_pointer + unknown_count;
         ++coefficient_pointer, ++solution_pointer) {
      sum -= (*coefficient_pointer * *solution_pointer) / GAUSS_SCALE;
    }

    solution[i] =
        (row_pointer[i] == 0) ? 0 : (sum * GAUSS_SCALE) / row_pointer[i];
  }
}

/*
 * Computes the determinant of the upper triangular matrix, flipping the sign
 * for each row swap. Returns the determinant in fixed-point form.
 */
int64_t gauss_determinant_upper(const int64_t *upper_matrix,
                                size_t column_count, size_t unknown_count,
                                uint32_t swap_count) {
  int64_t determinant =
      (swap_count & SWAP_PARITY_MASK) ? -GAUSS_SCALE : GAUSS_SCALE;

  for (size_t i = 0; i < unknown_count; ++i) {
    determinant =
        (determinant * upper_matrix[i * column_count + i]) / GAUSS_SCALE;
  }

  return determinant;
}

/*
 * Runs every Gaussian elimination variant on generated systems.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  const size_t unknown_count = UNKNOWN_COUNT;
  const size_t column_count = COLUMN_COUNT;
  int64_t augmented_none[20];
  int64_t augmented_partial[20];
  int64_t augmented_scaled[20];
  int64_t matrix_row_axpy[16];
  int64_t matrix_column_oriented[16];
  int64_t rhs_row_axpy[4];
  int64_t rhs_column_oriented[4];
  int64_t pointer_solution[4];
  int64_t index_solution[4];
  int64_t seed = (int64_t)(argc & SEED_MASK);

  for (size_t row = 0; row < unknown_count; ++row) {
    for (size_t column = 0; column < unknown_count; ++column) {
      int64_t value = (row == column)
                          ? (8 + seed) * GAUSS_SCALE
                          : ((int64_t)((row + column) & SMALL_VALUE_MASK) - 1) *
                                (GAUSS_SCALE / 2);

      augmented_none[row * column_count + column] = value;
      augmented_partial[row * column_count + column] = value;
      augmented_scaled[row * column_count + column] = value;
      matrix_row_axpy[row * unknown_count + column] = value;
      matrix_column_oriented[row * unknown_count + column] = value;
    }

    int64_t right_hand_side =
        (int64_t)(row + 2u) * GAUSS_SCALE + seed * RHS_SEED_STRIDE;

    augmented_none[row * column_count + unknown_count] = right_hand_side;
    augmented_partial[row * column_count + unknown_count] = right_hand_side;
    augmented_scaled[row * column_count + unknown_count] = right_hand_side;
    rhs_row_axpy[row] = right_hand_side;
    rhs_column_oriented[row] = right_hand_side;
  }

  uint32_t swap_count = 0u;
  int status_sum = gauss_elim_none(augmented_none, column_count, unknown_count);

  status_sum += gauss_elim_partial_pivot(augmented_partial, column_count,
                                         unknown_count, &swap_count);
  status_sum +=
      gauss_elim_scaled_pivot(augmented_scaled, column_count, unknown_count);
  status_sum +=
      gauss_elim_row_axpy(matrix_row_axpy, rhs_row_axpy, unknown_count);
  status_sum += gauss_elim_column_oriented(matrix_column_oriented,
                                           rhs_column_oriented, unknown_count);
  gauss_back_sub_pointer(augmented_partial, column_count, unknown_count,
                         pointer_solution);
  gauss_back_sub_index(matrix_row_axpy, rhs_row_axpy, unknown_count,
                       index_solution);

  int64_t determinant = gauss_determinant_upper(augmented_partial, column_count,
                                                unknown_count, swap_count);
  int64_t accumulated_value = status_sum + determinant;

  for (size_t i = 0; i < unknown_count; ++i) {
    accumulated_value += pointer_solution[i] + index_solution[i] +
                         rhs_column_oriented[i] +
                         augmented_none[i * column_count + unknown_count] +
                         augmented_scaled[i * column_count + unknown_count];
  }

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & EXIT_CODE_MASK);
}
