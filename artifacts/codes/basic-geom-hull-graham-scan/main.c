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
 * Returns the index of the bottom-most point, breaking ties by the leftmost x.
 */
size_t find_pivot_bottom_left(const Point2i *points, size_t point_count) {
  size_t best_index = 0;

  for (size_t i = 1; i < point_count; ++i) {
    if (points[i].y < points[best_index].y ||
        (points[i].y == points[best_index].y &&
         points[i].x < points[best_index].x)) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Returns the index of the bottom-most point, breaking ties by the leftmost x,
 * read from separate arrays.
 */
size_t find_pivot_separate_arrays(const int32_t *x_coordinates,
                                  const int32_t *y_coordinates,
                                  size_t point_count) {
  size_t best_index = 0;

  for (size_t i = 1; i < point_count; ++i) {
    if (y_coordinates[i] < y_coordinates[best_index] ||
        (y_coordinates[i] == y_coordinates[best_index] &&
         x_coordinates[i] < x_coordinates[best_index])) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Compares two points by counterclockwise angle around the pivot, then by
 * distance. Returns a negative value if first comes before second, a positive
 * value if after, or 0 if equal.
 */
int polar_compare_counterclockwise(Point2i pivot_point, Point2i first_point,
                                   Point2i second_point) {
  int64_t first_delta_x = (int64_t)(first_point.x - pivot_point.x);
  int64_t first_delta_y = (int64_t)(first_point.y - pivot_point.y);
  int64_t second_delta_x = (int64_t)(second_point.x - pivot_point.x);
  int64_t second_delta_y = (int64_t)(second_point.y - pivot_point.y);
  int64_t cross_product =
      first_delta_x * second_delta_y - first_delta_y * second_delta_x;

  if (cross_product != 0) {
    return cross_product > 0 ? -1 : 1;
  }

  int64_t first_squared_length =
      first_delta_x * first_delta_x + first_delta_y * first_delta_y;
  int64_t second_squared_length =
      second_delta_x * second_delta_x + second_delta_y * second_delta_y;

  return (first_squared_length > second_squared_length) -
         (first_squared_length < second_squared_length);
}

/*
 * Sorts the points around the pivot (the first point) using insertion sort.
 */
void polar_sort_insertion(Point2i *points, size_t point_count) {
  if (point_count < 3) {
    return;
  }

  Point2i pivot_point = points[0];

  for (size_t i = 2; i < point_count; ++i) {
    Point2i key_point = points[i];
    size_t insert_index = i;

    while (insert_index > 1 &&
           polar_compare_counterclockwise(pivot_point, key_point,
                                          points[insert_index - 1]) < 0) {
      points[insert_index] = points[insert_index - 1];
      --insert_index;
    }

    points[insert_index] = key_point;
  }
}

/*
 * Sorts the points around the pivot (the first point) using Shell sort on the
 * points after the pivot.
 */
void polar_sort_shell(Point2i *points, size_t point_count) {
  if (point_count < 3) {
    return;
  }

  Point2i pivot_point = points[0];
  size_t sortable_count = point_count - 1;

  for (size_t gap = sortable_count / 2; gap > 0; gap /= 2) {
    for (size_t i = gap; i < sortable_count; ++i) {
      Point2i key_point = points[1 + i];
      size_t insert_index = i;

      while (insert_index >= gap &&
             polar_compare_counterclockwise(
                 pivot_point, key_point, points[1 + insert_index - gap]) < 0) {
        points[1 + insert_index] = points[1 + insert_index - gap];
        insert_index -= gap;
      }

      points[1 + insert_index] = key_point;
    }
  }
}

/*
 * Sorts the points around the pivot (the first point) using selection sort.
 */
void polar_sort_selection(Point2i *points, size_t point_count) {
  if (point_count < 3) {
    return;
  }

  Point2i pivot_point = points[0];

  for (size_t i = 1; i + 1 < point_count; ++i) {
    size_t best_index = i;

    for (size_t j = i + 1; j < point_count; ++j) {
      if (polar_compare_counterclockwise(pivot_point, points[j],
                                         points[best_index]) < 0) {
        best_index = j;
      }
    }

    if (best_index != i) {
      Point2i saved_point = points[i];

      points[i] = points[best_index];
      points[best_index] = saved_point;
    }
  }
}

/*
 * Builds the hull on the stack, popping every point that is not a strict left
 * turn. Returns the number of hull points.
 */
size_t graham_pop_non_left_turns(const Point2i *sorted_points,
                                 size_t point_count, Point2i *hull) {
  size_t top = 0;

  for (size_t i = 0; i < point_count; ++i) {
    while (top >= 2) {
      Point2i second_last_point = hull[top - 2];
      Point2i last_point = hull[top - 1];
      Point2i candidate_point = sorted_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product > 0) {
        break;
      }

      --top;
    }

    hull[top++] = sorted_points[i];
  }

  return top;
}

/*
 * Builds the hull on the stack, popping only points that make a right turn, so
 * collinear points stay. Returns the number of hull points.
 */
size_t graham_pop_right_turns(const Point2i *sorted_points, size_t point_count,
                              Point2i *hull) {
  size_t top = 0;

  for (size_t i = 0; i < point_count; ++i) {
    while (top >= 2) {
      Point2i second_last_point = hull[top - 2];
      Point2i last_point = hull[top - 1];
      Point2i candidate_point = sorted_points[i];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product >= 0) {
        break;
      }

      --top;
    }

    hull[top++] = sorted_points[i];
  }

  return top;
}

/*
 * Runs a Graham scan with insertion sort on the points, which are reordered in
 * place. Returns the number of hull points written to hull.
 */
size_t graham_scan_with_insertion_sort(Point2i *work_points, size_t point_count,
                                       Point2i *hull) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull[i] = work_points[i];
    }

    return point_count;
  }

  size_t pivot_index = find_pivot_bottom_left(work_points, point_count);
  Point2i saved_point = work_points[0];

  work_points[0] = work_points[pivot_index];
  work_points[pivot_index] = saved_point;
  polar_sort_insertion(work_points, point_count);
  return graham_pop_non_left_turns(work_points, point_count, hull);
}

/*
 * Runs a Graham scan with Shell sort on the points, which are reordered in
 * place. Returns the number of hull points written to hull.
 */
size_t graham_scan_with_shell_sort(Point2i *work_points, size_t point_count,
                                   Point2i *hull) {
  if (point_count < 3) {
    for (size_t i = 0; i < point_count; ++i) {
      hull[i] = work_points[i];
    }

    return point_count;
  }

  size_t pivot_index = find_pivot_bottom_left(work_points, point_count);
  Point2i saved_point = work_points[0];

  work_points[0] = work_points[pivot_index];
  work_points[pivot_index] = saved_point;
  polar_sort_shell(work_points, point_count);
  return graham_pop_non_left_turns(work_points, point_count, hull);
}

/*
 * Runs a Graham scan that sorts and stacks indices instead of points, leaving
 * the points unchanged. Returns the number of hull indices written to
 * hull_indices.
 */
size_t graham_scan_with_index_stack(const Point2i *points, size_t point_count,
                                    size_t *order, size_t *hull_indices) {
  if (point_count == 0) {
    return 0;
  }

  size_t pivot_index = find_pivot_bottom_left(points, point_count);

  for (size_t i = 0; i < point_count; ++i) {
    order[i] = i;
  }

  size_t saved_first_index = order[0];

  order[0] = order[pivot_index];
  order[pivot_index] = saved_first_index;

  Point2i pivot_point = points[order[0]];

  for (size_t i = 2; i < point_count; ++i) {
    size_t key_index = order[i];
    size_t insert_index = i;

    while (insert_index > 1 && polar_compare_counterclockwise(
                                   pivot_point, points[key_index],
                                   points[order[insert_index - 1]]) < 0) {
      order[insert_index] = order[insert_index - 1];
      --insert_index;
    }

    order[insert_index] = key_index;
  }

  size_t top = 0;

  for (size_t i = 0; i < point_count; ++i) {
    while (top >= 2) {
      Point2i second_last_point = points[hull_indices[top - 2]];
      Point2i last_point = points[hull_indices[top - 1]];
      Point2i candidate_point = points[order[i]];
      int64_t cross_product =
          (int64_t)(last_point.x - second_last_point.x) *
              (int64_t)(candidate_point.y - second_last_point.y) -
          (int64_t)(last_point.y - second_last_point.y) *
              (int64_t)(candidate_point.x - second_last_point.x);

      if (cross_product > 0) {
        break;
      }

      --top;
    }

    hull_indices[top++] = order[i];
  }

  return top;
}

/*
 * Returns twice the signed area of the convex hull of the points, or 0 if the
 * hull has fewer than three points. The points are reordered in place. Inputs
 * larger than HULL_CAPACITY return 0.
 */
int64_t graham_hull_doubled_area(Point2i *work_points, size_t point_count) {
  Point2i hull_points[HULL_CAPACITY];

  if (point_count > HULL_CAPACITY) {
    return 0;
  }

  size_t hull_count =
      graham_scan_with_shell_sort(work_points, point_count, hull_points);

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
 * Runs every Graham scan routine on generated points.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum { POINT_COUNT = 32 };
  Point2i points[POINT_COUNT];
  Point2i work_insertion[POINT_COUNT];
  Point2i work_shell[POINT_COUNT];
  Point2i work_selection[POINT_COUNT];
  Point2i hull[POINT_COUNT];
  int32_t x_coordinates[POINT_COUNT];
  int32_t y_coordinates[POINT_COUNT];
  size_t order[POINT_COUNT];
  size_t hull_indices[POINT_COUNT];
  int32_t seed = (int32_t)argc * 13 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    int32_t generated_x =
        ((seed + (int32_t)i * 37) & COORDINATE_MASK) - COORDINATE_BIAS;
    int32_t generated_y =
        ((seed * 3 + (int32_t)i * 53) & COORDINATE_MASK) - COORDINATE_BIAS;

    points[i].x = generated_x;
    points[i].y = generated_y;
    work_insertion[i] = points[i];
    work_shell[i] = points[i];
    work_selection[i] = points[i];
    x_coordinates[i] = generated_x;
    y_coordinates[i] = generated_y;
  }

  uint64_t total_result = 0;

  total_result += (uint64_t)find_pivot_bottom_left(points, POINT_COUNT);
  total_result += (uint64_t)find_pivot_separate_arrays(
      x_coordinates, y_coordinates, POINT_COUNT);
  total_result += (uint64_t)(polar_compare_counterclockwise(
                                 points[0], points[1], points[2]) +
                             2);
  polar_sort_selection(work_selection, POINT_COUNT);
  total_result +=
      (uint64_t)graham_pop_right_turns(work_selection, POINT_COUNT, hull);
  total_result +=
      (uint64_t)graham_pop_non_left_turns(work_selection, POINT_COUNT, hull);
  polar_sort_insertion(work_insertion, POINT_COUNT);
  total_result += (uint64_t)work_insertion[POINT_COUNT - 1].x;
  polar_sort_shell(work_shell, POINT_COUNT);
  total_result += (uint64_t)work_shell[POINT_COUNT - 1].y;

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    work_insertion[i] = points[i];
    work_shell[i] = points[i];
    work_selection[i] = points[i];
  }

  total_result += (uint64_t)graham_scan_with_insertion_sort(work_insertion,
                                                            POINT_COUNT, hull);
  total_result +=
      (uint64_t)graham_scan_with_shell_sort(work_shell, POINT_COUNT, hull);
  total_result += (uint64_t)graham_scan_with_index_stack(points, POINT_COUNT,
                                                         order, hull_indices);
  total_result +=
      (uint64_t)graham_hull_doubled_area(work_selection, POINT_COUNT);

  return (int)(total_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
