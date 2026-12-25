// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define BASE_DIMENSION 8u
#define BASE_ELEMENT_COUNT 64u
#define ODD_DIMENSION 5u
#define ODD_ELEMENT_COUNT 25u
#define TWO_BY_TWO_ELEMENT_COUNT 4u
#define QUADRANT_ELEMENT_COUNT 16u
#define MAXIMUM_PADDED_DIMENSION 8u
#define PADDED_ELEMENT_COUNT 64u
#define EXIT_CODE_MASK 0x7fu

/*
 * Adds two square matrices element by element.
 * Writes the sum to result_matrix.
 */
void strassen_matrix_add(const int32_t *left_matrix,
                         const int32_t *right_matrix, int32_t *result_matrix,
                         size_t dimension) {
  for (size_t i = 0; i < dimension * dimension; ++i) {
    result_matrix[i] = left_matrix[i] + right_matrix[i];
  }
}

/*
 * Subtracts the right square matrix from the left one element by element.
 * Writes the difference to result_matrix.
 */
void strassen_matrix_subtract(const int32_t *left_matrix,
                              const int32_t *right_matrix,
                              int32_t *result_matrix, size_t dimension) {
  for (size_t i = 0; i < dimension * dimension; ++i) {
    result_matrix[i] = left_matrix[i] - right_matrix[i];
  }
}

/*
 * Multiplies two 2x2 matrices with the naive eight-multiplication method.
 * Writes the product to result_matrix.
 */
void strassen_multiply_2x2_naive(const int32_t *left_matrix,
                                 const int32_t *right_matrix,
                                 int32_t *result_matrix) {
  result_matrix[0] =
      left_matrix[0] * right_matrix[0] + left_matrix[1] * right_matrix[2];
  result_matrix[1] =
      left_matrix[0] * right_matrix[1] + left_matrix[1] * right_matrix[3];
  result_matrix[2] =
      left_matrix[2] * right_matrix[0] + left_matrix[3] * right_matrix[2];
  result_matrix[3] =
      left_matrix[2] * right_matrix[1] + left_matrix[3] * right_matrix[3];
}

/*
 * Multiplies two 2x2 matrices with Strassen's seven-multiplication method.
 * Writes the product to result_matrix.
 */
void strassen_multiply_2x2(const int32_t *left_matrix,
                           const int32_t *right_matrix,
                           int32_t *result_matrix) {
  int32_t product_1 =
      (left_matrix[0] + left_matrix[3]) * (right_matrix[0] + right_matrix[3]);
  int32_t product_2 = (left_matrix[2] + left_matrix[3]) * right_matrix[0];
  int32_t product_3 = left_matrix[0] * (right_matrix[1] - right_matrix[3]);
  int32_t product_4 = left_matrix[3] * (right_matrix[2] - right_matrix[0]);
  int32_t product_5 = (left_matrix[0] + left_matrix[1]) * right_matrix[3];
  int32_t product_6 =
      (left_matrix[2] - left_matrix[0]) * (right_matrix[0] + right_matrix[1]);
  int32_t product_7 =
      (left_matrix[1] - left_matrix[3]) * (right_matrix[2] + right_matrix[3]);

  result_matrix[0] = product_1 + product_4 - product_5 + product_7;
  result_matrix[1] = product_3 + product_5;
  result_matrix[2] = product_2 + product_4;
  result_matrix[3] = product_1 - product_2 + product_3 + product_6;
}

/*
 * Multiplies two 2x2 matrices with the Winograd variant of Strassen's method.
 * Writes the product to result_matrix.
 */
void strassen_multiply_winograd_2x2(const int32_t *left_matrix,
                                    const int32_t *right_matrix,
                                    int32_t *result_matrix) {
  int32_t left_intermediate_1 = left_matrix[2] + left_matrix[3];
  int32_t left_intermediate_2 = left_intermediate_1 - left_matrix[0];
  int32_t left_intermediate_3 = left_matrix[0] - left_matrix[2];
  int32_t left_intermediate_4 = left_matrix[1] - left_intermediate_2;
  int32_t right_intermediate_1 = right_matrix[1] - right_matrix[0];
  int32_t right_intermediate_2 = right_matrix[3] - right_intermediate_1;
  int32_t right_intermediate_3 = right_matrix[3] - right_matrix[1];
  int32_t right_intermediate_4 = right_intermediate_2 - right_matrix[2];
  int32_t product_1 = left_matrix[0] * right_matrix[0];
  int32_t product_2 = left_matrix[1] * right_matrix[2];
  int32_t product_3 = left_intermediate_4 * right_matrix[3];
  int32_t product_4 = left_matrix[3] * right_intermediate_4;
  int32_t product_5 = left_intermediate_1 * right_intermediate_1;
  int32_t product_6 = left_intermediate_2 * right_intermediate_2;
  int32_t product_7 = left_intermediate_3 * right_intermediate_3;
  int32_t partial_sum_1 = product_1 + product_2;
  int32_t partial_sum_2 = product_1 + product_6;
  int32_t partial_sum_3 = partial_sum_2 + product_7;

  result_matrix[0] = partial_sum_1;
  result_matrix[1] = partial_sum_2 + product_5 + product_3;
  result_matrix[2] = partial_sum_3 - product_4;
  result_matrix[3] = partial_sum_3 + product_5;
}

/*
 * Copies one half-by-half quadrant of a square matrix into destination_matrix.
 * The quadrant starts at row_offset and column_offset.
 */
void strassen_split_quadrant(const int32_t *source_matrix, size_t dimension,
                             size_t row_offset, size_t column_offset,
                             int32_t *destination_matrix) {
  size_t half_dimension = dimension / 2u;

  for (size_t row_index = 0; row_index < half_dimension; ++row_index) {
    for (size_t column_index = 0; column_index < half_dimension;
         ++column_index) {
      destination_matrix[row_index * half_dimension + column_index] =
          source_matrix[(row_index + row_offset) * dimension +
                        (column_index + column_offset)];
    }
  }
}

/*
 * Writes a half-by-half quadrant into destination_matrix at row_offset and
 * column_offset. The quadrant is read from source_matrix.
 */
void strassen_join_quadrant(const int32_t *source_matrix,
                            int32_t *destination_matrix, size_t dimension,
                            size_t row_offset, size_t column_offset) {
  size_t half_dimension = dimension / 2u;

  for (size_t row_index = 0; row_index < half_dimension; ++row_index) {
    for (size_t column_index = 0; column_index < half_dimension;
         ++column_index) {
      destination_matrix[(row_index + row_offset) * dimension +
                         (column_index + column_offset)] =
          source_matrix[row_index * half_dimension + column_index];
    }
  }
}

/*
 * Multiplies two square matrices with the classic triple loop.
 * Writes the product to result_matrix.
 */
void strassen_multiply_base(const int32_t *left_matrix,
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
 * Multiplies two square matrices with Strassen's recursive seven-product
 * scheme. Writes the product to result_matrix.
 */
void strassen_multiply_recursive(const int32_t *left_matrix,
                                 const int32_t *right_matrix,
                                 int32_t *result_matrix, size_t dimension) {
  if (dimension <= 2u) {
    if (dimension == 2u) {
      strassen_multiply_2x2(left_matrix, right_matrix, result_matrix);
    } else if (dimension == 1u) {
      result_matrix[0] = left_matrix[0] * right_matrix[0];
    }

    return;
  }

  size_t half_dimension = dimension / 2u;

  int32_t a_top_left[QUADRANT_ELEMENT_COUNT];
  int32_t a_top_right[QUADRANT_ELEMENT_COUNT];
  int32_t a_bottom_left[QUADRANT_ELEMENT_COUNT];
  int32_t a_bottom_right[QUADRANT_ELEMENT_COUNT];
  int32_t b_top_left[QUADRANT_ELEMENT_COUNT];
  int32_t b_top_right[QUADRANT_ELEMENT_COUNT];
  int32_t b_bottom_left[QUADRANT_ELEMENT_COUNT];
  int32_t b_bottom_right[QUADRANT_ELEMENT_COUNT];

  strassen_split_quadrant(left_matrix, dimension, 0u, 0u, a_top_left);
  strassen_split_quadrant(left_matrix, dimension, 0u, half_dimension,
                          a_top_right);
  strassen_split_quadrant(left_matrix, dimension, half_dimension, 0u,
                          a_bottom_left);
  strassen_split_quadrant(left_matrix, dimension, half_dimension,
                          half_dimension, a_bottom_right);
  strassen_split_quadrant(right_matrix, dimension, 0u, 0u, b_top_left);
  strassen_split_quadrant(right_matrix, dimension, 0u, half_dimension,
                          b_top_right);
  strassen_split_quadrant(right_matrix, dimension, half_dimension, 0u,
                          b_bottom_left);
  strassen_split_quadrant(right_matrix, dimension, half_dimension,
                          half_dimension, b_bottom_right);

  int32_t left_operand[QUADRANT_ELEMENT_COUNT];
  int32_t right_operand[QUADRANT_ELEMENT_COUNT];
  int32_t product_1[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_add(a_top_left, a_bottom_right, left_operand, half_dimension);
  strassen_matrix_add(b_top_left, b_bottom_right, right_operand,
                      half_dimension);
  strassen_multiply_recursive(left_operand, right_operand, product_1,
                              half_dimension);

  int32_t product_2[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_add(a_bottom_left, a_bottom_right, left_operand,
                      half_dimension);
  strassen_multiply_recursive(left_operand, b_top_left, product_2,
                              half_dimension);

  int32_t product_3[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_subtract(b_top_right, b_bottom_right, right_operand,
                           half_dimension);
  strassen_multiply_recursive(a_top_left, right_operand, product_3,
                              half_dimension);

  int32_t product_4[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_subtract(b_bottom_left, b_top_left, right_operand,
                           half_dimension);
  strassen_multiply_recursive(a_bottom_right, right_operand, product_4,
                              half_dimension);

  int32_t product_5[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_add(a_top_left, a_top_right, left_operand, half_dimension);
  strassen_multiply_recursive(left_operand, b_bottom_right, product_5,
                              half_dimension);

  int32_t product_6[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_subtract(a_bottom_left, a_top_left, left_operand,
                           half_dimension);
  strassen_matrix_add(b_top_left, b_top_right, right_operand, half_dimension);
  strassen_multiply_recursive(left_operand, right_operand, product_6,
                              half_dimension);

  int32_t product_7[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_subtract(a_top_right, a_bottom_right, left_operand,
                           half_dimension);
  strassen_matrix_add(b_bottom_left, b_bottom_right, right_operand,
                      half_dimension);
  strassen_multiply_recursive(left_operand, right_operand, product_7,
                              half_dimension);

  int32_t result_top_left[QUADRANT_ELEMENT_COUNT];
  int32_t result_top_right[QUADRANT_ELEMENT_COUNT];
  int32_t result_bottom_left[QUADRANT_ELEMENT_COUNT];
  int32_t result_bottom_right[QUADRANT_ELEMENT_COUNT];

  strassen_matrix_add(product_1, product_4, left_operand, half_dimension);
  strassen_matrix_subtract(left_operand, product_5, right_operand,
                           half_dimension);
  strassen_matrix_add(right_operand, product_7, result_top_left,
                      half_dimension);
  strassen_matrix_add(product_3, product_5, result_top_right, half_dimension);
  strassen_matrix_add(product_2, product_4, result_bottom_left, half_dimension);
  strassen_matrix_subtract(product_1, product_2, left_operand, half_dimension);
  strassen_matrix_add(left_operand, product_3, right_operand, half_dimension);
  strassen_matrix_add(right_operand, product_6, result_bottom_right,
                      half_dimension);

  strassen_join_quadrant(result_top_left, result_matrix, dimension, 0u, 0u);
  strassen_join_quadrant(result_top_right, result_matrix, dimension, 0u,
                         half_dimension);
  strassen_join_quadrant(result_bottom_left, result_matrix, dimension,
                         half_dimension, 0u);
  strassen_join_quadrant(result_bottom_right, result_matrix, dimension,
                         half_dimension, half_dimension);
}

/*
 * Pads both matrices to a power of two, multiplies them recursively, then
 * copies the top-left part back. Writes the product to result_matrix.
 */
void strassen_pad_and_multiply(const int32_t *left_matrix,
                               const int32_t *right_matrix,
                               int32_t *result_matrix, size_t dimension) {
  size_t padded_dimension = 1u;

  while (padded_dimension < dimension &&
         padded_dimension < MAXIMUM_PADDED_DIMENSION) {
    padded_dimension <<= 1u;
  }

  int32_t padded_left[PADDED_ELEMENT_COUNT];
  int32_t padded_right[PADDED_ELEMENT_COUNT];
  int32_t padded_result[PADDED_ELEMENT_COUNT];

  for (size_t i = 0; i < padded_dimension * padded_dimension; ++i) {
    padded_left[i] = 0;
    padded_right[i] = 0;
  }

  for (size_t row_index = 0; row_index < dimension; ++row_index) {
    for (size_t column_index = 0; column_index < dimension; ++column_index) {
      padded_left[row_index * padded_dimension + column_index] =
          left_matrix[row_index * dimension + column_index];
      padded_right[row_index * padded_dimension + column_index] =
          right_matrix[row_index * dimension + column_index];
    }
  }

  strassen_multiply_recursive(padded_left, padded_right, padded_result,
                              padded_dimension);

  for (size_t row_index = 0; row_index < dimension; ++row_index) {
    for (size_t column_index = 0; column_index < dimension; ++column_index) {
      result_matrix[row_index * dimension + column_index] =
          padded_result[row_index * padded_dimension + column_index];
    }
  }
}

/*
 * Runs every Strassen variant on the same generated input.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int32_t seed = (int32_t)(argc & 0xf);
  int32_t left_matrix_8[BASE_ELEMENT_COUNT];
  int32_t right_matrix_8[BASE_ELEMENT_COUNT];

  for (size_t i = 0; i < BASE_ELEMENT_COUNT; ++i) {
    left_matrix_8[i] = (int32_t)((i * 3u + (size_t)seed) & 0x7u) - 3;
    right_matrix_8[i] = (int32_t)((i * 5u + (size_t)seed) & 0x7u) - 2;
  }

  int32_t left_matrix_5[ODD_ELEMENT_COUNT];
  int32_t right_matrix_5[ODD_ELEMENT_COUNT];

  for (size_t i = 0; i < ODD_ELEMENT_COUNT; ++i) {
    left_matrix_5[i] = left_matrix_8[i];
    right_matrix_5[i] = right_matrix_8[i];
  }

  int32_t result_naive_2x2[TWO_BY_TWO_ELEMENT_COUNT];
  int32_t result_strassen_2x2[TWO_BY_TWO_ELEMENT_COUNT];
  int32_t result_winograd_2x2[TWO_BY_TWO_ELEMENT_COUNT];

  strassen_multiply_2x2_naive(left_matrix_8, right_matrix_8, result_naive_2x2);
  strassen_multiply_2x2(left_matrix_8, right_matrix_8, result_strassen_2x2);
  strassen_multiply_winograd_2x2(left_matrix_8, right_matrix_8,
                                 result_winograd_2x2);

  int32_t result_base[BASE_ELEMENT_COUNT];
  int32_t result_recursive[BASE_ELEMENT_COUNT];

  strassen_multiply_base(left_matrix_8, right_matrix_8, result_base,
                         BASE_DIMENSION);
  strassen_multiply_recursive(left_matrix_8, right_matrix_8, result_recursive,
                              BASE_DIMENSION);

  int32_t result_padded[ODD_ELEMENT_COUNT];

  strassen_pad_and_multiply(left_matrix_5, right_matrix_5, result_padded,
                            ODD_DIMENSION);

  uint32_t checksum = (uint32_t)(argv[0][0] == 0);

  for (size_t i = 0; i < BASE_ELEMENT_COUNT; ++i) {
    checksum += (uint32_t)result_recursive[i] ^ (uint32_t)result_base[i];
  }

  for (size_t i = 0; i < ODD_ELEMENT_COUNT; ++i) {
    checksum += (uint32_t)result_padded[i];
  }

  for (size_t i = 0; i < TWO_BY_TWO_ELEMENT_COUNT; ++i) {
    checksum += (uint32_t)result_naive_2x2[i] +
                (uint32_t)result_strassen_2x2[i] +
                (uint32_t)result_winograd_2x2[i];
  }

  return (int)(checksum & EXIT_CODE_MASK);
}
