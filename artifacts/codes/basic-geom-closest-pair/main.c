// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define BRUTE_FORCE_THRESHOLD 8
#define STRIP_CAPACITY 64
#define COORDINATE_MASK 0xff
#define COORDINATE_BIAS 128
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

/*
 * Returns the squared Euclidean (L2) distance between two points.
 */
uint64_t squared_distance_l2(Point2i first_point, Point2i second_point) {
  int64_t delta_x = (int64_t)first_point.x - (int64_t)second_point.x;
  int64_t delta_y = (int64_t)first_point.y - (int64_t)second_point.y;

  return (uint64_t)(delta_x * delta_x + delta_y * delta_y);
}

/*
 * Returns the Manhattan (L1) distance between two points.
 */
uint64_t distance_l1(Point2i first_point, Point2i second_point) {
  int64_t delta_x = (int64_t)first_point.x - (int64_t)second_point.x;
  int64_t delta_y = (int64_t)first_point.y - (int64_t)second_point.y;
  uint64_t absolute_delta_x = (uint64_t)(delta_x < 0 ? -delta_x : delta_x);
  uint64_t absolute_delta_y = (uint64_t)(delta_y < 0 ? -delta_y : delta_y);

  return absolute_delta_x + absolute_delta_y;
}

/*
 * Returns the Chebyshev (L-infinity) distance between two points.
 */
uint64_t distance_linf(Point2i first_point, Point2i second_point) {
  int64_t delta_x = (int64_t)first_point.x - (int64_t)second_point.x;
  int64_t delta_y = (int64_t)first_point.y - (int64_t)second_point.y;
  uint64_t absolute_delta_x = (uint64_t)(delta_x < 0 ? -delta_x : delta_x);
  uint64_t absolute_delta_y = (uint64_t)(delta_y < 0 ? -delta_y : delta_y);

  return absolute_delta_x > absolute_delta_y ? absolute_delta_x
                                             : absolute_delta_y;
}

/*
 * Returns the smallest squared L2 distance over all pairs, or 0 if there are
 * fewer than two points.
 */
uint64_t closest_pair_brute_force_l2(const Point2i *points,
                                     size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    for (size_t j = i + 1; j < point_count; ++j) {
      uint64_t distance = squared_distance_l2(points[i], points[j]);
      if (distance < best_distance) {
        best_distance = distance;
      }
    }
  }

  return best_distance;
}

/*
 * Returns the smallest squared L2 distance over all pairs, read from separate x
 * and y arrays. Returns 0 if there are fewer than two points.
 */
uint64_t closest_pair_brute_force_separate_arrays(const int32_t *x_coordinates,
                                                  const int32_t *y_coordinates,
                                                  size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    for (size_t j = i + 1; j < point_count; ++j) {
      int64_t delta_x = (int64_t)x_coordinates[i] - (int64_t)x_coordinates[j];
      int64_t delta_y = (int64_t)y_coordinates[i] - (int64_t)y_coordinates[j];
      uint64_t distance = (uint64_t)(delta_x * delta_x + delta_y * delta_y);
      if (distance < best_distance) {
        best_distance = distance;
      }
    }
  }

  return best_distance;
}

/*
 * Returns the smallest Manhattan (L1) distance over all pairs, or 0 if there
 * are fewer than two points.
 */
uint64_t closest_pair_brute_force_l1(const Point2i *points,
                                     size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    for (size_t j = i + 1; j < point_count; ++j) {
      uint64_t distance = distance_l1(points[i], points[j]);
      if (distance < best_distance) {
        best_distance = distance;
      }
    }
  }

  return best_distance;
}

/*
 * Returns the smallest Chebyshev (L-infinity) distance over all pairs, or 0 if
 * there are fewer than two points.
 */
uint64_t closest_pair_brute_force_linf(const Point2i *points,
                                       size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    for (size_t j = i + 1; j < point_count; ++j) {
      uint64_t distance = distance_linf(points[i], points[j]);
      if (distance < best_distance) {
        best_distance = distance;
      }
    }
  }

  return best_distance;
}

/*
 * Returns the smallest squared L2 distance over all pairs, or 0 as soon as two
 * points coincide. Returns 0 if there are fewer than two points.
 */
uint64_t closest_pair_with_early_zero_exit(const Point2i *points,
                                           size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    for (size_t j = i + 1; j < point_count; ++j) {
      uint64_t distance = squared_distance_l2(points[i], points[j]);
      if (distance == 0) {
        return 0;
      }

      if (distance < best_distance) {
        best_distance = distance;
      }
    }
  }

  return best_distance;
}

/*
 * Sorts the points in place by x, then by y, using insertion sort.
 */
void sort_points_by_x(Point2i *points, size_t point_count) {
  for (size_t i = 1; i < point_count; ++i) {
    Point2i key_point = points[i];
    size_t insert_index = i;

    while (insert_index > 0 && (points[insert_index - 1].x > key_point.x ||
                                (points[insert_index - 1].x == key_point.x &&
                                 points[insert_index - 1].y > key_point.y))) {
      points[insert_index] = points[insert_index - 1];
      --insert_index;
    }

    points[insert_index] = key_point;
  }
}

/*
 * Sorts the points in place by y, then by x, using insertion sort.
 */
void sort_points_by_y(Point2i *points, size_t point_count) {
  for (size_t i = 1; i < point_count; ++i) {
    Point2i key_point = points[i];
    size_t insert_index = i;

    while (insert_index > 0 && (points[insert_index - 1].y > key_point.y ||
                                (points[insert_index - 1].y == key_point.y &&
                                 points[insert_index - 1].x > key_point.x))) {
      points[insert_index] = points[insert_index - 1];
      --insert_index;
    }

    points[insert_index] = key_point;
  }
}

/*
 * Scans a strip sorted by y and returns the smaller of best_distance and the
 * closest pair distance found.
 */
uint64_t closest_strip_scan(const Point2i *strip_points, size_t strip_count,
                            uint64_t best_distance) {
  for (size_t i = 0; i < strip_count; ++i) {
    for (size_t j = i + 1; j < strip_count; ++j) {
      int64_t delta_y = (int64_t)strip_points[j].y - (int64_t)strip_points[i].y;
      if ((uint64_t)(delta_y * delta_y) >= best_distance) {
        break;
      }

      uint64_t distance = squared_distance_l2(strip_points[i], strip_points[j]);
      if (distance < best_distance) {
        best_distance = distance;
      }
    }
  }

  return best_distance;
}

/*
 * Returns the smallest squared L2 distance among points sorted by x, using
 * divide and conquer. Falls back to brute force for small inputs and for inputs
 * larger than the strip capacity.
 */
uint64_t closest_pair_divide_and_conquer(const Point2i *sorted_by_x,
                                         size_t point_count) {
  if (point_count <= BRUTE_FORCE_THRESHOLD || point_count > STRIP_CAPACITY) {
    return closest_pair_brute_force_l2(sorted_by_x, point_count);
  }

  size_t middle_index = point_count / 2;
  int32_t middle_x = sorted_by_x[middle_index].x;
  uint64_t left_distance =
      closest_pair_divide_and_conquer(sorted_by_x, middle_index);
  uint64_t right_distance = closest_pair_divide_and_conquer(
      sorted_by_x + middle_index, point_count - middle_index);
  uint64_t best_distance =
      left_distance < right_distance ? left_distance : right_distance;
  Point2i strip_points[STRIP_CAPACITY];
  size_t strip_count = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t delta_x = (int64_t)sorted_by_x[i].x - (int64_t)middle_x;
    if ((uint64_t)(delta_x * delta_x) < best_distance) {
      strip_points[strip_count++] = sorted_by_x[i];
    }
  }

  sort_points_by_y(strip_points, strip_count);
  return closest_strip_scan(strip_points, strip_count, best_distance);
}

/*
 * Runs every closest pair routine on generated points.
 * Returns an exit code derived from the accumulated distances.
 */
int main(int argc, char **argv) {
  enum { POINT_COUNT = 32 };
  Point2i points[POINT_COUNT];
  Point2i sorted_by_x[POINT_COUNT];
  Point2i sorted_by_y[POINT_COUNT];
  int32_t x_coordinates[POINT_COUNT];
  int32_t y_coordinates[POINT_COUNT];
  int32_t seed = (int32_t)argc * 23 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    int32_t generated_x =
        ((seed + (int32_t)i * 41) & COORDINATE_MASK) - COORDINATE_BIAS;
    int32_t generated_y =
        ((seed * 5 + (int32_t)i * 61) & COORDINATE_MASK) - COORDINATE_BIAS;

    points[i].x = generated_x;
    points[i].y = generated_y;
    sorted_by_x[i] = points[i];
    sorted_by_y[i] = points[i];
    x_coordinates[i] = generated_x;
    y_coordinates[i] = generated_y;
  }

  sort_points_by_x(sorted_by_x, POINT_COUNT);
  sort_points_by_y(sorted_by_y, POINT_COUNT);

  uint64_t total_result = 0;

  total_result += squared_distance_l2(points[0], points[1]);
  total_result += distance_l1(points[0], points[1]);
  total_result += distance_linf(points[0], points[1]);
  total_result += closest_pair_brute_force_l2(points, POINT_COUNT);
  total_result += closest_pair_brute_force_separate_arrays(
      x_coordinates, y_coordinates, POINT_COUNT);
  total_result += closest_pair_brute_force_l1(points, POINT_COUNT);
  total_result += closest_pair_brute_force_linf(points, POINT_COUNT);
  total_result += closest_pair_with_early_zero_exit(points, POINT_COUNT);
  total_result += closest_strip_scan(sorted_by_y, POINT_COUNT, UINT64_MAX);
  total_result += closest_pair_divide_and_conquer(sorted_by_x, POINT_COUNT);

  return (int)(total_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
