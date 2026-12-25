// @esw loop switch signed array static_local char enum struct
#include <stddef.h>
#include <stdint.h>

#define CELL_SIZE 256
#define HALF_CELL_SIZE 128
#define FRACTION_SCALE 256
#define FRACTION_MIDPOINT 128
#define PACKED_BUFFER_SIZE 128

typedef struct ContourSegment {
  int32_t start_x;
  int32_t start_y;
  int32_t end_x;
  int32_t end_y;
} ContourSegment;

/*
 * Returns the offset of the isolevel crossing along an edge, in 1/256 units,
 * clamped to 0 through 256.
 */
static int32_t interpolate_edge_position(int32_t start_value, int32_t end_value,
                                         int32_t isolevel) {
  int32_t value_difference = end_value - start_value;

  if (value_difference == 0) {
    return FRACTION_MIDPOINT;
  }

  int32_t scaled_fraction =
      ((isolevel - start_value) * FRACTION_SCALE) / value_difference;

  if (scaled_fraction < 0) {
    scaled_fraction = 0;
  }

  if (scaled_fraction > FRACTION_SCALE) {
    scaled_fraction = FRACTION_SCALE;
  }

  return scaled_fraction;
}

/*
 * Returns the 4-bit case index of a cell, setting one bit per corner at or
 * above the isolevel. Bit 0 is bottom_left, bit 1 is bottom_right, bit 2 is
 * top_right and bit 3 is top_left.
 */
uint8_t marching_squares_case_index_with_branches(int32_t top_left,
                                                  int32_t top_right,
                                                  int32_t bottom_right,
                                                  int32_t bottom_left,
                                                  int32_t isolevel) {
  uint8_t case_index = 0u;

  if (bottom_left >= isolevel) {
    case_index |= 0x1u;
  }

  if (bottom_right >= isolevel) {
    case_index |= 0x2u;
  }

  if (top_right >= isolevel) {
    case_index |= 0x4u;
  }

  if (top_left >= isolevel) {
    case_index |= 0x8u;
  }

  return case_index;
}

/*
 * Returns the same 4-bit case index as the branching version, computed without
 * if statements.
 */
uint8_t marching_squares_case_index_branchless(int32_t top_left,
                                               int32_t top_right,
                                               int32_t bottom_right,
                                               int32_t bottom_left,
                                               int32_t isolevel) {
  uint32_t bottom_left_bit = bottom_left >= isolevel ? 0x1u : 0u;
  uint32_t bottom_right_bit = bottom_right >= isolevel ? 0x2u : 0u;
  uint32_t top_right_bit = top_right >= isolevel ? 0x4u : 0u;
  uint32_t top_left_bit = top_left >= isolevel ? 0x8u : 0u;

  return (uint8_t)(bottom_left_bit | bottom_right_bit | top_right_bit |
                   top_left_bit);
}

/*
 * Returns the number of segments for a case index, found with a switch.
 */
uint32_t marching_squares_count_segments_with_switch(uint8_t case_index) {
  switch (case_index & 0xfu) {
  case 0:
  case 15:
    return 0u;
  case 5:
  case 10:
    return 2u;
  default:
    return 1u;
  }
}

/*
 * Returns the number of segments for a case index, read from a lookup table.
 */
uint32_t marching_squares_count_segments_with_lut(uint8_t case_index) {
  static const uint8_t segment_count_table[16] = {
      0u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 0u};

  return segment_count_table[case_index & 0xfu];
}

/*
 * Writes the segments of a cell cut through its edge midpoints, and returns how
 * many were written.
 */
size_t marching_squares_emit_midpoint_cell(uint8_t case_index, int32_t cell_x,
                                           int32_t cell_y,
                                           ContourSegment *out_segments) {
  int32_t left_x = cell_x * CELL_SIZE;
  int32_t top_y = cell_y * CELL_SIZE;
  int32_t mid_x = left_x + HALF_CELL_SIZE;
  int32_t mid_y = top_y + HALF_CELL_SIZE;
  int32_t right_x = left_x + CELL_SIZE;
  int32_t bottom_y = top_y + CELL_SIZE;

  switch (case_index & 0xfu) {
  case 1:
  case 14:
    out_segments[0] = (ContourSegment){left_x, mid_y, mid_x, bottom_y};
    return 1u;
  case 2:
  case 13:
    out_segments[0] = (ContourSegment){mid_x, bottom_y, right_x, mid_y};
    return 1u;
  case 3:
  case 12:
    out_segments[0] = (ContourSegment){left_x, mid_y, right_x, mid_y};
    return 1u;
  case 4:
  case 11:
    out_segments[0] = (ContourSegment){mid_x, top_y, right_x, mid_y};
    return 1u;
  case 6:
  case 9:
    out_segments[0] = (ContourSegment){mid_x, top_y, mid_x, bottom_y};
    return 1u;
  case 7:
  case 8:
    out_segments[0] = (ContourSegment){left_x, mid_y, mid_x, top_y};
    return 1u;
  case 5:
    out_segments[0] = (ContourSegment){left_x, mid_y, mid_x, top_y};
    out_segments[1] = (ContourSegment){mid_x, bottom_y, right_x, mid_y};
    return 2u;
  case 10:
    out_segments[0] = (ContourSegment){left_x, mid_y, mid_x, bottom_y};
    out_segments[1] = (ContourSegment){mid_x, top_y, right_x, mid_y};
    return 2u;
  default:
    return 0u;
  }
}

/*
 * Writes the segments of a cell whose edges are cut at interpolated crossing
 * points. Returns the number of segments written.
 */
size_t marching_squares_emit_linear_cell(int32_t top_left, int32_t top_right,
                                         int32_t bottom_right,
                                         int32_t bottom_left, int32_t isolevel,
                                         int32_t cell_x, int32_t cell_y,
                                         ContourSegment *out_segments) {
  uint8_t case_index = marching_squares_case_index_branchless(
      top_left, top_right, bottom_right, bottom_left, isolevel);
  int32_t left_x = cell_x * CELL_SIZE;
  int32_t top_y = cell_y * CELL_SIZE;
  int32_t top_x =
      left_x + interpolate_edge_position(top_left, top_right, isolevel);
  int32_t bottom_x =
      left_x + interpolate_edge_position(bottom_left, bottom_right, isolevel);
  int32_t left_y =
      top_y + interpolate_edge_position(top_left, bottom_left, isolevel);
  int32_t right_y =
      top_y + interpolate_edge_position(top_right, bottom_right, isolevel);
  int32_t right_x = left_x + CELL_SIZE;
  int32_t bottom_y = top_y + CELL_SIZE;

  switch (case_index) {
  case 1:
  case 14:
    out_segments[0] = (ContourSegment){left_x, left_y, bottom_x, bottom_y};
    return 1u;
  case 2:
  case 13:
    out_segments[0] = (ContourSegment){bottom_x, bottom_y, right_x, right_y};
    return 1u;
  case 3:
  case 12:
    out_segments[0] = (ContourSegment){left_x, left_y, right_x, right_y};
    return 1u;
  case 4:
  case 11:
    out_segments[0] = (ContourSegment){top_x, top_y, right_x, right_y};
    return 1u;
  case 6:
  case 9:
    out_segments[0] = (ContourSegment){top_x, top_y, bottom_x, bottom_y};
    return 1u;
  case 7:
  case 8:
    out_segments[0] = (ContourSegment){left_x, left_y, top_x, top_y};
    return 1u;
  case 5:
    out_segments[0] = (ContourSegment){left_x, left_y, top_x, top_y};
    out_segments[1] = (ContourSegment){bottom_x, bottom_y, right_x, right_y};
    return 2u;
  case 10:
    out_segments[0] = (ContourSegment){left_x, left_y, bottom_x, bottom_y};
    out_segments[1] = (ContourSegment){top_x, top_y, right_x, right_y};
    return 2u;
  default:
    return 0u;
  }
}

/*
 * Writes the segments of a cell, choosing how to join the saddle cases by the
 * center value. Returns the number of segments written.
 */
size_t marching_squares_resolve_saddle_center(
    int32_t top_left, int32_t top_right, int32_t bottom_right,
    int32_t bottom_left, int32_t isolevel, int32_t cell_x, int32_t cell_y,
    ContourSegment *out_segments) {
  uint8_t case_index = marching_squares_case_index_branchless(
      top_left, top_right, bottom_right, bottom_left, isolevel);

  if (case_index != 5u && case_index != 10u) {
    return marching_squares_emit_linear_cell(top_left, top_right, bottom_right,
                                             bottom_left, isolevel, cell_x,
                                             cell_y, out_segments);
  }

  int32_t left_x = cell_x * CELL_SIZE;
  int32_t top_y = cell_y * CELL_SIZE;
  int32_t top_x =
      left_x + interpolate_edge_position(top_left, top_right, isolevel);
  int32_t bottom_x =
      left_x + interpolate_edge_position(bottom_left, bottom_right, isolevel);
  int32_t left_y =
      top_y + interpolate_edge_position(top_left, bottom_left, isolevel);
  int32_t right_y =
      top_y + interpolate_edge_position(top_right, bottom_right, isolevel);
  int32_t right_x = left_x + CELL_SIZE;
  int32_t bottom_y = top_y + CELL_SIZE;
  int32_t is_center_high =
      (top_left + top_right + bottom_right + bottom_left) >= 4 * isolevel;
  int32_t should_join_top_left_bottom_right =
      (case_index == 5u) ? is_center_high : !is_center_high;

  if (should_join_top_left_bottom_right) {
    out_segments[0] = (ContourSegment){left_x, left_y, bottom_x, bottom_y};
    out_segments[1] = (ContourSegment){top_x, top_y, right_x, right_y};
  } else {
    out_segments[0] = (ContourSegment){left_x, left_y, top_x, top_y};
    out_segments[1] = (ContourSegment){bottom_x, bottom_y, right_x, right_y};
  }

  return 2u;
}

/*
 * Returns the total segment count over the grid, sweeping row by row and
 * reading each corner directly.
 */
uint32_t marching_squares_sweep_row_major(const int32_t *field, size_t width,
                                          size_t height, int32_t isolevel) {
  uint32_t total_segment_count = 0;

  for (size_t row = 0; row + 1u < height; ++row) {
    for (size_t column = 0; column + 1u < width; ++column) {
      int32_t top_left = field[row * width + column];
      int32_t top_right = field[row * width + column + 1u];
      int32_t bottom_left = field[(row + 1u) * width + column];
      int32_t bottom_right = field[(row + 1u) * width + column + 1u];
      uint8_t case_index = marching_squares_case_index_with_branches(
          top_left, top_right, bottom_right, bottom_left, isolevel);

      total_segment_count +=
          marching_squares_count_segments_with_switch(case_index);
    }
  }

  return total_segment_count;
}

/*
 * Returns the total segment count over the grid, reusing the previous column's
 * corners.
 */
uint32_t marching_squares_sweep_with_row_cache(const int32_t *field,
                                               size_t width, size_t height,
                                               int32_t isolevel) {
  uint32_t total_segment_count = 0;

  for (size_t row = 0; row + 1u < height; ++row) {
    const int32_t *top_row = field + row * width;
    const int32_t *bottom_row = top_row + width;
    uint32_t top_left = top_row[0] >= isolevel ? 1u : 0u;
    uint32_t bottom_left = bottom_row[0] >= isolevel ? 1u : 0u;

    for (size_t column = 0; column + 1u < width; ++column) {
      uint32_t top_right = top_row[column + 1u] >= isolevel ? 1u : 0u;
      uint32_t bottom_right = bottom_row[column + 1u] >= isolevel ? 1u : 0u;
      uint8_t case_index = (uint8_t)(bottom_left | (bottom_right << 1) |
                                     (top_right << 2) | (top_left << 3));

      total_segment_count +=
          marching_squares_count_segments_with_lut(case_index);
      top_left = top_right;
      bottom_left = bottom_right;
    }
  }

  return total_segment_count;
}

/*
 * Packs two 4-bit case indices into each byte, stopping early when the buffer
 * is full. Returns the number of cells packed.
 */
size_t marching_squares_pack_cell_nibbles(const int32_t *field, size_t width,
                                          size_t height, int32_t isolevel,
                                          uint8_t *packed,
                                          size_t packed_capacity) {
  size_t cell_index = 0;

  for (size_t row = 0; row + 1u < height; ++row) {
    for (size_t column = 0; column + 1u < width; ++column) {
      size_t byte_index = cell_index >> 1;

      if (byte_index >= packed_capacity) {
        return cell_index;
      }

      uint8_t case_index = marching_squares_case_index_branchless(
          field[row * width + column], field[row * width + column + 1u],
          field[(row + 1u) * width + column + 1u],
          field[(row + 1u) * width + column], isolevel);

      if ((cell_index & 0x1u) == 0u) {
        packed[byte_index] = case_index;
      } else {
        packed[byte_index] |= (uint8_t)(case_index << 4);
      }

      cell_index += 1u;
    }
  }

  return cell_index;
}

/*
 * Returns the number of horizontal and vertical isolevel crossings, combined
 * into one value.
 */
uint32_t marching_squares_count_edge_crossings(const int32_t *field,
                                               size_t width, size_t height,
                                               int32_t isolevel) {
  uint32_t horizontal_crossings = 0;
  uint32_t vertical_crossings = 0;

  for (size_t row = 0; row < height; ++row) {
    const int32_t *row_values = field + row * width;

    for (size_t column = 0; column + 1u < width; ++column) {
      uint32_t first_state = row_values[column] >= isolevel ? 1u : 0u;
      uint32_t second_state = row_values[column + 1u] >= isolevel ? 1u : 0u;

      horizontal_crossings += first_state ^ second_state;
    }
  }

  for (size_t row = 0; row + 1u < height; ++row) {
    const int32_t *top_row = field + row * width;
    const int32_t *bottom_row = top_row + width;

    for (size_t column = 0; column < width; ++column) {
      uint32_t top_state = top_row[column] >= isolevel ? 1u : 0u;
      uint32_t bottom_state = bottom_row[column] >= isolevel ? 1u : 0u;

      vertical_crossings += top_state ^ bottom_state;
    }
  }

  return (horizontal_crossings << 16) ^ vertical_crossings;
}

/*
 * Returns a checksum of the segment count and the bounding box of all contour
 * segments. Returns 0 when there are no segments.
 */
uint32_t marching_squares_contour_bbox_checksum(const int32_t *field,
                                                size_t width, size_t height,
                                                int32_t isolevel) {
  int32_t min_x = 0x7fffffff;
  int32_t max_x = -0x7fffffff;
  int32_t min_y = 0x7fffffff;
  int32_t max_y = -0x7fffffff;
  uint32_t total_segment_count = 0;
  ContourSegment segments[2];

  for (size_t row = 0; row + 1u < height; ++row) {
    for (size_t column = 0; column + 1u < width; ++column) {
      size_t resolved_count = marching_squares_resolve_saddle_center(
          field[row * width + column], field[row * width + column + 1u],
          field[(row + 1u) * width + column + 1u],
          field[(row + 1u) * width + column], isolevel, (int32_t)column,
          (int32_t)row, segments);

      for (size_t index = 0; index < resolved_count; ++index) {
        if (segments[index].start_x < min_x) {
          min_x = segments[index].start_x;
        }

        if (segments[index].start_x > max_x) {
          max_x = segments[index].start_x;
        }

        if (segments[index].end_x < min_x) {
          min_x = segments[index].end_x;
        }

        if (segments[index].end_x > max_x) {
          max_x = segments[index].end_x;
        }

        if (segments[index].start_y < min_y) {
          min_y = segments[index].start_y;
        }

        if (segments[index].start_y > max_y) {
          max_y = segments[index].start_y;
        }

        if (segments[index].end_y < min_y) {
          min_y = segments[index].end_y;
        }

        if (segments[index].end_y > max_y) {
          max_y = segments[index].end_y;
        }

        total_segment_count += 1u;
      }
    }
  }

  if (total_segment_count == 0u) {
    return 0u;
  }

  return total_segment_count + (uint32_t)((max_x - min_x) + (max_y - min_y));
}

/*
 * Runs every marching squares variant on a generated field and returns an exit
 * code from the checksum.
 */
int main(int argc, char **argv) {
  enum { GRID_WIDTH = 12, GRID_HEIGHT = 12 };

  int32_t field[GRID_WIDTH * GRID_HEIGHT];
  uint8_t packed[PACKED_BUFFER_SIZE];
  ContourSegment segments[2];
  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 0x7;

  for (size_t row = 0; row < GRID_HEIGHT; ++row) {
    for (size_t column = 0; column < GRID_WIDTH; ++column) {
      int32_t delta_x = (int32_t)column - (5 + (seed & 0x1));
      int32_t delta_y = (int32_t)row - (5 + ((seed >> 1) & 0x1));

      field[row * GRID_WIDTH + column] =
          64 - (delta_x * delta_x + delta_y * delta_y) * 3 + seed;
    }
  }

  int32_t isolevel = 24 + (seed & 0x3) * 4;
  uint32_t checksum = 0;
  uint8_t first_case_index = marching_squares_case_index_with_branches(
      field[0], field[1], field[GRID_WIDTH + 1], field[GRID_WIDTH], isolevel);
  uint8_t second_case_index = marching_squares_case_index_branchless(
      field[2], field[3], field[GRID_WIDTH + 3], field[GRID_WIDTH + 2],
      isolevel);

  checksum += marching_squares_count_segments_with_switch(first_case_index) +
              marching_squares_count_segments_with_lut(second_case_index);

  size_t midpoint_count =
      marching_squares_emit_midpoint_cell(5u, 2, 3, segments);

  for (size_t index = 0; index < midpoint_count; ++index) {
    checksum += (uint32_t)(segments[index].start_x + segments[index].end_y);
  }

  size_t linear_count =
      marching_squares_emit_linear_cell(10, 40, 12, 36, 24, 1, 1, segments);

  for (size_t index = 0; index < linear_count; ++index) {
    checksum += (uint32_t)(segments[index].end_x + segments[index].start_y);
  }

  size_t saddle_count = marching_squares_resolve_saddle_center(
      40, 10, 38, 12, 24, 2, 2, segments);

  for (size_t index = 0; index < saddle_count; ++index) {
    checksum += (uint32_t)(segments[index].start_x ^ segments[index].start_y);
  }

  checksum += marching_squares_sweep_row_major(field, GRID_WIDTH, GRID_HEIGHT,
                                               isolevel);
  checksum += marching_squares_sweep_with_row_cache(field, GRID_WIDTH,
                                                    GRID_HEIGHT, isolevel);

  size_t packed_cell_count = marching_squares_pack_cell_nibbles(
      field, GRID_WIDTH, GRID_HEIGHT, isolevel, packed, PACKED_BUFFER_SIZE);

  for (size_t index = 0; index < (packed_cell_count + 1u) / 2u; ++index) {
    checksum += packed[index];
  }

  checksum += marching_squares_count_edge_crossings(field, GRID_WIDTH,
                                                    GRID_HEIGHT, isolevel);
  checksum += marching_squares_contour_bbox_checksum(field, GRID_WIDTH,
                                                     GRID_HEIGHT, isolevel);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
