// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define HULL_CAPACITY 64
#define COORDINATE_MASK 0x7f
#define COORDINATE_BIAS 64
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

/*
 * Returns the index of the point with the smallest x, breaking ties by the
 * smallest y.
 */
size_t find_leftmost_index(const Point2i *points, size_t point_count) {
  size_t best_index = 0;

  for (size_t i = 1; i < point_count; ++i) {
    if (points[i].x < points[best_index].x ||
        (points[i].x == points[best_index].x &&
         points[i].y < points[best_index].y)) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Returns the index of the point with the largest x, breaking ties by the
 * largest y.
 */
size_t find_rightmost_index(const Point2i *points, size_t point_count) {
  size_t best_index = 0;

  for (size_t i = 1; i < point_count; ++i) {
    if (points[i].x > points[best_index].x ||
        (points[i].x == points[best_index].x &&
         points[i].y > points[best_index].y)) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Returns the index of the next hull point after current_index in
 * counterclockwise order. Among collinear candidates, the farthest point is
 * chosen.
 */
size_t jarvis_next_counterclockwise(const Point2i *points, size_t point_count,
                                    size_t current_index) {
  size_t next_index =
      (current_index + 1 == point_count) ? 0 : current_index + 1;
  Point2i current_point = points[current_index];

  for (size_t i = 0; i < point_count; ++i) {
    if (i == current_index) {
      continue;
    }

    Point2i next_point = points[next_index];
    Point2i candidate_point = points[i];
    int64_t cross_product = (int64_t)(next_point.x - current_point.x) *
                                (int64_t)(candidate_point.y - current_point.y) -
                            (int64_t)(next_point.y - current_point.y) *
                                (int64_t)(candidate_point.x - current_point.x);

    if (cross_product < 0) {
      next_index = i;
    } else if (cross_product == 0) {
      int64_t next_squared_distance =
          (int64_t)(next_point.x - current_point.x) *
              (int64_t)(next_point.x - current_point.x) +
          (int64_t)(next_point.y - current_point.y) *
              (int64_t)(next_point.y - current_point.y);
      int64_t candidate_squared_distance =
          (int64_t)(candidate_point.x - current_point.x) *
              (int64_t)(candidate_point.x - current_point.x) +
          (int64_t)(candidate_point.y - current_point.y) *
              (int64_t)(candidate_point.y - current_point.y);

      if (candidate_squared_distance > next_squared_distance) {
        next_index = i;
      }
    }
  }

  return next_index;
}

/*
 * Returns the index of the next hull point after current_index in clockwise
 * order. Among collinear candidates, the farthest point is chosen.
 */
size_t jarvis_next_clockwise(const Point2i *points, size_t point_count,
                             size_t current_index) {
  size_t next_index =
      (current_index + 1 == point_count) ? 0 : current_index + 1;
  Point2i current_point = points[current_index];

  for (size_t i = 0; i < point_count; ++i) {
    if (i == current_index) {
      continue;
    }

    Point2i next_point = points[next_index];
    Point2i candidate_point = points[i];
    int64_t cross_product = (int64_t)(next_point.x - current_point.x) *
                                (int64_t)(candidate_point.y - current_point.y) -
                            (int64_t)(next_point.y - current_point.y) *
                                (int64_t)(candidate_point.x - current_point.x);

    if (cross_product > 0) {
      next_index = i;
    } else if (cross_product == 0) {
      int64_t next_squared_distance =
          (int64_t)(next_point.x - current_point.x) *
              (int64_t)(next_point.x - current_point.x) +
          (int64_t)(next_point.y - current_point.y) *
              (int64_t)(next_point.y - current_point.y);
      int64_t candidate_squared_distance =
          (int64_t)(candidate_point.x - current_point.x) *
              (int64_t)(candidate_point.x - current_point.x) +
          (int64_t)(candidate_point.y - current_point.y) *
              (int64_t)(candidate_point.y - current_point.y);

      if (candidate_squared_distance > next_squared_distance) {
        next_index = i;
      }
    }
  }

  return next_index;
}

/*
 * Returns the index of the next hull point after current_index in
 * counterclockwise order. Among collinear candidates, the nearest point is
 * chosen, and points that are not beyond the next are skipped.
 */
size_t jarvis_next_nearest_collinear(const Point2i *points, size_t point_count,
                                     size_t current_index) {
  size_t next_index =
      (current_index + 1 == point_count) ? 0 : current_index + 1;
  Point2i current_point = points[current_index];

  for (size_t i = 0; i < point_count; ++i) {
    if (i == current_index) {
      continue;
    }

    Point2i next_point = points[next_index];
    Point2i candidate_point = points[i];
    int64_t cross_product = (int64_t)(next_point.x - current_point.x) *
                                (int64_t)(candidate_point.y - current_point.y) -
                            (int64_t)(next_point.y - current_point.y) *
                                (int64_t)(candidate_point.x - current_point.x);

    if (cross_product < 0) {
      next_index = i;
    } else if (cross_product == 0) {
      int64_t next_squared_distance =
          (int64_t)(next_point.x - current_point.x) *
              (int64_t)(next_point.x - current_point.x) +
          (int64_t)(next_point.y - current_point.y) *
              (int64_t)(next_point.y - current_point.y);
      int64_t candidate_squared_distance =
          (int64_t)(candidate_point.x - current_point.x) *
              (int64_t)(candidate_point.x - current_point.x) +
          (int64_t)(candidate_point.y - current_point.y) *
              (int64_t)(candidate_point.y - current_point.y);

      if (candidate_squared_distance > 0 &&
          (next_squared_distance == 0 ||
           candidate_squared_distance < next_squared_distance)) {
        next_index = i;
      }
    }
  }

  return next_index;
}

/*
 * Writes the convex hull in counterclockwise order, starting at the leftmost
 * point. Returns the number of hull points written to hull.
 */
size_t jarvis_march_counterclockwise(const Point2i *points, size_t point_count,
                                     Point2i *hull) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull[i] = points[i];
    }

    return point_count;
  }

  size_t start_index = find_leftmost_index(points, point_count);
  size_t current_index = start_index;
  size_t hull_count = 0;

  do {
    hull[hull_count++] = points[current_index];
    current_index =
        jarvis_next_counterclockwise(points, point_count, current_index);
  } while (current_index != start_index && hull_count < point_count);

  return hull_count;
}

/*
 * Writes the convex hull in clockwise order, starting at the rightmost point.
 * Returns the number of hull points written to hull.
 */
size_t jarvis_march_clockwise(const Point2i *points, size_t point_count,
                              Point2i *hull) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull[i] = points[i];
    }

    return point_count;
  }

  size_t start_index = find_rightmost_index(points, point_count);
  size_t current_index = start_index;
  size_t hull_count = 0;

  do {
    hull[hull_count++] = points[current_index];
    current_index = jarvis_next_clockwise(points, point_count, current_index);
  } while (current_index != start_index && hull_count < point_count);

  return hull_count;
}

/*
 * Writes the hull point indices, from separate x and y arrays, in
 * counterclockwise order. Returns the number of hull indices written, or
 * point_count when fewer than three points are given.
 */
size_t jarvis_march_separate_arrays(const int32_t *x_coordinates,
                                    const int32_t *y_coordinates,
                                    size_t point_count, size_t *hull_indices) {
  if (point_count < 3) {
    return point_count;
  }

  size_t start_index = 0;

  for (size_t i = 1; i < point_count; ++i) {
    if (x_coordinates[i] < x_coordinates[start_index] ||
        (x_coordinates[i] == x_coordinates[start_index] &&
         y_coordinates[i] < y_coordinates[start_index])) {
      start_index = i;
    }
  }

  size_t current_index = start_index;
  size_t hull_count = 0;

  do {
    hull_indices[hull_count++] = current_index;

    size_t next_index =
        (current_index + 1 == point_count) ? 0 : current_index + 1;

    for (size_t i = 0; i < point_count; ++i) {
      if (i == current_index) {
        continue;
      }

      int64_t cross_product =
          (int64_t)(x_coordinates[next_index] - x_coordinates[current_index]) *
              (int64_t)(y_coordinates[i] - y_coordinates[current_index]) -
          (int64_t)(y_coordinates[next_index] - y_coordinates[current_index]) *
              (int64_t)(x_coordinates[i] - x_coordinates[current_index]);

      if (cross_product < 0) {
        next_index = i;
      }
    }

    current_index = next_index;
  } while (current_index != start_index && hull_count < point_count);

  return hull_count;
}

/*
 * Writes the hull point indices in counterclockwise order, starting at the
 * leftmost point. Returns the number of hull indices written to hull_indices.
 */
size_t jarvis_march_collect_indices(const Point2i *points, size_t point_count,
                                    size_t *hull_indices) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull_indices[i] = i;
    }

    return point_count;
  }

  size_t start_index = find_leftmost_index(points, point_count);
  size_t current_index = start_index;
  size_t hull_count = 0;

  do {
    hull_indices[hull_count++] = current_index;
    current_index =
        jarvis_next_counterclockwise(points, point_count, current_index);
  } while (current_index != start_index && hull_count < point_count);

  return hull_count;
}

/*
 * Writes the convex hull in counterclockwise order, skipping points already
 * placed on the hull. Returns the number of hull points written, or 0 if the
 * input is too small or larger than HULL_CAPACITY.
 */
size_t jarvis_march_skip_visited(const Point2i *points, size_t point_count,
                                 Point2i *hull) {
  if (point_count < 3 || point_count > HULL_CAPACITY) {
    return 0;
  }

  uint8_t visited[HULL_CAPACITY] = {0};
  size_t start_index = find_leftmost_index(points, point_count);
  size_t current_index = start_index;
  size_t hull_count = 0;

  do {
    hull[hull_count++] = points[current_index];
    if (current_index != start_index) {
      visited[current_index] = 1;
    }

    size_t next_index = start_index;

    for (size_t i = 0; i < point_count; ++i) {
      if (i == current_index || visited[i]) {
        continue;
      }

      if (next_index == current_index) {
        next_index = i;
        continue;
      }

      int64_t cross_product =
          (int64_t)(points[next_index].x - points[current_index].x) *
              (int64_t)(points[i].y - points[current_index].y) -
          (int64_t)(points[next_index].y - points[current_index].y) *
              (int64_t)(points[i].x - points[current_index].x);

      if (cross_product < 0) {
        next_index = i;
      }
    }

    current_index = next_index;
  } while (current_index != start_index && hull_count < point_count);

  return hull_count;
}

/*
 * Returns the sum of the squared edge lengths of the counterclockwise hull, or
 * 0 if the hull has fewer than two points. Inputs larger than HULL_CAPACITY
 * return 0.
 */
uint64_t jarvis_hull_squared_perimeter(const Point2i *points,
                                       size_t point_count) {
  Point2i hull_points[HULL_CAPACITY];

  if (point_count > HULL_CAPACITY) {
    return 0;
  }

  size_t hull_count =
      jarvis_march_counterclockwise(points, point_count, hull_points);

  if (hull_count < 2) {
    return 0;
  }

  uint64_t squared_perimeter_total = 0;
  size_t previous_index = hull_count - 1;

  for (size_t i = 0; i < hull_count; ++i) {
    int64_t delta_x =
        (int64_t)(hull_points[i].x - hull_points[previous_index].x);
    int64_t delta_y =
        (int64_t)(hull_points[i].y - hull_points[previous_index].y);

    squared_perimeter_total +=
        (uint64_t)(delta_x * delta_x + delta_y * delta_y);
    previous_index = i;
  }

  return squared_perimeter_total;
}

/*
 * Runs every Jarvis march routine on generated points.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum { POINT_COUNT = 32 };
  Point2i points[POINT_COUNT];
  Point2i hull[POINT_COUNT];
  int32_t x_coordinates[POINT_COUNT];
  int32_t y_coordinates[POINT_COUNT];
  size_t hull_indices[POINT_COUNT];
  int32_t seed = (int32_t)argc * 17 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    int32_t generated_x =
        ((seed + (int32_t)i * 43) & COORDINATE_MASK) - COORDINATE_BIAS;
    int32_t generated_y =
        ((seed * 5 + (int32_t)i * 29) & COORDINATE_MASK) - COORDINATE_BIAS;

    points[i].x = generated_x;
    points[i].y = generated_y;
    x_coordinates[i] = generated_x;
    y_coordinates[i] = generated_y;
  }

  uint64_t total_result = 0;
  size_t leftmost_index = find_leftmost_index(points, POINT_COUNT);

  total_result += (uint64_t)leftmost_index;
  total_result += (uint64_t)find_rightmost_index(points, POINT_COUNT);
  total_result += (uint64_t)jarvis_next_counterclockwise(points, POINT_COUNT,
                                                         leftmost_index);
  total_result +=
      (uint64_t)jarvis_next_clockwise(points, POINT_COUNT, leftmost_index);
  total_result += (uint64_t)jarvis_next_nearest_collinear(points, POINT_COUNT,
                                                          leftmost_index);
  total_result +=
      (uint64_t)jarvis_march_counterclockwise(points, POINT_COUNT, hull);
  total_result += (uint64_t)jarvis_march_clockwise(points, POINT_COUNT, hull);
  total_result += (uint64_t)jarvis_march_separate_arrays(
      x_coordinates, y_coordinates, POINT_COUNT, hull_indices);
  total_result +=
      (uint64_t)jarvis_march_collect_indices(points, POINT_COUNT, hull_indices);
  total_result +=
      (uint64_t)jarvis_march_skip_visited(points, POINT_COUNT, hull);
  total_result += jarvis_hull_squared_perimeter(points, POINT_COUNT);

  return (int)(total_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
