// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define DIMENSION 4u
#define COLUMN_COUNT 4u
#define DIAGONAL_SCALE 4
#define SEED_MASK 0x7
#define SEED_STRIDE 64
#define COLUMN_OFFSET_STRIDE 32u
#define PARITY_MASK 0x1u
#define PASS_COUNT 2u
#define EXIT_CODE_MASK 0x7fu

static const int64_t GRAM_SCHMIDT_SCALE = 1024;

/*
 * Returns the integer square root of value, rounded down.
 */
uint64_t gram_isqrt_u64(uint64_t value) {
  uint64_t root = 0u;
  uint64_t bit = 1ull << 62u;

  while (bit > value) {
    bit >>= 2u;
  }

  while (bit != 0u) {
    if (value >= root + bit) {
      value -= root + bit;
      root = (root >> 1u) + bit;
    } else {
      root >>= 1u;
    }

    bit >>= 2u;
  }

  return root;
}

/*
 * Returns the fixed-point dot product of two vectors, reading both by index.
 */
int64_t gram_dot_index(const int64_t *first_vector,
                       const int64_t *second_vector, size_t dimension) {
  int64_t sum = 0;

  for (size_t i = 0; i < dimension; ++i) {
    sum += (first_vector[i] * second_vector[i]) / GRAM_SCHMIDT_SCALE;
  }

  return sum;
}

/*
 * Returns the fixed-point dot product of two vectors, walking both with
 * pointers.
 */
int64_t gram_dot_pointer(const int64_t *first_pointer,
                         const int64_t *second_pointer, size_t dimension) {
  int64_t sum = 0;
  const int64_t *end_pointer = first_pointer + dimension;

  while (first_pointer != end_pointer) {
    sum += (*first_pointer++ * *second_pointer++) / GRAM_SCHMIDT_SCALE;
  }

  return sum;
}

/*
 * Returns the fixed-point Euclidean norm of the vector.
 */
int64_t gram_norm_q(const int64_t *vector, size_t dimension) {
  uint64_t sum_of_squares = 0u;

  for (size_t i = 0; i < dimension; ++i) {
    uint64_t absolute_value =
        (uint64_t)((vector[i] < 0) ? -vector[i] : vector[i]);

    sum_of_squares += absolute_value * absolute_value;
  }

  return (int64_t)gram_isqrt_u64(sum_of_squares);
}

/*
 * Returns the fixed-point projection coefficient of v onto u.
 * Returns 0 if u has zero length.
 */
int64_t gram_proj_scalar(const int64_t *u, const int64_t *v, size_t dimension) {
  int64_t squared_norm_u = gram_dot_index(u, u, dimension);

  if (squared_norm_u == 0) {
    return 0;
  }

  return (gram_dot_index(u, v, dimension) * GRAM_SCHMIDT_SCALE) /
         squared_norm_u;
}

/*
 * Subtracts coefficient times u from v, in place.
 */
void gram_subtract_proj(int64_t *v, const int64_t *u, int64_t coefficient,
                        size_t dimension) {
  for (size_t i = 0; i < dimension; ++i) {
    v[i] -= (coefficient * u[i]) / GRAM_SCHMIDT_SCALE;
  }
}

/*
 * Scales the vector to unit length in place.
 * Returns the norm used, or 0 if the vector has zero length.
 */
int64_t gram_normalize_vec(int64_t *vector, size_t dimension) {
  int64_t norm = gram_norm_q(vector, dimension);

  if (norm == 0) {
    return 0;
  }

  for (size_t i = 0; i < dimension; ++i) {
    vector[i] = (vector[i] * GRAM_SCHMIDT_SCALE) / norm;
  }

  return norm;
}

/*
 * Orthonormalizes the input columns with classical Gram-Schmidt into q_cols.
 * Each column is projected against the original q columns before it.
 */
void gram_classical(const int64_t *input_columns, int64_t *q_columns,
                    size_t dimension, size_t column_count) {
  for (size_t j = 0; j < column_count; ++j) {
    const int64_t *input_column = input_columns + j * dimension;
    int64_t *output_column = q_columns + j * dimension;

    for (size_t element = 0; element < dimension; ++element) {
      output_column[element] = input_column[element];
    }

    for (size_t i = 0; i < j; ++i) {
      int64_t coefficient =
          gram_dot_pointer(q_columns + i * dimension, input_column, dimension);

      gram_subtract_proj(output_column, q_columns + i * dimension, coefficient,
                         dimension);
    }

    (void)gram_normalize_vec(output_column, dimension);
  }
}

/*
 * Orthonormalizes the input columns with modified Gram-Schmidt into q_cols.
 * Each column is projected against the updated q columns before it.
 */
void gram_modified(const int64_t *input_columns, int64_t *q_columns,
                   size_t dimension, size_t column_count) {
  for (size_t j = 0; j < column_count; ++j) {
    const int64_t *input_column = input_columns + j * dimension;
    int64_t *output_column = q_columns + j * dimension;

    for (size_t element = 0; element < dimension; ++element) {
      output_column[element] = input_column[element];
    }

    for (size_t i = 0; i < j; ++i) {
      int64_t coefficient =
          gram_dot_index(q_columns + i * dimension, output_column, dimension);

      gram_subtract_proj(output_column, q_columns + i * dimension, coefficient,
                         dimension);
    }

    (void)gram_normalize_vec(output_column, dimension);
  }
}

/*
 * Orthonormalizes the input columns with Gram-Schmidt, projecting twice per
 * column. Writes the result into q_cols.
 */
void gram_reorthogonalize(const int64_t *input_columns, int64_t *q_columns,
                          size_t dimension, size_t column_count) {
  for (size_t j = 0; j < column_count; ++j) {
    const int64_t *input_column = input_columns + j * dimension;
    int64_t *output_column = q_columns + j * dimension;

    for (size_t element = 0; element < dimension; ++element) {
      output_column[element] = input_column[element];
    }

    for (size_t pass = 0u; pass < PASS_COUNT; ++pass) {
      for (size_t i = 0; i < j; ++i) {
        int64_t coefficient =
            gram_dot_index(q_columns + i * dimension, output_column, dimension);

        gram_subtract_proj(output_column, q_columns + i * dimension,
                           coefficient, dimension);
      }
    }

    (void)gram_normalize_vec(output_column, dimension);
  }
}

/*
 * Factors the input columns into q_cols and the upper triangular r_matrix.
 * Writes the diagonal norms into r_matrix as well.
 */
void gram_qr_factor(const int64_t *input_columns, int64_t *q_columns,
                    int64_t *r_matrix, size_t dimension, size_t column_count) {
  for (size_t i = 0; i < column_count * column_count; ++i) {
    r_matrix[i] = 0;
  }

  for (size_t j = 0; j < column_count; ++j) {
    int64_t *output_column = q_columns + j * dimension;

    for (size_t element = 0; element < dimension; ++element) {
      output_column[element] = input_columns[j * dimension + element];
    }

    for (size_t i = 0; i < j; ++i) {
      int64_t r_value =
          gram_dot_index(q_columns + i * dimension, output_column, dimension);

      r_matrix[i * column_count + j] = r_value;
      gram_subtract_proj(output_column, q_columns + i * dimension, r_value,
                         dimension);
    }

    r_matrix[j * column_count + j] =
        gram_normalize_vec(output_column, dimension);
  }
}

/*
 * Returns the largest absolute dot product between two different q columns.
 * A value near 0 means the columns are orthogonal.
 */
int64_t gram_orthogonality_error(const int64_t *q_columns, size_t dimension,
                                 size_t column_count) {
  int64_t max_error = 0;

  for (size_t i = 0; i < column_count; ++i) {
    for (size_t j = i + 1u; j < column_count; ++j) {
      int64_t dot_product = gram_dot_index(
          q_columns + i * dimension, q_columns + j * dimension, dimension);
      int64_t absolute_dot = (dot_product < 0) ? -dot_product : dot_product;

      if (absolute_dot > max_error) {
        max_error = absolute_dot;
      }
    }
  }

  return max_error;
}

/*
 * Runs every Gram-Schmidt variant on a generated set of columns.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  const size_t dimension = DIMENSION;
  const size_t column_count = COLUMN_COUNT;
  int64_t input_columns[16];
  int64_t classical_q_columns[16];
  int64_t modified_q_columns[16];
  int64_t reorthogonalized_q_columns[16];
  int64_t qr_q_columns[16];
  int64_t r_matrix[16];
  int64_t seed = (int64_t)(argc & SEED_MASK);

  for (size_t j = 0; j < column_count; ++j) {
    for (size_t element = 0; element < dimension; ++element) {
      int64_t base_value = (j == element)
                               ? DIAGONAL_SCALE * GRAM_SCHMIDT_SCALE
                               : (int64_t)((j + element) & PARITY_MASK) *
                                     (GRAM_SCHMIDT_SCALE / 2);

      input_columns[j * dimension + element] =
          base_value + seed * SEED_STRIDE + (int64_t)(j * COLUMN_OFFSET_STRIDE);
    }
  }

  gram_classical(input_columns, classical_q_columns, dimension, column_count);
  gram_modified(input_columns, modified_q_columns, dimension, column_count);
  gram_reorthogonalize(input_columns, reorthogonalized_q_columns, dimension,
                       column_count);
  gram_qr_factor(input_columns, qr_q_columns, r_matrix, dimension,
                 column_count);

  int64_t projection =
      gram_proj_scalar(input_columns, input_columns + dimension, dimension);
  int64_t classical_error =
      gram_orthogonality_error(classical_q_columns, dimension, column_count);
  int64_t modified_error =
      gram_orthogonality_error(modified_q_columns, dimension, column_count);
  int64_t reorthogonalized_error = gram_orthogonality_error(
      reorthogonalized_q_columns, dimension, column_count);
  int64_t accumulated_value =
      projection + classical_error + modified_error + reorthogonalized_error;

  for (size_t i = 0; i < dimension * column_count; ++i) {
    accumulated_value += classical_q_columns[i] + modified_q_columns[i] +
                         reorthogonalized_q_columns[i] + qr_q_columns[i] +
                         r_matrix[i];
  }

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & EXIT_CODE_MASK);
}
