// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define FINITE_DIFFERENCE_SCALE 1024
#define COEFFICIENT_COUNT 4u
#define SAMPLE_COUNT 32u
#define GRID_SIDE_LENGTH 8u
#define GRID_CELL_COUNT 64u

/*
 * Evaluates the polynomial at point using fixed-point scaling.
 * Returns the polynomial value in the same fixed-point scale.
 */
int64_t finite_difference_evaluate_polynomial(const int64_t *coefficients,
                                              size_t coefficient_count,
                                              int64_t point) {
  int64_t accumulated_value = 0;

  for (size_t i = coefficient_count; i > 0u; --i) {
    accumulated_value = (accumulated_value * point) / FINITE_DIFFERENCE_SCALE +
                        coefficients[i - 1u];
  }

  return accumulated_value;
}

/*
 * Estimates the first derivative with a forward difference.
 * Returns 0 when step_size is zero, otherwise the derivative in fixed point.
 */
int64_t finite_difference_forward_first(const int64_t *coefficients,
                                        size_t coefficient_count, int64_t point,
                                        int64_t step_size) {
  if (step_size == 0) {
    return 0;
  }

  int64_t value_at_point = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point);
  int64_t value_after_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + step_size);

  return ((value_after_step - value_at_point) * FINITE_DIFFERENCE_SCALE) /
         step_size;
}

/*
 * Estimates the first derivative with a backward difference.
 * Returns 0 when step_size is zero, otherwise the derivative in fixed point.
 */
int64_t finite_difference_backward_first(const int64_t *coefficients,
                                         size_t coefficient_count,
                                         int64_t point, int64_t step_size) {
  if (step_size == 0) {
    return 0;
  }

  int64_t value_at_point = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point);
  int64_t value_before_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - step_size);

  return ((value_at_point - value_before_step) * FINITE_DIFFERENCE_SCALE) /
         step_size;
}

/*
 * Estimates the first derivative with a central difference.
 * Returns 0 when step_size is zero, otherwise the derivative in fixed point.
 */
int64_t finite_difference_central_first(const int64_t *coefficients,
                                        size_t coefficient_count, int64_t point,
                                        int64_t step_size) {
  if (step_size == 0) {
    return 0;
  }

  int64_t value_after_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + step_size);
  int64_t value_before_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - step_size);

  return ((value_after_step - value_before_step) * FINITE_DIFFERENCE_SCALE) /
         (2 * step_size);
}

/*
 * Estimates the second derivative with a central difference.
 * Returns 0 when step_size is zero or its squared value rounds to zero,
 * otherwise the derivative in fixed point.
 */
int64_t finite_difference_central_second(const int64_t *coefficients,
                                         size_t coefficient_count,
                                         int64_t point, int64_t step_size) {
  if (step_size == 0) {
    return 0;
  }

  int64_t value_before_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - step_size);
  int64_t value_at_point = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point);
  int64_t value_after_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + step_size);
  int64_t squared_step_size = (step_size * step_size) / FINITE_DIFFERENCE_SCALE;

  if (squared_step_size == 0) {
    return 0;
  }

  return ((value_after_step - 2 * value_at_point + value_before_step) *
          FINITE_DIFFERENCE_SCALE) /
         squared_step_size;
}

/*
 * Estimates the first derivative with a five-point stencil.
 * Returns 0 when step_size is zero, otherwise the derivative in fixed point.
 */
int64_t finite_difference_five_point_first(const int64_t *coefficients,
                                           size_t coefficient_count,
                                           int64_t point, int64_t step_size) {
  if (step_size == 0) {
    return 0;
  }

  int64_t value_two_steps_before = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - 2 * step_size);
  int64_t value_before_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - step_size);
  int64_t value_after_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + step_size);
  int64_t value_two_steps_after = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + 2 * step_size);

  return ((-value_two_steps_after + 8 * value_after_step -
           8 * value_before_step + value_two_steps_before) *
          FINITE_DIFFERENCE_SCALE) /
         (12 * step_size);
}

/*
 * Estimates the second derivative with a five-point stencil.
 * Returns 0 when step_size is zero or its squared value rounds to zero,
 * otherwise the derivative in fixed point.
 */
int64_t finite_difference_five_point_second(const int64_t *coefficients,
                                            size_t coefficient_count,
                                            int64_t point, int64_t step_size) {
  if (step_size == 0) {
    return 0;
  }

  int64_t value_two_steps_before = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - 2 * step_size);
  int64_t value_before_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point - step_size);
  int64_t value_at_point = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point);
  int64_t value_after_step = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + step_size);
  int64_t value_two_steps_after = finite_difference_evaluate_polynomial(
      coefficients, coefficient_count, point + 2 * step_size);
  int64_t squared_step_size = (step_size * step_size) / FINITE_DIFFERENCE_SCALE;

  if (squared_step_size == 0) {
    return 0;
  }

  return ((-value_two_steps_after + 16 * value_after_step -
           30 * value_at_point + 16 * value_before_step -
           value_two_steps_before) *
          FINITE_DIFFERENCE_SCALE) /
         (12 * squared_step_size);
}

/*
 * Writes the forward difference derivative of each sample, copying the
 * last-but-one value to the last sample. Does nothing when there are fewer than
 * two samples or step_size is zero.
 */
void finite_difference_array_forward(const int64_t *samples, int64_t *output,
                                     size_t sample_count, int64_t step_size) {
  if (sample_count < 2u || step_size == 0) {
    return;
  }

  for (size_t i = 0; i + 1u < sample_count; ++i) {
    output[i] =
        ((samples[i + 1u] - samples[i]) * FINITE_DIFFERENCE_SCALE) / step_size;
  }

  output[sample_count - 1u] = output[sample_count - 2u];
}

/*
 * Writes the central difference derivative of each sample, using one-sided
 * differences at both ends. Does nothing when there are fewer than three
 * samples or step_size is zero.
 */
void finite_difference_array_central(const int64_t *samples, int64_t *output,
                                     size_t sample_count, int64_t step_size) {
  if (sample_count < 3u || step_size == 0) {
    return;
  }

  output[0] = ((samples[1] - samples[0]) * FINITE_DIFFERENCE_SCALE) / step_size;

  for (size_t i = 1u; i + 1u < sample_count; ++i) {
    output[i] =
        ((samples[i + 1u] - samples[i - 1u]) * FINITE_DIFFERENCE_SCALE) /
        (2 * step_size);
  }

  output[sample_count - 1u] =
      ((samples[sample_count - 1u] - samples[sample_count - 2u]) *
       FINITE_DIFFERENCE_SCALE) /
      step_size;
}

/*
 * Sums the central difference derivatives of the interior samples, using
 * pointer arithmetic. Returns 0 when there are fewer than three samples or
 * step_size is zero.
 */
int64_t finite_difference_array_central_pointer(const int64_t *samples,
                                                size_t sample_count,
                                                int64_t step_size) {
  if (sample_count < 3u || step_size == 0) {
    return 0;
  }

  int64_t derivative_sum = 0;
  const int64_t *end = samples + sample_count - 1u;

  for (const int64_t *pointer = samples + 1u; pointer != end; ++pointer) {
    derivative_sum +=
        ((*(pointer + 1) - *(pointer - 1)) * FINITE_DIFFERENCE_SCALE) /
        (2 * step_size);
  }

  return derivative_sum;
}

/*
 * Writes the discrete Laplacian of each interior sample and returns the sum of
 * those values. Returns 0 when there are fewer than three samples.
 */
int64_t finite_difference_laplacian_one_dimensional(const int64_t *samples,
                                                    int64_t *output,
                                                    size_t sample_count) {
  if (sample_count < 3u) {
    return 0;
  }

  int64_t laplacian_sum = 0;

  output[0] = 0;

  for (size_t i = 1u; i + 1u < sample_count; ++i) {
    int64_t laplacian_value =
        samples[i - 1u] - 2 * samples[i] + samples[i + 1u];

    output[i] = laplacian_value;
    laplacian_sum += laplacian_value;
  }

  output[sample_count - 1u] = 0;

  return laplacian_sum;
}

/*
 * Writes the five-point discrete Laplacian of each interior grid cell and
 * returns the sum of those values. Border cells are written as zero.
 */
int64_t finite_difference_laplacian_two_dimensional(const int64_t *grid,
                                                    size_t row_count,
                                                    size_t column_count,
                                                    int64_t *output) {
  int64_t laplacian_sum = 0;

  for (size_t row = 0; row < row_count; ++row) {
    for (size_t column = 0; column < column_count; ++column) {
      size_t cell_index = row * column_count + column;

      if (row == 0u || column == 0u || row + 1u == row_count ||
          column + 1u == column_count) {
        output[cell_index] = 0;
        continue;
      }

      int64_t laplacian_value =
          grid[cell_index - column_count] + grid[cell_index + column_count] +
          grid[cell_index - 1u] + grid[cell_index + 1u] - 4 * grid[cell_index];

      output[cell_index] = laplacian_value;
      laplacian_sum += laplacian_value;
    }
  }

  return laplacian_sum;
}

/*
 * Estimates the first derivative with Richardson extrapolation of two central
 * differences. Returns the extrapolated derivative in fixed point.
 */
int64_t finite_difference_richardson_first(const int64_t *coefficients,
                                           size_t coefficient_count,
                                           int64_t point, int64_t step_size) {
  int64_t single_step_derivative = finite_difference_central_first(
      coefficients, coefficient_count, point, step_size);
  int64_t double_step_derivative = finite_difference_central_first(
      coefficients, coefficient_count, point, 2 * step_size);

  return (4 * single_step_derivative - double_step_derivative) / 3;
}

/*
 * Runs every finite difference variant on a generated polynomial and returns an
 * exit code from the results.
 */
int main(int argc, char **argv) {
  int64_t base_value = (int64_t)(argc & 0xf);
  int64_t coefficients[COEFFICIENT_COUNT] = {512, 1024 + base_value * 16, -256,
                                             384};
  int64_t point = 1024 + base_value * 32;
  int64_t step_size = 128;
  int64_t samples[SAMPLE_COUNT];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    samples[i] = finite_difference_evaluate_polynomial(
        coefficients, COEFFICIENT_COUNT, (int64_t)i * 64);
  }

  int64_t grid[GRID_CELL_COUNT];

  for (size_t row = 0; row < GRID_SIDE_LENGTH; ++row) {
    for (size_t column = 0; column < GRID_SIDE_LENGTH; ++column) {
      grid[row * GRID_SIDE_LENGTH + column] =
          (int64_t)((row + 1u) * (row + 1u) + (column + 1u) * (column + 1u)) *
          (16 + base_value);
    }
  }

  int64_t forward_derivatives[SAMPLE_COUNT];
  int64_t central_derivatives[SAMPLE_COUNT];
  int64_t laplacian_one_dimensional_output[SAMPLE_COUNT];
  int64_t laplacian_two_dimensional_output[GRID_CELL_COUNT];

  finite_difference_array_forward(samples, forward_derivatives, SAMPLE_COUNT,
                                  64);
  finite_difference_array_central(samples, central_derivatives, SAMPLE_COUNT,
                                  64);

  int64_t accumulated_value = forward_derivatives[10] + central_derivatives[10];

  accumulated_value += finite_difference_forward_first(
      coefficients, COEFFICIENT_COUNT, point, step_size);
  accumulated_value += finite_difference_backward_first(
      coefficients, COEFFICIENT_COUNT, point, step_size);
  accumulated_value += finite_difference_central_first(
      coefficients, COEFFICIENT_COUNT, point, step_size);
  accumulated_value += finite_difference_central_second(
      coefficients, COEFFICIENT_COUNT, point, step_size);
  accumulated_value += finite_difference_five_point_first(
      coefficients, COEFFICIENT_COUNT, point, step_size);
  accumulated_value += finite_difference_five_point_second(
      coefficients, COEFFICIENT_COUNT, point, step_size);
  accumulated_value +=
      finite_difference_array_central_pointer(samples, SAMPLE_COUNT, 64);
  accumulated_value += finite_difference_laplacian_one_dimensional(
      samples, laplacian_one_dimensional_output, SAMPLE_COUNT);
  accumulated_value += finite_difference_laplacian_two_dimensional(
      grid, GRID_SIDE_LENGTH, GRID_SIDE_LENGTH,
      laplacian_two_dimensional_output);
  accumulated_value += finite_difference_richardson_first(
      coefficients, COEFFICIENT_COUNT, point, step_size);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
