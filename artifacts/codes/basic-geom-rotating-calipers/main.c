// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define HULL_POINT_COUNT 16
#define HULL_START_X -24
#define HULL_START_Y -32
#define SELECTOR_MASK 0x7
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

/*
 * Returns the absolute cross product of an edge and the offset from the edge
 * start to a point. Returns the magnitude of the cross product as an int64_t.
 */
int64_t calipers_cross_edge(const Point2i *hull, size_t point_count,
                            size_t edge_index, size_t point_index) {
  size_t next_index = (edge_index + 1 == point_count) ? 0 : edge_index + 1;
  int64_t edge_x = (int64_t)(hull[next_index].x - hull[edge_index].x);
  int64_t edge_y = (int64_t)(hull[next_index].y - hull[edge_index].y);
  int64_t offset_x = (int64_t)(hull[point_index].x - hull[edge_index].x);
  int64_t offset_y = (int64_t)(hull[point_index].y - hull[edge_index].y);
  int64_t cross = edge_x * offset_y - edge_y * offset_x;

  return cross < 0 ? -cross : cross;
}

/*
 * Finds the largest squared distance between two hull points by checking every
 * pair. Returns the largest squared distance.
 */
uint64_t calipers_diameter_squared_brute_force(const Point2i *hull,
                                               size_t point_count) {
  uint64_t best_distance_squared = 0;

  for (size_t i = 0; i < point_count; ++i) {
    for (size_t j = i + 1; j < point_count; ++j) {
      int64_t delta_x = (int64_t)(hull[i].x - hull[j].x);
      int64_t delta_y = (int64_t)(hull[i].y - hull[j].y);
      uint64_t distance_squared =
          (uint64_t)(delta_x * delta_x + delta_y * delta_y);

      if (distance_squared > best_distance_squared) {
        best_distance_squared = distance_squared;
      }
    }
  }

  return best_distance_squared;
}

/*
 * Finds the largest squared distance between two hull points with a rotating
 * antipodal pointer. Returns the largest squared distance, or 0 if there are
 * fewer than two points.
 */
uint64_t calipers_diameter_squared_two_pointer(const Point2i *hull,
                                               size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance_squared = 0;
  size_t antipodal_index = 1;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1 == point_count) ? 0 : i + 1;

    while (calipers_cross_edge(
               hull, point_count, i,
               (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1) >
           calipers_cross_edge(hull, point_count, i, antipodal_index)) {
      antipodal_index =
          (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1;
    }

    int64_t delta_x_to_i = (int64_t)(hull[i].x - hull[antipodal_index].x);
    int64_t delta_y_to_i = (int64_t)(hull[i].y - hull[antipodal_index].y);
    uint64_t distance_squared_to_i =
        (uint64_t)(delta_x_to_i * delta_x_to_i + delta_y_to_i * delta_y_to_i);
    int64_t delta_x_to_next =
        (int64_t)(hull[next_index].x - hull[antipodal_index].x);
    int64_t delta_y_to_next =
        (int64_t)(hull[next_index].y - hull[antipodal_index].y);
    uint64_t distance_squared_to_next =
        (uint64_t)(delta_x_to_next * delta_x_to_next +
                   delta_y_to_next * delta_y_to_next);

    if (distance_squared_to_i > best_distance_squared) {
      best_distance_squared = distance_squared_to_i;
    }

    if (distance_squared_to_next > best_distance_squared) {
      best_distance_squared = distance_squared_to_next;
    }
  }

  return best_distance_squared;
}

/*
 * Finds the largest squared distance using separate x and y coordinate arrays.
 * Returns the largest squared distance, or 0 if there are fewer than two
 * points.
 */
uint64_t calipers_diameter_squared_structure_of_arrays(const int32_t *x_coords,
                                                       const int32_t *y_coords,
                                                       size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t best_distance_squared = 0;
  size_t antipodal_index = 1;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1 == point_count) ? 0 : i + 1;
    int64_t edge_x = (int64_t)(x_coords[next_index] - x_coords[i]);
    int64_t edge_y = (int64_t)(y_coords[next_index] - y_coords[i]);

    for (;;) {
      size_t next_antipodal_index =
          (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1;
      int64_t current_cross =
          edge_x * (int64_t)(y_coords[antipodal_index] - y_coords[i]) -
          edge_y * (int64_t)(x_coords[antipodal_index] - x_coords[i]);
      int64_t next_cross =
          edge_x * (int64_t)(y_coords[next_antipodal_index] - y_coords[i]) -
          edge_y * (int64_t)(x_coords[next_antipodal_index] - x_coords[i]);

      if ((next_cross < 0 ? -next_cross : next_cross) <=
          (current_cross < 0 ? -current_cross : current_cross)) {
        break;
      }

      antipodal_index = next_antipodal_index;
    }

    int64_t delta_x = (int64_t)(x_coords[i] - x_coords[antipodal_index]);
    int64_t delta_y = (int64_t)(y_coords[i] - y_coords[antipodal_index]);
    uint64_t distance_squared =
        (uint64_t)(delta_x * delta_x + delta_y * delta_y);

    if (distance_squared > best_distance_squared) {
      best_distance_squared = distance_squared;
    }
  }

  return best_distance_squared;
}

/*
 * Finds the hull point farthest from the first point by squared distance.
 * Returns the index of that point, or 0 if there is only one point.
 */
size_t calipers_farthest_index(const Point2i *hull, size_t point_count) {
  size_t best_index = 0;
  uint64_t best_distance_squared = 0;

  for (size_t i = 1; i < point_count; ++i) {
    int64_t delta_x = (int64_t)(hull[i].x - hull[0].x);
    int64_t delta_y = (int64_t)(hull[i].y - hull[0].y);
    uint64_t distance_squared =
        (uint64_t)(delta_x * delta_x + delta_y * delta_y);

    if (distance_squared > best_distance_squared) {
      best_distance_squared = distance_squared;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Computes the area of the axis aligned bounding box around the hull points.
 * Returns the bounding box area, or 0 if there are no points.
 */
uint64_t calipers_axis_aligned_bounding_box_area(const Point2i *hull,
                                                 size_t point_count) {
  if (point_count == 0) {
    return 0;
  }

  int32_t min_x = hull[0].x;
  int32_t max_x = hull[0].x;
  int32_t min_y = hull[0].y;
  int32_t max_y = hull[0].y;

  for (size_t i = 1; i < point_count; ++i) {
    if (hull[i].x < min_x) {
      min_x = hull[i].x;
    }

    if (hull[i].x > max_x) {
      max_x = hull[i].x;
    }

    if (hull[i].y < min_y) {
      min_y = hull[i].y;
    }

    if (hull[i].y > max_y) {
      max_y = hull[i].y;
    }
  }

  return (uint64_t)(max_x - min_x) * (uint64_t)(max_y - min_y);
}

/*
 * Finds the minimum width of the hull, squared and scaled by the edge length
 * squared. Returns the integer quotient of the best cross and edge length
 * squared, or 0 for fewer than three points.
 */
uint64_t calipers_width_squared_scaled(const Point2i *hull,
                                       size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  uint64_t best_cross_squared = 0;
  uint64_t best_edge_length_squared = 1;
  int has_best = 0;
  size_t antipodal_index = 1;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1 == point_count) ? 0 : i + 1;

    while (calipers_cross_edge(
               hull, point_count, i,
               (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1) >
           calipers_cross_edge(hull, point_count, i, antipodal_index)) {
      antipodal_index =
          (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1;
    }

    int64_t edge_x = (int64_t)(hull[next_index].x - hull[i].x);
    int64_t edge_y = (int64_t)(hull[next_index].y - hull[i].y);
    uint64_t edge_length_squared =
        (uint64_t)(edge_x * edge_x + edge_y * edge_y);

    if (edge_length_squared == 0) {
      continue;
    }

    uint64_t cross =
        (uint64_t)calipers_cross_edge(hull, point_count, i, antipodal_index);
    uint64_t cross_squared = cross * cross;

    if (!has_best || cross_squared * best_edge_length_squared <
                         best_cross_squared * edge_length_squared) {
      best_cross_squared = cross_squared;
      best_edge_length_squared = edge_length_squared;
      has_best = 1;
    }
  }

  return has_best ? best_cross_squared / best_edge_length_squared : 0;
}

/*
 * Finds the smallest axis aligned rectangle that has one side on a hull edge.
 * Returns the smallest rectangle area in integer units, or 0 if no rectangle is
 * found.
 */
uint64_t calipers_min_rectangle_area_integer(const Point2i *hull,
                                             size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  uint64_t best_area = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1 == point_count) ? 0 : i + 1;
    int64_t edge_x = (int64_t)(hull[next_index].x - hull[i].x);
    int64_t edge_y = (int64_t)(hull[next_index].y - hull[i].y);
    uint64_t edge_length_squared =
        (uint64_t)(edge_x * edge_x + edge_y * edge_y);

    if (edge_length_squared == 0) {
      continue;
    }

    int64_t min_dot = 0;
    int64_t max_dot = 0;
    int64_t max_cross = 0;

    for (size_t k = 0; k < point_count; ++k) {
      int64_t offset_x = (int64_t)(hull[k].x - hull[i].x);
      int64_t offset_y = (int64_t)(hull[k].y - hull[i].y);
      int64_t dot = edge_x * offset_x + edge_y * offset_y;
      int64_t cross = edge_x * offset_y - edge_y * offset_x;

      if (cross < 0) {
        cross = -cross;
      }

      if (dot < min_dot) {
        min_dot = dot;
      }

      if (dot > max_dot) {
        max_dot = dot;
      }

      if (cross > max_cross) {
        max_cross = cross;
      }
    }

    uint64_t rectangle_area =
        ((uint64_t)(max_dot - min_dot) * (uint64_t)max_cross) /
        edge_length_squared;

    if (rectangle_area < best_area) {
      best_area = rectangle_area;
    }
  }

  return best_area == UINT64_MAX ? 0 : best_area;
}

/*
 * Finds the largest triangle area formed by three hull points, returned as
 * twice the area. Returns twice the largest triangle area, or 0 if there are
 * fewer than three points.
 */
int64_t calipers_max_triangle_twice_area(const Point2i *hull,
                                         size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  int64_t best_twice_area = 0;

  for (size_t i = 0; i < point_count; ++i) {
    size_t third_index = (i + 2) % point_count;

    for (size_t j = (i + 1) % point_count; j != i;
         j = (j + 1 == point_count) ? 0 : j + 1) {
      int64_t vector_to_j_x = (int64_t)(hull[j].x - hull[i].x);
      int64_t vector_to_j_y = (int64_t)(hull[j].y - hull[i].y);
      int64_t current_cross =
          vector_to_j_x * (int64_t)(hull[third_index].y - hull[i].y) -
          vector_to_j_y * (int64_t)(hull[third_index].x - hull[i].x);

      if (current_cross < 0) {
        current_cross = -current_cross;
      }

      for (;;) {
        size_t next_third_index =
            (third_index + 1 == point_count) ? 0 : third_index + 1;
        int64_t next_cross =
            vector_to_j_x * (int64_t)(hull[next_third_index].y - hull[i].y) -
            vector_to_j_y * (int64_t)(hull[next_third_index].x - hull[i].x);

        if (next_cross < 0) {
          next_cross = -next_cross;
        }

        if (next_cross <= current_cross) {
          break;
        }

        current_cross = next_cross;
        third_index = next_third_index;
      }

      if (current_cross > best_twice_area) {
        best_twice_area = current_cross;
      }
    }
  }

  return best_twice_area;
}

/*
 * Finds the smallest width of the hull, measured as the projection span onto
 * each edge direction. Returns the smallest projection span, or 0 if there are
 * fewer than three points.
 */
uint64_t calipers_min_span_projection(const Point2i *hull, size_t point_count) {
  if (point_count < 3) {
    return 0;
  }

  uint64_t best_span = UINT64_MAX;

  for (size_t i = 0; i < point_count; ++i) {
    size_t next_index = (i + 1 == point_count) ? 0 : i + 1;
    int64_t edge_x = (int64_t)(hull[next_index].x - hull[i].x);
    int64_t edge_y = (int64_t)(hull[next_index].y - hull[i].y);
    int64_t min_dot = 0;
    int64_t max_dot = 0;

    for (size_t k = 0; k < point_count; ++k) {
      int64_t dot = edge_x * (int64_t)(hull[k].x - hull[i].x) +
                    edge_y * (int64_t)(hull[k].y - hull[i].y);

      if (dot < min_dot) {
        min_dot = dot;
      }

      if (dot > max_dot) {
        max_dot = dot;
      }
    }

    uint64_t span = (uint64_t)(max_dot - min_dot);

    if (span < best_span) {
      best_span = span;
    }
  }

  return best_span == UINT64_MAX ? 0 : best_span;
}

/*
 * Counts the steps the antipodal pointer takes while rotating once around the
 * hull. Returns the total number of steps, or 0 if there are fewer than two
 * points.
 */
size_t calipers_antipodal_step_count(const Point2i *hull, size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  size_t step_count = 0;
  size_t antipodal_index = 1;

  for (size_t i = 0; i < point_count; ++i) {
    while (calipers_cross_edge(
               hull, point_count, i,
               (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1) >
           calipers_cross_edge(hull, point_count, i, antipodal_index)) {
      antipodal_index =
          (antipodal_index + 1 == point_count) ? 0 : antipodal_index + 1;
      ++step_count;
    }

    ++step_count;
  }

  return step_count;
}

/*
 * Sums the squared lengths of all hull edges, including the closing edge.
 * Returns the sum of squared edge lengths, or 0 if there are fewer than two
 * points.
 */
uint64_t calipers_perimeter_squared_sum(const Point2i *hull,
                                        size_t point_count) {
  if (point_count < 2) {
    return 0;
  }

  uint64_t squared_edge_length_sum = 0;
  const Point2i *previous_point = hull + point_count - 1;
  const Point2i *end_point = hull + point_count;

  for (const Point2i *current_point = hull; current_point != end_point;
       ++current_point) {
    int64_t delta_x = (int64_t)(current_point->x - previous_point->x);
    int64_t delta_y = (int64_t)(current_point->y - previous_point->y);
    squared_edge_length_sum +=
        (uint64_t)(delta_x * delta_x + delta_y * delta_y);
    previous_point = current_point;
  }

  return squared_edge_length_sum;
}

/*
 * Builds a sample convex polygon from scaled edge vectors and runs every
 * calipers function on it. Returns an exit code derived from the accumulated
 * results.
 */
int main(int argc, char **argv) {
  Point2i hull[HULL_POINT_COUNT];
  int32_t x_coords[HULL_POINT_COUNT];
  int32_t y_coords[HULL_POINT_COUNT];
  int32_t selector =
      ((int32_t)argc + (int32_t)(unsigned char)argv[0][0]) & SELECTOR_MASK;
  int32_t scale_x = 1 + (selector & 1);
  int32_t scale_y = 1 + ((selector >> 1) & 1);
  int32_t edge_delta_x[HULL_POINT_COUNT] = {8,  7,  5,  2,  -2, -5, -7, -8,
                                            -8, -7, -5, -2, 2,  5,  7,  8};
  int32_t edge_delta_y[HULL_POINT_COUNT] = {2,  5,  7,  8,  8,  7,  5,  2,
                                            -2, -5, -7, -8, -8, -7, -5, -2};
  int32_t cursor_x = HULL_START_X + selector;
  int32_t cursor_y = HULL_START_Y;

  for (size_t i = 0; i < HULL_POINT_COUNT; ++i) {
    hull[i].x = cursor_x;
    hull[i].y = cursor_y;
    x_coords[i] = cursor_x;
    y_coords[i] = cursor_y;
    cursor_x += edge_delta_x[i] * scale_x;
    cursor_y += edge_delta_y[i] * scale_y;
  }

  uint64_t accumulator = 0;
  accumulator += (uint64_t)calipers_cross_edge(hull, HULL_POINT_COUNT, 0,
                                               HULL_POINT_COUNT / 2);
  accumulator += calipers_diameter_squared_brute_force(hull, HULL_POINT_COUNT);
  accumulator += calipers_diameter_squared_two_pointer(hull, HULL_POINT_COUNT);
  accumulator += calipers_diameter_squared_structure_of_arrays(
      x_coords, y_coords, HULL_POINT_COUNT);
  accumulator += (uint64_t)calipers_farthest_index(hull, HULL_POINT_COUNT);
  accumulator +=
      calipers_axis_aligned_bounding_box_area(hull, HULL_POINT_COUNT);
  accumulator += calipers_width_squared_scaled(hull, HULL_POINT_COUNT);
  accumulator += calipers_min_rectangle_area_integer(hull, HULL_POINT_COUNT);
  accumulator +=
      (uint64_t)calipers_max_triangle_twice_area(hull, HULL_POINT_COUNT);
  accumulator += calipers_min_span_projection(hull, HULL_POINT_COUNT);
  accumulator +=
      (uint64_t)calipers_antipodal_step_count(hull, HULL_POINT_COUNT);
  accumulator += calipers_perimeter_squared_sum(hull, HULL_POINT_COUNT);

  return (int)(accumulator & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
