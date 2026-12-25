// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define SYSTEM_SIZE 6u
#define ITERATION_COUNT 4u
#define MAX_ITERATIONS 8u
#define SOR_OMEGA 1152
#define TOLERANCE 16
#define SEED_MASK 0x7
#define RHS_SEED_STRIDE 48
#define PARITY_MASK 0x1u
#define EXIT_CODE_MASK 0x7fu

static const int64_t GAUSS_SEIDEL_SCALE = 1024;

/*
 * Performs one forward Gauss-Seidel sweep, updating x in place.
 * Each unknown uses the newest values of the unknowns before it.
 */
void gauss_seidel_step_forward(const int64_t *matrix, const int64_t *rhs,
                               int64_t *x, size_t size) {
  for (size_t i = 0; i < size; ++i) {
    int64_t sum = rhs[i];
    const int64_t *row_pointer = matrix + i * size;

    for (size_t j = 0; j < size; ++j) {
      if (j != i) {
        sum -= (row_pointer[j] * x[j]) / GAUSS_SEIDEL_SCALE;
      }
    }

    x[i] =
        (row_pointer[i] == 0) ? 0 : (sum * GAUSS_SEIDEL_SCALE) / row_pointer[i];
  }
}

/*
 * Performs one backward Gauss-Seidel sweep, updating x in place.
 * Unknowns are updated from the last to the first.
 */
void gauss_seidel_step_backward(const int64_t *matrix, const int64_t *rhs,
                                int64_t *x, size_t size) {
  for (size_t index = size; index > 0u; --index) {
    size_t i = index - 1u;
    int64_t sum = rhs[i];
    const int64_t *row_pointer = matrix + i * size;

    for (size_t j = 0; j < size; ++j) {
      if (j != i) {
        sum -= (row_pointer[j] * x[j]) / GAUSS_SEIDEL_SCALE;
      }
    }

    x[i] =
        (row_pointer[i] == 0) ? 0 : (sum * GAUSS_SEIDEL_SCALE) / row_pointer[i];
  }
}

/*
 * Performs a forward sweep followed by a backward sweep.
 * Updates x in place.
 */
void gauss_seidel_step_symmetric(const int64_t *matrix, const int64_t *rhs,
                                 int64_t *x, size_t size) {
  gauss_seidel_step_forward(matrix, rhs, x, size);
  gauss_seidel_step_backward(matrix, rhs, x, size);
}

/*
 * Performs one Gauss-Seidel sweep, summing the lower and upper parts in
 * separate loops. Updates x in place.
 */
void gauss_seidel_step_split_triangles(const int64_t *matrix,
                                       const int64_t *rhs, int64_t *x,
                                       size_t size) {
  for (size_t i = 0; i < size; ++i) {
    const int64_t *row_pointer = matrix + i * size;
    int64_t sum = rhs[i];

    for (size_t j = 0; j < i; ++j) {
      sum -= (row_pointer[j] * x[j]) / GAUSS_SEIDEL_SCALE;
    }

    for (size_t j = i + 1u; j < size; ++j) {
      sum -= (row_pointer[j] * x[j]) / GAUSS_SEIDEL_SCALE;
    }

    x[i] =
        (row_pointer[i] == 0) ? 0 : (sum * GAUSS_SEIDEL_SCALE) / row_pointer[i];
  }
}

/*
 * Performs one Gauss-Seidel sweep by walking each row and the solution with
 * pointers. Updates x in place.
 */
void gauss_seidel_step_pointer_walk(const int64_t *matrix, const int64_t *rhs,
                                    int64_t *x, size_t size) {
  const int64_t *row_pointer = matrix;

  for (size_t i = 0; i < size; ++i, row_pointer += size) {
    int64_t sum = rhs[i];
    const int64_t *coefficient_pointer = row_pointer;
    const int64_t *diagonal_pointer = row_pointer + i;
    const int64_t *solution_pointer = x;

    while (coefficient_pointer != diagonal_pointer) {
      sum -=
          (*coefficient_pointer++ * *solution_pointer++) / GAUSS_SEIDEL_SCALE;
    }

    coefficient_pointer += 1;
    solution_pointer += 1;

    const int64_t *row_end_pointer = row_pointer + size;

    while (coefficient_pointer != row_end_pointer) {
      sum -=
          (*coefficient_pointer++ * *solution_pointer++) / GAUSS_SEIDEL_SCALE;
    }

    x[i] = (*diagonal_pointer == 0)
               ? 0
               : (sum * GAUSS_SEIDEL_SCALE) / *diagonal_pointer;
  }
}

/*
 * Performs one successive over-relaxation sweep with relaxation factor omega,
 * updating x in place. Omega is in Q10 fixed-point form.
 */
void gauss_seidel_step_sor(const int64_t *matrix, const int64_t *rhs,
                           int64_t *x, size_t size, int64_t omega) {
  int64_t one_minus_omega = GAUSS_SEIDEL_SCALE - omega;

  for (size_t i = 0; i < size; ++i) {
    const int64_t *row_pointer = matrix + i * size;
    int64_t sum = rhs[i];

    for (size_t j = 0; j < size; ++j) {
      if (j != i) {
        sum -= (row_pointer[j] * x[j]) / GAUSS_SEIDEL_SCALE;
      }
    }

    int64_t gauss_seidel_value =
        (row_pointer[i] == 0) ? 0 : (sum * GAUSS_SEIDEL_SCALE) / row_pointer[i];

    x[i] = (one_minus_omega * x[i] + omega * gauss_seidel_value) /
           GAUSS_SEIDEL_SCALE;
  }
}

/*
 * Performs one red-black Gauss-Seidel sweep, updating the even rows first and
 * then the odd rows. Updates x in place.
 */
void gauss_seidel_step_red_black(const int64_t *matrix, const int64_t *rhs,
                                 int64_t *x, size_t size) {
  for (size_t color = 0u; color < 2u; ++color) {
    for (size_t i = color; i < size; i += 2u) {
      const int64_t *row_pointer = matrix + i * size;
      int64_t sum = rhs[i];

      for (size_t j = 0; j < size; ++j) {
        if (j != i) {
          sum -= (row_pointer[j] * x[j]) / GAUSS_SEIDEL_SCALE;
        }
      }

      x[i] = (row_pointer[i] == 0)
                 ? 0
                 : (sum * GAUSS_SEIDEL_SCALE) / row_pointer[i];
    }
  }
}

/*
 * Performs one Jacobi sweep that reads from x_in and writes to x_out.
 * The two arrays must not overlap.
 */
void gauss_seidel_step_jacobi_compare(const int64_t *matrix, const int64_t *rhs,
                                      const int64_t *x_in, int64_t *x_out,
                                      size_t size) {
  for (size_t i = 0; i < size; ++i) {
    const int64_t *row_pointer = matrix + i * size;
    int64_t sum = rhs[i];

    for (size_t j = 0; j < size; ++j) {
      if (j != i) {
        sum -= (row_pointer[j] * x_in[j]) / GAUSS_SEIDEL_SCALE;
      }
    }

    x_out[i] =
        (row_pointer[i] == 0) ? 0 : (sum * GAUSS_SEIDEL_SCALE) / row_pointer[i];
  }
}

/*
 * Computes the sum of the absolute residuals of Ax = b.
 * Returns the L1 norm of the residual.
 */
int64_t gauss_seidel_residual_l1(const int64_t *matrix, const int64_t *rhs,
                                 const int64_t *x, size_t size) {
  int64_t norm = 0;

  for (size_t i = 0; i < size; ++i) {
    int64_t row_dot_x = 0;

    for (size_t j = 0; j < size; ++j) {
      row_dot_x += (matrix[i * size + j] * x[j]) / GAUSS_SEIDEL_SCALE;
    }

    int64_t residual = rhs[i] - row_dot_x;

    norm += (residual < 0) ? -residual : residual;
  }

  return norm;
}

/*
 * Computes the largest absolute residual of Ax = b.
 * Returns the L-infinity norm of the residual.
 */
int64_t gauss_seidel_residual_linf(const int64_t *matrix, const int64_t *rhs,
                                   const int64_t *x, size_t size) {
  int64_t largest_residual = 0;

  for (size_t i = 0; i < size; ++i) {
    int64_t row_dot_x = 0;

    for (size_t j = 0; j < size; ++j) {
      row_dot_x += (matrix[i * size + j] * x[j]) / GAUSS_SEIDEL_SCALE;
    }

    int64_t residual = rhs[i] - row_dot_x;
    int64_t absolute_residual = (residual < 0) ? -residual : residual;

    if (absolute_residual > largest_residual) {
      largest_residual = absolute_residual;
    }
  }

  return largest_residual;
}

/*
 * Repeats forward sweeps until the residual is within tolerance or
 * max_iterations is reached. Returns the number of sweeps made.
 */
size_t gauss_seidel_solve_tolerance(const int64_t *matrix, const int64_t *rhs,
                                    int64_t *x, size_t size,
                                    size_t max_iterations, int64_t tolerance) {
  for (size_t iteration = 0; iteration < max_iterations; ++iteration) {
    gauss_seidel_step_forward(matrix, rhs, x, size);

    if (gauss_seidel_residual_linf(matrix, rhs, x, size) <= tolerance) {
      return iteration + 1u;
    }
  }

  return max_iterations;
}

/*
 * Runs every Gauss-Seidel variant on a generated system.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int64_t matrix[36];
  int64_t right_hand_side[6];
  int64_t forward_solution[6];
  int64_t backward_solution[6];
  int64_t symmetric_solution[6];
  int64_t split_solution[6];
  int64_t pointer_solution[6];
  int64_t sor_solution[6];
  int64_t red_black_solution[6];
  int64_t jacobi_solution[6];
  int64_t tolerance_solution[6];
  int64_t seed = (int64_t)(argc & SEED_MASK);

  for (size_t row = 0; row < SYSTEM_SIZE; ++row) {
    for (size_t column = 0; column < SYSTEM_SIZE; ++column) {
      if (row == column) {
        matrix[row * SYSTEM_SIZE + column] = (10 + seed) * GAUSS_SEIDEL_SCALE;
      } else if (row + 1u == column || column + 1u == row) {
        matrix[row * SYSTEM_SIZE + column] = -GAUSS_SEIDEL_SCALE;
      } else {
        matrix[row * SYSTEM_SIZE + column] =
            (int64_t)((row + column) & PARITY_MASK) * (GAUSS_SEIDEL_SCALE / 4);
      }
    }

    right_hand_side[row] =
        (int64_t)(row + 1u) * GAUSS_SEIDEL_SCALE + seed * RHS_SEED_STRIDE;

    forward_solution[row] = 0;
    backward_solution[row] = 0;
    symmetric_solution[row] = 0;
    split_solution[row] = 0;
    pointer_solution[row] = 0;
    sor_solution[row] = 0;
    red_black_solution[row] = 0;
    jacobi_solution[row] = 0;
    tolerance_solution[row] = 0;
  }

  for (size_t iteration = 0; iteration < ITERATION_COUNT; ++iteration) {
    gauss_seidel_step_forward(matrix, right_hand_side, forward_solution,
                              SYSTEM_SIZE);
    gauss_seidel_step_backward(matrix, right_hand_side, backward_solution,
                               SYSTEM_SIZE);
    gauss_seidel_step_symmetric(matrix, right_hand_side, symmetric_solution,
                                SYSTEM_SIZE);
    gauss_seidel_step_split_triangles(matrix, right_hand_side, split_solution,
                                      SYSTEM_SIZE);
    gauss_seidel_step_pointer_walk(matrix, right_hand_side, pointer_solution,
                                   SYSTEM_SIZE);
    gauss_seidel_step_sor(matrix, right_hand_side, sor_solution, SYSTEM_SIZE,
                          SOR_OMEGA);
    gauss_seidel_step_red_black(matrix, right_hand_side, red_black_solution,
                                SYSTEM_SIZE);
  }

  gauss_seidel_step_jacobi_compare(matrix, right_hand_side, forward_solution,
                                   jacobi_solution, SYSTEM_SIZE);

  size_t iteration_count =
      gauss_seidel_solve_tolerance(matrix, right_hand_side, tolerance_solution,
                                   SYSTEM_SIZE, MAX_ITERATIONS, TOLERANCE);
  int64_t accumulated_value =
      (int64_t)iteration_count +
      gauss_seidel_residual_l1(matrix, right_hand_side, forward_solution,
                               SYSTEM_SIZE) +
      gauss_seidel_residual_linf(matrix, right_hand_side, sor_solution,
                                 SYSTEM_SIZE);

  for (size_t i = 0; i < SYSTEM_SIZE; ++i) {
    accumulated_value +=
        forward_solution[i] + backward_solution[i] + symmetric_solution[i] +
        split_solution[i] + pointer_solution[i] + sor_solution[i] +
        red_black_solution[i] + jacobi_solution[i] + tolerance_solution[i];
  }

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & EXIT_CODE_MASK);
}
