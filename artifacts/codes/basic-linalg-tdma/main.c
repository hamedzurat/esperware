// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

static const int64_t TDMA_SCALE = 1024;

#define SYSTEM_ELEMENT_COUNT 8u
#define OFF_DIAGONAL_ELEMENT_COUNT 7u
#define SCRATCH_ELEMENT_COUNT 16u
#define EXIT_CODE_MASK 0x7fu

/*
 * Solves a tridiagonal system in place with fixed-point Thomas elimination.
 * Returns 1 on success, or 0 if a zero pivot is found.
 */
int tdma_solve_in_place(const int64_t *lower_diagonal,
                        const int64_t *main_diagonal, int64_t *upper_diagonal,
                        int64_t *right_hand_side, size_t equation_count) {
  if (equation_count == 0u || main_diagonal[0] == 0) {
    return 0;
  }

  upper_diagonal[0] = (upper_diagonal[0] * TDMA_SCALE) / main_diagonal[0];
  right_hand_side[0] = (right_hand_side[0] * TDMA_SCALE) / main_diagonal[0];

  for (size_t i = 1u; i < equation_count; ++i) {
    int64_t denom = main_diagonal[i] -
                    (lower_diagonal[i] * upper_diagonal[i - 1u]) / TDMA_SCALE;

    if (denom == 0) {
      return 0;
    }

    if (i + 1u < equation_count) {
      upper_diagonal[i] = (upper_diagonal[i] * TDMA_SCALE) / denom;
    }

    int64_t reduced_rhs =
        right_hand_side[i] -
        (lower_diagonal[i] * right_hand_side[i - 1u]) / TDMA_SCALE;

    right_hand_side[i] = (reduced_rhs * TDMA_SCALE) / denom;
  }

  for (size_t reverse_index = equation_count - 1u; reverse_index > 0u;
       --reverse_index) {
    size_t i = reverse_index - 1u;

    right_hand_side[i] -=
        (upper_diagonal[i] * right_hand_side[i + 1u]) / TDMA_SCALE;
  }

  return 1;
}

/*
 * Solves a tridiagonal system using separate scratch buffers for the modified
 * coefficients. Returns 1 on success, or 0 if a zero pivot is found.
 */
int tdma_solve_split_buffers(const int64_t *lower_diagonal,
                             const int64_t *main_diagonal,
                             const int64_t *upper_diagonal,
                             const int64_t *right_hand_side,
                             int64_t *modified_sup, int64_t *modified_rhs,
                             int64_t *solution, size_t equation_count) {
  if (equation_count == 0u || main_diagonal[0] == 0) {
    return 0;
  }

  modified_sup[0] = (upper_diagonal[0] * TDMA_SCALE) / main_diagonal[0];
  modified_rhs[0] = (right_hand_side[0] * TDMA_SCALE) / main_diagonal[0];

  for (size_t i = 1u; i < equation_count; ++i) {
    int64_t denom = main_diagonal[i] -
                    (lower_diagonal[i] * modified_sup[i - 1u]) / TDMA_SCALE;

    if (denom == 0) {
      return 0;
    }

    modified_sup[i] = (i + 1u < equation_count)
                          ? (upper_diagonal[i] * TDMA_SCALE) / denom
                          : 0;

    int64_t reduced_rhs =
        right_hand_side[i] -
        (lower_diagonal[i] * modified_rhs[i - 1u]) / TDMA_SCALE;

    modified_rhs[i] = (reduced_rhs * TDMA_SCALE) / denom;
  }

  solution[equation_count - 1u] = modified_rhs[equation_count - 1u];

  for (size_t reverse_index = equation_count - 1u; reverse_index > 0u;
       --reverse_index) {
    size_t i = reverse_index - 1u;

    solution[i] =
        modified_rhs[i] - (modified_sup[i] * solution[i + 1u]) / TDMA_SCALE;
  }

  return 1;
}

/*
 * Solves a tridiagonal system by walking the diagonals with pointers.
 * Returns 1 on success, or 0 if a zero pivot is found.
 */
int tdma_solve_pointer_walk(const int64_t *lower_diagonal,
                            const int64_t *main_diagonal,
                            int64_t *upper_diagonal, int64_t *right_hand_side,
                            size_t equation_count) {
  if (equation_count == 0u || *main_diagonal == 0) {
    return 0;
  }

  *upper_diagonal = (*upper_diagonal * TDMA_SCALE) / *main_diagonal;
  *right_hand_side = (*right_hand_side * TDMA_SCALE) / *main_diagonal;

  const int64_t *lower_pointer = lower_diagonal + 1;
  const int64_t *main_pointer = main_diagonal + 1;
  int64_t *upper_pointer = upper_diagonal + 1;
  int64_t *rhs_pointer = right_hand_side + 1;
  const int64_t *main_end = main_diagonal + equation_count;

  while (main_pointer != main_end) {
    int64_t denom =
        *main_pointer - (*lower_pointer * upper_pointer[-1]) / TDMA_SCALE;

    if (denom == 0) {
      return 0;
    }

    if (main_pointer + 1 != main_end) {
      *upper_pointer = (*upper_pointer * TDMA_SCALE) / denom;
    }

    int64_t reduced_rhs =
        *rhs_pointer - (*lower_pointer * rhs_pointer[-1]) / TDMA_SCALE;

    *rhs_pointer = (reduced_rhs * TDMA_SCALE) / denom;
    ++lower_pointer;
    ++main_pointer;
    ++upper_pointer;
    ++rhs_pointer;
  }

  for (int64_t *rhs_cursor = right_hand_side + equation_count - 1u,
               *upper_cursor = upper_diagonal + equation_count - 2u;
       rhs_cursor != right_hand_side; --rhs_cursor, --upper_cursor) {
    rhs_cursor[-1] -= (*upper_cursor * *rhs_cursor) / TDMA_SCALE;
  }

  return 1;
}

/*
 * Solves a tridiagonal system with the back substitution unrolled by two.
 * Returns 1 on success, or 0 if a zero pivot is found.
 */
int tdma_solve_unrolled_back(const int64_t *lower_diagonal,
                             const int64_t *main_diagonal,
                             const int64_t *upper_diagonal,
                             const int64_t *right_hand_side, int64_t *solution,
                             size_t equation_count) {
  int64_t modified_sup[SCRATCH_ELEMENT_COUNT];
  int64_t modified_rhs[SCRATCH_ELEMENT_COUNT];

  if (!tdma_solve_split_buffers(lower_diagonal, main_diagonal, upper_diagonal,
                                right_hand_side, modified_sup, modified_rhs,
                                solution, equation_count)) {
    return 0;
  }

  solution[equation_count - 1u] = modified_rhs[equation_count - 1u];

  size_t i = equation_count - 1u;

  while (i >= 2u) {
    solution[i - 1u] = modified_rhs[i - 1u] -
                       (modified_sup[i - 1u] * solution[i]) / TDMA_SCALE;
    solution[i - 2u] = modified_rhs[i - 2u] -
                       (modified_sup[i - 2u] * solution[i - 1u]) / TDMA_SCALE;
    i -= 2u;
  }

  if (i == 1u) {
    solution[0] =
        modified_rhs[0] - (modified_sup[0] * solution[1]) / TDMA_SCALE;
  }

  return 1;
}

/*
 * Solves a tridiagonal system whose diagonals are all constant.
 * Returns 1 on success, or 0 if a zero pivot is found.
 */
int tdma_solve_constant_diagonal(int64_t lower_value, int64_t diagonal_value,
                                 int64_t upper_value,
                                 const int64_t *right_hand_side,
                                 int64_t *solution, size_t equation_count) {
  int64_t modified_sup[SCRATCH_ELEMENT_COUNT];
  int64_t modified_rhs[SCRATCH_ELEMENT_COUNT];

  if (equation_count == 0u || diagonal_value == 0) {
    return 0;
  }

  modified_sup[0] = (upper_value * TDMA_SCALE) / diagonal_value;
  modified_rhs[0] = (right_hand_side[0] * TDMA_SCALE) / diagonal_value;

  for (size_t i = 1u; i < equation_count; ++i) {
    int64_t denom =
        diagonal_value - (lower_value * modified_sup[i - 1u]) / TDMA_SCALE;

    if (denom == 0) {
      return 0;
    }

    modified_sup[i] =
        (i + 1u < equation_count) ? (upper_value * TDMA_SCALE) / denom : 0;

    int64_t reduced_rhs =
        right_hand_side[i] - (lower_value * modified_rhs[i - 1u]) / TDMA_SCALE;

    modified_rhs[i] = (reduced_rhs * TDMA_SCALE) / denom;
  }

  solution[equation_count - 1u] = modified_rhs[equation_count - 1u];

  for (size_t reverse_index = equation_count - 1u; reverse_index > 0u;
       --reverse_index) {
    solution[reverse_index - 1u] =
        modified_rhs[reverse_index - 1u] -
        (modified_sup[reverse_index - 1u] * solution[reverse_index]) /
            TDMA_SCALE;
  }

  return 1;
}

/*
 * Solves a symmetric positive definite tridiagonal system given its
 * off-diagonal. Returns 1 on success, or 0 if a zero pivot is found.
 */
int tdma_solve_symmetric_positive_definite(const int64_t *main_diagonal,
                                           const int64_t *off_diagonal,
                                           const int64_t *right_hand_side,
                                           int64_t *solution,
                                           size_t equation_count) {
  int64_t lower_diagonal[SCRATCH_ELEMENT_COUNT];
  int64_t upper_diagonal[SCRATCH_ELEMENT_COUNT];
  int64_t modified_sup[SCRATCH_ELEMENT_COUNT];
  int64_t modified_rhs[SCRATCH_ELEMENT_COUNT];

  lower_diagonal[0] = 0;

  for (size_t i = 0; i + 1u < equation_count; ++i) {
    lower_diagonal[i + 1u] = off_diagonal[i];
    upper_diagonal[i] = off_diagonal[i];
  }

  upper_diagonal[equation_count - 1u] = 0;

  return tdma_solve_split_buffers(lower_diagonal, main_diagonal, upper_diagonal,
                                  right_hand_side, modified_sup, modified_rhs,
                                  solution, equation_count);
}

/*
 * Checks whether each row's diagonal is at least the sum of its off-diagonal
 * magnitudes. Returns 1 if the matrix is diagonally dominant, otherwise 0.
 */
int tdma_is_diagonally_dominant(const int64_t *lower_diagonal,
                                const int64_t *main_diagonal,
                                const int64_t *upper_diagonal,
                                size_t equation_count) {
  for (size_t i = 0; i < equation_count; ++i) {
    int64_t diagonal_magnitude =
        (main_diagonal[i] < 0) ? -main_diagonal[i] : main_diagonal[i];
    int64_t lower_magnitude =
        (i > 0u)
            ? ((lower_diagonal[i] < 0) ? -lower_diagonal[i] : lower_diagonal[i])
            : 0;
    int64_t upper_magnitude =
        (i + 1u < equation_count)
            ? ((upper_diagonal[i] < 0) ? -upper_diagonal[i] : upper_diagonal[i])
            : 0;

    if (diagonal_magnitude < lower_magnitude + upper_magnitude) {
      return 0;
    }
  }

  return 1;
}

/*
 * Solves a tridiagonal system only if it is diagonally dominant.
 * Returns 1 on success, or 0 if the system is not dominant or a zero pivot is
 * found.
 */
int tdma_solve_guarded(const int64_t *lower_diagonal,
                       const int64_t *main_diagonal,
                       const int64_t *upper_diagonal,
                       const int64_t *right_hand_side, int64_t *solution,
                       size_t equation_count) {
  if (!tdma_is_diagonally_dominant(lower_diagonal, main_diagonal,
                                   upper_diagonal, equation_count)) {
    return 0;
  }

  int64_t modified_sup[SCRATCH_ELEMENT_COUNT];
  int64_t modified_rhs[SCRATCH_ELEMENT_COUNT];

  return tdma_solve_split_buffers(lower_diagonal, main_diagonal, upper_diagonal,
                                  right_hand_side, modified_sup, modified_rhs,
                                  solution, equation_count);
}

/*
 * Solves a cyclic tridiagonal system with the Sherman-Morrison correction.
 * Returns 1 on success, or 0 if a zero pivot or zero denominator is found.
 */
int tdma_solve_cyclic_sherman(const int64_t *lower_diagonal,
                              const int64_t *main_diagonal,
                              const int64_t *upper_diagonal,
                              const int64_t *right_hand_side, int64_t alpha,
                              int64_t beta, int64_t *solution,
                              size_t equation_count) {
  if (equation_count < 3u || main_diagonal[0] == 0) {
    return 0;
  }

  int64_t modified_diagonal[SCRATCH_ELEMENT_COUNT];
  int64_t correction_vector[SCRATCH_ELEMENT_COUNT];
  int64_t solution_base[SCRATCH_ELEMENT_COUNT];
  int64_t solution_correction[SCRATCH_ELEMENT_COUNT];
  int64_t modified_sup[SCRATCH_ELEMENT_COUNT];
  int64_t modified_rhs[SCRATCH_ELEMENT_COUNT];
  int64_t gamma = -main_diagonal[0];

  for (size_t i = 0; i < equation_count; ++i) {
    modified_diagonal[i] = main_diagonal[i];
    correction_vector[i] = 0;
  }

  modified_diagonal[0] -= gamma;
  modified_diagonal[equation_count - 1u] -= (alpha * beta) / gamma;
  correction_vector[0] = gamma;
  correction_vector[equation_count - 1u] = alpha;

  if (!tdma_solve_split_buffers(lower_diagonal, modified_diagonal,
                                upper_diagonal, right_hand_side, modified_sup,
                                modified_rhs, solution_base, equation_count)) {
    return 0;
  }

  if (!tdma_solve_split_buffers(
          lower_diagonal, modified_diagonal, upper_diagonal, correction_vector,
          modified_sup, modified_rhs, solution_correction, equation_count)) {
    return 0;
  }

  int64_t numerator =
      solution_base[0] + (beta * solution_base[equation_count - 1u]) / gamma;
  int64_t denominator =
      TDMA_SCALE + solution_correction[0] +
      (beta * solution_correction[equation_count - 1u]) / gamma;

  if (denominator == 0) {
    return 0;
  }

  int64_t factor = (numerator * TDMA_SCALE) / denominator;

  for (size_t i = 0; i < equation_count; ++i) {
    solution[i] =
        solution_base[i] - (factor * solution_correction[i]) / TDMA_SCALE;
  }

  return 1;
}

/*
 * Multiplies the tridiagonal matrix by a vector.
 * Writes the product to result_vector.
 */
void tdma_matrix_vector_product(const int64_t *lower_diagonal,
                                const int64_t *main_diagonal,
                                const int64_t *upper_diagonal,
                                const int64_t *vector, int64_t *result_vector,
                                size_t equation_count) {
  for (size_t i = 0; i < equation_count; ++i) {
    int64_t sum = (main_diagonal[i] * vector[i]) / TDMA_SCALE;

    if (i > 0u) {
      sum += (lower_diagonal[i] * vector[i - 1u]) / TDMA_SCALE;
    }

    if (i + 1u < equation_count) {
      sum += (upper_diagonal[i] * vector[i + 1u]) / TDMA_SCALE;
    }

    result_vector[i] = sum;
  }
}

/*
 * Measures how far the solution is from the right-hand side, as a sum of
 * absolute differences. Returns the absolute sum of the residual.
 */
int64_t tdma_residual_absolute_sum(const int64_t *lower_diagonal,
                                   const int64_t *main_diagonal,
                                   const int64_t *upper_diagonal,
                                   const int64_t *right_hand_side,
                                   const int64_t *solution,
                                   size_t equation_count) {
  int64_t matrix_product[SCRATCH_ELEMENT_COUNT];

  tdma_matrix_vector_product(lower_diagonal, main_diagonal, upper_diagonal,
                             solution, matrix_product, equation_count);

  int64_t absolute_sum = 0;

  for (size_t i = 0; i < equation_count; ++i) {
    int64_t difference = right_hand_side[i] - matrix_product[i];

    absolute_sum += (difference < 0) ? -difference : difference;
  }

  return absolute_sum;
}

/*
 * Runs every tridiagonal solver variant on the same generated system.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  const size_t equation_count = SYSTEM_ELEMENT_COUNT;
  int64_t seed = (int64_t)(argc & 0x7);
  int64_t lower_diagonal[SYSTEM_ELEMENT_COUNT];
  int64_t main_diagonal[SYSTEM_ELEMENT_COUNT];
  int64_t upper_diagonal[SYSTEM_ELEMENT_COUNT];
  int64_t upper_diagonal_in_place[SYSTEM_ELEMENT_COUNT];
  int64_t upper_diagonal_pointer[SYSTEM_ELEMENT_COUNT];
  int64_t off_diagonal[OFF_DIAGONAL_ELEMENT_COUNT];
  int64_t right_hand_side[SYSTEM_ELEMENT_COUNT];
  int64_t right_hand_side_in_place[SYSTEM_ELEMENT_COUNT];
  int64_t right_hand_side_pointer[SYSTEM_ELEMENT_COUNT];

  for (size_t i = 0; i < equation_count; ++i) {
    lower_diagonal[i] = (i == 0u) ? 0 : -TDMA_SCALE;
    main_diagonal[i] = (5 + (seed & 0x3)) * TDMA_SCALE;
    upper_diagonal[i] = (i + 1u < equation_count) ? -TDMA_SCALE : 0;
    upper_diagonal_in_place[i] = upper_diagonal[i];
    upper_diagonal_pointer[i] = upper_diagonal[i];

    if (i + 1u < equation_count) {
      off_diagonal[i] = -TDMA_SCALE;
    }

    right_hand_side[i] = (int64_t)(i + 1u) * TDMA_SCALE + seed * 32;
    right_hand_side_in_place[i] = right_hand_side[i];
    right_hand_side_pointer[i] = right_hand_side[i];
  }

  int success_count = tdma_solve_in_place(
      lower_diagonal, main_diagonal, upper_diagonal_in_place,
      right_hand_side_in_place, equation_count);

  int64_t solution_split_buffers[SYSTEM_ELEMENT_COUNT];
  int64_t modified_sup[SYSTEM_ELEMENT_COUNT];
  int64_t modified_rhs[SYSTEM_ELEMENT_COUNT];

  success_count += tdma_solve_split_buffers(
      lower_diagonal, main_diagonal, upper_diagonal, right_hand_side,
      modified_sup, modified_rhs, solution_split_buffers, equation_count);
  success_count += tdma_solve_pointer_walk(
      lower_diagonal, main_diagonal, upper_diagonal_pointer,
      right_hand_side_pointer, equation_count);

  int64_t solution_unrolled_back[SYSTEM_ELEMENT_COUNT];

  success_count += tdma_solve_unrolled_back(
      lower_diagonal, main_diagonal, upper_diagonal, right_hand_side,
      solution_unrolled_back, equation_count);

  int64_t solution_constant_diagonal[SYSTEM_ELEMENT_COUNT];

  success_count += tdma_solve_constant_diagonal(
      -TDMA_SCALE, main_diagonal[0], -TDMA_SCALE, right_hand_side,
      solution_constant_diagonal, equation_count);

  int64_t solution_symmetric[SYSTEM_ELEMENT_COUNT];

  success_count += tdma_solve_symmetric_positive_definite(
      main_diagonal, off_diagonal, right_hand_side, solution_symmetric,
      equation_count);

  int64_t solution_guarded[SYSTEM_ELEMENT_COUNT];

  success_count +=
      tdma_solve_guarded(lower_diagonal, main_diagonal, upper_diagonal,
                         right_hand_side, solution_guarded, equation_count);

  int64_t solution_cyclic[SYSTEM_ELEMENT_COUNT];

  success_count += tdma_solve_cyclic_sherman(
      lower_diagonal, main_diagonal, upper_diagonal, right_hand_side, -512,
      -512, solution_cyclic, equation_count);

  int64_t accumulator =
      success_count +
      tdma_residual_absolute_sum(lower_diagonal, main_diagonal, upper_diagonal,
                                 right_hand_side, solution_split_buffers,
                                 equation_count);

  for (size_t i = 0; i < equation_count; ++i) {
    accumulator += right_hand_side_in_place[i] + right_hand_side_pointer[i] +
                   solution_split_buffers[i] + solution_unrolled_back[i] +
                   solution_constant_diagonal[i] + solution_symmetric[i] +
                   solution_guarded[i] + solution_cyclic[i];
  }

  uint64_t mixed_checksum = (uint64_t)accumulator ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_checksum & EXIT_CODE_MASK);
}
