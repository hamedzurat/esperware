// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define POOL_CAPACITY 64u
#define STACK_CAPACITY 64u
#define PLANE_COUNT 6u
#define POINT_COUNT 24u

typedef struct {
  int32_t normal_x;
  int32_t normal_y;
  int32_t constant_term;
} BspPlane;

typedef struct {
  int32_t x;
  int32_t y;
  uint32_t value;
} BspPoint;

typedef struct {
  BspPlane plane;
  int32_t front;
  int32_t back;
  uint32_t count;
  uint32_t sum;
} BspNode;

typedef struct {
  BspNode nodes[POOL_CAPACITY];
  uint32_t size;
} BspPool;

/*
 * Returns the signed distance of a point from a plane, scaled by the plane
 * normal.
 */
int64_t bsp_signed_distance(BspPlane plane, int32_t x, int32_t y) {
  int64_t normal_term = (int64_t)plane.normal_x * (int64_t)x +
                        (int64_t)plane.normal_y * (int64_t)y;

  return normal_term + (int64_t)plane.constant_term;
}

/*
 * Classifies a point against a plane using branches.
 * Returns 1 if the point is in front, -1 if it is behind, and 0 if it is on the
 * plane.
 */
int32_t bsp_classify_with_branch(BspPlane plane, int32_t x, int32_t y) {
  int64_t distance = bsp_signed_distance(plane, x, y);

  if (distance > 0) {
    return 1;
  }

  if (distance < 0) {
    return -1;
  }

  return 0;
}

/*
 * Classifies a point against a plane without branches.
 * Returns 1 if the point is in front, -1 if it is behind, and 0 if it is on the
 * plane.
 */
int32_t bsp_classify_branchless(BspPlane plane, int32_t x, int32_t y) {
  int64_t distance = bsp_signed_distance(plane, x, y);

  return (int32_t)(distance > 0) - (int32_t)(distance < 0);
}

/*
 * Allocates a node from the pool with the given plane and no children.
 * Returns the node index, or -1 if the pool is full.
 */
int32_t bsp_allocate_node(BspPool *pool, BspPlane plane) {
  if (pool->size >= POOL_CAPACITY) {
    return -1;
  }

  uint32_t node_index = pool->size++;
  BspNode *node = &pool->nodes[node_index];

  node->plane = plane;
  node->front = -1;
  node->back = -1;
  node->count = 0u;
  node->sum = 0u;
  return (int32_t)node_index;
}

/*
 * Inserts a point below the root by walking down the tree iteratively, adding a
 * leaf when needed. Returns the index of the new leaf, or -1 if no leaf was
 * created.
 */
int32_t bsp_insert_iterative(BspPool *pool, int32_t root_index, BspPoint point,
                             BspPlane leaf_plane) {
  int32_t current_index = root_index;

  while (current_index >= 0) {
    BspNode *node = &pool->nodes[current_index];

    node->count += 1u;
    node->sum += point.value;

    int32_t side = bsp_classify_branchless(node->plane, point.x, point.y);
    int32_t next_index = side >= 0 ? node->front : node->back;

    if (next_index < 0) {
      int32_t created_index = bsp_allocate_node(pool, leaf_plane);

      if (created_index < 0) {
        return -1;
      }

      pool->nodes[created_index].count = 1u;
      pool->nodes[created_index].sum = point.value;

      if (side >= 0) {
        pool->nodes[current_index].front = created_index;
      } else {
        pool->nodes[current_index].back = created_index;
      }

      return created_index;
    }

    current_index = next_index;
  }

  return -1;
}

/*
 * Inserts a point below the given node by recursing down the tree, adding a
 * leaf when needed. Returns the index of the new leaf, or -1 if no leaf was
 * created.
 */
int32_t bsp_insert_recursive(BspPool *pool, int32_t node_index, BspPoint point,
                             BspPlane leaf_plane) {
  if (node_index < 0) {
    return -1;
  }

  BspNode *node = &pool->nodes[node_index];

  node->count += 1u;
  node->sum += point.value;

  int32_t side = bsp_classify_with_branch(node->plane, point.x, point.y);
  int32_t next_index = side >= 0 ? node->front : node->back;

  if (next_index < 0) {
    int32_t created_index = bsp_allocate_node(pool, leaf_plane);

    if (created_index < 0) {
      return -1;
    }

    pool->nodes[created_index].count = 1u;
    pool->nodes[created_index].sum = point.value;

    if (side >= 0) {
      pool->nodes[node_index].front = created_index;
    } else {
      pool->nodes[node_index].back = created_index;
    }

    return created_index;
  }

  return bsp_insert_recursive(pool, next_index, point, leaf_plane);
}

/*
 * Scores how evenly a plane splits the points, where a lower score is better.
 * Returns the front-to-back imbalance plus the number of points on the plane.
 */
uint32_t bsp_partition_score(BspPlane plane, const BspPoint *points,
                             size_t point_count) {
  uint32_t front_count = 0u;
  uint32_t back_count = 0u;
  uint32_t on_plane_count = 0u;

  for (size_t i = 0u; i < point_count; ++i) {
    int32_t side = bsp_classify_branchless(plane, points[i].x, points[i].y);

    front_count += (uint32_t)(side > 0);
    back_count += (uint32_t)(side < 0);
    on_plane_count += (uint32_t)(side == 0);
  }

  uint32_t imbalance = front_count > back_count ? front_count - back_count
                                                : back_count - front_count;

  return imbalance + on_plane_count;
}

/*
 * Picks the plane with the best partition score for the given points.
 * Returns the index of the chosen plane, or 0 if no plane has a better score
 * than the first.
 */
size_t bsp_select_split_plane(const BspPlane *planes, size_t plane_count,
                              const BspPoint *points, size_t point_count) {
  size_t best_index = 0u;
  uint32_t best_score = UINT32_MAX;

  for (size_t i = 0u; i < plane_count; ++i) {
    uint32_t score = bsp_partition_score(planes[i], points, point_count);

    if (score < best_score) {
      best_score = score;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Visits the tree front to back from the viewpoint, using an explicit stack.
 * Returns the sum of each visited node's sum multiplied by its visit rank.
 */
uint32_t bsp_traverse_front_to_back(const BspPool *pool, int32_t root_index,
                                    int32_t view_x, int32_t view_y) {
  int32_t stack[STACK_CAPACITY];
  size_t stack_top = 0u;
  uint32_t accumulator = 0u;
  uint32_t rank = 1u;

  if (root_index >= 0) {
    stack[stack_top++] = root_index;
  }

  while (stack_top > 0u) {
    int32_t node_index = stack[--stack_top];
    const BspNode *node = &pool->nodes[node_index];
    int32_t side = bsp_classify_branchless(node->plane, view_x, view_y);
    int32_t near_child_index = side >= 0 ? node->front : node->back;
    int32_t far_child_index = side >= 0 ? node->back : node->front;

    accumulator += node->sum * rank++;

    if (far_child_index >= 0 && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = far_child_index;
    }

    if (near_child_index >= 0 && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = near_child_index;
    }
  }

  return accumulator;
}

/*
 * Visits the tree back to front from the viewpoint, recursing through the
 * children. Returns the sum of each visited node's sum multiplied by its visit
 * rank, advancing rank as it goes.
 */
uint32_t bsp_traverse_back_to_front(const BspPool *pool, int32_t node_index,
                                    int32_t view_x, int32_t view_y,
                                    uint32_t *rank) {
  if (node_index < 0) {
    return 0u;
  }

  const BspNode *node = &pool->nodes[node_index];
  int32_t side = bsp_classify_with_branch(node->plane, view_x, view_y);
  int32_t near_child_index = side >= 0 ? node->front : node->back;
  int32_t far_child_index = side >= 0 ? node->back : node->front;
  uint32_t accumulator =
      bsp_traverse_back_to_front(pool, far_child_index, view_x, view_y, rank);

  accumulator += node->sum * (*rank)++;
  accumulator +=
      bsp_traverse_back_to_front(pool, near_child_index, view_x, view_y, rank);
  return accumulator;
}

/*
 * Follows the query point down from the root and adds up the sums of the nodes
 * it passes. Returns the total of those node sums.
 */
uint32_t bsp_query_halfspace_sum(const BspPool *pool, int32_t root_index,
                                 int32_t query_x, int32_t query_y) {
  int32_t current_index = root_index;
  uint32_t total = 0u;

  while (current_index >= 0) {
    const BspNode *node = &pool->nodes[current_index];
    int32_t side = bsp_classify_branchless(node->plane, query_x, query_y);

    total += node->sum;
    current_index = side >= 0 ? node->front : node->back;
  }

  return total;
}

/*
 * Checks whether the segment between two points has its ends strictly on
 * opposite sides of the plane. Returns 1 if it crosses the plane, otherwise 0.
 */
int bsp_segment_crosses_plane(BspPlane plane, int32_t start_x, int32_t start_y,
                              int32_t end_x, int32_t end_y) {
  int32_t start_side = bsp_classify_branchless(plane, start_x, start_y);
  int32_t end_side = bsp_classify_branchless(plane, end_x, end_y);

  return (int)((start_side > 0 && end_side < 0) ||
               (start_side < 0 && end_side > 0));
}

/*
 * Builds a BSP tree from generated planes and points, then runs every query on
 * it. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  BspPool pool;

  pool.size = 0u;

  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  BspPlane planes[PLANE_COUNT];

  for (size_t i = 0u; i < PLANE_COUNT; ++i) {
    int32_t signed_index = (int32_t)i;

    planes[i].normal_x = (i & 0x1u) ? 1 : -2 + signed_index;
    planes[i].normal_y = (i & 0x1u) ? -1 + signed_index : 2;
    planes[i].constant_term = (int32_t)((seed + (uint32_t)i * 7u) & 0x1fu) - 16;
  }

  BspPoint points[POINT_COUNT];

  for (size_t i = 0u; i < POINT_COUNT; ++i) {
    points[i].x = (int32_t)((seed * 5u + (uint32_t)i * 9u) & 0x3fu) - 32;
    points[i].y = (int32_t)((seed * 11u + (uint32_t)i * 7u) & 0x3fu) - 32;
    points[i].value = (uint32_t)i + 1u + (seed & 0x3u);
  }

  size_t split_index =
      bsp_select_split_plane(planes, PLANE_COUNT, points, POINT_COUNT);
  int32_t root_index = bsp_allocate_node(&pool, planes[split_index]);
  uint32_t accumulator = (uint32_t)split_index;

  for (size_t i = 0u; i < POINT_COUNT; ++i) {
    BspPlane leaf_plane = planes[(i + split_index) % PLANE_COUNT];

    if ((i & 0x1u) == 0u) {
      accumulator ^= (uint32_t)bsp_insert_iterative(&pool, root_index,
                                                    points[i], leaf_plane);
    } else {
      accumulator ^= (uint32_t)bsp_insert_recursive(&pool, root_index,
                                                    points[i], leaf_plane);
    }

    accumulator += (uint32_t)(bsp_classify_with_branch(leaf_plane, points[i].x,
                                                       points[i].y) +
                              2);
    accumulator += (uint32_t)(bsp_classify_branchless(leaf_plane, points[i].x,
                                                      points[i].y) +
                              2);
  }

  int32_t view_x = (int32_t)(seed & 0x1fu) - 16;
  int32_t view_y = (int32_t)((seed * 3u) & 0x1fu) - 16;
  uint32_t rank = 1u;

  accumulator += bsp_traverse_front_to_back(&pool, root_index, view_x, view_y);
  accumulator +=
      bsp_traverse_back_to_front(&pool, root_index, view_x, view_y, &rank);
  accumulator += bsp_query_halfspace_sum(&pool, root_index, view_x, view_y);
  accumulator += (uint32_t)bsp_segment_crosses_plane(planes[0], view_x, view_y,
                                                     -view_x, -view_y);
  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
