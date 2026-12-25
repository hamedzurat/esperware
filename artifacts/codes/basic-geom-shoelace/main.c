// @esw loop switch signed array float char struct
#include <stddef.h>
#include <stdint.h>

#define POINT_COUNT 32
#define POINTS_PER_SIDE 8
#define HALF_SIDE_LENGTH 64
#define STEP_SIZE 16
#define WOBBLE_MASK 0xf
#define WOBBLE_BIAS 7
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

/*
 * Computes twice the signed polygon area, wrapping the next index with a
 * modulo. Returns twice the signed area, or 0 if there are fewer than three
 * points.
 */
int64_t signed_twice_area_modulo_index(const Point2i *points,
                                       size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1) % point_count;

    accumulator += (int64_t)points[i].x * (int64_t)points[next_index].y -
                   (int64_t)points[next_index].x * (int64_t)points[i].y;
  }

  return accumulator;
}

/*
 * Computes twice the signed polygon area, carrying the previous index forward
 * between steps. Returns twice the signed area, or 0 if there are fewer than
 * three points.
 */
int64_t signed_twice_area_previous_wrap(const Point2i *points,
                                        size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;
  size_t previous_index = point_count - 1;

  for (size_t i = 0; i < point_count; ++i) {
    accumulator += (int64_t)points[previous_index].x * (int64_t)points[i].y -
                   (int64_t)points[i].x * (int64_t)points[previous_index].y;
    previous_index = i;
  }

  return accumulator;
}

/*
 * Computes twice the signed polygon area, wrapping the next index with a
 * conditional. Returns twice the signed area, or 0 if there are fewer than
 * three points.
 */
int64_t signed_twice_area_branch_wrap(const Point2i *points,
                                      size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1 == point_count) ? 0 : i + 1;

    accumulator += (int64_t)points[i].x * (int64_t)points[next_index].y -
                   (int64_t)points[next_index].x * (int64_t)points[i].y;
  }

  return accumulator;
}

/*
 * Computes twice the signed polygon area from separate x and y coordinate
 * arrays. Returns twice the signed area, or 0 if there are fewer than three
 * points.
 */
int64_t signed_twice_area_structure_of_arrays(const int32_t *x_coords,
                                              const int32_t *y_coords,
                                              size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;

  for (size_t i = 0; i + 1 < point_count; ++i) {
    accumulator += (int64_t)x_coords[i] * (int64_t)y_coords[i + 1] -
                   (int64_t)x_coords[i + 1] * (int64_t)y_coords[i];
  }

  accumulator += (int64_t)x_coords[point_count - 1] * (int64_t)y_coords[0] -
                 (int64_t)x_coords[0] * (int64_t)y_coords[point_count - 1];

  return accumulator;
}

/*
 * Computes twice the signed polygon area from an array with x and y values
 * interleaved. Returns twice the signed area, or 0 if there are fewer than
 * three points.
 */
int64_t signed_twice_area_interleaved(const int32_t *interleaved_coords,
                                      size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;

  for (size_t i = 0; i + 1 < point_count; ++i) {
    size_t current_offset = i * 2;
    size_t next_offset = current_offset + 2;

    accumulator += (int64_t)interleaved_coords[current_offset] *
                       (int64_t)interleaved_coords[next_offset + 1] -
                   (int64_t)interleaved_coords[next_offset] *
                       (int64_t)interleaved_coords[current_offset + 1];
  }

  size_t last_offset = (point_count - 1) * 2;

  accumulator += (int64_t)interleaved_coords[last_offset] *
                     (int64_t)interleaved_coords[1] -
                 (int64_t)interleaved_coords[0] *
                     (int64_t)interleaved_coords[last_offset + 1];

  return accumulator;
}

/*
 * Computes twice the signed polygon area by walking a pointer along the points.
 * Returns twice the signed area, or 0 if there are fewer than three points.
 */
int64_t signed_twice_area_pointer_walk(const Point2i *points,
                                       size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;
  const Point2i *current_point = points;
  const Point2i *end_point = points + point_count - 1;

  while (current_point != end_point) {
    const Point2i *next_point = current_point + 1;

    accumulator += (int64_t)current_point->x * (int64_t)next_point->y -
                   (int64_t)next_point->x * (int64_t)current_point->y;
    current_point = next_point;
  }

  accumulator += (int64_t)end_point->x * (int64_t)points->y -
                 (int64_t)points->x * (int64_t)end_point->y;

  return accumulator;
}

/*
 * Computes twice the signed polygon area by walking the points in reverse
 * order. Returns twice the signed area, or 0 if there are fewer than three
 * points.
 */
int64_t signed_twice_area_reverse(const Point2i *points, size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator =
      (int64_t)points[point_count - 1].x * (int64_t)points[0].y -
      (int64_t)points[0].x * (int64_t)points[point_count - 1].y;
  size_t current_index = point_count - 1;

  while (current_index > 0) {
    size_t previous_index = current_index - 1;

    accumulator +=
        (int64_t)points[previous_index].x * (int64_t)points[current_index].y -
        (int64_t)points[current_index].x * (int64_t)points[previous_index].y;
    current_index = previous_index;
  }

  return accumulator;
}

/*
 * Computes twice the signed polygon area with two accumulators, processing two
 * edges per step. Returns twice the signed area, or 0 if there are fewer than
 * three points.
 */
int64_t signed_twice_area_unrolled_by_two(const Point2i *points,
                                          size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t even_accumulator = 0;
  int64_t odd_accumulator = 0;
  size_t i = 0;

  for (; i + 2 < point_count; i += 2) {
    even_accumulator += (int64_t)points[i].x * (int64_t)points[i + 1].y -
                        (int64_t)points[i + 1].x * (int64_t)points[i].y;
    odd_accumulator += (int64_t)points[i + 1].x * (int64_t)points[i + 2].y -
                       (int64_t)points[i + 2].x * (int64_t)points[i + 1].y;
  }

  for (; i + 1 < point_count; ++i) {
    even_accumulator += (int64_t)points[i].x * (int64_t)points[i + 1].y -
                        (int64_t)points[i + 1].x * (int64_t)points[i].y;
  }

  odd_accumulator += (int64_t)points[point_count - 1].x * (int64_t)points[0].y -
                     (int64_t)points[0].x * (int64_t)points[point_count - 1].y;

  return even_accumulator + odd_accumulator;
}

/*
 * Computes twice the signed polygon area as a sum of trapezoid terms.
 * Returns twice the signed area, or 0 if there are fewer than three points.
 */
int64_t signed_twice_area_trapezoid(const Point2i *points, size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t accumulator = 0;
  size_t previous_index = point_count - 1;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t y_sum = (int64_t)points[i].y + (int64_t)points[previous_index].y;
    int64_t x_difference =
        (int64_t)points[previous_index].x - (int64_t)points[i].x;

    accumulator += y_sum * x_difference;
    previous_index = i;
  }

  return accumulator;
}

/*
 * Computes twice the signed polygon area using triangles fanned from the first
 * point. Returns twice the signed area, or 0 if there are fewer than three
 * points.
 */
int64_t signed_twice_area_origin_shifted(const Point2i *points,
                                         size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t origin_x = (int64_t)points[0].x;
  int64_t origin_y = (int64_t)points[0].y;
  int64_t accumulator = 0;

  for (size_t i = 1; i + 1 < point_count; ++i) {
    int64_t first_offset_x = (int64_t)points[i].x - origin_x;
    int64_t first_offset_y = (int64_t)points[i].y - origin_y;
    int64_t second_offset_x = (int64_t)points[i + 1].x - origin_x;
    int64_t second_offset_y = (int64_t)points[i + 1].y - origin_y;

    accumulator +=
        first_offset_x * second_offset_y - first_offset_y * second_offset_x;
  }

  return accumulator;
}

/*
 * Computes twice the signed polygon area by summing positive and negative terms
 * separately. Returns twice the signed area, or 0 if there are fewer than three
 * points.
 */
int64_t signed_twice_area_split_terms(const Point2i *points,
                                      size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t positive_terms = 0;
  int64_t negative_terms = 0;
  size_t previous_index = point_count - 1;

  for (size_t i = 0; i < point_count; ++i) {
    positive_terms += (int64_t)points[previous_index].x * (int64_t)points[i].y;
    negative_terms += (int64_t)points[i].x * (int64_t)points[previous_index].y;
    previous_index = i;
  }

  return positive_terms - negative_terms;
}

/*
 * Computes the absolute twice area of the polygon without a branch, using a
 * sign mask. Returns the absolute value of twice the signed area, or 0 if there
 * are fewer than three points.
 */
uint64_t absolute_twice_area_branchless(const Point2i *points,
                                        size_t point_count) {
  int64_t signed_area = signed_twice_area_previous_wrap(points, point_count);
  uint64_t unsigned_value = (uint64_t)signed_area;
  uint64_t sign_mask = (uint64_t)0 - (uint64_t)(signed_area < 0);

  return (unsigned_value ^ sign_mask) - sign_mask;
}

/*
 * Computes the area centroid of a simple polygon, truncated to integer
 * coordinates. Returns the centroid, or the first point if the polygon has zero
 * area or the centroid overflows int32_t.
 */
Point2i polygon_centroid(const Point2i *points, size_t point_count) {
  Point2i centroid = {0, 0};
  double twice_area = 0.0;
  double weighted_x = 0.0;
  double weighted_y = 0.0;

  if (point_count == 0) {
    return centroid;
  }

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1) % point_count;
    double cross = (double)points[i].x * (double)points[next_index].y -
                   (double)points[next_index].x * (double)points[i].y;

    twice_area += cross;
    weighted_x += ((double)points[i].x + (double)points[next_index].x) * cross;
    weighted_y += ((double)points[i].y + (double)points[next_index].y) * cross;
  }

  if (twice_area == 0.0) {
    return points[0];
  }

  double centroid_x = weighted_x / (3.0 * twice_area);
  double centroid_y = weighted_y / (3.0 * twice_area);

  if (!(centroid_x >= -2147483648.0 && centroid_x <= 2147483647.0) ||
      !(centroid_y >= -2147483648.0 && centroid_y <= 2147483647.0)) {
    return points[0];
  }

  centroid.x = (int32_t)centroid_x;
  centroid.y = (int32_t)centroid_y;

  return centroid;
}

/*
 * Generates a square of points from the arguments, runs every area function,
 * and folds the results. Returns an exit code derived from the accumulated
 * results.
 */
int main(int argc, char **argv) {
  Point2i points[POINT_COUNT];
  int32_t x_coords[POINT_COUNT];
  int32_t y_coords[POINT_COUNT];
  int32_t interleaved_coords[POINT_COUNT * 2];
  int32_t seed = (int32_t)argc * 7 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    int32_t side = (int32_t)(i / POINTS_PER_SIDE);
    int32_t step =
        (int32_t)(i % POINTS_PER_SIDE) * STEP_SIZE - HALF_SIDE_LENGTH;
    int32_t wobble = ((seed + (int32_t)i * 13) & WOBBLE_MASK) - WOBBLE_BIAS;
    int32_t x = 0;
    int32_t y = 0;

    switch (side) {
    case 0:
      x = step;
      y = -HALF_SIDE_LENGTH + wobble;
      break;

    case 1:
      x = HALF_SIDE_LENGTH + wobble;
      y = step;
      break;

    case 2:
      x = -step;
      y = HALF_SIDE_LENGTH + wobble;
      break;

    default:
      x = -HALF_SIDE_LENGTH + wobble;
      y = -step;
      break;
    }

    points[i].x = x;
    points[i].y = y;
    x_coords[i] = x;
    y_coords[i] = y;
    interleaved_coords[i * 2] = x;
    interleaved_coords[i * 2 + 1] = y;
  }

  uint64_t accumulator = 0;
  accumulator += (uint64_t)signed_twice_area_modulo_index(points, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_previous_wrap(points, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_branch_wrap(points, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_structure_of_arrays(
      x_coords, y_coords, POINT_COUNT);
  accumulator +=
      (uint64_t)signed_twice_area_interleaved(interleaved_coords, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_pointer_walk(points, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_reverse(points, POINT_COUNT);
  accumulator +=
      (uint64_t)signed_twice_area_unrolled_by_two(points, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_trapezoid(points, POINT_COUNT);
  accumulator +=
      (uint64_t)signed_twice_area_origin_shifted(points, POINT_COUNT);
  accumulator += (uint64_t)signed_twice_area_split_terms(points, POINT_COUNT);
  accumulator += absolute_twice_area_branchless(points, POINT_COUNT);

  Point2i coverage_center = polygon_centroid(points, POINT_COUNT);

  return (int)((accumulator ^ (uint64_t)(uint32_t)coverage_center.x ^
                (uint64_t)(uint32_t)coverage_center.y) &
               EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
