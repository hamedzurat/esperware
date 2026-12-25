// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define MATRIX_DIMENSION 8u
#define MATRIX_ELEMENT_COUNT 64u
#define BLOCK_TILE_SIZE 4u
#define RECTANGULAR_ROW_COUNT 4u
#define RECTANGULAR_INNER_DIMENSION 8u
#define RECTANGULAR_COLUMN_COUNT 4u
#define EXIT_CODE_MASK 0x7fu

/*
 * Multiplies two square matrices using i, j, k loop order.
 * Writes the product to result_matrix.
 */
void matrix_multiply_ijk(const int32_t *left_matrix,
                         const int32_t *right_matrix, int32_t *result_matrix,
                         size_t dimension) {
  for (size_t i = 0; i < dimension; ++i) {
    for (size_t j = 0; j < dimension; ++j) {
      int32_t sum = 0;

      for (size_t k = 0; k < dimension; ++k) {
        sum += left_matrix[i * dimension + k] * right_matrix[k * dimension + j];
      }

      result_matrix[i * dimension + j] = sum;
    }
  }
}

/*
 * Multiplies two square matrices using i, k, j loop order.
 * Writes the product to result_matrix.
 */
void matrix_multiply_ikj(const int32_t *left_matrix,
                         const int32_t *right_matrix, int32_t *result_matrix,
                         size_t dimension) {
  for (size_t i = 0; i < dimension * dimension; ++i) {
    result_matrix[i] = 0;
  }

  for (size_t i = 0; i < dimension; ++i) {
    for (size_t k = 0; k < dimension; ++k) {
      int32_t left_element = left_matrix[i * dimension + k];

      for (size_t j = 0; j < dimension; ++j) {
        result_matrix[i * dimension + j] +=
            left_element * right_matrix[k * dimension + j];
      }
    }
  }
}

/*
 * Multiplies two square matrices using j, k, i loop order.
 * Writes the product to result_matrix.
 */
void matrix_multiply_jki(const int32_t *left_matrix,
                         const int32_t *right_matrix, int32_t *result_matrix,
                         size_t dimension) {
  for (size_t i = 0; i < dimension * dimension; ++i) {
    result_matrix[i] = 0;
  }

  for (size_t j = 0; j < dimension; ++j) {
    for (size_t k = 0; k < dimension; ++k) {
      int32_t right_element = right_matrix[k * dimension + j];

      for (size_t i = 0; i < dimension; ++i) {
        result_matrix[i * dimension + j] +=
            left_matrix[i * dimension + k] * right_element;
      }
    }
  }
}

/*
 * Multiplies two square matrices using k, i, j loop order.
 * Writes the product to result_matrix.
 */
void matrix_multiply_kij(const int32_t *left_matrix,
                         const int32_t *right_matrix, int32_t *result_matrix,
                         size_t dimension) {
  for (size_t i = 0; i < dimension * dimension; ++i) {
    result_matrix[i] = 0;
  }

  for (size_t k = 0; k < dimension; ++k) {
    for (size_t i = 0; i < dimension; ++i) {
      int32_t left_element = left_matrix[i * dimension + k];

      for (size_t j = 0; j < dimension; ++j) {
        result_matrix[i * dimension + j] +=
            left_element * right_matrix[k * dimension + j];
      }
    }
  }
}

/*
 * Multiplies two square matrices after copying the right matrix in transposed
 * order. Writes the product to result_matrix.
 */
void matrix_multiply_transposed_right(const int32_t *left_matrix,
                                      const int32_t *right_matrix,
                                      int32_t *result_matrix,
                                      size_t dimension) {
  int32_t transposed_right[MATRIX_ELEMENT_COUNT];

  for (size_t row_index = 0; row_index < dimension; ++row_index) {
    for (size_t column_index = 0; column_index < dimension; ++column_index) {
      size_t right_index = row_index * dimension + column_index;

      transposed_right[column_index * dimension + row_index] =
          right_matrix[right_index];
    }
  }

  for (size_t i = 0; i < dimension; ++i) {
    for (size_t j = 0; j < dimension; ++j) {
      int32_t sum = 0;

      for (size_t k = 0; k < dimension; ++k) {
        sum += left_matrix[i * dimension + k] *
               transposed_right[j * dimension + k];
      }

      result_matrix[i * dimension + j] = sum;
    }
  }
}

/*
 * Multiplies two square matrices by walking the rows and columns with pointers.
 * Writes the product to result_matrix.
 */
void matrix_multiply_pointer_walk(const int32_t *left_matrix,
                                  const int32_t *right_matrix,
                                  int32_t *result_matrix, size_t dimension) {
  for (size_t i = 0; i < dimension; ++i) {
    const int32_t *left_row = left_matrix + i * dimension;
    int32_t *result_row = result_matrix + i * dimension;

    for (size_t j = 0; j < dimension; ++j) {
      const int32_t *left_pointer = left_row;
      const int32_t *right_pointer = right_matrix + j;
      const int32_t *row_end = left_row + dimension;
      int32_t sum = 0;

      while (left_pointer != row_end) {
        sum += *left_pointer++ * *right_pointer;
        right_pointer += dimension;
      }

      result_row[j] = sum;
    }
  }
}

/*
 * Multiplies two square matrices with the inner loop unrolled by four.
 * Writes the product to result_matrix.
 */
void matrix_multiply_unrolled_by_four(const int32_t *left_matrix,
                                      const int32_t *right_matrix,
                                      int32_t *result_matrix,
                                      size_t dimension) {
  for (size_t i = 0; i < dimension; ++i) {
    for (size_t j = 0; j < dimension; ++j) {
      int32_t sum = 0;
      size_t k = 0u;

      for (; k + 4u <= dimension; k += 4u) {
        sum += left_matrix[i * dimension + k] * right_matrix[k * dimension + j];
        sum += left_matrix[i * dimension + k + 1u] *
               right_matrix[(k + 1u) * dimension + j];
        sum += left_matrix[i * dimension + k + 2u] *
               right_matrix[(k + 2u) * dimension + j];
        sum += left_matrix[i * dimension + k + 3u] *
               right_matrix[(k + 3u) * dimension + j];
      }

      for (; k < dimension; ++k) {
        sum += left_matrix[i * dimension + k] * right_matrix[k * dimension + j];
      }

      result_matrix[i * dimension + j] = sum;
    }
  }
}

/*
 * Multiplies two square matrices one tile at a time.
 * Writes the product to result_matrix.
 */
void matrix_multiply_blocked_tile(const int32_t *left_matrix,
                                  const int32_t *right_matrix,
                                  int32_t *result_matrix, size_t dimension,
                                  size_t tile_size) {
  for (size_t i = 0; i < dimension * dimension; ++i) {
    result_matrix[i] = 0;
  }

  for (size_t block_row = 0; block_row < dimension; block_row += tile_size) {
    for (size_t block_inner = 0; block_inner < dimension;
         block_inner += tile_size) {
      for (size_t block_column = 0; block_column < dimension;
           block_column += tile_size) {
        size_t row_end = (block_row + tile_size < dimension)
                             ? block_row + tile_size
                             : dimension;
        size_t inner_end = (block_inner + tile_size < dimension)
                               ? block_inner + tile_size
                               : dimension;
        size_t column_end = (block_column + tile_size < dimension)
                                ? block_column + tile_size
                                : dimension;

        for (size_t i = block_row; i < row_end; ++i) {
          for (size_t k = block_inner; k < inner_end; ++k) {
            int32_t left_element = left_matrix[i * dimension + k];

            for (size_t j = block_column; j < column_end; ++j) {
              result_matrix[i * dimension + j] +=
                  left_element * right_matrix[k * dimension + j];
            }
          }
        }
      }
    }
  }
}

/*
 * Multiplies a row_count by inner_dimension matrix with an inner_dimension by
 * column_count matrix. Writes the product to result_matrix.
 */
void matrix_multiply_rectangular(const int32_t *left_matrix,
                                 const int32_t *right_matrix,
                                 int32_t *result_matrix, size_t row_count,
                                 size_t inner_dimension, size_t column_count) {
  for (size_t i = 0; i < row_count; ++i) {
    for (size_t j = 0; j < column_count; ++j) {
      int32_t sum = 0;

      for (size_t k = 0; k < inner_dimension; ++k) {
        sum += left_matrix[i * inner_dimension + k] *
               right_matrix[k * column_count + j];
      }

      result_matrix[i * column_count + j] = sum;
    }
  }
}

/*
 * Multiplies a matrix by a vector, one dot product per row.
 * Writes one value per row to result_vector.
 */
void matrix_multiply_vector_dot(const int32_t *matrix, const int32_t *vector,
                                int32_t *result_vector, size_t row_count,
                                size_t column_count) {
  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    int32_t sum = 0;
    const int32_t *row_pointer = matrix + row_index * column_count;

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      sum += row_pointer[column_index] * vector[column_index];
    }

    result_vector[row_index] = sum;
  }
}

/*
 * Builds the outer product of two vectors as a square matrix.
 * Writes the product to output_matrix.
 */
void matrix_multiply_outer_product(const int32_t *left_vector,
                                   const int32_t *right_vector,
                                   int32_t *output_matrix, size_t dimension) {
  for (size_t i = 0; i < dimension; ++i) {
    int32_t left_value = left_vector[i];

    for (size_t j = 0; j < dimension; ++j) {
      output_matrix[i * dimension + j] = left_value * right_vector[j];
    }
  }
}

/*
 * Multiplies a matrix by its own transpose, filling both halves of the
 * symmetric result. Writes the product to result_matrix.
 */
void matrix_multiply_gram_symmetric(const int32_t *matrix,
                                    int32_t *result_matrix, size_t dimension) {
  for (size_t i = 0; i < dimension; ++i) {
    for (size_t j = i; j < dimension; ++j) {
      int32_t sum = 0;

      for (size_t k = 0; k < dimension; ++k) {
        sum += matrix[i * dimension + k] * matrix[j * dimension + k];
      }

      result_matrix[i * dimension + j] = sum;
      result_matrix[j * dimension + i] = sum;
    }
  }
}

/*
 * Runs every matrix multiply variant on the same generated input.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  const size_t dimension = MATRIX_DIMENSION;
  int32_t seed = (int32_t)(argc & 0xf);
  int32_t left_matrix[MATRIX_ELEMENT_COUNT];
  int32_t right_matrix[MATRIX_ELEMENT_COUNT];
  int32_t accumulated_matrix[MATRIX_ELEMENT_COUNT];

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    left_matrix[i] = (int32_t)((i * 3u + (size_t)seed) & 0x7u) - 3;
    right_matrix[i] = (int32_t)((i * 5u + (size_t)seed) & 0x7u) - 2;
    accumulated_matrix[i] = 0;
  }

  int32_t input_vector[MATRIX_DIMENSION];
  int32_t output_vector[MATRIX_DIMENSION];

  for (size_t i = 0; i < dimension; ++i) {
    input_vector[i] = (int32_t)i - (seed & 0x3);
  }

  int32_t result_matrix[MATRIX_ELEMENT_COUNT];

  matrix_multiply_ijk(left_matrix, right_matrix, result_matrix, dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_ikj(left_matrix, right_matrix, result_matrix, dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_jki(left_matrix, right_matrix, result_matrix, dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_kij(left_matrix, right_matrix, result_matrix, dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_transposed_right(left_matrix, right_matrix, result_matrix,
                                   dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_pointer_walk(left_matrix, right_matrix, result_matrix,
                               dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_unrolled_by_four(left_matrix, right_matrix, result_matrix,
                                   dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_blocked_tile(left_matrix, right_matrix, result_matrix,
                               dimension, BLOCK_TILE_SIZE);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_rectangular(
      left_matrix, right_matrix, result_matrix, RECTANGULAR_ROW_COUNT,
      RECTANGULAR_INNER_DIMENSION, RECTANGULAR_COLUMN_COUNT);

  for (size_t i = 0; i < RECTANGULAR_ROW_COUNT * RECTANGULAR_COLUMN_COUNT;
       ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_vector_dot(left_matrix, input_vector, output_vector,
                             dimension, dimension);
  matrix_multiply_outer_product(input_vector, output_vector, result_matrix,
                                dimension);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    accumulated_matrix[i] += result_matrix[i];
  }

  matrix_multiply_gram_symmetric(left_matrix, result_matrix, dimension);

  uint32_t checksum = (uint32_t)(argv[0][0] == 0);

  for (size_t i = 0; i < MATRIX_ELEMENT_COUNT; ++i) {
    checksum += (uint32_t)accumulated_matrix[i] + (uint32_t)result_matrix[i];
  }

  return (int)(checksum & EXIT_CODE_MASK);
}
