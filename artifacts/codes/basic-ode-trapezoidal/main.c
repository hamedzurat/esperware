// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define TRAPEZOIDAL_SCALE 1024
#define COEFFICIENT_COUNT 4u
#define SAMPLE_COUNT 33u
#define PANEL_COUNT 32u
#define COARSE_PANEL_COUNT 16u

/*
 * Evaluates the polynomial at point using fixed-point scaling.
 * Returns the polynomial value in the same fixed-point scale.
 */
int64_t trapezoidal_evaluate_polynomial(const int64_t *coefficients,
                                        size_t coefficient_count,
                                        int64_t point) {
  int64_t accumulated_value = 0;

  for (size_t i = coefficient_count; i > 0u; --i) {
    accumulated_value =
        (accumulated_value * point) / TRAPEZOIDAL_SCALE + coefficients[i - 1u];
  }

  return accumulated_value;
}

/*
 * Returns the area of one trapezoid with the given end heights and width.
 */
int64_t trapezoidal_single_panel(int64_t first_height, int64_t second_height,
                                 int64_t step_size) {
  return ((first_height + second_height) * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Integrates the samples with the composite trapezoid rule, summing the
 * interior samples with index access. Returns 0 when there are fewer than two
 * samples.
 */
int64_t trapezoidal_composite_endpoints(const int64_t *samples,
                                        size_t sample_count,
                                        int64_t step_size) {
  if (sample_count < 2u) {
    return 0;
  }

  int64_t sum = samples[0] + samples[sample_count - 1u];

  for (size_t i = 1u; i + 1u < sample_count; ++i) {
    sum += 2 * samples[i];
  }

  return (sum * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Integrates the samples with the composite trapezoid rule, summing each
 * adjacent pair. Returns 0 when there are no pairs.
 */
int64_t trapezoidal_composite_pairwise(const int64_t *samples,
                                       size_t sample_count, int64_t step_size) {
  int64_t sum = 0;

  for (size_t i = 0; i + 1u < sample_count; ++i) {
    sum += samples[i] + samples[i + 1u];
  }

  return (sum * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Integrates the samples with the composite trapezoid rule, walking the
 * interior with pointer arithmetic. Returns 0 when there are fewer than two
 * samples.
 */
int64_t trapezoidal_composite_pointer(const int64_t *samples,
                                      size_t sample_count, int64_t step_size) {
  if (sample_count < 2u) {
    return 0;
  }

  const int64_t *end = samples + sample_count - 1u;
  int64_t sum = *samples + *end;

  for (const int64_t *pointer = samples + 1u; pointer != end; ++pointer) {
    sum += 2 * (*pointer);
  }

  return (sum * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Integrates the samples with the composite trapezoid rule, with the interior
 * loop unrolled by two. Returns 0 when there are fewer than two samples.
 */
int64_t trapezoidal_composite_unrolled_by_two(const int64_t *samples,
                                              size_t sample_count,
                                              int64_t step_size) {
  if (sample_count < 2u) {
    return 0;
  }

  int64_t sum = samples[0] + samples[sample_count - 1u];
  size_t i = 1u;
  size_t interior_end = sample_count - 1u;

  for (; i + 1u < interior_end; i += 2u) {
    sum += 2 * (samples[i] + samples[i + 1u]);
  }

  for (; i < interior_end; ++i) {
    sum += 2 * samples[i];
  }

  return (sum * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Integrates samples taken at non-uniform points with the trapezoid rule.
 * Returns the total area.
 */
int64_t trapezoidal_nonuniform_grid(const int64_t *points,
                                    const int64_t *samples,
                                    size_t sample_count) {
  int64_t area = 0;

  for (size_t i = 0; i + 1u < sample_count; ++i) {
    area += ((points[i + 1u] - points[i]) * (samples[i] + samples[i + 1u])) /
            (2 * TRAPEZOIDAL_SCALE);
  }

  return area;
}

/*
 * Integrates the polynomial over [lower_bound, upper_bound] with uniform
 * panels. Returns 0 when panel_count is zero.
 */
int64_t trapezoidal_uniform_polynomial(const int64_t *coefficients,
                                       size_t coefficient_count,
                                       int64_t lower_bound, int64_t upper_bound,
                                       size_t panel_count) {
  if (panel_count == 0u) {
    return 0;
  }

  int64_t step_size = (upper_bound - lower_bound) / (int64_t)panel_count;
  int64_t sum = trapezoidal_evaluate_polynomial(coefficients, coefficient_count,
                                                lower_bound) +
                trapezoidal_evaluate_polynomial(coefficients, coefficient_count,
                                                upper_bound);

  for (size_t i = 1u; i < panel_count; ++i) {
    sum += 2 * trapezoidal_evaluate_polynomial(coefficients, coefficient_count,
                                               lower_bound +
                                                   (int64_t)i * step_size);
  }

  return (sum * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Writes the running trapezoid integral at each sample, starting from zero at
 * index 0. Does nothing when sample_count is zero.
 */
void trapezoidal_cumulative_prefix(const int64_t *samples, int64_t *output,
                                   size_t sample_count, int64_t step_size) {
  if (sample_count == 0u) {
    return;
  }

  int64_t running_area = 0;

  output[0] = 0;

  for (size_t i = 1u; i < sample_count; ++i) {
    running_area +=
        ((samples[i - 1u] + samples[i]) * step_size) / (2 * TRAPEZOIDAL_SCALE);
    output[i] = running_area;
  }
}

/*
 * Computes the trapezoid integral with coarse panels and a midpoint correction,
 * storing the coarse integral. Returns the refined integral, or 0 when
 * coarse_panel_count is zero.
 */
int64_t trapezoidal_refine_reuse(const int64_t *coefficients,
                                 size_t coefficient_count, int64_t lower_bound,
                                 int64_t upper_bound, size_t coarse_panel_count,
                                 int64_t *output_coarse) {
  if (coarse_panel_count == 0u) {
    *output_coarse = 0;
    return 0;
  }

  int64_t step_size = (upper_bound - lower_bound) / (int64_t)coarse_panel_count;
  int64_t coarse_integral = trapezoidal_uniform_polynomial(
      coefficients, coefficient_count, lower_bound, upper_bound,
      coarse_panel_count);
  int64_t midpoint_sum = 0;

  for (size_t i = 0; i < coarse_panel_count; ++i) {
    int64_t midpoint_x = lower_bound + (int64_t)i * step_size + step_size / 2;

    midpoint_sum += trapezoidal_evaluate_polynomial(
        coefficients, coefficient_count, midpoint_x);
  }

  *output_coarse = coarse_integral;

  return coarse_integral / 2 +
         (midpoint_sum * step_size) / (2 * TRAPEZOIDAL_SCALE);
}

/*
 * Returns the Romberg extrapolation of the coarse and fine trapezoid integrals.
 */
int64_t trapezoidal_romberg_extrapolation(int64_t coarse_integral,
                                          int64_t fine_integral) {
  return (4 * fine_integral - coarse_integral) / 3;
}

/*
 * Integrates the polynomial over [lower_bound, upper_bound] with the midpoint
 * rule. Returns 0 when panel_count is zero.
 */
int64_t trapezoidal_midpoint_rule(const int64_t *coefficients,
                                  size_t coefficient_count, int64_t lower_bound,
                                  int64_t upper_bound, size_t panel_count) {
  if (panel_count == 0u) {
    return 0;
  }

  int64_t step_size = (upper_bound - lower_bound) / (int64_t)panel_count;
  int64_t sum = 0;

  for (size_t i = 0; i < panel_count; ++i) {
    int64_t midpoint_x = lower_bound + (int64_t)i * step_size + step_size / 2;

    sum += trapezoidal_evaluate_polynomial(coefficients, coefficient_count,
                                           midpoint_x);
  }

  return (sum * step_size) / TRAPEZOIDAL_SCALE;
}

/*
 * Runs every trapezoid variant on a generated polynomial and returns an exit
 * code from the results.
 */
int main(int argc, char **argv) {
  int64_t base_value = (int64_t)(argc & 0xf);
  int64_t coefficients[COEFFICIENT_COUNT] = {1024 + base_value * 16, 512, 256,
                                             128};
  int64_t points[SAMPLE_COUNT];
  int64_t samples[SAMPLE_COUNT];
  int64_t prefix_integrals[SAMPLE_COUNT];
  int64_t step_size = 64;

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    points[i] = (int64_t)i * step_size;
    samples[i] = trapezoidal_evaluate_polynomial(coefficients,
                                                 COEFFICIENT_COUNT, points[i]);
  }

  trapezoidal_cumulative_prefix(samples, prefix_integrals, SAMPLE_COUNT,
                                step_size);

  int64_t coarse_integral = 0;
  int64_t fine_integral =
      trapezoidal_refine_reuse(coefficients, COEFFICIENT_COUNT, 0, 2048,
                               COARSE_PANEL_COUNT, &coarse_integral);
  int64_t accumulated_value = prefix_integrals[SAMPLE_COUNT - 1u];

  accumulated_value +=
      trapezoidal_single_panel(samples[0], samples[1], step_size);
  accumulated_value +=
      trapezoidal_composite_endpoints(samples, SAMPLE_COUNT, step_size);
  accumulated_value +=
      trapezoidal_composite_pairwise(samples, SAMPLE_COUNT, step_size);
  accumulated_value +=
      trapezoidal_composite_pointer(samples, SAMPLE_COUNT, step_size);
  accumulated_value +=
      trapezoidal_composite_unrolled_by_two(samples, SAMPLE_COUNT, step_size);
  accumulated_value +=
      trapezoidal_nonuniform_grid(points, samples, SAMPLE_COUNT);
  accumulated_value += trapezoidal_uniform_polynomial(
      coefficients, COEFFICIENT_COUNT, 0, 2048, PANEL_COUNT);
  accumulated_value += coarse_integral + fine_integral;
  accumulated_value +=
      trapezoidal_romberg_extrapolation(coarse_integral, fine_integral);
  accumulated_value += trapezoidal_midpoint_rule(
      coefficients, COEFFICIENT_COUNT, 0, 2048, PANEL_COUNT);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
