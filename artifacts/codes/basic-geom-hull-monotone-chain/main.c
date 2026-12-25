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
 * Compares two points by x, then by y.
 * Returns -1, 0 or 1 when first is before, equal to, or after second.
 */
int lexicographic_compare_xy(Point2i first_point, Point2i second_point) {
  if (first_point.x != second_point.x) {
    return (first_point.x > second_point.x) - (first_point.x < second_point.x);
  }

  return (first_point.y > second_point.y) - (first_point.y < second_point.y);
}

/*
 * Compares two points by y, then by x.
 * Returns -1, 0 or 1 when first is before, equal to, or after second.
 */
int lexicographic_compare_yx(Point2i first_point, Point2i second_point) {
  if (first_point.y != second_point.y) {
    return (first_point.y > second_point.y) - (first_point.y < second_point.y);
  }

  return (first_point.x > second_point.x) - (first_point.x < second_point.x);
}

/*
 * Sorts the points in place by x, then by y, using insertion sort.
 */
void lexicographic_sort_insertion(Point2i *points, size_t point_count) {
  for (size_t i = 1; i < point_count; ++i) {
    Point2i key_point = points[i];
    size_t insert_index = i;

    while (insert_index > 0 &&
           lexicographic_compare_xy(key_point, points[insert_index - 1]) < 0) {
      points[insert_index] = points[insert_index - 1];
      --insert_index;
    }

    points[insert_index] = key_point;
  }
}

/*
 * Sorts the points in place by x, then by y, using Shell sort.
 */
void lexicographic_sort_shell(Point2i *points, size_t point_count) {
  for (size_t gap = point_count / 2; gap > 0; gap /= 2) {
    for (size_t i = gap; i < point_count; ++i) {
      Point2i key_point = points[i];
      size_t insert_index = i;

      while (insert_index >= gap &&
             lexicographic_compare_xy(key_point, points[insert_index - gap]) <
                 0) {
        points[insert_index] = points[insert_index - gap];
        insert_index -= gap;
      }

      points[insert_index] = key_point;
    }
  }
}

/*
 * Builds the lower hull from points sorted by x, popping points that are not
 * strict left turns. Returns the number of hull points written to hull_points.
 */
size_t build_lower_hull(const Point2i *sorted_points, size_t point_count,
                        Point2i *hull_points) {
  size_t hull_count = 0;

  for (size_t i = 0; i < point_count; ++i) {
    while (hull_count >= 2) {
      Point2i second_last_point = hull_points[hull_count - 2];
      Point2i last_point = hull_points[hull_count - 1];
      Point2i candidate_point = sorted_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product > 0) {
        break;
      }

      --hull_count;
    }

    hull_points[hull_count++] = sorted_points[i];
  }

  return hull_count;
}

/*
 * Builds the upper hull from points sorted by x, scanning from the largest x
 * down. Returns the number of hull points written to hull_points.
 */
size_t build_upper_hull(const Point2i *sorted_points, size_t point_count,
                        Point2i *hull_points) {
  size_t hull_count = 0;
  size_t i = point_count;

  while (i > 0) {
    --i;

    while (hull_count >= 2) {
      Point2i second_last_point = hull_points[hull_count - 2];
      Point2i last_point = hull_points[hull_count - 1];
      Point2i candidate_point = sorted_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product > 0) {
        break;
      }

      --hull_count;
    }

    hull_points[hull_count++] = sorted_points[i];
  }

  return hull_count;
}

/*
 * Builds the lower hull from points sorted by x, keeping collinear points.
 * Returns the number of hull points written to hull_points.
 */
size_t build_lower_hull_collinear(const Point2i *sorted_points,
                                  size_t point_count, Point2i *hull_points) {
  size_t hull_count = 0;

  for (size_t i = 0; i < point_count; ++i) {
    while (hull_count >= 2) {
      Point2i second_last_point = hull_points[hull_count - 2];
      Point2i last_point = hull_points[hull_count - 1];
      Point2i candidate_point = sorted_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product >= 0) {
        break;
      }

      --hull_count;
    }

    hull_points[hull_count++] = sorted_points[i];
  }

  return hull_count;
}

/*
 * Runs Andrew's monotone chain with insertion sort by x, then y, on the points
 * in place. Returns the number of hull points written to hull_points.
 */
size_t monotone_chain_xy(Point2i *work_points, size_t point_count,
                         Point2i *hull_points) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull_points[i] = work_points[i];
    }

    return point_count;
  }

  lexicographic_sort_insertion(work_points, point_count);

  size_t hull_count = build_lower_hull(work_points, point_count, hull_points);
  size_t upper_hull_floor = hull_count + 1;
  size_t i = point_count - 1;

  while (i > 0) {
    --i;

    while (hull_count >= upper_hull_floor) {
      Point2i second_last_point = hull_points[hull_count - 2];
      Point2i last_point = hull_points[hull_count - 1];
      Point2i candidate_point = work_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product > 0) {
        break;
      }

      --hull_count;
    }

    hull_points[hull_count++] = work_points[i];
  }

  return hull_count > 1 ? hull_count - 1 : hull_count;
}

/*
 * Runs Andrew's monotone chain with Shell sort by x, then y, on the points in
 * place. Returns the number of hull points written to hull_points.
 */
size_t monotone_chain_xy_shell(Point2i *work_points, size_t point_count,
                               Point2i *hull_points) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull_points[i] = work_points[i];
    }

    return point_count;
  }

  lexicographic_sort_shell(work_points, point_count);

  size_t hull_count = build_lower_hull(work_points, point_count, hull_points);
  size_t upper_hull_floor = hull_count + 1;
  size_t i = point_count - 1;

  while (i > 0) {
    --i;

    while (hull_count >= upper_hull_floor) {
      Point2i second_last_point = hull_points[hull_count - 2];
      Point2i last_point = hull_points[hull_count - 1];
      Point2i candidate_point = work_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product > 0) {
        break;
      }

      --hull_count;
    }

    hull_points[hull_count++] = work_points[i];
  }

  return hull_count > 1 ? hull_count - 1 : hull_count;
}

/*
 * Runs the monotone chain with insertion sort by y, then x, on the points in
 * place. Returns the number of hull points written to hull_points.
 */
size_t monotone_chain_yx(Point2i *work_points, size_t point_count,
                         Point2i *hull_points) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull_points[i] = work_points[i];
    }

    return point_count;
  }

  for (size_t i = 1; i < point_count; ++i) {
    Point2i key_point = work_points[i];
    size_t insert_index = i;

    while (insert_index > 0 &&
           lexicographic_compare_yx(key_point, work_points[insert_index - 1]) <
               0) {
      work_points[insert_index] = work_points[insert_index - 1];
      --insert_index;
    }

    work_points[insert_index] = key_point;
  }

  size_t lower_count = build_lower_hull(work_points, point_count, hull_points);
  size_t upper_count =
      build_upper_hull(work_points, point_count, hull_points + lower_count - 1);

  return (lower_count + upper_count > 2) ? (lower_count + upper_count - 2)
                                         : (lower_count + upper_count - 1);
}

/*
 * Writes the hull as point indices, sorting the indices by x, then y, without
 * changing the points. Returns the number of hull indices written to
 * hull_indices, or point_count when fewer than three points are given.
 */
size_t monotone_chain_collect_indices(const Point2i *points, size_t point_count,
                                      size_t *order, size_t *hull_indices) {
  if (point_count < 3) {
    return point_count;
  }

  for (size_t i = 0; i < point_count; ++i) {
    order[i] = i;
  }

  for (size_t i = 1; i < point_count; ++i) {
    size_t key_index = order[i];
    size_t insert_index = i;

    while (insert_index > 0 &&
           lexicographic_compare_xy(points[key_index],
                                    points[order[insert_index - 1]]) < 0) {
      order[insert_index] = order[insert_index - 1];
      --insert_index;
    }

    order[insert_index] = key_index;
  }

  size_t hull_count = 0;

  for (size_t pass_number = 0; pass_number < 2; ++pass_number) {
    size_t pass_start_count = (pass_number == 0) ? 0 : hull_count - 1;

    for (size_t step = 0; step < point_count; ++step) {
      size_t point_index =
          order[pass_number == 0 ? step : (point_count - 1 - step)];

      while (hull_count >= pass_start_count + 2) {
        Point2i second_last_point = points[hull_indices[hull_count - 2]];
        Point2i last_point = points[hull_indices[hull_count - 1]];
        Point2i candidate_point = points[point_index];
        int64_t cross_product =
            (int64_t)(last_point.x - second_last_point.x) *
                (int64_t)(candidate_point.y - second_last_point.y) -
            (int64_t)(last_point.y - second_last_point.y) *
                (int64_t)(candidate_point.x - second_last_point.x);

        if (cross_product > 0) {
          break;
        }

        --hull_count;
      }

      hull_indices[hull_count++] = point_index;
    }
  }

  return hull_count > 1 ? hull_count - 1 : hull_count;
}

/*
 * Returns twice the signed area of the convex hull of the points, or 0 if the
 * hull has fewer than three points. The points are reordered in place. Inputs
 * larger than HULL_CAPACITY return 0.
 */
int64_t monotone_chain_doubled_area(Point2i *work_points, size_t point_count) {
  Point2i hull_points[HULL_CAPACITY];

  if (point_count > HULL_CAPACITY) {
    return 0;
  }

  size_t hull_count =
      monotone_chain_xy_shell(work_points, point_count, hull_points);

  if (hull_count < 3) {
    return 0;
  }

  int64_t doubled_area = 0;
  size_t previous_index = hull_count - 1;

  for (size_t i = 0; i < hull_count; ++i) {
    doubled_area +=
        (int64_t)hull_points[previous_index].x * (int64_t)hull_points[i].y -
        (int64_t)hull_points[i].x * (int64_t)hull_points[previous_index].y;
    previous_index = i;
  }

  return doubled_area;
}

/*
 * Runs every monotone chain routine on generated points.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum { POINT_COUNT = 32 };
  Point2i points[POINT_COUNT];
  Point2i work_insertion[POINT_COUNT];
  Point2i work_shell[POINT_COUNT];
  Point2i work_yx[POINT_COUNT];
  Point2i work_area[POINT_COUNT];
  Point2i hull_points[POINT_COUNT * 2];
  size_t order[POINT_COUNT];
  size_t hull_indices[POINT_COUNT * 2];
  int32_t seed = (int32_t)argc * 19 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    points[i].x =
        ((seed + (int32_t)i * 31) & COORDINATE_MASK) - COORDINATE_BIAS;
    points[i].y =
        ((seed * 7 + (int32_t)i * 47) & COORDINATE_MASK) - COORDINATE_BIAS;
    work_insertion[i] = points[i];
    work_shell[i] = points[i];
    work_yx[i] = points[i];
    work_area[i] = points[i];
  }

  uint64_t total_result = 0;

  total_result +=
      (uint64_t)(lexicographic_compare_xy(points[0], points[1]) + 2);
  total_result +=
      (uint64_t)(lexicographic_compare_yx(points[0], points[1]) + 2);
  lexicographic_sort_insertion(work_insertion, POINT_COUNT);
  total_result +=
      (uint64_t)build_lower_hull(work_insertion, POINT_COUNT, hull_points);
  total_result +=
      (uint64_t)build_upper_hull(work_insertion, POINT_COUNT, hull_points);
  total_result += (uint64_t)build_lower_hull_collinear(
      work_insertion, POINT_COUNT, hull_points);
  lexicographic_sort_shell(work_shell, POINT_COUNT);
  total_result += (uint64_t)work_shell[0].x;

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    work_insertion[i] = points[i];
    work_shell[i] = points[i];
  }

  total_result +=
      (uint64_t)monotone_chain_xy(work_insertion, POINT_COUNT, hull_points);
  total_result +=
      (uint64_t)monotone_chain_xy_shell(work_shell, POINT_COUNT, hull_points);
  total_result +=
      (uint64_t)monotone_chain_yx(work_yx, POINT_COUNT, hull_points);
  total_result += (uint64_t)monotone_chain_collect_indices(points, POINT_COUNT,
                                                           order, hull_indices);
  total_result += (uint64_t)monotone_chain_doubled_area(work_area, POINT_COUNT);

  return (int)(total_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
