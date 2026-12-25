// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define LERP_SCALE 1024
#define TABLE_LENGTH 32u
#define GRID_SIZE 8u
#define GRID_CELL_COUNT 64u
#define CUBE_CORNER_COUNT 8u
#define SEED_MASK 0xf
#define EXIT_CODE_MASK 0x7fu

/*
 * Linearly interpolates between two values using the classic a + (b - a) * t
 * form. Returns the interpolated value.
 */
int64_t lerp_classic(int64_t start_value, int64_t end_value, int64_t fraction) {
  return start_value + ((end_value - start_value) * fraction) / LERP_SCALE;
}

/*
 * Linearly interpolates between two values using a weighted sum of both
 * endpoints. Returns the interpolated value.
 */
int64_t lerp_weighted(int64_t start_value, int64_t end_value,
                      int64_t fraction) {
  return (start_value * (LERP_SCALE - fraction) + end_value * fraction) /
         LERP_SCALE;
}

/*
 * Linearly interpolates between two values, clamping the fraction to [0,
 * LERP_SCALE]. Returns the interpolated value.
 */
int64_t lerp_clamped(int64_t start_value, int64_t end_value, int64_t fraction) {
  fraction = (fraction < 0) ? 0 : fraction;
  fraction = (fraction > LERP_SCALE) ? LERP_SCALE : fraction;

  return (start_value * (LERP_SCALE - fraction) + end_value * fraction) /
         LERP_SCALE;
}

/*
 * Linearly interpolates between two values, rounding the result half away from
 * zero. Returns the rounded interpolated value.
 */
int64_t lerp_rounded(int64_t start_value, int64_t end_value, int64_t fraction) {
  int64_t scaled_sum =
      start_value * (LERP_SCALE - fraction) + end_value * fraction;

  if (scaled_sum >= 0) {
    return (scaled_sum + LERP_SCALE / 2) / LERP_SCALE;
  }

  return (scaled_sum - LERP_SCALE / 2) / LERP_SCALE;
}

/*
 * Finds the fraction of value between start_value and end_value.
 * Returns 0 if the two endpoints are equal.
 */
int64_t lerp_inverse(int64_t start_value, int64_t end_value, int64_t value) {
  int64_t span = end_value - start_value;

  if (span == 0) {
    return 0;
  }

  return ((value - start_value) * LERP_SCALE) / span;
}

/*
 * Maps a value from one input range to an output range.
 * Returns the remapped value.
 */
int64_t lerp_remap(int64_t value, int64_t input_low, int64_t input_high,
                   int64_t output_low, int64_t output_high) {
  int64_t fraction = lerp_inverse(input_low, input_high, value);

  return lerp_clamped(output_low, output_high, fraction);
}

/*
 * Interpolates a table whose samples are evenly spaced at LERP_SCALE intervals.
 * Returns 0 if the table is empty.
 */
int64_t lerp_array_uniform(const int64_t *y_values, size_t count,
                           int64_t x_q10) {
  if (count == 0u) {
    return 0;
  }

  if (x_q10 <= 0) {
    return y_values[0];
  }

  int64_t max_x_q10 = (int64_t)(count - 1u) * LERP_SCALE;

  if (x_q10 >= max_x_q10) {
    return y_values[count - 1u];
  }

  size_t index = (size_t)(x_q10 / LERP_SCALE);
  int64_t fraction = x_q10 - (int64_t)index * LERP_SCALE;

  return lerp_weighted(y_values[index], y_values[index + 1u], fraction);
}

/*
 * Interpolates a table of x and y values by scanning for the segment that
 * contains x. Returns 0 if the table is empty.
 */
int64_t lerp_table_linear_scan(const int64_t *x_values, const int64_t *y_values,
                               size_t count, int64_t x) {
  if (count == 0u) {
    return 0;
  }

  if (x <= x_values[0]) {
    return y_values[0];
  }

  for (size_t i = 0; i + 1u < count; ++i) {
    if (x <= x_values[i + 1u]) {
      int64_t fraction = lerp_inverse(x_values[i], x_values[i + 1u], x);

      return lerp_weighted(y_values[i], y_values[i + 1u], fraction);
    }
  }

  return y_values[count - 1u];
}

/*
 * Interpolates a table of x and y values by binary searching for the segment
 * that contains x. Returns 0 if the table is empty.
 */
int64_t lerp_table_binary_search(const int64_t *x_values,
                                 const int64_t *y_values, size_t count,
                                 int64_t x) {
  if (count == 0u) {
    return 0;
  }

  if (x <= x_values[0]) {
    return y_values[0];
  }

  if (x >= x_values[count - 1u]) {
    return y_values[count - 1u];
  }

  size_t low_index = 0u;
  size_t high_index = count - 1u;

  while (low_index + 1u < high_index) {
    size_t mid_index = low_index + (high_index - low_index) / 2u;

    if (x_values[mid_index] <= x) {
      low_index = mid_index;
    } else {
      high_index = mid_index;
    }
  }

  int64_t fraction = lerp_inverse(x_values[low_index], x_values[high_index], x);

  return lerp_weighted(y_values[low_index], y_values[high_index], fraction);
}

/*
 * Interpolates between two values with a smoothstep easing curve.
 * Returns the eased interpolated value.
 */
int64_t lerp_smoothstep(int64_t start_value, int64_t end_value,
                        int64_t fraction) {
  fraction = (fraction < 0) ? 0 : fraction;
  fraction = (fraction > LERP_SCALE) ? LERP_SCALE : fraction;

  int64_t fraction_squared = (fraction * fraction) / LERP_SCALE;
  int64_t smoothed_fraction =
      (fraction_squared * (3 * LERP_SCALE - 2 * fraction)) / LERP_SCALE;

  return lerp_weighted(start_value, end_value, smoothed_fraction);
}

/*
 * Interpolates a flat row-major grid at a Q10 position with two linear steps.
 * Returns 0 if the grid has fewer than two rows or columns.
 */
int64_t lerp_bilinear_flat(const int64_t *grid, size_t rows, size_t columns,
                           int64_t x_q10, int64_t y_q10) {
  if (rows < 2u || columns < 2u) {
    return 0;
  }

  size_t row_index = (x_q10 < 0) ? 0u : (size_t)(x_q10 / LERP_SCALE);
  size_t column_index = (y_q10 < 0) ? 0u : (size_t)(y_q10 / LERP_SCALE);

  if (row_index + 1u >= rows) {
    row_index = rows - 2u;
  }

  if (column_index + 1u >= columns) {
    column_index = columns - 2u;
  }

  int64_t fraction_x = x_q10 - (int64_t)row_index * LERP_SCALE;
  int64_t fraction_y = y_q10 - (int64_t)column_index * LERP_SCALE;
  int64_t top_value =
      lerp_weighted(grid[row_index * columns + column_index],
                    grid[row_index * columns + column_index + 1u], fraction_y);
  int64_t bottom_value = lerp_weighted(
      grid[(row_index + 1u) * columns + column_index],
      grid[(row_index + 1u) * columns + column_index + 1u], fraction_y);

  return lerp_clamped(top_value, bottom_value, fraction_x);
}

/*
 * Interpolates the eight corners of a unit cube at a point with three linear
 * steps. Returns the interpolated value.
 */
int64_t lerp_trilinear_cell(const int64_t corner_values[CUBE_CORNER_COUNT],
                            int64_t fraction_x, int64_t fraction_y,
                            int64_t fraction_z) {
  int64_t edge_y0_z0 =
      lerp_weighted(corner_values[0], corner_values[1], fraction_x);
  int64_t edge_y1_z0 =
      lerp_weighted(corner_values[2], corner_values[3], fraction_x);
  int64_t edge_y0_z1 =
      lerp_weighted(corner_values[4], corner_values[5], fraction_x);
  int64_t edge_y1_z1 =
      lerp_weighted(corner_values[6], corner_values[7], fraction_x);
  int64_t plane_z0 = lerp_weighted(edge_y0_z0, edge_y1_z0, fraction_y);
  int64_t plane_z1 = lerp_weighted(edge_y0_z1, edge_y1_z1, fraction_y);

  return lerp_weighted(plane_z0, plane_z1, fraction_z);
}

/*
 * Interpolates two arrays element by element into the output array, using
 * pointers. Returns the sum of the interpolated values.
 */
int64_t lerp_batch_pointer(const int64_t *start_values,
                           const int64_t *end_values, int64_t *output_values,
                           size_t count, int64_t fraction) {
  const int64_t *start_pointer = start_values;
  const int64_t *end_pointer_source = end_values;
  int64_t *output_pointer = output_values;
  int64_t *end_pointer = output_values + count;
  int64_t sum = 0;

  while (output_pointer != end_pointer) {
    int64_t value =
        lerp_weighted(*start_pointer++, *end_pointer_source++, fraction);

    *output_pointer++ = value;
    sum += value;
  }

  return sum;
}

/*
 * Fills runs of missing samples by linear interpolation between the known
 * samples around them. Gaps at either end copy the nearest known sample.
 * Returns the number of samples filled.
 */
size_t lerp_fill_missing_samples(int64_t *samples,
                                 const unsigned char *is_present,
                                 size_t count) {
  size_t filled_count = 0u;
  size_t previous_known = count;

  for (size_t i = 0; i < count; ++i) {
    if (!is_present[i]) {
      continue;
    }

    if (previous_known == count) {
      for (size_t k = 0; k < i; ++k) {
        samples[k] = samples[i];
        ++filled_count;
      }
    } else if (i > previous_known + 1u) {
      size_t gap_length = i - previous_known;

      for (size_t k = previous_known + 1u; k < i; ++k) {
        int64_t fraction =
            (int64_t)(k - previous_known) * LERP_SCALE / (int64_t)gap_length;

        samples[k] =
            lerp_weighted(samples[previous_known], samples[i], fraction);
        ++filled_count;
      }
    }

    previous_known = i;
  }

  if (previous_known != count) {
    for (size_t k = previous_known + 1u; k < count; ++k) {
      samples[k] = samples[previous_known];
      ++filled_count;
    }
  }

  return filled_count;
}

/*
 * Runs every interpolation variant on generated tables and values.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & SEED_MASK);
  int64_t start_value = 100 + base * 13;
  int64_t end_value = 900 + base * 29;
  int64_t fraction = 256 + base * 32;
  int64_t x_values[TABLE_LENGTH];
  int64_t y_values[TABLE_LENGTH];
  int64_t end_values[TABLE_LENGTH];
  int64_t output_values[TABLE_LENGTH];

  for (size_t i = 0; i < TABLE_LENGTH; ++i) {
    x_values[i] = (int64_t)(i * i) * 8 + (int64_t)i * 16;
    y_values[i] = start_value + (int64_t)i * (20 + base);
    end_values[i] = end_value - (int64_t)i * 11;
  }

  int64_t grid[GRID_CELL_COUNT];

  for (size_t row = 0; row < GRID_SIZE; ++row) {
    for (size_t column = 0; column < GRID_SIZE; ++column) {
      grid[row * GRID_SIZE + column] =
          (int64_t)(row * 64u + column * 32u) + base * 17;
    }
  }

  int64_t cube_corners[CUBE_CORNER_COUNT];

  for (size_t i = 0; i < CUBE_CORNER_COUNT; ++i) {
    cube_corners[i] = (int64_t)i * 128 + base * 9;
  }

  int64_t query_x = x_values[12] + (x_values[13] - x_values[12]) / 3;
  int64_t accumulated_value = 0;

  accumulated_value += lerp_classic(start_value, end_value, fraction);
  accumulated_value += lerp_weighted(start_value, end_value, fraction);
  accumulated_value += lerp_clamped(start_value, end_value, fraction + 1024);
  accumulated_value += lerp_rounded(start_value, end_value, fraction);
  accumulated_value += lerp_inverse(
      start_value, end_value, start_value + (end_value - start_value) / 3);
  accumulated_value +=
      lerp_remap(start_value + 200, start_value, end_value, 0, 2048);
  accumulated_value +=
      lerp_array_uniform(y_values, TABLE_LENGTH, 12 * 1024 + fraction);
  accumulated_value +=
      lerp_table_linear_scan(x_values, y_values, TABLE_LENGTH, query_x);
  accumulated_value +=
      lerp_table_binary_search(x_values, y_values, TABLE_LENGTH, query_x);
  accumulated_value += lerp_smoothstep(start_value, end_value, fraction);
  accumulated_value += lerp_bilinear_flat(
      grid, GRID_SIZE, GRID_SIZE, 3 * 1024 + fraction, 4 * 1024 + fraction / 2);
  accumulated_value += lerp_trilinear_cell(cube_corners, fraction, 512, 768);
  accumulated_value += lerp_batch_pointer(y_values, end_values, output_values,
                                          TABLE_LENGTH, fraction);

  int64_t gapped_samples[TABLE_LENGTH];
  unsigned char sample_is_present[TABLE_LENGTH];

  for (size_t i = 0; i < TABLE_LENGTH; ++i) {
    gapped_samples[i] = y_values[i];
    sample_is_present[i] = (unsigned char)((i % 4u) != 1u);
  }

  size_t filled_sample_count = lerp_fill_missing_samples(
      gapped_samples, sample_is_present, TABLE_LENGTH);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)((mixed_value ^ (uint64_t)filled_sample_count) & EXIT_CODE_MASK);
}
