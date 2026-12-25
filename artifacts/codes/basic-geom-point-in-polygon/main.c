// @esw loop switch signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define VERTICES_PER_SIDE 4
#define SIDE_STEP 32
#define POLYGON_HALF_SIZE 64
#define COORDINATE_MASK 0xff
#define COORDINATE_BIAS 128
#define BOUNDARY_COORDINATE_LIMIT 16384
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

/*
 * Returns 1 if the query point is inside the polygon, using the crossing-parity
 * ray cast. Returns 0 otherwise.
 */
int point_in_polygon_ray_cast_cross(const Point2i *polygon_points,
                                    size_t vertex_count, Point2i query_point) {
  int crossing_parity = 0;
  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i previous_point = polygon_points[previous_index];
    Point2i current_point = polygon_points[i];
    int64_t cross_product = (int64_t)(current_point.x - previous_point.x) *
                                (int64_t)(query_point.y - previous_point.y) -
                            (int64_t)(current_point.y - previous_point.y) *
                                (int64_t)(query_point.x - previous_point.x);

    if (previous_point.y <= query_point.y) {
      if (current_point.y > query_point.y && cross_product > 0) {
        crossing_parity ^= 1;
      }
    } else if (current_point.y <= query_point.y && cross_product < 0) {
      crossing_parity ^= 1;
    }

    previous_index = i;
  }

  return crossing_parity;
}

/*
 * Returns 1 if the query point is inside the polygon, using a ray cast that
 * tests each edge's y range first. Returns 0 otherwise.
 */
int point_in_polygon_ray_cast_branch_y(const Point2i *polygon_points,
                                       size_t vertex_count,
                                       Point2i query_point) {
  int crossing_parity = 0;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i start_point = polygon_points[i];
    Point2i end_point = polygon_points[(i + 1 == vertex_count) ? 0 : i + 1];
    int is_upward_crossing =
        (start_point.y <= query_point.y) && (query_point.y < end_point.y);
    int is_downward_crossing =
        (end_point.y <= query_point.y) && (query_point.y < start_point.y);

    if (!is_upward_crossing && !is_downward_crossing) {
      continue;
    }

    int64_t cross_product = (int64_t)(end_point.x - start_point.x) *
                                (int64_t)(query_point.y - start_point.y) -
                            (int64_t)(end_point.y - start_point.y) *
                                (int64_t)(query_point.x - start_point.x);

    if ((is_upward_crossing && cross_product > 0) ||
        (is_downward_crossing && cross_product < 0)) {
      crossing_parity ^= 1;
    }
  }

  return crossing_parity;
}

/*
 * Returns 1 if the query point is inside the polygon, using the crossing-parity
 * ray cast on separate x and y arrays. Returns 0 otherwise.
 */
int point_in_polygon_ray_cast_separate_arrays(const int32_t *x_coordinates,
                                              const int32_t *y_coordinates,
                                              size_t vertex_count,
                                              Point2i query_point) {
  int crossing_parity = 0;
  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    int32_t previous_x = x_coordinates[previous_index];
    int32_t previous_y = y_coordinates[previous_index];
    int32_t current_x = x_coordinates[i];
    int32_t current_y = y_coordinates[i];
    int64_t cross_product = (int64_t)(current_x - previous_x) *
                                (int64_t)(query_point.y - previous_y) -
                            (int64_t)(current_y - previous_y) *
                                (int64_t)(query_point.x - previous_x);

    if (previous_y <= query_point.y) {
      if (current_y > query_point.y && cross_product > 0) {
        crossing_parity ^= 1;
      }
    } else if (current_y <= query_point.y && cross_product < 0) {
      crossing_parity ^= 1;
    }

    previous_index = i;
  }

  return crossing_parity;
}

/*
 * Returns 1 if the query point is inside the polygon, using the crossing-parity
 * ray cast over pointers. Returns 0 otherwise.
 */
int point_in_polygon_ray_cast_pointer(const Point2i *polygon_points,
                                      size_t vertex_count,
                                      Point2i query_point) {
  int crossing_parity = 0;
  const Point2i *previous_ptr = polygon_points + vertex_count - 1;
  const Point2i *end_ptr = polygon_points + vertex_count;

  for (const Point2i *current_ptr = polygon_points; current_ptr != end_ptr;
       ++current_ptr) {
    int64_t cross_product = (int64_t)(current_ptr->x - previous_ptr->x) *
                                (int64_t)(query_point.y - previous_ptr->y) -
                            (int64_t)(current_ptr->y - previous_ptr->y) *
                                (int64_t)(query_point.x - previous_ptr->x);

    if (previous_ptr->y <= query_point.y) {
      if (current_ptr->y > query_point.y && cross_product > 0) {
        crossing_parity ^= 1;
      }
    } else if (current_ptr->y <= query_point.y && cross_product < 0) {
      crossing_parity ^= 1;
    }

    previous_ptr = current_ptr;
  }

  return crossing_parity;
}

/*
 * Returns 1 if the query point is inside the polygon, rejecting points outside
 * the bounding box first. Returns 0 otherwise, and 0 for polygons with fewer
 * than three vertices.
 */
int point_in_polygon_ray_cast_bounding_box(const Point2i *polygon_points,
                                           size_t vertex_count,
                                           Point2i query_point) {
  if (vertex_count < 3) {
    return 0;
  }

  int32_t min_x = polygon_points[0].x;
  int32_t max_x = polygon_points[0].x;
  int32_t min_y = polygon_points[0].y;
  int32_t max_y = polygon_points[0].y;

  for (size_t i = 1; i < vertex_count; ++i) {
    if (polygon_points[i].x < min_x) {
      min_x = polygon_points[i].x;
    }

    if (polygon_points[i].x > max_x) {
      max_x = polygon_points[i].x;
    }

    if (polygon_points[i].y < min_y) {
      min_y = polygon_points[i].y;
    }

    if (polygon_points[i].y > max_y) {
      max_y = polygon_points[i].y;
    }
  }

  if (query_point.x < min_x || query_point.x > max_x || query_point.y < min_y ||
      query_point.y > max_y) {
    return 0;
  }

  return point_in_polygon_ray_cast_cross(polygon_points, vertex_count,
                                         query_point);
}

/*
 * Returns the winding number of the polygon around the query point.
 * A nonzero value means the point is inside.
 */
int point_in_polygon_winding_number(const Point2i *polygon_points,
                                    size_t vertex_count, Point2i query_point) {
  int32_t winding_number = 0;
  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i previous_point = polygon_points[previous_index];
    Point2i current_point = polygon_points[i];
    int64_t cross_product = (int64_t)(current_point.x - previous_point.x) *
                                (int64_t)(query_point.y - previous_point.y) -
                            (int64_t)(current_point.y - previous_point.y) *
                                (int64_t)(query_point.x - previous_point.x);

    if (previous_point.y <= query_point.y) {
      if (current_point.y > query_point.y && cross_product > 0) {
        ++winding_number;
      }
    } else if (current_point.y <= query_point.y && cross_product < 0) {
      --winding_number;
    }

    previous_index = i;
  }

  return winding_number;
}

/*
 * Returns the winding number of the polygon around the query point, read from
 * separate x and y arrays. A nonzero value means the point is inside.
 */
int point_in_polygon_winding_separate_arrays(const int32_t *x_coordinates,
                                             const int32_t *y_coordinates,
                                             size_t vertex_count,
                                             Point2i query_point) {
  int32_t winding_number = 0;
  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    int64_t cross_product =
        (int64_t)(x_coordinates[i] - x_coordinates[previous_index]) *
            (int64_t)(query_point.y - y_coordinates[previous_index]) -
        (int64_t)(y_coordinates[i] - y_coordinates[previous_index]) *
            (int64_t)(query_point.x - x_coordinates[previous_index]);

    if (y_coordinates[previous_index] <= query_point.y) {
      if (y_coordinates[i] > query_point.y && cross_product > 0) {
        ++winding_number;
      }
    } else if (y_coordinates[i] <= query_point.y && cross_product < 0) {
      --winding_number;
    }

    previous_index = i;
  }

  return winding_number;
}

/*
 * Returns 1 if the query point is inside the polygon, computing the winding
 * test without branches. Returns 0 otherwise.
 */
int point_in_polygon_winding_branchless(const Point2i *polygon_points,
                                        size_t vertex_count,
                                        Point2i query_point) {
  int32_t winding_number = 0;
  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i previous_point = polygon_points[previous_index];
    Point2i current_point = polygon_points[i];
    int64_t cross_product = (int64_t)(current_point.x - previous_point.x) *
                                (int64_t)(query_point.y - previous_point.y) -
                            (int64_t)(current_point.y - previous_point.y) *
                                (int64_t)(query_point.x - previous_point.x);
    int32_t increment_flag =
        (previous_point.y <= query_point.y && current_point.y > query_point.y &&
         cross_product > 0);
    int32_t decrement_flag =
        (previous_point.y > query_point.y && current_point.y <= query_point.y &&
         cross_product < 0);

    winding_number += increment_flag - decrement_flag;
    previous_index = i;
  }

  return winding_number != 0;
}

/*
 * Returns 1 if the query point is on the left of every edge of a convex
 * polygon, otherwise 0. Returns 0 for polygons with fewer than three vertices.
 */
int point_in_convex_polygon_all_left(const Point2i *polygon_points,
                                     size_t vertex_count, Point2i query_point) {
  if (vertex_count < 3) {
    return 0;
  }

  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i previous_point = polygon_points[previous_index];
    Point2i current_point = polygon_points[i];
    int64_t cross_product = (int64_t)(current_point.x - previous_point.x) *
                                (int64_t)(query_point.y - previous_point.y) -
                            (int64_t)(current_point.y - previous_point.y) *
                                (int64_t)(query_point.x - previous_point.x);

    if (cross_product < 0) {
      return 0;
    }

    previous_index = i;
  }

  return 1;
}

/*
 * Returns 1 if the query point is inside a convex polygon, found by binary
 * search over its fan of edges. Returns 0 otherwise, and 0 for polygons with
 * fewer than three vertices.
 */
int point_in_convex_polygon_binary_search(const Point2i *polygon_points,
                                          size_t vertex_count,
                                          Point2i query_point) {
  if (vertex_count < 3) {
    return 0;
  }

  Point2i origin_point = polygon_points[0];
  int64_t first_cross = (int64_t)(polygon_points[1].x - origin_point.x) *
                            (int64_t)(query_point.y - origin_point.y) -
                        (int64_t)(polygon_points[1].y - origin_point.y) *
                            (int64_t)(query_point.x - origin_point.x);
  int64_t last_cross =
      (int64_t)(polygon_points[vertex_count - 1].x - origin_point.x) *
          (int64_t)(query_point.y - origin_point.y) -
      (int64_t)(polygon_points[vertex_count - 1].y - origin_point.y) *
          (int64_t)(query_point.x - origin_point.x);

  if (first_cross < 0 || last_cross > 0) {
    return 0;
  }

  size_t low_index = 1;
  size_t high_index = vertex_count - 1;

  while (high_index - low_index > 1) {
    size_t middle_index = low_index + (high_index - low_index) / 2;
    int64_t middle_cross =
        (int64_t)(polygon_points[middle_index].x - origin_point.x) *
            (int64_t)(query_point.y - origin_point.y) -
        (int64_t)(polygon_points[middle_index].y - origin_point.y) *
            (int64_t)(query_point.x - origin_point.x);

    if (middle_cross >= 0) {
      low_index = middle_index;
    } else {
      high_index = middle_index;
    }
  }

  int64_t edge_cross =
      (int64_t)(polygon_points[high_index].x - polygon_points[low_index].x) *
          (int64_t)(query_point.y - polygon_points[low_index].y) -
      (int64_t)(polygon_points[high_index].y - polygon_points[low_index].y) *
          (int64_t)(query_point.x - polygon_points[low_index].x);

  return edge_cross >= 0;
}

/*
 * Returns 1 if the query point lies exactly on one of the polygon's edges,
 * otherwise 0. Returns 0 for polygons with fewer than two vertices.
 */
int point_on_polygon_boundary(const Point2i *polygon_points,
                              size_t vertex_count, Point2i query_point) {
  if (vertex_count < 2) {
    return 0;
  }

  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i previous_point = polygon_points[previous_index];
    Point2i current_point = polygon_points[i];
    int64_t cross_product = (int64_t)(current_point.x - previous_point.x) *
                                (int64_t)(query_point.y - previous_point.y) -
                            (int64_t)(current_point.y - previous_point.y) *
                                (int64_t)(query_point.x - previous_point.x);

    if (cross_product == 0) {
      int32_t min_x = previous_point.x < current_point.x ? previous_point.x
                                                         : current_point.x;
      int32_t max_x = previous_point.x > current_point.x ? previous_point.x
                                                         : current_point.x;
      int32_t min_y = previous_point.y < current_point.y ? previous_point.y
                                                         : current_point.y;
      int32_t max_y = previous_point.y > current_point.y ? previous_point.y
                                                         : current_point.y;

      if (query_point.x >= min_x && query_point.x <= max_x &&
          query_point.y >= min_y && query_point.y <= max_y) {
        return 1;
      }
    }

    previous_index = i;
  }

  return 0;
}

/*
 * Returns the squared distance from the query point to the nearest polygon
 * edge, rounded down. Returns UINT64_MAX for an empty polygon or coordinates
 * beyond BOUNDARY_COORDINATE_LIMIT.
 */
uint64_t squared_distance_to_polygon_boundary(const Point2i *polygon_points,
                                              size_t vertex_count,
                                              Point2i query_point) {
  if (vertex_count == 0) {
    return UINT64_MAX;
  }

  if (query_point.x > BOUNDARY_COORDINATE_LIMIT ||
      query_point.x < -BOUNDARY_COORDINATE_LIMIT ||
      query_point.y > BOUNDARY_COORDINATE_LIMIT ||
      query_point.y < -BOUNDARY_COORDINATE_LIMIT) {
    return UINT64_MAX;
  }

  for (size_t i = 0; i < vertex_count; ++i) {
    if (polygon_points[i].x > BOUNDARY_COORDINATE_LIMIT ||
        polygon_points[i].x < -BOUNDARY_COORDINATE_LIMIT ||
        polygon_points[i].y > BOUNDARY_COORDINATE_LIMIT ||
        polygon_points[i].y < -BOUNDARY_COORDINATE_LIMIT) {
      return UINT64_MAX;
    }
  }

  uint64_t best_squared_distance = UINT64_MAX;
  size_t previous_index = vertex_count - 1;

  for (size_t i = 0; i < vertex_count; ++i) {
    Point2i previous_point = polygon_points[previous_index];
    Point2i current_point = polygon_points[i];
    int64_t edge_x = (int64_t)current_point.x - previous_point.x;
    int64_t edge_y = (int64_t)current_point.y - previous_point.y;
    int64_t offset_x = (int64_t)query_point.x - previous_point.x;
    int64_t offset_y = (int64_t)query_point.y - previous_point.y;
    int64_t projection = offset_x * edge_x + offset_y * edge_y;
    int64_t edge_squared_length = edge_x * edge_x + edge_y * edge_y;
    uint64_t candidate_squared_distance = 0;

    if (projection <= 0) {
      candidate_squared_distance =
          (uint64_t)(offset_x * offset_x + offset_y * offset_y);
    } else if (projection >= edge_squared_length) {
      int64_t end_offset_x = (int64_t)query_point.x - current_point.x;
      int64_t end_offset_y = (int64_t)query_point.y - current_point.y;

      candidate_squared_distance =
          (uint64_t)(end_offset_x * end_offset_x + end_offset_y * end_offset_y);
    } else {
      int64_t cross_product = offset_x * edge_y - offset_y * edge_x;

      candidate_squared_distance = (uint64_t)(cross_product * cross_product) /
                                   (uint64_t)edge_squared_length;
    }

    if (candidate_squared_distance < best_squared_distance) {
      best_squared_distance = candidate_squared_distance;
    }

    previous_index = i;
  }

  return best_squared_distance;
}

/*
 * Returns how many of the query points are inside the polygon, using the
 * crossing-parity ray cast.
 */
size_t count_queries_inside_polygon(const Point2i *polygon_points,
                                    size_t vertex_count,
                                    const Point2i *query_points,
                                    size_t query_count) {
  size_t hit_count = 0;

  for (size_t k = 0; k < query_count; ++k) {
    hit_count += (size_t)point_in_polygon_ray_cast_cross(
        polygon_points, vertex_count, query_points[k]);
  }

  return hit_count;
}

/*
 * Runs every point-in-polygon routine on a generated polygon and query points.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum { VERTEX_COUNT = 16, QUERY_COUNT = 16 };
  Point2i polygon[VERTEX_COUNT];
  int32_t x_coordinates[VERTEX_COUNT];
  int32_t y_coordinates[VERTEX_COUNT];
  Point2i queries[QUERY_COUNT];
  int32_t seed = (int32_t)argc * 5 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VERTEX_COUNT; ++i) {
    int32_t side_index = (int32_t)(i / VERTICES_PER_SIDE);
    int32_t side_offset =
        (int32_t)(i % VERTICES_PER_SIDE) * SIDE_STEP - POLYGON_HALF_SIZE;
    int32_t vertex_x = 0;
    int32_t vertex_y = 0;

    switch (side_index) {
    case 0:
      vertex_x = side_offset;
      vertex_y = -POLYGON_HALF_SIZE;
      break;

    case 1:
      vertex_x = POLYGON_HALF_SIZE;
      vertex_y = side_offset;
      break;

    case 2:
      vertex_x = -side_offset;
      vertex_y = POLYGON_HALF_SIZE;
      break;

    default:
      vertex_x = -POLYGON_HALF_SIZE;
      vertex_y = -side_offset;
      break;
    }

    polygon[i].x = vertex_x;
    polygon[i].y = vertex_y;
    x_coordinates[i] = vertex_x;
    y_coordinates[i] = vertex_y;
  }

  for (size_t i = 0; i < QUERY_COUNT; ++i) {
    queries[i].x =
        ((seed + (int32_t)i * 29) & COORDINATE_MASK) - COORDINATE_BIAS;
    queries[i].y =
        ((seed * 3 + (int32_t)i * 19) & COORDINATE_MASK) - COORDINATE_BIAS;
  }

  Point2i probe_point = queries[(size_t)seed % QUERY_COUNT];
  uint32_t total_result = 0;

  total_result += (uint32_t)point_in_polygon_ray_cast_cross(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_ray_cast_branch_y(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_ray_cast_separate_arrays(
      x_coordinates, y_coordinates, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_ray_cast_pointer(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_ray_cast_bounding_box(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_winding_number(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_winding_separate_arrays(
      x_coordinates, y_coordinates, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_polygon_winding_branchless(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_convex_polygon_all_left(
      polygon, VERTEX_COUNT, probe_point);
  total_result += (uint32_t)point_in_convex_polygon_binary_search(
      polygon, VERTEX_COUNT, probe_point);
  total_result +=
      (uint32_t)point_on_polygon_boundary(polygon, VERTEX_COUNT, polygon[0]);
  total_result += (uint32_t)count_queries_inside_polygon(polygon, VERTEX_COUNT,
                                                         queries, QUERY_COUNT);

  uint64_t probe_boundary_distance =
      squared_distance_to_polygon_boundary(polygon, VERTEX_COUNT, probe_point);

  return (int)((total_result ^ (uint32_t)probe_boundary_distance) &
               EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
