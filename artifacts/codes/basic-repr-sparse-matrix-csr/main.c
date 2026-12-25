// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define CSR_ROW_COUNT 12u
#define CSR_COLUMN_COUNT 12u
#define CSR_MAX_NONZERO_COUNT 144u
#define CSR_SCALE_FACTOR 2
#define CSR_EXIT_CODE_MASK 0x7fu

struct CsrMatrix {
  const uint32_t *row_ptr;
  const uint32_t *column_indices;
  const int64_t *values;
  uint32_t row_count;
  uint32_t column_count;
};

/*
 * Builds the CSR arrays from a dense row-major matrix.
 * Returns the number of nonzero values stored.
 */
static uint32_t csr_build_from_dense(const int64_t *dense, uint32_t row_count,
                                     uint32_t column_count, uint32_t *row_ptr,
                                     uint32_t *column_indices,
                                     int64_t *values) {
  uint32_t nonzero_count = 0u;

  row_ptr[0] = 0u;

  for (uint32_t row_index = 0u; row_index < row_count; ++row_index) {
    size_t row_base_index = (size_t)row_index * (size_t)column_count;

    for (uint32_t column_index = 0u; column_index < column_count;
         ++column_index) {
      int64_t value = dense[row_base_index + (size_t)column_index];

      if (value != 0) {
        column_indices[nonzero_count] = column_index;
        values[nonzero_count] = value;
        ++nonzero_count;
      }
    }

    row_ptr[row_index + 1u] = nonzero_count;
  }

  return nonzero_count;
}

/*
 * Linearly searches a row for a column and returns its value, or 0 if the entry
 * is absent.
 */
static int64_t csr_get_linear(const struct CsrMatrix *matrix,
                              uint32_t row_index, uint32_t column_index) {
  uint32_t begin = matrix->row_ptr[row_index];
  uint32_t end = matrix->row_ptr[row_index + 1u];

  for (uint32_t value_index = begin; value_index < end; ++value_index) {
    if (matrix->column_indices[value_index] == column_index) {
      return matrix->values[value_index];
    }
  }

  return 0;
}

/*
 * Binary searches a row for a column and returns its value, or 0 if the entry
 * is absent.
 */
static int64_t csr_get_binary(const struct CsrMatrix *matrix,
                              uint32_t row_index, uint32_t column_index) {
  uint32_t low_index = matrix->row_ptr[row_index];
  uint32_t high_index = matrix->row_ptr[row_index + 1u];

  while (low_index < high_index) {
    uint32_t middle_index = low_index + (high_index - low_index) / 2u;
    uint32_t middle_column = matrix->column_indices[middle_index];

    if (middle_column < column_index) {
      low_index = middle_index + 1u;
    } else if (middle_column > column_index) {
      high_index = middle_index;
    } else {
      return matrix->values[middle_index];
    }
  }

  return 0;
}

/*
 * Returns the number of nonzero values in a row.
 */
static uint32_t csr_row_nonzero_count(const struct CsrMatrix *matrix,
                                      uint32_t row_index) {
  return matrix->row_ptr[row_index + 1u] - matrix->row_ptr[row_index];
}

/*
 * Multiplies the matrix by input_vector one value at a time, storing each row
 * in output_vector. Returns the sum of all row results.
 */
static uint64_t csr_spmv_indexed(const struct CsrMatrix *matrix,
                                 const int64_t *input_vector,
                                 int64_t *output_vector) {
  uint64_t accumulator = 0u;

  for (uint32_t row_index = 0u; row_index < matrix->row_count; ++row_index) {
    int64_t sum = 0;
    uint32_t begin = matrix->row_ptr[row_index];
    uint32_t end = matrix->row_ptr[row_index + 1u];

    for (uint32_t value_index = begin; value_index < end; ++value_index) {
      sum += matrix->values[value_index] *
             input_vector[matrix->column_indices[value_index]];
    }

    output_vector[row_index] = sum;
    accumulator += (uint64_t)sum;
  }

  return accumulator;
}

/*
 * Multiplies the matrix by input_vector two values at a time, storing each row
 * in output_vector. Returns the sum of all row results.
 */
static uint64_t csr_spmv_unrolled_by_two(const struct CsrMatrix *matrix,
                                         const int64_t *input_vector,
                                         int64_t *output_vector) {
  uint64_t accumulator = 0u;

  for (uint32_t row_index = 0u; row_index < matrix->row_count; ++row_index) {
    int64_t first_lane_sum = 0;
    int64_t second_lane_sum = 0;
    uint32_t value_index = matrix->row_ptr[row_index];
    uint32_t end = matrix->row_ptr[row_index + 1u];

    for (; value_index + 1u < end; value_index += 2u) {
      first_lane_sum += matrix->values[value_index] *
                        input_vector[matrix->column_indices[value_index]];
      second_lane_sum += matrix->values[value_index + 1u] *
                         input_vector[matrix->column_indices[value_index + 1u]];
    }

    int64_t sum = first_lane_sum + second_lane_sum;

    if (value_index < end) {
      sum += matrix->values[value_index] *
             input_vector[matrix->column_indices[value_index]];
    }

    output_vector[row_index] = sum;
    accumulator += (uint64_t)sum;
  }

  return accumulator;
}

/*
 * Stores the diagonal values in diagonal and returns their sum.
 */
static uint64_t csr_extract_diagonal(const struct CsrMatrix *matrix,
                                     int64_t *diagonal) {
  uint32_t diagonal_count = matrix->row_count < matrix->column_count
                                ? matrix->row_count
                                : matrix->column_count;
  uint64_t trace = 0u;

  for (uint32_t i = 0u; i < diagonal_count; ++i) {
    diagonal[i] = csr_get_binary(matrix, i, i);
    trace += (uint64_t)diagonal[i];
  }

  return trace;
}

/*
 * Returns the sum of the absolute values in a row.
 */
static uint64_t csr_row_abs_sum(const struct CsrMatrix *matrix,
                                uint32_t row_index) {
  uint64_t abs_sum = 0u;
  uint32_t begin = matrix->row_ptr[row_index];
  uint32_t end = matrix->row_ptr[row_index + 1u];

  for (uint32_t value_index = begin; value_index < end; ++value_index) {
    int64_t value = matrix->values[value_index];

    abs_sum += value < 0 ? (uint64_t)(-value) : (uint64_t)value;
  }

  return abs_sum;
}

/*
 * Returns the largest number of nonzero values in any row.
 */
static uint32_t csr_max_row_nonzero_count(const struct CsrMatrix *matrix) {
  uint32_t max_count = 0u;

  for (uint32_t row_index = 0u; row_index < matrix->row_count; ++row_index) {
    uint32_t row_count =
        matrix->row_ptr[row_index + 1u] - matrix->row_ptr[row_index];

    if (row_count > max_count) {
      max_count = row_count;
    }
  }

  return max_count;
}

/*
 * Transposes the matrix into CSC arrays.
 * Returns the number of nonzero values stored.
 */
static uint32_t csr_transpose_to_csc(const struct CsrMatrix *matrix,
                                     uint32_t *column_ptr,
                                     uint32_t *row_indices, int64_t *values) {
  uint32_t cursor[CSR_COLUMN_COUNT + 1u];

  for (uint32_t column_index = 0u; column_index <= matrix->column_count;
       ++column_index) {
    column_ptr[column_index] = 0u;
  }

  uint32_t nonzero_count = matrix->row_ptr[matrix->row_count];

  for (uint32_t value_index = 0u; value_index < nonzero_count; ++value_index) {
    column_ptr[matrix->column_indices[value_index] + 1u] += 1u;
  }

  for (uint32_t column_index = 0u; column_index < matrix->column_count;
       ++column_index) {
    column_ptr[column_index + 1u] += column_ptr[column_index];
    cursor[column_index] = column_ptr[column_index];
  }

  for (uint32_t row_index = 0u; row_index < matrix->row_count; ++row_index) {
    uint32_t begin = matrix->row_ptr[row_index];
    uint32_t end = matrix->row_ptr[row_index + 1u];

    for (uint32_t value_index = begin; value_index < end; ++value_index) {
      uint32_t destination_index =
          cursor[matrix->column_indices[value_index]]++;

      row_indices[destination_index] = row_index;
      values[destination_index] = matrix->values[value_index];
    }
  }

  return nonzero_count;
}

/*
 * Returns the dot product of two rows, computed over the columns they share.
 */
static uint64_t csr_dot_rows(const struct CsrMatrix *matrix, uint32_t first_row,
                             uint32_t second_row) {
  uint32_t first_value_index = matrix->row_ptr[first_row];
  uint32_t first_end = matrix->row_ptr[first_row + 1u];
  uint32_t second_value_index = matrix->row_ptr[second_row];
  uint32_t second_end = matrix->row_ptr[second_row + 1u];
  int64_t dot = 0;

  while (first_value_index < first_end && second_value_index < second_end) {
    uint32_t first_column = matrix->column_indices[first_value_index];
    uint32_t second_column = matrix->column_indices[second_value_index];

    if (first_column < second_column) {
      ++first_value_index;
    } else if (second_column < first_column) {
      ++second_value_index;
    } else {
      dot += matrix->values[first_value_index] *
             matrix->values[second_value_index];
      ++first_value_index;
      ++second_value_index;
    }
  }

  return (uint64_t)dot;
}

/*
 * Multiplies each of the first nonzero_count values by factor in place.
 * Returns the sum of the scaled values.
 */
static uint64_t csr_scale_values(uint32_t nonzero_count, int64_t *values,
                                 int64_t factor) {
  uint64_t accumulator = 0u;

  for (uint32_t value_index = 0u; value_index < nonzero_count; ++value_index) {
    values[value_index] *= factor;
    accumulator += (uint64_t)values[value_index];
  }

  return accumulator;
}

/*
 * Runs every CSR operation on the same generated matrix.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  int64_t dense[CSR_ROW_COUNT * CSR_COLUMN_COUNT];

  for (uint32_t row_index = 0u; row_index < CSR_ROW_COUNT; ++row_index) {
    for (uint32_t column_index = 0u; column_index < CSR_COLUMN_COUNT;
         ++column_index) {
      uint32_t pattern_hash = (row_index * 5u + column_index * 9u + seed) % 7u;
      int64_t value =
          pattern_hash < 3u
              ? (int64_t)((row_index + column_index + seed) % 11u) - 5
              : 0;

      dense[(size_t)row_index * (size_t)CSR_COLUMN_COUNT +
            (size_t)column_index] = value;
    }
  }

  int64_t input_vector[CSR_COLUMN_COUNT];

  for (uint32_t column_index = 0u; column_index < CSR_COLUMN_COUNT;
       ++column_index) {
    input_vector[column_index] = (int64_t)((column_index * 3u + seed) % 9u) - 4;
  }

  uint32_t row_ptr[CSR_ROW_COUNT + 1u];
  uint32_t column_indices[CSR_MAX_NONZERO_COUNT];
  int64_t values[CSR_MAX_NONZERO_COUNT];
  uint32_t nonzero_count = csr_build_from_dense(
      dense, CSR_ROW_COUNT, CSR_COLUMN_COUNT, row_ptr, column_indices, values);
  struct CsrMatrix matrix;

  matrix.row_ptr = row_ptr;
  matrix.column_indices = column_indices;
  matrix.values = values;
  matrix.row_count = CSR_ROW_COUNT;
  matrix.column_count = CSR_COLUMN_COUNT;

  uint32_t probe_row = seed % CSR_ROW_COUNT;
  uint32_t neighbor_row = (probe_row + 1u) % CSR_ROW_COUNT;
  uint32_t probe_column = (seed * 3u) % CSR_COLUMN_COUNT;
  uint64_t accumulator = nonzero_count;

  accumulator += (uint64_t)csr_get_linear(&matrix, probe_row, probe_column);
  accumulator += (uint64_t)csr_get_binary(&matrix, probe_row, probe_column);
  accumulator += csr_row_nonzero_count(&matrix, probe_row);

  int64_t indexed_output[CSR_ROW_COUNT];

  accumulator += csr_spmv_indexed(&matrix, input_vector, indexed_output);

  int64_t unrolled_output[CSR_ROW_COUNT];

  accumulator +=
      csr_spmv_unrolled_by_two(&matrix, input_vector, unrolled_output);

  int64_t diagonal[CSR_ROW_COUNT];

  accumulator += csr_extract_diagonal(&matrix, diagonal);
  accumulator += csr_row_abs_sum(&matrix, probe_row);
  accumulator += csr_max_row_nonzero_count(&matrix);

  uint32_t column_ptr[CSR_COLUMN_COUNT + 1u];
  uint32_t csc_row_indices[CSR_MAX_NONZERO_COUNT];
  int64_t csc_values[CSR_MAX_NONZERO_COUNT];

  accumulator +=
      csr_transpose_to_csc(&matrix, column_ptr, csc_row_indices, csc_values);
  accumulator += csr_dot_rows(&matrix, probe_row, neighbor_row);
  accumulator += csr_scale_values(nonzero_count, values, CSR_SCALE_FACTOR);

  return (int)(accumulator & CSR_EXIT_CODE_MASK) + (argv[0][0] == 0);
}
