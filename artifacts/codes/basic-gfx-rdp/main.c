// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define BITS_PER_WORD 32u

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

typedef struct Segment {
  size_t start;
  size_t end;
} Segment;

/*
 * Returns the absolute value of a 64-bit integer.
 */
static int64_t absolute_value_int64(int64_t value) {
  return value < 0 ? -value : value;
}

/*
 * Returns 1 if the point is farther from the line than the tolerance, or 0 if
 * it is not. Writes the scaled squared distance to scaled_squared_distance_out.
 */
static uint32_t exceeds_line_tolerance(Point point, Point line_start,
                                       Point line_end,
                                       int64_t tolerance_squared,
                                       int64_t *scaled_squared_distance_out) {
  int64_t delta_x = (int64_t)line_end.x - line_start.x;
  int64_t delta_y = (int64_t)line_end.y - line_start.y;
  int64_t length_squared = delta_x * delta_x + delta_y * delta_y;

  if (length_squared == 0) {
    int64_t offset_x = (int64_t)point.x - line_start.x;
    int64_t offset_y = (int64_t)point.y - line_start.y;
    int64_t squared_distance = offset_x * offset_x + offset_y * offset_y;

    *scaled_squared_distance_out = squared_distance;
    return squared_distance > tolerance_squared ? 1u : 0u;
  }

  int64_t cross_product = ((int64_t)point.x - line_start.x) * delta_y -
                          ((int64_t)point.y - line_start.y) * delta_x;
  int64_t cross_product_squared = cross_product * cross_product;

  *scaled_squared_distance_out = cross_product_squared;
  return cross_product_squared > tolerance_squared * length_squared ? 1u : 0u;
}

/*
 * Returns the index of the point farthest from the line between start and end,
 * or start if none. Writes 1 to has_split_out if such a point exceeds the
 * tolerance, or 0 otherwise.
 */
size_t rdp_farthest_point_by_cross_product(const Point *points, size_t start,
                                           size_t end,
                                           int64_t tolerance_squared,
                                           uint32_t *has_split_out) {
  int64_t max_numerator = -1;
  size_t index = start;

  *has_split_out = 0u;

  for (size_t i = start + 1u; i < end; ++i) {
    int64_t numerator = 0;
    uint32_t exceeds = exceeds_line_tolerance(
        points[i], points[start], points[end], tolerance_squared, &numerator);

    if (exceeds != 0u && numerator > max_numerator) {
      max_numerator = numerator;
      index = i;
      *has_split_out = 1u;
    }
  }

  return index;
}

/*
 * Returns the index of the point farthest from the segment, measured to the
 * nearest endpoint when the projection falls outside it. Returns start if there
 * are no interior points.
 */
size_t rdp_farthest_point_clamped_to_segment(const Point *points, size_t start,
                                             size_t end) {
  Point line_start = points[start];
  Point line_end = points[end];
  int64_t delta_x = (int64_t)line_end.x - line_start.x;
  int64_t delta_y = (int64_t)line_end.y - line_start.y;
  int64_t length_squared = delta_x * delta_x + delta_y * delta_y;
  int64_t max_scaled_value = -1;
  size_t index = start;

  for (size_t i = start + 1u; i < end; ++i) {
    int64_t start_offset_x = (int64_t)points[i].x - line_start.x;
    int64_t start_offset_y = (int64_t)points[i].y - line_start.y;
    int64_t dot_product = start_offset_x * delta_x + start_offset_y * delta_y;
    int64_t scaled_value = 0;

    if (length_squared == 0 || dot_product <= 0) {
      scaled_value =
          (start_offset_x * start_offset_x + start_offset_y * start_offset_y) *
          (length_squared == 0 ? 1 : length_squared);
    } else if (dot_product >= length_squared) {
      int64_t end_offset_x = (int64_t)points[i].x - line_end.x;
      int64_t end_offset_y = (int64_t)points[i].y - line_end.y;

      scaled_value =
          (end_offset_x * end_offset_x + end_offset_y * end_offset_y) *
          length_squared;
    } else {
      int64_t cross_product =
          start_offset_x * delta_y - start_offset_y * delta_x;

      scaled_value = cross_product * cross_product;
    }

    if (scaled_value > max_scaled_value) {
      max_scaled_value = scaled_value;
      index = i;
    }
  }

  return index;
}

/*
 * Returns the index of the point farthest from the line, measured with an L1
 * norm proxy. Writes 1 to has_split_out if a point exceeds the tolerance, or 0
 * otherwise.
 */
size_t rdp_farthest_point_l1_proxy(const Point *points, size_t start,
                                   size_t end, int64_t tolerance,
                                   uint32_t *has_split_out) {
  Point line_start = points[start];
  Point line_end = points[end];
  int64_t delta_x = (int64_t)line_end.x - line_start.x;
  int64_t delta_y = (int64_t)line_end.y - line_start.y;
  int64_t denominator =
      absolute_value_int64(delta_x) + absolute_value_int64(delta_y);
  int64_t max_numerator = -1;
  size_t index = start;

  *has_split_out = 0u;

  for (size_t i = start + 1u; i < end; ++i) {
    int64_t numerator =
        absolute_value_int64(((int64_t)points[i].x - line_start.x) * delta_y -
                             ((int64_t)points[i].y - line_start.y) * delta_x);
    int64_t threshold = denominator == 0 ? tolerance : tolerance * denominator;

    if (numerator > threshold && numerator > max_numerator) {
      max_numerator = numerator;
      index = i;
      *has_split_out = 1u;
    }
  }

  return index;
}

/*
 * Marks the points kept by recursively splitting the range between start and
 * end.
 */
static void rdp_recurse_keep_marks(const Point *points, size_t start,
                                   size_t end, int64_t tolerance_squared,
                                   uint8_t *keep) {
  if (end <= start + 1u) {
    return;
  }

  uint32_t has_split = 0u;
  size_t index = rdp_farthest_point_by_cross_product(
      points, start, end, tolerance_squared, &has_split);

  if (has_split != 0u) {
    keep[index] = 1u;
    rdp_recurse_keep_marks(points, start, index, tolerance_squared, keep);
    rdp_recurse_keep_marks(points, index, end, tolerance_squared, keep);
  }
}

/*
 * Marks the kept points with recursion and returns how many points were kept.
 */
size_t rdp_recursive_keep_mask(const Point *points, size_t count,
                               int64_t tolerance_squared, uint8_t *keep) {
  for (size_t i = 0; i < count; ++i) {
    keep[i] = 0u;
  }

  if (count == 0) {
    return 0u;
  }

  keep[0] = 1u;
  keep[count - 1u] = 1u;
  rdp_recurse_keep_marks(points, 0u, count - 1u, tolerance_squared, keep);

  size_t kept_count = 0;

  for (size_t i = 0; i < count; ++i) {
    kept_count += keep[i];
  }

  return kept_count;
}

/*
 * Marks the kept points with an explicit stack and returns how many points were
 * kept. Returns count if there are fewer than two points or no stack space.
 */
size_t rdp_iterative_stack(const Point *points, size_t count,
                           int64_t tolerance_squared, uint8_t *keep,
                           Segment *stack, size_t stack_capacity) {
  for (size_t i = 0; i < count; ++i) {
    keep[i] = 0u;
  }

  if (count < 2u || stack_capacity == 0) {
    return count;
  }

  keep[0] = 1u;
  keep[count - 1u] = 1u;

  size_t stack_top = 0;

  stack[stack_top++] = (Segment){0u, count - 1u};

  while (stack_top > 0) {
    Segment segment = stack[--stack_top];

    if (segment.end <= segment.start + 1u) {
      continue;
    }

    uint32_t has_split = 0u;
    size_t index = rdp_farthest_point_by_cross_product(
        points, segment.start, segment.end, tolerance_squared, &has_split);

    if (has_split != 0u) {
      keep[index] = 1u;

      if (stack_top + 2u <= stack_capacity) {
        stack[stack_top++] = (Segment){segment.start, index};
        stack[stack_top++] = (Segment){index, segment.end};
      }
    }
  }

  size_t kept_count = 0;

  for (size_t i = 0; i < count; ++i) {
    kept_count += keep[i];
  }

  return kept_count;
}

/*
 * Marks the kept points with an explicit stack, pushing the longer side first.
 * Returns how many points were kept.
 */
size_t rdp_iterative_large_first(const Point *points, size_t count,
                                 int64_t tolerance_squared, uint8_t *keep,
                                 Segment *stack, size_t stack_capacity) {
  for (size_t i = 0; i < count; ++i) {
    keep[i] = 0u;
  }

  if (count < 2u || stack_capacity == 0) {
    return count;
  }

  keep[0] = 1u;
  keep[count - 1u] = 1u;

  size_t stack_top = 0;

  stack[stack_top++] = (Segment){0u, count - 1u};

  while (stack_top > 0) {
    Segment segment = stack[--stack_top];

    if (segment.end <= segment.start + 1u) {
      continue;
    }

    uint32_t has_split = 0u;
    size_t index = rdp_farthest_point_by_cross_product(
        points, segment.start, segment.end, tolerance_squared, &has_split);

    if (has_split != 0u && stack_top + 2u <= stack_capacity) {
      keep[index] = 1u;

      size_t left_length = index - segment.start;
      size_t right_length = segment.end - index;

      if (left_length >= right_length) {
        stack[stack_top++] = (Segment){segment.start, index};
        stack[stack_top++] = (Segment){index, segment.end};
      } else {
        stack[stack_top++] = (Segment){index, segment.end};
        stack[stack_top++] = (Segment){segment.start, index};
      }
    }
  }

  size_t kept_count = 0;

  for (size_t i = 0; i < count; ++i) {
    kept_count += keep[i];
  }

  return kept_count;
}

/*
 * Marks the kept points in a bitset with an explicit stack, and returns how
 * many were kept. Returns 0 if the bitset or stack is too small, or there are
 * fewer than two points.
 */
size_t rdp_bitset_keep(const Point *points, size_t count,
                       int64_t tolerance_squared, uint32_t *bits,
                       size_t word_capacity, Segment *stack,
                       size_t stack_capacity) {
  for (size_t i = 0; i < word_capacity; ++i) {
    bits[i] = 0u;
  }

  if (count < 2u || word_capacity * BITS_PER_WORD < count ||
      stack_capacity == 0) {
    return 0u;
  }

  bits[0] |= 0x1u;
  bits[(count - 1u) >> 5] |= 0x1u << ((count - 1u) & 0x1fu);

  size_t stack_top = 0;

  stack[stack_top++] = (Segment){0u, count - 1u};

  while (stack_top > 0) {
    Segment segment = stack[--stack_top];
    uint32_t has_split = 0u;
    size_t index = rdp_farthest_point_by_cross_product(
        points, segment.start, segment.end, tolerance_squared, &has_split);

    if (has_split != 0u && stack_top + 2u <= stack_capacity) {
      bits[index >> 5] |= 0x1u << (index & 0x1fu);
      stack[stack_top++] = (Segment){segment.start, index};
      stack[stack_top++] = (Segment){index, segment.end};
    }
  }

  size_t kept_count = 0;

  for (size_t i = 0; i < count; ++i) {
    kept_count += (bits[i >> 5] >> (i & 0x1fu)) & 0x1u;
  }

  return kept_count;
}

/*
 * Returns the index of the point farthest from the line, reading coordinates
 * from two separate arrays. Returns start if there are no interior points.
 */
size_t rdp_farthest_point_struct_of_arrays(const int32_t *x_values,
                                           const int32_t *y_values,
                                           size_t start, size_t end) {
  int64_t delta_x = (int64_t)x_values[end] - x_values[start];
  int64_t delta_y = (int64_t)y_values[end] - y_values[start];
  int64_t max_cross_product_squared = -1;
  size_t index = start;

  for (size_t i = start + 1u; i < end; ++i) {
    int64_t cross_product = ((int64_t)x_values[i] - x_values[start]) * delta_y -
                            ((int64_t)y_values[i] - y_values[start]) * delta_x;
    int64_t cross_product_squared = cross_product * cross_product;

    if (cross_product_squared > max_cross_product_squared) {
      max_cross_product_squared = cross_product_squared;
      index = i;
    }
  }

  return index;
}

/*
 * Returns the first point that exceeds the tolerance, or start if none does.
 * Writes 1 to has_split_out if such a point exists, or 0 otherwise.
 */
size_t rdp_early_exit_split(const Point *points, size_t start, size_t end,
                            int64_t tolerance_squared,
                            uint32_t *has_split_out) {
  *has_split_out = 0u;

  for (size_t i = start + 1u; i < end; ++i) {
    int64_t numerator = 0;

    if (exceeds_line_tolerance(points[i], points[start], points[end],
                               tolerance_squared, &numerator) != 0u) {
      *has_split_out = 1u;
      return i;
    }
  }

  return start;
}

/*
 * Copies the points to output, dropping interior points that are collinear with
 * their neighbors. Returns the number of points written.
 */
size_t rdp_drop_collinear(const Point *points, size_t count,
                          Point *output_points) {
  if (count <= 2u) {
    for (size_t i = 0; i < count; ++i) {
      output_points[i] = points[i];
    }

    return count;
  }

  size_t output_count = 0;

  output_points[output_count++] = points[0];

  for (size_t i = 1u; i + 1u < count; ++i) {
    Point last_kept = output_points[output_count - 1u];
    Point middle_point = points[i];
    Point next_point = points[i + 1u];
    int64_t cross_product = ((int64_t)middle_point.x - last_kept.x) *
                                ((int64_t)next_point.y - last_kept.y) -
                            ((int64_t)middle_point.y - last_kept.y) *
                                ((int64_t)next_point.x - last_kept.x);

    if (cross_product != 0) {
      output_points[output_count++] = middle_point;
    }
  }

  output_points[output_count++] = points[count - 1u];

  return output_count;
}

/*
 * Copies the points marked in keep to output, in order.
 * Returns the number of points copied.
 */
size_t rdp_compact_kept(const Point *points, const uint8_t *keep, size_t count,
                        Point *output_points) {
  size_t output_count = 0;

  for (size_t i = 0; i < count; ++i) {
    if (keep[i] != 0u) {
      output_points[output_count++] = points[i];
    }
  }

  return output_count;
}

/*
 * Runs the iterative stack simplification for each tolerance and returns the
 * summed kept counts.
 */
uint32_t rdp_tolerance_sweep(const Point *points, size_t count,
                             const int64_t *tolerance_squared_list,
                             size_t tolerance_count, uint8_t *keep,
                             Segment *stack, size_t stack_capacity) {
  uint32_t total_count = 0;

  for (size_t i = 0; i < tolerance_count; ++i) {
    total_count += (uint32_t)rdp_iterative_stack(
        points, count, tolerance_squared_list[i], keep, stack, stack_capacity);
  }

  return total_count;
}

/*
 * Encodes the kept points as zigzag varint deltas from the previous kept point,
 * starting at (0, 0), so the track fits in a small LoRa payload. Returns the
 * number of bytes written, or SIZE_MAX if the buffer is too small.
 */
size_t rdp_encode_kept_delta_varints(const Point *points, const uint8_t *keep,
                                     size_t count, uint8_t *buffer,
                                     size_t buffer_capacity) {
  size_t byte_count = 0;
  int64_t previous_x = 0;
  int64_t previous_y = 0;

  for (size_t i = 0; i < count; ++i) {
    if (keep[i] == 0u) {
      continue;
    }

    int64_t deltas[2] = {(int64_t)points[i].x - previous_x,
                         (int64_t)points[i].y - previous_y};

    previous_x = points[i].x;
    previous_y = points[i].y;

    for (size_t axis = 0; axis < 2; ++axis) {
      uint64_t zigzag = deltas[axis] < 0
                            ? ((uint64_t)(-(deltas[axis] + 1)) << 1) | 0x1u
                            : (uint64_t)deltas[axis] << 1;

      do {
        uint8_t byte = (uint8_t)(zigzag & 0x7fu);

        zigzag >>= 7;

        if (zigzag != 0) {
          byte = (uint8_t)(byte | 0x80u);
        }

        if (byte_count >= buffer_capacity) {
          return SIZE_MAX;
        }

        buffer[byte_count++] = byte;
      } while (zigzag != 0);
    }
  }

  return byte_count;
}

/*
 * Runs every simplification variant on a generated polyline and returns an exit
 * code from the checksum.
 */
int main(int argc, char **argv) {
  enum { POINT_COUNT = 48 };

  Point points[POINT_COUNT];
  Point output_points[POINT_COUNT];
  int32_t x_values[POINT_COUNT];
  int32_t y_values[POINT_COUNT];
  uint8_t keep[POINT_COUNT];
  uint32_t bits[2];
  Segment stack[POINT_COUNT * 2];
  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 0xf;

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    int32_t wave = (int32_t)(((i * 7u + (size_t)seed) & 0xfu)) - 7;

    points[i].x = (int32_t)(i * 3u);
    points[i].y = 32 + wave * (i % 5u == 0 ? 3 : 1);
    x_values[i] = points[i].x;
    y_values[i] = points[i].y;
  }

  int64_t tolerance_squared_list[4] = {4, 25, 100, 256};
  uint32_t split_flag = 0;
  uint32_t checksum = 0;

  checksum += (uint32_t)rdp_farthest_point_by_cross_product(
                  points, 0, POINT_COUNT - 1, 25, &split_flag) +
              split_flag;
  checksum += (uint32_t)rdp_farthest_point_clamped_to_segment(points, 0,
                                                              POINT_COUNT - 1);
  checksum += (uint32_t)rdp_farthest_point_l1_proxy(points, 0, POINT_COUNT - 1,
                                                    5, &split_flag) +
              split_flag;
  checksum += (uint32_t)rdp_recursive_keep_mask(points, POINT_COUNT, 25, keep);
  checksum += (uint32_t)rdp_iterative_stack(points, POINT_COUNT, 25, keep,
                                            stack, POINT_COUNT * 2);
  checksum += (uint32_t)rdp_iterative_large_first(points, POINT_COUNT, 25, keep,
                                                  stack, POINT_COUNT * 2);
  checksum += (uint32_t)rdp_bitset_keep(points, POINT_COUNT, 25, bits, 2, stack,
                                        POINT_COUNT * 2);
  checksum += (uint32_t)rdp_farthest_point_struct_of_arrays(x_values, y_values,
                                                            0, POINT_COUNT - 1);
  checksum += (uint32_t)rdp_early_exit_split(points, 0, POINT_COUNT - 1, 25,
                                             &split_flag) +
              split_flag;
  checksum += (uint32_t)rdp_drop_collinear(points, POINT_COUNT, output_points);

  size_t compacted_count =
      rdp_compact_kept(points, keep, POINT_COUNT, output_points);

  for (size_t i = 0; i < compacted_count; ++i) {
    checksum += (uint32_t)(output_points[i].x + output_points[i].y);
  }

  checksum += rdp_tolerance_sweep(points, POINT_COUNT, tolerance_squared_list,
                                  4, keep, stack, POINT_COUNT * 2);

  uint8_t encoded_bytes[POINT_COUNT * 4];
  size_t encoded_byte_count = rdp_encode_kept_delta_varints(
      points, keep, POINT_COUNT, encoded_bytes, sizeof(encoded_bytes));

  return (int)((checksum ^ (uint32_t)encoded_byte_count) & 0x7fu) +
         (argv[0][0] == 0);
}
