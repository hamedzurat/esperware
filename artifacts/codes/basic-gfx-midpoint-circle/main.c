// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define RECORD_CAPACITY 32

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

/*
 * Sets one pixel if it lies inside the grid, and returns 1 if it was set or 0
 * if it was clipped.
 */
static uint32_t plot_clipped_pixel(uint8_t *grid, size_t width, size_t height,
                                   int32_t x, int32_t y, uint8_t value) {
  if (x < 0 || y < 0 || (size_t)x >= width || (size_t)y >= height) {
    return 0u;
  }

  grid[(size_t)y * width + (size_t)x] = value;
  return 1u;
}

/*
 * Plots the eight octant-symmetric copies of a point around the center.
 * Returns the number of pixels that were set.
 */
static uint32_t plot_octant_symmetric_pixels(uint8_t *grid, size_t width,
                                             size_t height, int32_t center_x,
                                             int32_t center_y, int32_t x,
                                             int32_t y, uint8_t value) {
  uint32_t plotted_count = 0;

  plotted_count += plot_clipped_pixel(grid, width, height, center_x + x,
                                      center_y + y, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x - x,
                                      center_y + y, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x + x,
                                      center_y - y, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x - x,
                                      center_y - y, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x + y,
                                      center_y + x, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x - y,
                                      center_y + x, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x + y,
                                      center_y - x, value);
  plotted_count += plot_clipped_pixel(grid, width, height, center_x - y,
                                      center_y - x, value);

  return plotted_count;
}

/*
 * Draws a circle with the classic midpoint algorithm, recomputing the decision
 * from scratch. Returns the number of pixels that were set.
 */
uint32_t circle_midpoint_classic(uint8_t *grid, size_t width, size_t height,
                                 int32_t center_x, int32_t center_y,
                                 int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  uint32_t count = 0;

  while (x <= y) {
    count += plot_octant_symmetric_pixels(grid, width, height, center_x,
                                          center_y, x, y, 1u);

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return count;
}

/*
 * Draws a circle with the midpoint algorithm, updating the decision with
 * incremental steps. Returns the number of pixels that were set.
 */
uint32_t circle_midpoint_incremental(uint8_t *grid, size_t width, size_t height,
                                     int32_t center_x, int32_t center_y,
                                     int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  int32_t decision_step_x = 3;
  int32_t decision_step_y = 2 - 2 * radius;
  uint32_t count = 0;

  while (x <= y) {
    count += plot_octant_symmetric_pixels(grid, width, height, center_x,
                                          center_y, x, y, 2u);

    if (decision < 0) {
      decision += decision_step_x;
    } else {
      decision += decision_step_x + decision_step_y;
      decision_step_y += 2;
      y -= 1;
    }

    decision_step_x += 2;
    x += 1;
  }

  return count;
}

/*
 * Draws a circle with the Bresenham error term, which steps when the decision
 * is zero or negative. Returns the number of pixels that were set.
 */
uint32_t circle_bresenham_with_error(uint8_t *grid, size_t width, size_t height,
                                     int32_t center_x, int32_t center_y,
                                     int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 3 - 2 * radius;
  uint32_t count = 0;

  while (x <= y) {
    count += plot_octant_symmetric_pixels(grid, width, height, center_x,
                                          center_y, x, y, 3u);

    if (decision <= 0) {
      decision += 4 * x + 6;
    } else {
      decision += 4 * (x - y) + 10;
      y -= 1;
    }

    x += 1;
  }

  return count;
}

/*
 * Draws a circle with the midpoint algorithm, computing the y step without
 * branches. Returns the number of pixels that were set.
 */
uint32_t circle_midpoint_branchless(uint8_t *grid, size_t width, size_t height,
                                    int32_t center_x, int32_t center_y,
                                    int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  uint32_t count = 0;

  while (x <= y) {
    count += plot_octant_symmetric_pixels(grid, width, height, center_x,
                                          center_y, x, y, 4u);

    int32_t y_step = decision >= 0 ? 1 : 0;

    decision += 2 * x + 3 - y_step * (2 * y - 2);
    y -= y_step;
    x += 1;
  }

  return count;
}

/*
 * Draws a circle with the midpoint algorithm, plotting the axis and diagonal
 * points only once. Returns the number of pixels that were set.
 */
uint32_t circle_midpoint_unique_axes(uint8_t *grid, size_t width, size_t height,
                                     int32_t center_x, int32_t center_y,
                                     int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  uint32_t count = 0;

  while (x <= y) {
    if (x == 0) {
      count +=
          plot_clipped_pixel(grid, width, height, center_x, center_y + y, 5u);
      count +=
          plot_clipped_pixel(grid, width, height, center_x, center_y - y, 5u);
      count +=
          plot_clipped_pixel(grid, width, height, center_x + y, center_y, 5u);
      count +=
          plot_clipped_pixel(grid, width, height, center_x - y, center_y, 5u);
    } else if (x == y) {
      count += plot_clipped_pixel(grid, width, height, center_x + x,
                                  center_y + y, 5u);
      count += plot_clipped_pixel(grid, width, height, center_x - x,
                                  center_y + y, 5u);
      count += plot_clipped_pixel(grid, width, height, center_x + x,
                                  center_y - y, 5u);
      count += plot_clipped_pixel(grid, width, height, center_x - x,
                                  center_y - y, 5u);
    } else {
      count += plot_octant_symmetric_pixels(grid, width, height, center_x,
                                            center_y, x, y, 5u);
    }

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return count;
}

/*
 * Draws a circle through row pointers, which requires the whole circle to fit
 * in the grid. Returns the number of pixels that were set, or 0 if the circle
 * does not fit.
 */
uint32_t circle_midpoint_with_row_pointers(uint8_t *grid, size_t width,
                                           size_t height, int32_t center_x,
                                           int32_t center_y, int32_t radius) {
  if (center_x < radius || center_y < radius ||
      (size_t)(center_x + radius) >= width ||
      (size_t)(center_y + radius) >= height) {
    return 0u;
  }

  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  uint32_t count = 0;

  while (x <= y) {
    uint8_t *row_plus_y =
        grid + (size_t)(center_y + y) * width + (size_t)center_x;
    uint8_t *row_minus_y =
        grid + (size_t)(center_y - y) * width + (size_t)center_x;
    uint8_t *row_plus_x =
        grid + (size_t)(center_y + x) * width + (size_t)center_x;
    uint8_t *row_minus_x =
        grid + (size_t)(center_y - x) * width + (size_t)center_x;

    row_plus_y[x] = 6u;
    row_plus_y[-x] = 6u;
    row_minus_y[x] = 6u;
    row_minus_y[-x] = 6u;
    row_plus_x[y] = 6u;
    row_plus_x[-y] = 6u;
    row_minus_x[y] = 6u;
    row_minus_x[-y] = 6u;
    count += 8u;

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return count;
}

/*
 * Fills one row from start_x to end_x, clamping to the grid.
 * Returns the number of pixels that were set.
 */
static uint32_t draw_horizontal_line(uint8_t *grid, size_t width, size_t height,
                                     int32_t start_x, int32_t end_x, int32_t y,
                                     uint8_t value) {
  if (y < 0 || (size_t)y >= height) {
    return 0u;
  }

  if (start_x < 0) {
    start_x = 0;
  }

  if ((size_t)end_x >= width) {
    end_x = (int32_t)width - 1;
  }

  uint32_t plotted_count = 0;
  uint8_t *row = grid + (size_t)y * width;

  for (int32_t x = start_x; x <= end_x; ++x) {
    row[x] = value;
    plotted_count += 1u;
  }

  return plotted_count;
}

/*
 * Fills a circle with one scanline per octant edge, so rows may be drawn twice.
 * Returns the number of pixels that were set.
 */
uint32_t circle_filled_scanlines(uint8_t *grid, size_t width, size_t height,
                                 int32_t center_x, int32_t center_y,
                                 int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  uint32_t count = 0;

  while (x <= y) {
    count += draw_horizontal_line(grid, width, height, center_x - x,
                                  center_x + x, center_y + y, 7u);
    count += draw_horizontal_line(grid, width, height, center_x - x,
                                  center_x + x, center_y - y, 7u);
    count += draw_horizontal_line(grid, width, height, center_x - y,
                                  center_x + y, center_y + x, 7u);
    count += draw_horizontal_line(grid, width, height, center_x - y,
                                  center_x + y, center_y - x, 7u);

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return count;
}

/*
 * Fills a circle with one scanline per row, skipping rows that were already
 * drawn. Returns the number of pixels that were set.
 */
uint32_t circle_filled_no_overlap(uint8_t *grid, size_t width, size_t height,
                                  int32_t center_x, int32_t center_y,
                                  int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  int32_t previous_y = -1;
  uint32_t count = 0;

  while (x <= y) {
    if (x != 0) {
      count += draw_horizontal_line(grid, width, height, center_x - y,
                                    center_x + y, center_y + x, 8u);
      count += draw_horizontal_line(grid, width, height, center_x - y,
                                    center_x + y, center_y - x, 8u);
    } else {
      count += draw_horizontal_line(grid, width, height, center_x - y,
                                    center_x + y, center_y, 8u);
    }

    if (y != previous_y && y > x) {
      count += draw_horizontal_line(grid, width, height, center_x - x,
                                    center_x + x, center_y + y, 8u);
      count += draw_horizontal_line(grid, width, height, center_x - x,
                                    center_x + x, center_y - y, 8u);
      previous_y = y;
    }

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return count;
}

/*
 * Draws an annulus by testing each pixel's squared distance from the center.
 * Returns the number of pixels that were set.
 */
uint32_t circle_annulus_by_squared_distance(uint8_t *grid, size_t width,
                                            size_t height, int32_t center_x,
                                            int32_t center_y,
                                            int32_t inner_radius,
                                            int32_t outer_radius) {
  int64_t inner_radius_squared = (int64_t)inner_radius * inner_radius;
  int64_t outer_radius_squared = (int64_t)outer_radius * outer_radius;
  uint32_t count = 0;

  for (int32_t dy = -outer_radius; dy <= outer_radius; ++dy) {
    int64_t dy_squared = (int64_t)dy * dy;

    for (int32_t dx = -outer_radius; dx <= outer_radius; ++dx) {
      int64_t distance_squared = dy_squared + (int64_t)dx * dx;

      if (distance_squared >= inner_radius_squared &&
          distance_squared <= outer_radius_squared) {
        count += plot_clipped_pixel(grid, width, height, center_x + dx,
                                    center_y + dy, 9u);
      }
    }
  }

  return count;
}

/*
 * Stores the octant points of a circle as an array of structs, up to the
 * capacity. Returns the number of points stored.
 */
size_t circle_octant_records_array_of_structs(Point *points, size_t capacity,
                                              int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  size_t stored_count = 0;

  while (x <= y && stored_count < capacity) {
    points[stored_count].x = x;
    points[stored_count].y = y;
    stored_count += 1u;

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return stored_count;
}

/*
 * Stores the octant points of a circle in two separate arrays, up to the
 * capacity. Returns the number of points stored.
 */
size_t circle_octant_records_struct_of_arrays(int32_t *x_values,
                                              int32_t *y_values,
                                              size_t capacity, int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  size_t stored_count = 0;

  while (x <= y && stored_count < capacity) {
    x_values[stored_count] = x;
    y_values[stored_count] = y;
    stored_count += 1u;

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return stored_count;
}

/*
 * Returns a checksum of the midpoint walk for a circle, without drawing
 * anything.
 */
uint32_t circle_midpoint_checksum(int32_t center_x, int32_t center_y,
                                  int32_t radius) {
  int32_t x = 0;
  int32_t y = radius;
  int32_t decision = 1 - radius;
  uint32_t checksum = 0;

  while (x <= y) {
    checksum = checksum * 17u + (uint32_t)(center_x + x + 64) +
               (uint32_t)(center_y + y + 64) * 3u;

    if (decision < 0) {
      decision += 2 * x + 3;
    } else {
      decision += 2 * (x - y) + 5;
      y -= 1;
    }

    x += 1;
  }

  return checksum;
}

/*
 * Fills the pixels of a circular sector between two edge vectors, going
 * counterclockwise from the start edge to the end edge. The edges must span
 * less than a half turn, and their components and the radius must stay below
 * 2^30. Returns the number of pixels that were set.
 */
uint32_t circle_sector_coverage_by_cross_products(
    uint8_t *grid, size_t width, size_t height, int32_t center_x,
    int32_t center_y, int32_t radius, int32_t start_edge_x,
    int32_t start_edge_y, int32_t end_edge_x, int32_t end_edge_y,
    uint8_t value) {
  uint32_t count = 0;
  int64_t radius_squared = (int64_t)radius * radius;

  for (int32_t dy = -radius; dy <= radius; ++dy) {
    for (int32_t dx = -radius; dx <= radius; ++dx) {
      int64_t distance_squared = (int64_t)dx * dx + (int64_t)dy * dy;

      if (distance_squared > radius_squared) {
        continue;
      }

      int64_t start_cross =
          (int64_t)start_edge_x * dy - (int64_t)start_edge_y * dx;
      int64_t end_cross = (int64_t)dx * end_edge_y - (int64_t)dy * end_edge_x;

      if (start_cross >= 0 && end_cross >= 0) {
        count += plot_clipped_pixel(grid, width, height, center_x + dx,
                                    center_y + dy, value);
      }
    }
  }

  return count;
}

/*
 * Runs every circle variant on a generated grid and returns an exit code from
 * the checksum.
 */
int main(int argc, char **argv) {
  enum { GRID_WIDTH = 40, GRID_HEIGHT = 40 };

  uint8_t grid[GRID_WIDTH * GRID_HEIGHT];
  Point points[RECORD_CAPACITY];
  int32_t x_values[RECORD_CAPACITY];
  int32_t y_values[RECORD_CAPACITY];

  for (size_t index = 0; index < GRID_WIDTH * GRID_HEIGHT; ++index) {
    grid[index] = 0u;
  }

  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 0x7;
  int32_t center_x = 18 + (seed & 0x3);
  int32_t center_y = 18 + ((seed >> 1) & 0x3);
  int32_t radius = 7 + (seed & 0x7);
  uint32_t checksum = 0;

  checksum += circle_midpoint_classic(grid, GRID_WIDTH, GRID_HEIGHT, center_x,
                                      center_y, radius);
  checksum += circle_midpoint_incremental(grid, GRID_WIDTH, GRID_HEIGHT,
                                          center_x, center_y, radius + 1);
  checksum += circle_bresenham_with_error(grid, GRID_WIDTH, GRID_HEIGHT,
                                          center_x, center_y, radius + 2);
  checksum += circle_midpoint_branchless(grid, GRID_WIDTH, GRID_HEIGHT,
                                         center_x, center_y, radius);
  checksum += circle_midpoint_unique_axes(grid, GRID_WIDTH, GRID_HEIGHT,
                                          center_x, center_y, radius - 1);
  checksum += circle_midpoint_with_row_pointers(grid, GRID_WIDTH, GRID_HEIGHT,
                                                center_x, center_y, radius - 2);
  checksum += circle_filled_scanlines(grid, GRID_WIDTH, GRID_HEIGHT, center_x,
                                      center_y, radius - 3);
  checksum += circle_filled_no_overlap(grid, GRID_WIDTH, GRID_HEIGHT, center_x,
                                       center_y, radius - 2);
  checksum += circle_annulus_by_squared_distance(grid, GRID_WIDTH, GRID_HEIGHT,
                                                 center_x, center_y, radius - 2,
                                                 radius + 1);

  size_t struct_record_count =
      circle_octant_records_array_of_structs(points, RECORD_CAPACITY, radius);
  size_t array_record_count = circle_octant_records_struct_of_arrays(
      x_values, y_values, RECORD_CAPACITY, radius);

  for (size_t index = 0; index < struct_record_count; ++index) {
    checksum += (uint32_t)(points[index].x + points[index].y);
  }

  for (size_t index = 0; index < array_record_count; ++index) {
    checksum += (uint32_t)(x_values[index] ^ y_values[index]);
  }

  checksum += circle_midpoint_checksum(center_x, center_y, radius);

  for (size_t index = 0; index < GRID_WIDTH * GRID_HEIGHT; ++index) {
    checksum += grid[index];
  }

  uint32_t sector_pixel_count = circle_sector_coverage_by_cross_products(
      grid, GRID_WIDTH, GRID_HEIGHT, center_x, center_y, radius, 1, 0, 0, 1,
      10u);

  return (int)((checksum ^ sector_pixel_count) & 0x7fu) + (argv[0][0] == 0);
}
