// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define POINT_COUNT 16u
#define TREE_NODE_COUNT 15u
#define VP_TREE_MAX_NODES 64u
#define SEARCH_STACK_CAPACITY 64u
#define MEDIAN_SAMPLE_CAPACITY 32u

typedef struct {
  int32_t x;
  int32_t y;
} VpPoint;

typedef struct {
  VpPoint vantage;
  uint64_t radius;
  int32_t inner_child_index;
  int32_t outer_child_index;
  uint32_t point_index;
} VpNode;

typedef struct {
  VpNode nodes[VP_TREE_MAX_NODES];
  uint32_t node_count;
} VpTree;

/*
 * Returns the squared Euclidean distance between two points.
 */
uint64_t vp_squared_euclidean_distance(VpPoint first, VpPoint second) {
  int64_t delta_x = (int64_t)first.x - (int64_t)second.x;
  int64_t delta_y = (int64_t)first.y - (int64_t)second.y;

  return (uint64_t)delta_x * (uint64_t)delta_x +
         (uint64_t)delta_y * (uint64_t)delta_y;
}

/*
 * Returns the Manhattan distance between two points.
 */
uint64_t vp_manhattan_distance(VpPoint first, VpPoint second) {
  int64_t delta_x = (int64_t)first.x - (int64_t)second.x;
  int64_t delta_y = (int64_t)first.y - (int64_t)second.y;
  uint64_t absolute_x = delta_x < 0 ? (uint64_t)(-delta_x) : (uint64_t)delta_x;
  uint64_t absolute_y = delta_y < 0 ? (uint64_t)(-delta_y) : (uint64_t)delta_y;

  return absolute_x + absolute_y;
}

/*
 * Returns the Chebyshev distance between two points.
 */
uint64_t vp_chebyshev_distance(VpPoint first, VpPoint second) {
  int64_t delta_x = (int64_t)first.x - (int64_t)second.x;
  int64_t delta_y = (int64_t)first.y - (int64_t)second.y;
  uint64_t absolute_x = delta_x < 0 ? (uint64_t)(-delta_x) : (uint64_t)delta_x;
  uint64_t absolute_y = delta_y < 0 ? (uint64_t)(-delta_y) : (uint64_t)delta_y;

  return absolute_x > absolute_y ? absolute_x : absolute_y;
}

/*
 * Returns the integer square root of the value, rounded down.
 */
uint64_t vp_integer_square_root(uint64_t value) {
  uint64_t result = 0;
  uint64_t bit = UINT64_C(1) << 62;

  while (bit > value) {
    bit >>= 2;
  }

  while (bit != 0) {
    if (value >= result + bit) {
      value -= result + bit;
      result = (result >> 1) + bit;
    } else {
      result >>= 1;
    }

    bit >>= 2;
  }

  return result;
}

/*
 * Returns the index of the point whose Manhattan distances to the others have
 * the widest spread.
 */
uint32_t vp_select_vantage_index_with_widest_spread(const VpPoint *points,
                                                    uint32_t point_count) {
  uint32_t best_index = 0;
  uint64_t best_spread = 0;

  for (uint32_t i = 0; i < point_count; ++i) {
    uint64_t min_distance = UINT64_MAX;
    uint64_t max_distance = 0;

    for (uint32_t j = 0; j < point_count; ++j) {
      if (i == j) {
        continue;
      }

      uint64_t distance = vp_manhattan_distance(points[i], points[j]);

      if (distance < min_distance) {
        min_distance = distance;
      }

      if (distance > max_distance) {
        max_distance = distance;
      }
    }

    uint64_t spread =
        max_distance > min_distance ? max_distance - min_distance : 0;

    if (spread > best_spread) {
      best_spread = spread;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Returns the median Manhattan distance from the vantage to up to
 * MEDIAN_SAMPLE_CAPACITY points. Returns 0 if there are no points.
 */
uint64_t vp_median_radius(const VpPoint *points, uint32_t point_count,
                          VpPoint vantage) {
  uint64_t distances[MEDIAN_SAMPLE_CAPACITY];
  uint32_t sample_count = point_count < MEDIAN_SAMPLE_CAPACITY
                              ? point_count
                              : MEDIAN_SAMPLE_CAPACITY;

  if (sample_count == 0) {
    return 0;
  }

  for (uint32_t i = 0; i < sample_count; ++i) {
    distances[i] = vp_manhattan_distance(points[i], vantage);
  }

  for (uint32_t i = 1; i < sample_count; ++i) {
    uint64_t key_distance = distances[i];
    uint32_t j = i;

    while (j > 0 && distances[j - 1] > key_distance) {
      distances[j] = distances[j - 1];
      --j;
    }

    distances[j] = key_distance;
  }

  return distances[sample_count / 2];
}

/*
 * Moves the points within the radius of the vantage to the front, keeping their
 * ids in step. Returns the number of points moved to the front.
 */
uint32_t vp_partition_by_radius(VpPoint *points, uint32_t *point_ids,
                                uint32_t point_count, VpPoint vantage,
                                uint64_t radius) {
  uint32_t inside_count = 0;

  for (uint32_t i = 0; i < point_count; ++i) {
    if (vp_manhattan_distance(points[i], vantage) <= radius) {
      VpPoint swapped_point = points[inside_count];
      uint32_t swapped_id = point_ids[inside_count];

      points[inside_count] = points[i];
      point_ids[inside_count] = point_ids[i];
      points[i] = swapped_point;
      point_ids[i] = swapped_id;
      ++inside_count;
    }
  }

  return inside_count;
}

/*
 * Returns 1 if the inner child can be skipped for a query with the given
 * radius, or 0 if it must be searched.
 */
uint32_t vp_can_prune_inner(uint64_t distance, uint64_t radius,
                            uint64_t query_radius) {
  return distance > radius && (distance - radius) > query_radius;
}

/*
 * Returns 1 if the outer child can be skipped for a query with the given
 * radius, or 0 if it must be searched.
 */
uint32_t vp_can_prune_outer(uint64_t distance, uint64_t radius,
                            uint64_t query_radius) {
  return distance < radius && (radius - distance) > query_radius;
}

/*
 * Counts the nodes within the query radius of the query point (Manhattan
 * distance), visiting nodes with a stack. Returns the hit count.
 */
uint32_t vp_range_search_manhattan_with_stack(const VpTree *tree,
                                              uint32_t root_index,
                                              VpPoint query_point,
                                              uint64_t query_radius) {
  uint32_t stack[SEARCH_STACK_CAPACITY];
  uint32_t stack_size = 0;
  uint32_t hit_count = 0;

  if (root_index >= tree->node_count) {
    return 0;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    const VpNode *node = &tree->nodes[stack[--stack_size]];
    uint64_t distance = vp_manhattan_distance(query_point, node->vantage);

    if (distance <= query_radius) {
      ++hit_count;
    }

    if (node->inner_child_index >= 0 &&
        !vp_can_prune_inner(distance, node->radius, query_radius) &&
        stack_size < SEARCH_STACK_CAPACITY) {
      stack[stack_size++] = (uint32_t)node->inner_child_index;
    }

    if (node->outer_child_index >= 0 &&
        !vp_can_prune_outer(distance, node->radius, query_radius) &&
        stack_size < SEARCH_STACK_CAPACITY) {
      stack[stack_size++] = (uint32_t)node->outer_child_index;
    }
  }

  return hit_count;
}

/*
 * Counts the nodes within the query radius of the query point (Euclidean
 * distance), visiting nodes with a stack. Returns the hit count.
 */
uint32_t vp_range_search_euclidean_with_stack(const VpTree *tree,
                                              uint32_t root_index,
                                              VpPoint query_point,
                                              uint64_t query_radius) {
  uint32_t stack[SEARCH_STACK_CAPACITY];
  uint32_t stack_size = 0;
  uint32_t hit_count = 0;

  if (root_index >= tree->node_count) {
    return 0;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    const VpNode *node = &tree->nodes[stack[--stack_size]];
    uint64_t distance = vp_integer_square_root(
        vp_squared_euclidean_distance(query_point, node->vantage));

    if (distance <= query_radius) {
      ++hit_count;
    }

    if (node->inner_child_index >= 0 &&
        !vp_can_prune_inner(distance, node->radius, query_radius) &&
        stack_size < SEARCH_STACK_CAPACITY) {
      stack[stack_size++] = (uint32_t)node->inner_child_index;
    }

    if (node->outer_child_index >= 0 &&
        !vp_can_prune_outer(distance, node->radius, query_radius) &&
        stack_size < SEARCH_STACK_CAPACITY) {
      stack[stack_size++] = (uint32_t)node->outer_child_index;
    }
  }

  return hit_count;
}

/*
 * Finds the smallest Manhattan distance from the query point to any node,
 * visiting nodes with a stack. Returns the distance, or UINT64_MAX if the
 * search does not reach any node.
 */
uint64_t vp_nearest_neighbor_manhattan_with_stack(const VpTree *tree,
                                                  uint32_t root_index,
                                                  VpPoint query_point) {
  uint32_t stack[SEARCH_STACK_CAPACITY];
  uint32_t stack_size = 0;
  uint64_t best_distance = UINT64_MAX;

  if (root_index >= tree->node_count) {
    return best_distance;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    const VpNode *node = &tree->nodes[stack[--stack_size]];
    uint64_t distance = vp_manhattan_distance(query_point, node->vantage);

    if (distance < best_distance) {
      best_distance = distance;
    }

    if (node->inner_child_index >= 0 &&
        !vp_can_prune_inner(distance, node->radius, best_distance) &&
        stack_size < SEARCH_STACK_CAPACITY) {
      stack[stack_size++] = (uint32_t)node->inner_child_index;
    }

    if (node->outer_child_index >= 0 &&
        !vp_can_prune_outer(distance, node->radius, best_distance) &&
        stack_size < SEARCH_STACK_CAPACITY) {
      stack[stack_size++] = (uint32_t)node->outer_child_index;
    }
  }

  return best_distance;
}

/*
 * Builds a vantage-point tree from generated points, runs every search, and
 * returns an exit code derived from the checksum.
 */
int main(int argc, char **argv) {
  VpPoint points[POINT_COUNT];
  uint32_t point_ids[POINT_COUNT];
  VpTree tree;
  int32_t origin_offset = (int32_t)(argc & 0xf) - 6;

  for (uint32_t i = 0; i < POINT_COUNT; ++i) {
    points[i].x =
        (int32_t)((i * 7u + (uint32_t)argc * 3u) & 0x1fu) + origin_offset;
    points[i].y =
        (int32_t)((i * 13u + (uint32_t)argc * 5u) & 0x1fu) + origin_offset;
    point_ids[i] = i;
  }

  uint32_t root_vantage_index =
      vp_select_vantage_index_with_widest_spread(points, POINT_COUNT);
  uint64_t root_radius =
      vp_median_radius(points, POINT_COUNT, points[root_vantage_index]);

  tree.node_count = TREE_NODE_COUNT;

  for (uint32_t i = 0; i < TREE_NODE_COUNT; ++i) {
    tree.nodes[i].vantage = points[i];
    tree.nodes[i].radius = vp_median_radius(points, POINT_COUNT, points[i]);
    tree.nodes[i].inner_child_index =
        (i * 2u + 1u < TREE_NODE_COUNT) ? (int32_t)(i * 2u + 1u) : -1;
    tree.nodes[i].outer_child_index =
        (i * 2u + 2u < TREE_NODE_COUNT) ? (int32_t)(i * 2u + 2u) : -1;
    tree.nodes[i].point_index = i;
  }

  VpPoint query_point = {origin_offset + 12, origin_offset + 14};
  uint64_t checksum = 0;

  checksum += vp_squared_euclidean_distance(points[0], query_point);
  checksum += vp_manhattan_distance(points[0], query_point);
  checksum += vp_chebyshev_distance(points[0], query_point);
  checksum += vp_integer_square_root(
      vp_squared_euclidean_distance(points[1], query_point));
  checksum += root_vantage_index;
  checksum += root_radius;
  checksum += vp_partition_by_radius(points, point_ids, POINT_COUNT,
                                     points[root_vantage_index], root_radius);
  checksum += point_ids[0] + point_ids[POINT_COUNT - 1];
  checksum += vp_can_prune_inner(20, 8, 5);
  checksum += vp_can_prune_outer(2, 10, 4);
  checksum += vp_range_search_manhattan_with_stack(&tree, 0, query_point, 12);
  checksum += vp_range_search_euclidean_with_stack(&tree, 0, query_point, 10);
  checksum += vp_nearest_neighbor_manhattan_with_stack(&tree, 0, query_point);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
