// @esw loop switch signed array float char enum struct
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STACK_CAPACITY 64u
#define PI_VALUE 3.14159265358979323846
#define SPEED_OF_LIGHT_METERS_PER_SECOND 299792458.0
#define ISM_868_FREQUENCY_HERTZ 868000000.0

typedef struct {
  int32_t x;
  int32_t y;
  int32_t z;
} Point3;

typedef struct {
  Point3 point;
  int32_t left;
  int32_t right;
  uint8_t axis;
} KdNode;

/*
 * Returns the squared Euclidean (L2) distance between two points.
 */
uint64_t squared_distance_l2_3d(Point3 first, Point3 second) {
  int64_t delta_x = (int64_t)first.x - (int64_t)second.x;
  int64_t delta_y = (int64_t)first.y - (int64_t)second.y;
  int64_t delta_z = (int64_t)first.z - (int64_t)second.z;

  return (uint64_t)(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
}

/*
 * Returns the Manhattan (L1) distance between two points.
 */
uint64_t distance_l1_3d(Point3 first, Point3 second) {
  int64_t delta_x = (int64_t)first.x - (int64_t)second.x;
  int64_t delta_y = (int64_t)first.y - (int64_t)second.y;
  int64_t delta_z = (int64_t)first.z - (int64_t)second.z;
  uint64_t absolute_delta_x =
      delta_x < 0 ? (uint64_t)(-delta_x) : (uint64_t)delta_x;
  uint64_t absolute_delta_y =
      delta_y < 0 ? (uint64_t)(-delta_y) : (uint64_t)delta_y;
  uint64_t absolute_delta_z =
      delta_z < 0 ? (uint64_t)(-delta_z) : (uint64_t)delta_z;

  return absolute_delta_x + absolute_delta_y + absolute_delta_z;
}

/*
 * Returns the Chebyshev distance between two points, the largest absolute
 * difference on any axis.
 */
uint64_t distance_chebyshev_3d(Point3 first, Point3 second) {
  int64_t delta_x = (int64_t)first.x - (int64_t)second.x;
  int64_t delta_y = (int64_t)first.y - (int64_t)second.y;
  int64_t delta_z = (int64_t)first.z - (int64_t)second.z;
  uint64_t absolute_delta_x =
      delta_x < 0 ? (uint64_t)(-delta_x) : (uint64_t)delta_x;
  uint64_t absolute_delta_y =
      delta_y < 0 ? (uint64_t)(-delta_y) : (uint64_t)delta_y;
  uint64_t absolute_delta_z =
      delta_z < 0 ? (uint64_t)(-delta_z) : (uint64_t)delta_z;
  uint64_t largest_xy =
      absolute_delta_x > absolute_delta_y ? absolute_delta_x : absolute_delta_y;

  return absolute_delta_z > largest_xy ? absolute_delta_z : largest_xy;
}

/*
 * Returns the coordinate of a point along an axis: 0 for x, 1 for y, and any
 * other value for z.
 */
int32_t kd_axis_coordinate(Point3 point, uint8_t axis) {
  switch (axis) {
  case 0:
    return point.x;

  case 1:
    return point.y;

  default:
    return point.z;
  }
}

/*
 * Finds the axis with the largest extent among the points in an index range.
 * Returns 0 for x, 1 for y, or 2 for z; ties favor the earlier axis.
 */
uint8_t kd_widest_axis_3d(const Point3 *points, const int32_t *indices,
                          size_t low_index, size_t high_index) {
  Point3 first_point = points[indices[low_index]];
  int32_t min_x = first_point.x;
  int32_t max_x = first_point.x;
  int32_t min_y = first_point.y;
  int32_t max_y = first_point.y;
  int32_t min_z = first_point.z;
  int32_t max_z = first_point.z;

  for (size_t i = low_index + 1; i < high_index; ++i) {
    Point3 point = points[indices[i]];

    if (point.x < min_x) {
      min_x = point.x;
    }

    if (point.x > max_x) {
      max_x = point.x;
    }

    if (point.y < min_y) {
      min_y = point.y;
    }

    if (point.y > max_y) {
      max_y = point.y;
    }

    if (point.z < min_z) {
      min_z = point.z;
    }

    if (point.z > max_z) {
      max_z = point.z;
    }
  }

  int64_t extent_x = (int64_t)max_x - (int64_t)min_x;
  int64_t extent_y = (int64_t)max_y - (int64_t)min_y;
  int64_t extent_z = (int64_t)max_z - (int64_t)min_z;

  if (extent_x >= extent_y && extent_x >= extent_z) {
    return 0;
  }

  return extent_y >= extent_z ? 1 : 2;
}

/*
 * Partitions an index range around the pivot value on an axis, moving the pivot
 * to its final position. Returns the final position of the pivot.
 */
size_t kd_partition_indices(const Point3 *points, int32_t *indices,
                            size_t low_index, size_t high_index,
                            size_t pivot_position, uint8_t axis) {
  int32_t pivot_index = indices[pivot_position];
  int32_t pivot_value = kd_axis_coordinate(points[pivot_index], axis);

  indices[pivot_position] = indices[high_index - 1];
  indices[high_index - 1] = pivot_index;

  size_t store_index = low_index;

  for (size_t i = low_index; i < high_index - 1; ++i) {
    if (kd_axis_coordinate(points[indices[i]], axis) < pivot_value) {
      int32_t swapped_index = indices[store_index];

      indices[store_index] = indices[i];
      indices[i] = swapped_index;
      ++store_index;
    }
  }

  indices[high_index - 1] = indices[store_index];
  indices[store_index] = pivot_index;
  return store_index;
}

/*
 * Reorders an index range so the entry at target_index is the one that would be
 * there if sorted by axis. Returns nothing; the indices are reordered in place.
 */
void kd_select_median_index(const Point3 *points, int32_t *indices,
                            size_t low_index, size_t high_index,
                            size_t target_index, uint8_t axis) {
  while (high_index - low_index > 1) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);
    size_t partition_index = kd_partition_indices(
        points, indices, low_index, high_index, middle_index, axis);

    if (partition_index == target_index) {
      return;
    }

    if (target_index < partition_index) {
      high_index = partition_index;
    } else {
      low_index = partition_index + 1;
    }
  }
}

/*
 * Builds a balanced k-d tree from an index range by splitting at the median on
 * each axis. Returns the pool index of the subtree root, or -1 if the range is
 * empty.
 */
int32_t kd_build_balanced_recursive(const Point3 *points, int32_t *indices,
                                    size_t low_index, size_t high_index,
                                    uint8_t depth, KdNode *pool,
                                    int32_t *pool_count) {
  if (low_index >= high_index) {
    return -1;
  }

  uint8_t axis = (uint8_t)(depth % 3u);
  size_t middle_index = low_index + ((high_index - low_index) >> 1);

  kd_select_median_index(points, indices, low_index, high_index, middle_index,
                         axis);

  int32_t node_index = (*pool_count)++;

  pool[node_index].point = points[indices[middle_index]];
  pool[node_index].axis = axis;
  pool[node_index].left =
      kd_build_balanced_recursive(points, indices, low_index, middle_index,
                                  (uint8_t)(depth + 1u), pool, pool_count);
  pool[node_index].right =
      kd_build_balanced_recursive(points, indices, middle_index + 1, high_index,
                                  (uint8_t)(depth + 1u), pool, pool_count);
  return node_index;
}

/*
 * Inserts a node into the k-d tree by walking down from the root without
 * recursion. Returns the root index after the insert, which is node_index if
 * the tree was empty.
 */
int32_t kd_insert_iterative(KdNode *pool, int32_t root_index,
                            int32_t node_index) {
  pool[node_index].left = -1;
  pool[node_index].right = -1;

  if (root_index < 0) {
    pool[node_index].axis = 0;
    return node_index;
  }

  int32_t current_index = root_index;

  while (true) {
    uint8_t axis = pool[current_index].axis;
    int32_t node_value = kd_axis_coordinate(pool[node_index].point, axis);
    int32_t current_value = kd_axis_coordinate(pool[current_index].point, axis);
    int32_t *child_slot = node_value < current_value
                              ? &pool[current_index].left
                              : &pool[current_index].right;

    if (*child_slot < 0) {
      pool[node_index].axis = (uint8_t)((axis + 1u) % 3u);
      *child_slot = node_index;
      return root_index;
    }

    current_index = *child_slot;
  }
}

/*
 * Finds the point nearest to the query by squared L2 distance, checking every
 * point. Returns the index of the nearest point.
 */
size_t kd_nearest_linear_l2(const Point3 *points, size_t count, Point3 query) {
  size_t best_index = 0;
  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < count; ++i) {
    uint64_t distance = squared_distance_l2_3d(points[i], query);

    if (distance < best_distance) {
      best_distance = distance;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Finds the point nearest to the query by L1 distance, reading points stored as
 * separate coordinate arrays. Returns the index of the nearest point.
 */
size_t kd_nearest_linear_soa_l1(const int32_t *x_values,
                                const int32_t *y_values,
                                const int32_t *z_values, size_t count,
                                Point3 query) {
  size_t best_index = 0;
  uint64_t best_distance = UINT64_MAX;

  for (size_t i = 0; i < count; ++i) {
    Point3 point = {x_values[i], y_values[i], z_values[i]};
    uint64_t distance = distance_l1_3d(point, query);

    if (distance < best_distance) {
      best_distance = distance;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Finds the squared L2 distance to the nearest point, pruning subtrees with an
 * explicit stack. Returns UINT64_MAX for an empty tree.
 */
uint64_t kd_nearest_stack_l2(const KdNode *pool, int32_t root_index,
                             Point3 query) {
  if (root_index < 0) {
    return UINT64_MAX;
  }

  int32_t stack[STACK_CAPACITY];
  size_t stack_top = 0;

  stack[stack_top++] = root_index;

  uint64_t best_distance = UINT64_MAX;

  while (stack_top > 0) {
    int32_t current_index = stack[--stack_top];
    uint64_t distance =
        squared_distance_l2_3d(pool[current_index].point, query);

    if (distance < best_distance) {
      best_distance = distance;
    }

    int32_t query_coordinate =
        kd_axis_coordinate(query, pool[current_index].axis);
    int32_t node_coordinate =
        kd_axis_coordinate(pool[current_index].point, pool[current_index].axis);
    int64_t coordinate_difference =
        (int64_t)query_coordinate - (int64_t)node_coordinate;
    int32_t near_child_index = coordinate_difference < 0
                                   ? pool[current_index].left
                                   : pool[current_index].right;
    int32_t far_child_index = coordinate_difference < 0
                                  ? pool[current_index].right
                                  : pool[current_index].left;
    uint64_t plane_squared_distance =
        (uint64_t)(coordinate_difference * coordinate_difference);

    if (far_child_index >= 0 && plane_squared_distance < best_distance &&
        stack_top < STACK_CAPACITY) {
      stack[stack_top++] = far_child_index;
    }

    if (near_child_index >= 0 && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = near_child_index;
    }
  }

  return best_distance;
}

/*
 * Counts the points inside the box by recursing into the subtrees the box can
 * reach. Returns the number of points inside the box.
 */
uint32_t kd_range_count_recursive(const KdNode *pool, int32_t node_index,
                                  Point3 box_low, Point3 box_high) {
  if (node_index < 0) {
    return 0;
  }

  Point3 point = pool[node_index].point;
  bool is_inside_box = point.x >= box_low.x && point.x <= box_high.x &&
                       point.y >= box_low.y && point.y <= box_high.y &&
                       point.z >= box_low.z && point.z <= box_high.z;
  uint32_t hit_count = is_inside_box ? 1u : 0u;
  uint8_t axis = pool[node_index].axis;
  int32_t node_value = kd_axis_coordinate(point, axis);

  if (kd_axis_coordinate(box_low, axis) <= node_value) {
    hit_count += kd_range_count_recursive(pool, pool[node_index].left, box_low,
                                          box_high);
  }

  if (kd_axis_coordinate(box_high, axis) >= node_value) {
    hit_count += kd_range_count_recursive(pool, pool[node_index].right, box_low,
                                          box_high);
  }

  return hit_count;
}

/*
 * Returns the free-space path loss in decibels over a distance in meters and a
 * frequency in hertz, or 0.0 when the distance is zero.
 */
double kd_free_space_path_loss_decibels(uint64_t squared_distance_meters,
                                        double frequency_hertz) {
  if (squared_distance_meters == 0u) {
    return 0.0;
  }

  double distance_meters = sqrt((double)squared_distance_meters);
  double wavelength_ratio = 4.0 * PI_VALUE * distance_meters * frequency_hertz /
                            SPEED_OF_LIGHT_METERS_PER_SECOND;

  return 20.0 * log10(wavelength_ratio);
}

/*
 * Runs every k-d tree variant on the same generated points and combines their
 * results. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  enum { POINT_COUNT = 32 };
  Point3 points[POINT_COUNT];
  int32_t x_values[POINT_COUNT];
  int32_t y_values[POINT_COUNT];
  int32_t z_values[POINT_COUNT];
  int32_t indices[POINT_COUNT];
  KdNode balanced_pool[POINT_COUNT];
  KdNode iterative_pool[POINT_COUNT];

  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1);

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t iterative_root = -1;

  for (int32_t i = 0; i < POINT_COUNT; ++i) {
    uint32_t unsigned_index = (uint32_t)i;

    points[i].x = (int32_t)((unsigned_index * 13u + seed * 5u) & 0x3fu) - 32;
    points[i].y = (int32_t)((unsigned_index * 29u + seed * 3u) & 0x3fu) - 32;
    points[i].z = (int32_t)((unsigned_index * 17u + seed * 7u) & 0x3fu) - 32;
    x_values[i] = points[i].x;
    y_values[i] = points[i].y;
    z_values[i] = points[i].z;
    indices[i] = i;
    iterative_pool[i].point = points[i];
    iterative_root = kd_insert_iterative(iterative_pool, iterative_root, i);
  }

  uint8_t widest_axis = kd_widest_axis_3d(points, indices, 0, POINT_COUNT);
  int32_t pool_count = 0;
  int32_t balanced_root = kd_build_balanced_recursive(
      points, indices, 0, POINT_COUNT, 0, balanced_pool, &pool_count);

  Point3 query = {(int32_t)(seed & 0x1fu) - 16,
                  (int32_t)((seed * 3u) & 0x1fu) - 16,
                  (int32_t)((seed * 7u) & 0x1fu) - 16};
  Point3 box_low = {query.x - 10, query.y - 10, query.z - 10};
  Point3 box_high = {query.x + 10, query.y + 10, query.z + 10};

  uint64_t accumulator = widest_axis;

  accumulator += distance_chebyshev_3d(points[0], query);
  accumulator += kd_nearest_linear_l2(points, POINT_COUNT, query);
  accumulator += kd_nearest_linear_soa_l1(x_values, y_values, z_values,
                                          POINT_COUNT, query);
  accumulator += kd_nearest_stack_l2(balanced_pool, balanced_root, query);
  accumulator += kd_nearest_stack_l2(iterative_pool, iterative_root, query);
  accumulator +=
      kd_range_count_recursive(balanced_pool, balanced_root, box_low, box_high);
  accumulator += (uint64_t)(int64_t)kd_free_space_path_loss_decibels(
      squared_distance_l2_3d(points[1], query), ISM_868_FREQUENCY_HERTZ);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
