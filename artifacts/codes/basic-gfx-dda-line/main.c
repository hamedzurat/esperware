// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define GRID_WIDTH 32
#define GRID_HEIGHT 32
#define POINT_CAPACITY 64
#define Q16_ONE 65536
#define Q8_ONE 256
#define EXIT_CODE_MASK 0x7fu

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

/*
 * Returns the absolute value of a 32-bit integer.
 * Returns the non-negative magnitude of value.
 */
static int32_t absolute_int32(int32_t value) {
  return value < 0 ? -value : value;
}

/*
 * Divides two integers and rounds the quotient to the nearest integer, with
 * halves rounded away from zero. Returns the rounded quotient as a 32-bit
 * integer.
 */
static int32_t round_divide_to_nearest(int64_t numerator, int64_t denominator) {
  if (numerator >= 0) {
    return (int32_t)((numerator + denominator / 2) / denominator);
  }

  return (int32_t)(-(((-numerator) + denominator / 2) / denominator));
}

/*
 * Draws a line with a 16.16 fixed-point DDA, truncating each coordinate toward
 * zero. Returns the number of pixels written inside the grid.
 */
uint32_t dda_q16_truncation(uint8_t *grid, size_t grid_width,
                            size_t grid_height, int32_t start_x,
                            int32_t start_y, int32_t end_x, int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t absolute_delta_x = absolute_int32(delta_x);
  int32_t absolute_delta_y = absolute_int32(delta_y);
  int32_t step_count = absolute_delta_x >= absolute_delta_y ? absolute_delta_x
                                                            : absolute_delta_y;

  if (step_count == 0) {
    if (start_x >= 0 && start_y >= 0 && (size_t)start_x < grid_width &&
        (size_t)start_y < grid_height) {
      grid[(size_t)start_y * grid_width + (size_t)start_x] = 1u;
    }

    return 1u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  uint32_t count = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = (int32_t)(fixed_x / Q16_ONE);
    int32_t pixel_y = (int32_t)(fixed_y / Q16_ONE);

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 1u;
      count += 1u;
    }

    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return count;
}

/*
 * Draws a line with a 16.16 fixed-point DDA, rounding each coordinate to the
 * nearest pixel. Returns the number of pixels written inside the grid, or 0 for
 * a zero-length line.
 */
uint32_t dda_q16_rounding(uint8_t *grid, size_t grid_width, size_t grid_height,
                          int32_t start_x, int32_t start_y, int32_t end_x,
                          int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  uint32_t count = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 2u;
      count += 1u;
    }

    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return count;
}

/*
 * Draws a line with an 8.8 fixed-point DDA, rounding each coordinate to the
 * nearest pixel. Returns the number of pixels written inside the grid, or 0 for
 * a zero-length line.
 */
uint32_t dda_q8_rounding(uint8_t *grid, size_t grid_width, size_t grid_height,
                         int32_t start_x, int32_t start_y, int32_t end_x,
                         int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int32_t fixed_x = start_x * Q8_ONE;
  int32_t fixed_y = start_y * Q8_ONE;
  int32_t fixed_x_increment = (delta_x * Q8_ONE) / step_count;
  int32_t fixed_y_increment = (delta_y * Q8_ONE) / step_count;
  uint32_t count = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q8_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q8_ONE);

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 3u;
      count += 1u;
    }

    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return count;
}

/*
 * Draws a line with a 16.16 fixed-point DDA, writing through a pixel pointer.
 * Returns the number of pixels written inside the grid, or 0 for a zero-length
 * line.
 */
uint32_t dda_q16_pointer_walk(uint8_t *grid, size_t grid_width,
                              size_t grid_height, int32_t start_x,
                              int32_t start_y, int32_t end_x, int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  uint32_t count = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      uint8_t *pixel_pointer =
          grid + (size_t)pixel_y * grid_width + (size_t)pixel_x;

      *pixel_pointer = 4u;
      count += 1u;
    }

    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return count;
}

/*
 * Draws a line by stepping along the major axis and tracking the minor axis in
 * fixed point. Returns the number of pixels written inside the grid, or 0 for a
 * zero-length line.
 */
uint32_t dda_q16_split_major_axis(uint8_t *grid, size_t grid_width,
                                  size_t grid_height, int32_t start_x,
                                  int32_t start_y, int32_t end_x,
                                  int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t absolute_delta_x = absolute_int32(delta_x);
  int32_t absolute_delta_y = absolute_int32(delta_y);
  uint32_t count = 0;

  if (absolute_delta_x == 0 && absolute_delta_y == 0) {
    return 0u;
  }

  if (absolute_delta_x >= absolute_delta_y) {
    int32_t step_x = delta_x >= 0 ? 1 : -1;
    int64_t fixed_y = (int64_t)start_y * Q16_ONE;
    int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / absolute_delta_x;

    for (int32_t i = 0; i <= absolute_delta_x; ++i) {
      int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);

      if (start_x >= 0 && pixel_y >= 0 && (size_t)start_x < grid_width &&
          (size_t)pixel_y < grid_height) {
        grid[(size_t)pixel_y * grid_width + (size_t)start_x] = 5u;
        count += 1u;
      }

      start_x += step_x;
      fixed_y += fixed_y_increment;
    }
  } else {
    int32_t step_y = delta_y >= 0 ? 1 : -1;
    int64_t fixed_x = (int64_t)start_x * Q16_ONE;
    int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / absolute_delta_y;

    for (int32_t i = 0; i <= absolute_delta_y; ++i) {
      int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);

      if (pixel_x >= 0 && start_y >= 0 && (size_t)pixel_x < grid_width &&
          (size_t)start_y < grid_height) {
        grid[(size_t)start_y * grid_width + (size_t)pixel_x] = 5u;
        count += 1u;
      }

      start_y += step_y;
      fixed_x += fixed_x_increment;
    }
  }

  return count;
}

/*
 * Draws a line with a 16.16 fixed-point DDA, computing the in-bounds test
 * without a branch. Returns the number of pixels written inside the grid.
 */
uint32_t dda_q16_branchless_clipping(uint8_t *grid, size_t grid_width,
                                     size_t grid_height, int32_t start_x,
                                     int32_t start_y, int32_t end_x,
                                     int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  uint32_t count = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);
    uint32_t is_in_bounds = (uint32_t)((uint32_t)pixel_x < grid_width) &
                            (uint32_t)((uint32_t)pixel_y < grid_height);

    if (is_in_bounds != 0u) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 6u;
    }

    count += is_in_bounds;
    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return count;
}

/*
 * Draws a line with a 16.16 fixed-point DDA, adding delta to each pixel it
 * touches with saturation. Returns the sum of the saturated pixel values
 * written along the line.
 */
uint32_t dda_q16_saturate_add(uint8_t *grid, size_t grid_width,
                              size_t grid_height, int32_t start_x,
                              int32_t start_y, int32_t end_x, int32_t end_y,
                              uint8_t delta) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  uint32_t accumulator = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      size_t pixel_index = (size_t)pixel_y * grid_width + (size_t)pixel_x;
      uint32_t new_value = (uint32_t)grid[pixel_index] + delta;

      grid[pixel_index] = new_value > 255u ? 255u : (uint8_t)new_value;
      accumulator += grid[pixel_index];
    }

    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return accumulator;
}

/*
 * Draws a line whose pixel values ramp from start_color to end_color along its
 * length. Returns the sum of the color values written inside the grid, or 0 for
 * a zero-length line.
 */
uint32_t dda_q16_gradient(uint8_t *grid, size_t grid_width, size_t grid_height,
                          int32_t start_x, int32_t start_y, int32_t end_x,
                          int32_t end_y, uint8_t start_color,
                          uint8_t end_color) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_color = (int64_t)start_color * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  int64_t fixed_color_increment =
      (((int64_t)end_color - (int64_t)start_color) * Q16_ONE) / step_count;
  uint32_t accumulator = 0;

  for (int32_t i = 0; i <= step_count; ++i) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);
    int32_t color_value = round_divide_to_nearest(fixed_color, Q16_ONE);

    if (color_value < 0) {
      color_value = 0;
    }

    if (color_value > 255) {
      color_value = 255;
    }

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] =
          (uint8_t)color_value;
      accumulator += (uint32_t)color_value;
    }

    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
    fixed_color += fixed_color_increment;
  }

  return accumulator;
}

/*
 * Draws a shallow anti-aliased line, splitting each column's intensity between
 * two rows. Returns the sum of the intensity values written inside the grid, or
 * 0 if the line is not shallow.
 */
uint32_t dda_q16_anti_aliased_pair(uint8_t *grid, size_t grid_width,
                                   size_t grid_height, int32_t start_x,
                                   int32_t start_y, int32_t end_x,
                                   int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;

  if (delta_x <= 0 || absolute_int32(delta_y) > delta_x) {
    return 0u;
  }

  int64_t fixed_y = (int64_t)start_y * Q8_ONE;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q8_ONE) / delta_x;
  uint32_t accumulator = 0;

  for (int32_t x = start_x; x <= end_x; ++x) {
    if (fixed_y >= 0 && x >= 0 && (size_t)x < grid_width) {
      int32_t pixel_y = (int32_t)(fixed_y / Q8_ONE);
      uint8_t fraction = (uint8_t)((uint64_t)fixed_y & 0xffu);
      uint8_t inverse_fraction = (uint8_t)(255u - fraction);

      if ((size_t)pixel_y < grid_height) {
        grid[(size_t)pixel_y * grid_width + (size_t)x] = inverse_fraction;
        accumulator += inverse_fraction;
      }

      if ((size_t)(pixel_y + 1) < grid_height) {
        grid[(size_t)(pixel_y + 1) * grid_width + (size_t)x] = fraction;
        accumulator += fraction;
      }
    }

    fixed_y += fixed_y_increment;
  }

  return accumulator;
}

/*
 * Draws a line with a 16.16 fixed-point DDA, processing two pixels per loop
 * iteration. Returns the number of pixels written inside the grid, or 0 for a
 * zero-length line.
 */
uint32_t dda_q16_unrolled_by_two(uint8_t *grid, size_t grid_width,
                                 size_t grid_height, int32_t start_x,
                                 int32_t start_y, int32_t end_x,
                                 int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  uint32_t count = 0;
  int32_t i = 0;

  for (; i + 1 <= step_count; i += 2) {
    int32_t first_pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t first_pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);

    if (first_pixel_x >= 0 && first_pixel_y >= 0 &&
        (size_t)first_pixel_x < grid_width &&
        (size_t)first_pixel_y < grid_height) {
      grid[(size_t)first_pixel_y * grid_width + (size_t)first_pixel_x] = 7u;
      count += 1u;
    }

    int32_t second_pixel_x =
        round_divide_to_nearest(fixed_x + fixed_x_increment, Q16_ONE);
    int32_t second_pixel_y =
        round_divide_to_nearest(fixed_y + fixed_y_increment, Q16_ONE);

    if (second_pixel_x >= 0 && second_pixel_y >= 0 &&
        (size_t)second_pixel_x < grid_width &&
        (size_t)second_pixel_y < grid_height) {
      grid[(size_t)second_pixel_y * grid_width + (size_t)second_pixel_x] = 7u;
      count += 1u;
    }

    fixed_x += 2 * fixed_x_increment;
    fixed_y += 2 * fixed_y_increment;
  }

  if (i <= step_count) {
    int32_t pixel_x = round_divide_to_nearest(fixed_x, Q16_ONE);
    int32_t pixel_y = round_divide_to_nearest(fixed_y, Q16_ONE);

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 7u;
      count += 1u;
    }
  }

  return count;
}

/*
 * Records the rounded points of a line into an array of Point structs, up to
 * capacity entries. Returns the number of points recorded.
 */
size_t dda_q16_record_array_of_structs(Point *output_points, size_t capacity,
                                       int32_t start_x, int32_t start_y,
                                       int32_t end_x, int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  size_t point_count = 0;

  for (int32_t i = 0; i <= step_count && point_count < capacity; ++i) {
    output_points[point_count].x = round_divide_to_nearest(fixed_x, Q16_ONE);
    output_points[point_count].y = round_divide_to_nearest(fixed_y, Q16_ONE);
    point_count += 1u;
    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return point_count;
}

/*
 * Records the rounded points of a line into separate x and y arrays, up to
 * capacity entries. Returns the number of points recorded.
 */
size_t dda_q16_record_structure_of_arrays(int32_t *x_coords, int32_t *y_coords,
                                          size_t capacity, int32_t start_x,
                                          int32_t start_y, int32_t end_x,
                                          int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t step_count = absolute_int32(delta_x) >= absolute_int32(delta_y)
                           ? absolute_int32(delta_x)
                           : absolute_int32(delta_y);

  if (step_count == 0) {
    return 0u;
  }

  int64_t fixed_x = (int64_t)start_x * Q16_ONE;
  int64_t fixed_y = (int64_t)start_y * Q16_ONE;
  int64_t fixed_x_increment = ((int64_t)delta_x * Q16_ONE) / step_count;
  int64_t fixed_y_increment = ((int64_t)delta_y * Q16_ONE) / step_count;
  size_t point_count = 0;

  for (int32_t i = 0; i <= step_count && point_count < capacity; ++i) {
    x_coords[point_count] = round_divide_to_nearest(fixed_x, Q16_ONE);
    y_coords[point_count] = round_divide_to_nearest(fixed_y, Q16_ONE);
    point_count += 1u;
    fixed_x += fixed_x_increment;
    fixed_y += fixed_y_increment;
  }

  return point_count;
}

/*
 * Draws several DDA line variants on a shared grid and folds the results into a
 * checksum. Returns an exit code derived from the checksum and the
 * argument-dependent start.
 */
int main(int argc, char **argv) {
  uint8_t grid[GRID_WIDTH * GRID_HEIGHT];
  Point points[POINT_CAPACITY];
  int32_t x_coords[POINT_CAPACITY];
  int32_t y_coords[POINT_CAPACITY];

  for (size_t i = 0; i < GRID_WIDTH * GRID_HEIGHT; ++i) {
    grid[i] = 0u;
  }

  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 0x7;
  int32_t start_x = seed;
  int32_t start_y = (seed + 1) & 0x7;
  int32_t end_x = 22 + (seed & 0x7);
  int32_t end_y = start_y + 9 + (seed & 0x3);
  uint32_t checksum = 0;

  checksum += dda_q16_truncation(grid, GRID_WIDTH, GRID_HEIGHT, start_x,
                                 start_y, end_x, end_y);
  checksum += dda_q16_rounding(grid, GRID_WIDTH, GRID_HEIGHT, start_x,
                               start_y + 2, end_x, end_y + 2);
  checksum += dda_q8_rounding(grid, GRID_WIDTH, GRID_HEIGHT, end_x, start_y,
                              start_x, end_y);
  checksum += dda_q16_pointer_walk(grid, GRID_WIDTH, GRID_HEIGHT, start_x,
                                   end_y, end_x, start_y);
  checksum +=
      dda_q16_split_major_axis(grid, GRID_WIDTH, GRID_HEIGHT, 3, 2, 11, 29);
  checksum += dda_q16_branchless_clipping(grid, GRID_WIDTH, GRID_HEIGHT, -3,
                                          start_y, end_x + 4, end_y);
  checksum += dda_q16_saturate_add(grid, GRID_WIDTH, GRID_HEIGHT, start_x, 12,
                                   end_x, 24, 40u);
  checksum += dda_q16_gradient(grid, GRID_WIDTH, GRID_HEIGHT, start_x, 18,
                               end_x, 28, 10u, 220u);
  checksum += dda_q16_anti_aliased_pair(grid, GRID_WIDTH, GRID_HEIGHT, start_x,
                                        4, end_x, 14);
  checksum += dda_q16_unrolled_by_two(grid, GRID_WIDTH, GRID_HEIGHT, start_x, 8,
                                      end_x, 16);

  size_t array_of_structs_count = dda_q16_record_array_of_structs(
      points, POINT_CAPACITY, start_x, start_y, end_x, end_y);
  size_t structure_of_arrays_count = dda_q16_record_structure_of_arrays(
      x_coords, y_coords, POINT_CAPACITY, start_x, start_y, end_x, end_y);

  for (size_t i = 0; i < array_of_structs_count; ++i) {
    checksum += (uint32_t)(points[i].x + points[i].y);
  }

  for (size_t i = 0; i < structure_of_arrays_count; ++i) {
    checksum += (uint32_t)(x_coords[i] ^ y_coords[i]);
  }

  for (size_t i = 0; i < GRID_WIDTH * GRID_HEIGHT; ++i) {
    checksum += grid[i];
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
