// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define QUADTREE_MAX_NODES 128u
#define QUERY_BUFFER_CAPACITY 128u
#define QUADRANT_COUNT 4u
#define POINT_INSERT_COUNT 24u
#define INSERT_MAX_DEPTH 4u
#define ROOT_CENTER 32u
#define ROOT_HALF_EXTENT 32u
#define QUERY_EXTENT 36u

struct QuadtreePoint {
  uint32_t x;
  uint32_t y;
  uint32_t value;
};

struct QuadtreeNode {
  uint32_t center_x;
  uint32_t center_y;
  uint32_t half_extent;
  int32_t children[QUADRANT_COUNT];
  uint32_t point_count;
  uint32_t value_sum;
};

struct QuadtreeRectangle {
  uint32_t min_x;
  uint32_t min_y;
  uint32_t max_x;
  uint32_t max_y;
};

struct QuadtreePool {
  struct QuadtreeNode nodes[QUADTREE_MAX_NODES];
  uint32_t node_count;
};

/*
 * Returns the quadrant index (0 to 3) of a point, using nested if statements.
 */
uint32_t quadtree_quadrant_with_branches(uint32_t point_x, uint32_t point_y,
                                         uint32_t center_x, uint32_t center_y) {
  if (point_y < center_y) {
    if (point_x < center_x) {
      return 0u;
    }

    return 1u;
  }

  if (point_x < center_x) {
    return 2u;
  }

  return 3u;
}

/*
 * Returns the quadrant index (0 to 3) of a point, computed without branches.
 */
uint32_t quadtree_quadrant_branchless(uint32_t point_x, uint32_t point_y,
                                      uint32_t center_x, uint32_t center_y) {
  uint32_t is_east = (uint32_t)(point_x >= center_x);
  uint32_t is_south = (uint32_t)(point_y >= center_y);

  return is_east | (is_south << 1u);
}

/*
 * Allocates a node from the pool and returns its index, or -1 if the pool is
 * full.
 */
int32_t quadtree_allocate_node(struct QuadtreePool *pool, uint32_t center_x,
                               uint32_t center_y, uint32_t half_extent) {
  if (pool->node_count >= QUADTREE_MAX_NODES) {
    return -1;
  }

  uint32_t node_index = pool->node_count++;
  struct QuadtreeNode *node = &pool->nodes[node_index];

  node->center_x = center_x;
  node->center_y = center_y;
  node->half_extent = half_extent;
  node->children[0] = -1;
  node->children[1] = -1;
  node->children[2] = -1;
  node->children[3] = -1;
  node->point_count = 0u;
  node->value_sum = 0u;

  return (int32_t)node_index;
}

/*
 * Sets the center and half extent of the child node in one quadrant of the
 * parent.
 */
void quadtree_child_bounds(const struct QuadtreeNode *parent,
                           uint32_t quadrant_index, uint32_t *child_center_x,
                           uint32_t *child_center_y,
                           uint32_t *child_half_extent) {
  uint32_t half_step = parent->half_extent >> 1u;
  uint32_t center_offset = half_step > 0u ? half_step : 1u;

  *child_center_x = (quadrant_index & 0x1u) ? parent->center_x + center_offset
                                            : parent->center_x - center_offset;
  *child_center_y = (quadrant_index & 0x2u) ? parent->center_y + center_offset
                                            : parent->center_y - center_offset;
  *child_half_extent = half_step;
}

/*
 * Inserts a point by walking down from the root in a loop.
 * Returns the index of the deepest node reached, or -1 if the pool is full.
 */
int32_t quadtree_insert_iterative(struct QuadtreePool *pool, int32_t root_index,
                                  struct QuadtreePoint point,
                                  uint32_t max_depth) {
  int32_t current_index = root_index;

  for (uint32_t depth = 0u; depth < max_depth && current_index >= 0; ++depth) {
    struct QuadtreeNode *node = &pool->nodes[current_index];

    node->point_count += 1u;
    node->value_sum += point.value;
    if (node->half_extent <= 1u) {
      break;
    }

    uint32_t quadrant_index = quadtree_quadrant_branchless(
        point.x, point.y, node->center_x, node->center_y);

    if (node->children[quadrant_index] < 0) {
      uint32_t child_center_x = 0u;
      uint32_t child_center_y = 0u;
      uint32_t child_half_extent = 0u;

      quadtree_child_bounds(node, quadrant_index, &child_center_x,
                            &child_center_y, &child_half_extent);

      int32_t next_index = quadtree_allocate_node(
          pool, child_center_x, child_center_y, child_half_extent);
      if (next_index < 0) {
        return -1;
      }

      pool->nodes[current_index].children[quadrant_index] = next_index;
    }

    current_index = pool->nodes[current_index].children[quadrant_index];
  }

  return current_index;
}

/*
 * Inserts a point by recursing down from the given node.
 * Returns the index of the deepest node reached, or -1 if the pool is full.
 */
int32_t quadtree_insert_recursive(struct QuadtreePool *pool, int32_t node_index,
                                  struct QuadtreePoint point,
                                  uint32_t depth_left) {
  if (node_index < 0) {
    return -1;
  }

  struct QuadtreeNode *node = &pool->nodes[node_index];

  node->point_count += 1u;
  node->value_sum += point.value;
  if (depth_left == 0u || node->half_extent <= 1u) {
    return node_index;
  }

  uint32_t quadrant_index = quadtree_quadrant_with_branches(
      point.x, point.y, node->center_x, node->center_y);
  int32_t child_index = node->children[quadrant_index];

  if (child_index < 0) {
    uint32_t child_center_x = 0u;
    uint32_t child_center_y = 0u;
    uint32_t child_half_extent = 0u;

    quadtree_child_bounds(node, quadrant_index, &child_center_x,
                          &child_center_y, &child_half_extent);

    child_index = quadtree_allocate_node(pool, child_center_x, child_center_y,
                                         child_half_extent);
    if (child_index < 0) {
      return -1;
    }

    pool->nodes[node_index].children[quadrant_index] = child_index;
  }

  return quadtree_insert_recursive(pool, child_index, point, depth_left - 1u);
}

/*
 * Returns 1 if the node's square overlaps the rectangle, using nested if
 * statements, or 0 if not.
 */
int quadtree_rectangle_intersects_with_branches(
    const struct QuadtreeNode *node, struct QuadtreeRectangle rectangle) {
  uint32_t node_min_x = node->center_x >= node->half_extent
                            ? node->center_x - node->half_extent
                            : 0u;
  uint32_t node_min_y = node->center_y >= node->half_extent
                            ? node->center_y - node->half_extent
                            : 0u;
  uint32_t node_max_x = node->center_x + node->half_extent;
  uint32_t node_max_y = node->center_y + node->half_extent;

  if (node_max_x < rectangle.min_x || node_min_x > rectangle.max_x) {
    return 0;
  }

  if (node_max_y < rectangle.min_y || node_min_y > rectangle.max_y) {
    return 0;
  }

  return 1;
}

/*
 * Returns 1 if the node's square overlaps the rectangle, computed without
 * branches, or 0 if not.
 */
int quadtree_rectangle_intersects_branchless(
    const struct QuadtreeNode *node, struct QuadtreeRectangle rectangle) {
  uint32_t node_min_x = node->center_x >= node->half_extent
                            ? node->center_x - node->half_extent
                            : 0u;
  uint32_t node_min_y = node->center_y >= node->half_extent
                            ? node->center_y - node->half_extent
                            : 0u;
  uint32_t node_max_x = node->center_x + node->half_extent;
  uint32_t node_max_y = node->center_y + node->half_extent;
  int is_x_overlapping =
      (node_max_x >= rectangle.min_x) & (node_min_x <= rectangle.max_x);
  int is_y_overlapping =
      (node_max_y >= rectangle.min_y) & (node_min_y <= rectangle.max_y);

  return (int)(is_x_overlapping & is_y_overlapping);
}

/*
 * Sums the values of the leaf nodes overlapping the rectangle, visiting nodes
 * depth first with a stack. Returns the sum.
 */
uint32_t quadtree_query_sum_with_stack(const struct QuadtreePool *pool,
                                       int32_t root_index,
                                       struct QuadtreeRectangle rectangle) {
  int32_t stack[QUERY_BUFFER_CAPACITY];
  size_t top = 0u;
  uint32_t total = 0u;

  if (root_index >= 0) {
    stack[top++] = root_index;
  }

  while (top > 0u) {
    int32_t node_index = stack[--top];
    const struct QuadtreeNode *node = &pool->nodes[node_index];

    if (!quadtree_rectangle_intersects_branchless(node, rectangle)) {
      continue;
    }

    int32_t has_child = 0;

    for (size_t quadrant_index = 0u; quadrant_index < QUADRANT_COUNT;
         ++quadrant_index) {
      if (node->children[quadrant_index] >= 0) {
        if (top < QUERY_BUFFER_CAPACITY) {
          stack[top++] = node->children[quadrant_index];
        }

        has_child = 1;
      }
    }

    if (!has_child) {
      total += node->value_sum;
    }
  }

  return total;
}

/*
 * Sums the values of the leaf nodes overlapping the rectangle, visiting nodes
 * breadth first with a queue. Returns the sum.
 */
uint32_t quadtree_query_sum_with_queue(const struct QuadtreePool *pool,
                                       int32_t root_index,
                                       struct QuadtreeRectangle rectangle) {
  int32_t queue[QUERY_BUFFER_CAPACITY];
  size_t head = 0u;
  size_t tail = 0u;
  uint32_t total = 0u;

  if (root_index >= 0) {
    queue[tail++] = root_index;
  }

  while (head < tail) {
    int32_t node_index = queue[head++];
    const struct QuadtreeNode *node = &pool->nodes[node_index];

    if (!quadtree_rectangle_intersects_with_branches(node, rectangle)) {
      continue;
    }

    int32_t has_child = 0;

    for (size_t quadrant_index = 0u; quadrant_index < QUADRANT_COUNT;
         ++quadrant_index) {
      if (node->children[quadrant_index] >= 0) {
        if (tail < QUERY_BUFFER_CAPACITY) {
          queue[tail++] = node->children[quadrant_index];
        }

        has_child = 1;
      }
    }

    if (!has_child) {
      total += node->value_sum;
    }
  }

  return total;
}

/*
 * Sums the values of the leaf nodes overlapping the rectangle, visiting nodes
 * with recursion. Returns the sum.
 */
uint32_t quadtree_query_sum_recursive(const struct QuadtreePool *pool,
                                      int32_t node_index,
                                      struct QuadtreeRectangle rectangle) {
  if (node_index < 0) {
    return 0u;
  }

  const struct QuadtreeNode *node = &pool->nodes[node_index];

  if (!quadtree_rectangle_intersects_with_branches(node, rectangle)) {
    return 0u;
  }

  uint32_t total = 0u;
  int32_t has_child = 0;

  for (size_t quadrant_index = 0u; quadrant_index < QUADRANT_COUNT;
       ++quadrant_index) {
    if (node->children[quadrant_index] >= 0) {
      total += quadtree_query_sum_recursive(
          pool, node->children[quadrant_index], rectangle);
      has_child = 1;
    }
  }

  return has_child ? total : node->value_sum;
}

/*
 * Interleaves the bits of x and y into a Morton (Z-order) code, using the low
 * 16 bits of each. Returns the interleaved code.
 */
uint32_t quadtree_morton_2d_interleave(uint32_t x, uint32_t y) {
  x &= 0xffffu;
  y &= 0xffffu;
  x = (x | (x << 8u)) & 0x00ff00ffu;
  x = (x | (x << 4u)) & 0x0f0f0f0fu;
  x = (x | (x << 2u)) & 0x33333333u;
  x = (x | (x << 1u)) & 0x55555555u;
  y = (y | (y << 8u)) & 0x00ff00ffu;
  y = (y | (y << 4u)) & 0x0f0f0f0fu;
  y = (y | (y << 2u)) & 0x33333333u;
  y = (y | (y << 1u)) & 0x55555555u;

  return x | (y << 1u);
}

/*
 * Builds a quadtree from generated points, runs every query variant, and
 * returns an exit code derived from the checksum.
 */
int main(int argc, char **argv) {
  struct QuadtreePool pool;

  pool.node_count = 0u;

  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  int32_t root_index =
      quadtree_allocate_node(&pool, ROOT_CENTER, ROOT_CENTER, ROOT_HALF_EXTENT);
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < POINT_INSERT_COUNT; ++i) {
    struct QuadtreePoint point;

    point.x = (seed * 7u + i * 11u) & 0x3fu;
    point.y = (seed * 13u + i * 5u) & 0x3fu;
    point.value = i + 1u + (seed & 0x7u);
    if ((i & 0x1u) == 0u) {
      checksum ^= (uint32_t)quadtree_insert_iterative(&pool, root_index, point,
                                                      INSERT_MAX_DEPTH);
    } else {
      checksum ^= (uint32_t)quadtree_insert_recursive(&pool, root_index, point,
                                                      INSERT_MAX_DEPTH);
    }

    checksum += quadtree_quadrant_with_branches(point.x, point.y, ROOT_CENTER,
                                                ROOT_CENTER);
    checksum += quadtree_quadrant_branchless(point.x, point.y, ROOT_CENTER,
                                             ROOT_CENTER);
    checksum ^= quadtree_morton_2d_interleave(point.x, point.y);
  }

  struct QuadtreeRectangle rectangle;

  rectangle.min_x = seed & 0xfu;
  rectangle.min_y = (seed + 5u) & 0xfu;
  rectangle.max_x = rectangle.min_x + QUERY_EXTENT;
  rectangle.max_y = rectangle.min_y + QUERY_EXTENT;

  checksum += quadtree_query_sum_with_stack(&pool, root_index, rectangle);
  checksum += quadtree_query_sum_with_queue(&pool, root_index, rectangle);
  checksum += quadtree_query_sum_recursive(&pool, root_index, rectangle);
  checksum += (uint32_t)quadtree_rectangle_intersects_with_branches(
      &pool.nodes[0], rectangle);
  checksum += (uint32_t)quadtree_rectangle_intersects_branchless(&pool.nodes[0],
                                                                 rectangle);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
