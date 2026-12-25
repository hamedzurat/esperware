// @esw loop signed array static_local char struct
#include <stddef.h>
#include <stdint.h>

#define GRID_WIDTH 32
#define GRID_HEIGHT 32
#define POINT_CAPACITY 64
#define COORDINATE_BIAS 64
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
 * Draws a line in the first octant using a branch to choose each step.
 * Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_octant_zero_with_branch(uint8_t *grid, size_t grid_width,
                                           size_t grid_height, int32_t start_x,
                                           int32_t start_y, int32_t end_x,
                                           int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t decision = 2 * delta_y - delta_x;
  int32_t y = start_y;
  uint32_t count = 0;

  for (int32_t x = start_x; x <= end_x; ++x) {
    if (x >= 0 && y >= 0 && (size_t)x < grid_width && (size_t)y < grid_height) {
      grid[(size_t)y * grid_width + (size_t)x] = 1u;
      count += 1u;
    }

    if (decision > 0) {
      y += 1;
      decision += 2 * (delta_y - delta_x);
    } else {
      decision += 2 * delta_y;
    }
  }

  return count;
}

/*
 * Draws a line in the first octant, computing each y step arithmetically
 * instead of branching. Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_octant_zero_branchless(uint8_t *grid, size_t grid_width,
                                          size_t grid_height, int32_t start_x,
                                          int32_t start_y, int32_t end_x,
                                          int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t decision = 2 * delta_y - delta_x;
  int32_t y = start_y;
  uint32_t count = 0;

  for (int32_t x = start_x; x <= end_x; ++x) {
    if (x >= 0 && y >= 0 && (size_t)x < grid_width && (size_t)y < grid_height) {
      grid[(size_t)y * grid_width + (size_t)x] = 2u;
      count += 1u;
    }

    int32_t y_step = decision > 0 ? 1 : 0;

    y += y_step;
    decision += 2 * delta_y - 2 * delta_x * y_step;
  }

  return count;
}

/*
 * Draws a line in the first octant by advancing a pixel pointer through the
 * grid. Returns the number of pixels written, or 0 if the line does not fit in
 * the grid.
 */
uint32_t bresenham_octant_zero_pointer_stride(uint8_t *grid, size_t grid_width,
                                              size_t grid_height,
                                              int32_t start_x, int32_t start_y,
                                              int32_t end_x, int32_t end_y) {
  if (start_x < 0 || start_y < 0 || end_x < start_x ||
      (size_t)end_x >= grid_width || (size_t)end_y >= grid_height) {
    return 0u;
  }

  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t decision = 2 * delta_y - delta_x;
  uint8_t *pixel_pointer =
      grid + (size_t)start_y * grid_width + (size_t)start_x;
  uint32_t count = 0;

  for (int32_t i = 0; i <= delta_x; ++i) {
    *pixel_pointer = 3u;
    count += 1u;

    if (decision > 0) {
      pixel_pointer += grid_width + 1u;
      decision += 2 * (delta_y - delta_x);
    } else {
      pixel_pointer += 1u;
      decision += 2 * delta_y;
    }
  }

  return count;
}

/*
 * Draws a line in the first octant, processing two x steps per loop iteration.
 * Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_octant_zero_unrolled_by_two(uint8_t *grid, size_t grid_width,
                                               size_t grid_height,
                                               int32_t start_x, int32_t start_y,
                                               int32_t end_x, int32_t end_y) {
  int32_t delta_x = end_x - start_x;
  int32_t delta_y = end_y - start_y;
  int32_t decision = 2 * delta_y - delta_x;
  int32_t x = start_x;
  int32_t y = start_y;
  uint32_t count = 0;

  while (x + 1 <= end_x) {
    if (x >= 0 && y >= 0 && (size_t)x < grid_width && (size_t)y < grid_height) {
      grid[(size_t)y * grid_width + (size_t)x] = 4u;
      count += 1u;
    }

    int32_t first_step = decision > 0 ? 1 : 0;

    y += first_step;
    decision += 2 * delta_y - 2 * delta_x * first_step;
    x += 1;

    if (x >= 0 && y >= 0 && (size_t)x < grid_width && (size_t)y < grid_height) {
      grid[(size_t)y * grid_width + (size_t)x] = 4u;
      count += 1u;
    }

    int32_t second_step = decision > 0 ? 1 : 0;

    y += second_step;
    decision += 2 * delta_y - 2 * delta_x * second_step;
    x += 1;
  }

  if (x <= end_x && x >= 0 && y >= 0 && (size_t)x < grid_width &&
      (size_t)y < grid_height) {
    grid[(size_t)y * grid_width + (size_t)x] = 4u;
    count += 1u;
  }

  return count;
}

/*
 * Draws a line in any octant by stepping both axes with a running error term.
 * Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_all_octants_error_term(uint8_t *grid, size_t grid_width,
                                          size_t grid_height, int32_t start_x,
                                          int32_t start_y, int32_t end_x,
                                          int32_t end_y) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t error_term = delta_x - delta_y;
  uint32_t count = 0;

  for (;;) {
    if (start_x >= 0 && start_y >= 0 && (size_t)start_x < grid_width &&
        (size_t)start_y < grid_height) {
      grid[(size_t)start_y * grid_width + (size_t)start_x] = 5u;
      count += 1u;
    }

    if (start_x == end_x && start_y == end_y) {
      break;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
    }
  }

  return count;
}

/*
 * Draws a line in any octant by swapping axes so that the line is shallow, then
 * stepping along x. Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_all_octants_swap(uint8_t *grid, size_t grid_width,
                                    size_t grid_height, int32_t start_x,
                                    int32_t start_y, int32_t end_x,
                                    int32_t end_y) {
  int32_t is_steep =
      absolute_int32(end_y - start_y) > absolute_int32(end_x - start_x);

  if (is_steep) {
    int32_t swapped_value = start_x;

    start_x = start_y;
    start_y = swapped_value;
    swapped_value = end_x;
    end_x = end_y;
    end_y = swapped_value;
  }

  if (start_x > end_x) {
    int32_t swapped_value = start_x;

    start_x = end_x;
    end_x = swapped_value;
    swapped_value = start_y;
    start_y = end_y;
    end_y = swapped_value;
  }

  int32_t delta_x = end_x - start_x;
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t error_term = delta_x / 2;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t y = start_y;
  uint32_t count = 0;

  for (int32_t x = start_x; x <= end_x; ++x) {
    int32_t pixel_x = is_steep ? y : x;
    int32_t pixel_y = is_steep ? x : y;

    if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
        (size_t)pixel_y < grid_height) {
      grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 6u;
      count += 1u;
    }

    error_term -= delta_y;

    if (error_term < 0) {
      y += step_y;
      error_term += delta_x;
    }
  }

  return count;
}

/*
 * Draws a line by choosing the major axis first and stepping only that axis in
 * each loop. Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_split_steep(uint8_t *grid, size_t grid_width,
                               size_t grid_height, int32_t start_x,
                               int32_t start_y, int32_t end_x, int32_t end_y) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  uint32_t count = 0;

  if (delta_x >= delta_y) {
    int32_t decision = 2 * delta_y - delta_x;

    for (int32_t i = 0; i <= delta_x; ++i) {
      if (start_x >= 0 && start_y >= 0 && (size_t)start_x < grid_width &&
          (size_t)start_y < grid_height) {
        grid[(size_t)start_y * grid_width + (size_t)start_x] = 7u;
        count += 1u;
      }

      if (decision > 0) {
        start_y += step_y;
        decision -= 2 * delta_x;
      }

      decision += 2 * delta_y;
      start_x += step_x;
    }
  } else {
    int32_t decision = 2 * delta_x - delta_y;

    for (int32_t i = 0; i <= delta_y; ++i) {
      if (start_x >= 0 && start_y >= 0 && (size_t)start_x < grid_width &&
          (size_t)start_y < grid_height) {
        grid[(size_t)start_y * grid_width + (size_t)start_x] = 7u;
        count += 1u;
      }

      if (decision > 0) {
        start_x += step_x;
        decision -= 2 * delta_y;
      }

      decision += 2 * delta_x;
      start_y += step_y;
    }
  }

  return count;
}

/*
 * Draws a three pixel thick line by stamping offset copies of each pixel along
 * the line. Returns the number of pixels written inside the grid, counting
 * repeated writes.
 */
uint32_t bresenham_thick_cross(uint8_t *grid, size_t grid_width,
                               size_t grid_height, int32_t start_x,
                               int32_t start_y, int32_t end_x, int32_t end_y) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t error_term = delta_x - delta_y;
  uint32_t count = 0;

  for (;;) {
    static const int32_t thickness_offsets[3] = {0, -1, 1};

    for (size_t k = 0; k < 3; ++k) {
      int32_t pixel_x =
          start_x + (delta_x < delta_y ? thickness_offsets[k] : 0);
      int32_t pixel_y =
          start_y + (delta_x >= delta_y ? thickness_offsets[k] : 0);

      if (pixel_x >= 0 && pixel_y >= 0 && (size_t)pixel_x < grid_width &&
          (size_t)pixel_y < grid_height) {
        grid[(size_t)pixel_y * grid_width + (size_t)pixel_x] = 8u;
        count += 1u;
      }
    }

    if (start_x == end_x && start_y == end_y) {
      break;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
    }
  }

  return count;
}

/*
 * Draws a line with a repeating bit pattern, writing a pixel only where the
 * pattern bit is set. Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_dashed_mask(uint8_t *grid, size_t grid_width,
                               size_t grid_height, int32_t start_x,
                               int32_t start_y, int32_t end_x, int32_t end_y,
                               uint32_t pattern) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t error_term = delta_x - delta_y;
  uint32_t pattern_bit_index = 0;
  uint32_t count = 0;

  for (;;) {
    if (((pattern >> (pattern_bit_index & 0x1fu)) & 1u) != 0u && start_x >= 0 &&
        start_y >= 0 && (size_t)start_x < grid_width &&
        (size_t)start_y < grid_height) {
      grid[(size_t)start_y * grid_width + (size_t)start_x] = 9u;
      count += 1u;
    }

    if (start_x == end_x && start_y == end_y) {
      break;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
    }

    pattern_bit_index += 1u;
  }

  return count;
}

/*
 * Draws a line from both ends toward the middle, writing two pixels per step.
 * Returns the number of pixels written inside the grid.
 */
uint32_t bresenham_symmetric_ends(uint8_t *grid, size_t grid_width,
                                  size_t grid_height, int32_t start_x,
                                  int32_t start_y, int32_t end_x,
                                  int32_t end_y) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t step_count = delta_x >= delta_y ? delta_x : delta_y;
  int32_t half_step_count = step_count / 2;
  int32_t error_term = delta_x - delta_y;
  uint32_t count = 0;

  for (int32_t i = 0; i <= half_step_count; ++i) {
    if (start_x >= 0 && start_y >= 0 && (size_t)start_x < grid_width &&
        (size_t)start_y < grid_height) {
      grid[(size_t)start_y * grid_width + (size_t)start_x] = 10u;
      count += 1u;
    }

    if (end_x >= 0 && end_y >= 0 && (size_t)end_x < grid_width &&
        (size_t)end_y < grid_height) {
      grid[(size_t)end_y * grid_width + (size_t)end_x] = 10u;
      count += 1u;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
      end_x -= step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
      end_y -= step_y;
    }
  }

  return count;
}

/*
 * Records each pixel of a line into output_points, up to capacity entries.
 * Returns the number of points on the line, which may exceed capacity.
 */
size_t bresenham_record_points(Point *output_points, size_t capacity,
                               int32_t start_x, int32_t start_y, int32_t end_x,
                               int32_t end_y) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t error_term = delta_x - delta_y;
  size_t point_count = 0;

  for (;;) {
    if (point_count < capacity) {
      output_points[point_count].x = start_x;
      output_points[point_count].y = start_y;
      point_count += 1u;
    }

    if (start_x == end_x && start_y == end_y) {
      break;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
    }
  }

  return point_count;
}

/*
 * Walks a line without drawing and folds every visited coordinate into a
 * checksum. Returns the checksum of all visited coordinates.
 */
uint32_t bresenham_checksum_only(int32_t start_x, int32_t start_y,
                                 int32_t end_x, int32_t end_y) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t error_term = delta_x - delta_y;
  uint32_t checksum = 0;

  for (;;) {
    checksum = checksum * 31u + (uint32_t)(start_x + COORDINATE_BIAS) * 3u +
               (uint32_t)(start_y + COORDINATE_BIAS);

    if (start_x == end_x && start_y == end_y) {
      break;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
    }
  }

  return checksum;
}

/*
 * Checks whether a radio line between two antennas clears the terrain cells it
 * crosses. Returns 1 if no cell rises above the straight sight line, or 0 if a
 * cell blocks it or leaves the grid.
 */
int bresenham_terrain_line_of_sight(const int32_t *terrain_heights,
                                    size_t grid_width, size_t grid_height,
                                    int32_t start_x, int32_t start_y,
                                    int32_t end_x, int32_t end_y,
                                    int32_t start_height, int32_t end_height) {
  int32_t delta_x = absolute_int32(end_x - start_x);
  int32_t delta_y = absolute_int32(end_y - start_y);
  int32_t step_x = start_x < end_x ? 1 : -1;
  int32_t step_y = start_y < end_y ? 1 : -1;
  int32_t error_term = delta_x - delta_y;
  int32_t total_steps = delta_x > delta_y ? delta_x : delta_y;
  int64_t scale = total_steps > 0 ? total_steps : 1;
  int32_t step_index = 0;

  for (;;) {
    if (start_x < 0 || start_y < 0 || (size_t)start_x >= grid_width ||
        (size_t)start_y >= grid_height) {
      return 0;
    }

    int64_t terrain_scaled =
        (int64_t)
            terrain_heights[(size_t)start_y * grid_width + (size_t)start_x] *
        scale;
    int64_t sight_scaled =
        (int64_t)start_height * scale +
        ((int64_t)end_height - (int64_t)start_height) * step_index;

    if (terrain_scaled > sight_scaled) {
      return 0;
    }

    if (start_x == end_x && start_y == end_y) {
      return 1;
    }

    int32_t doubled_error = 2 * error_term;

    if (doubled_error > -delta_y) {
      error_term -= delta_y;
      start_x += step_x;
    }

    if (doubled_error < delta_x) {
      error_term += delta_x;
      start_y += step_y;
    }

    step_index += 1;
  }
}

/*
 * Runs every line variant on a shared grid and folds the results into a
 * checksum. Returns an exit code derived from the checksum and the
 * argument-dependent start.
 */
int main(int argc, char **argv) {
  uint8_t grid[GRID_WIDTH * GRID_HEIGHT];
  Point points[POINT_CAPACITY];

  for (size_t i = 0; i < GRID_WIDTH * GRID_HEIGHT; ++i) {
    grid[i] = 0u;
  }

  int32_t base = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 0x7;
  int32_t start_x = base;
  int32_t start_y = (base + 2) & 0x7;
  int32_t end_x = 22 + (base & 0x7);
  int32_t end_y = start_y + 8 + (base & 0x3);
  uint32_t checksum = 0;

  checksum += bresenham_octant_zero_with_branch(grid, GRID_WIDTH, GRID_HEIGHT,
                                                start_x, start_y, end_x, end_y);
  checksum += bresenham_octant_zero_branchless(
      grid, GRID_WIDTH, GRID_HEIGHT, start_x, start_y + 1, end_x, end_y + 1);
  checksum += bresenham_octant_zero_pointer_stride(
      grid, GRID_WIDTH, GRID_HEIGHT, start_x, start_y + 2, end_x, end_y + 2);
  checksum += bresenham_octant_zero_unrolled_by_two(
      grid, GRID_WIDTH, GRID_HEIGHT, start_x, start_y + 3, end_x, end_y + 3);
  checksum += bresenham_all_octants_error_term(grid, GRID_WIDTH, GRID_HEIGHT,
                                               end_x, start_y, start_x, end_y);
  checksum += bresenham_all_octants_swap(grid, GRID_WIDTH, GRID_HEIGHT, start_x,
                                         end_y, end_x, start_y);
  checksum += bresenham_split_steep(grid, GRID_WIDTH, GRID_HEIGHT, start_x + 4,
                                    2, start_x + 10, 29);
  checksum += bresenham_thick_cross(grid, GRID_WIDTH, GRID_HEIGHT, start_x, 15,
                                    end_x, 20);
  checksum += bresenham_dashed_mask(grid, GRID_WIDTH, GRID_HEIGHT, start_x, 5,
                                    end_x, 25, 0x3333cc0fu);
  checksum +=
      bresenham_symmetric_ends(grid, GRID_WIDTH, GRID_HEIGHT, 1, 28, 30, 4);

  size_t point_count = bresenham_record_points(points, POINT_CAPACITY, start_x,
                                               start_y, end_x, end_y);

  for (size_t i = 0; i < point_count; ++i) {
    checksum += (uint32_t)(points[i].x + points[i].y);
  }

  checksum += bresenham_checksum_only(start_x, start_y, end_x, end_y);

  for (size_t i = 0; i < GRID_WIDTH * GRID_HEIGHT; ++i) {
    checksum += grid[i];
  }

  int32_t terrain_heights[GRID_WIDTH * GRID_HEIGHT];

  for (size_t i = 0; i < GRID_WIDTH * GRID_HEIGHT; ++i) {
    terrain_heights[i] = (int32_t)(i % 7);
  }

  int terrain_line_is_clear =
      bresenham_terrain_line_of_sight(terrain_heights, GRID_WIDTH, GRID_HEIGHT,
                                      start_x, start_y, end_x, end_y, 4, 4);

  return (int)((checksum ^ (uint32_t)terrain_line_is_clear) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
