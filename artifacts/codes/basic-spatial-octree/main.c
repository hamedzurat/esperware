// @esw loop signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define POOL_CAPACITY 160u
#define STACK_CAPACITY 160u
#define QUEUE_CAPACITY 160u
#define OCTANT_COUNT 8u
#define POINT_COUNT 24u
#define ROOT_CENTER 16u
#define ROOT_HALF_SIZE 16u
#define MAX_INSERT_DEPTH 4u

typedef struct {
  uint32_t x;
  uint32_t y;
  uint32_t z;
  uint32_t value;
} OctPoint;

typedef struct {
  uint32_t center_x;
  uint32_t center_y;
  uint32_t center_z;
  uint32_t half_size;
  int32_t child[OCTANT_COUNT];
  uint32_t count;
  uint32_t sum;
} OctNode;

typedef struct {
  uint32_t min_x;
  uint32_t min_y;
  uint32_t min_z;
  uint32_t max_x;
  uint32_t max_y;
  uint32_t max_z;
} OctBox;

typedef struct {
  OctNode nodes[POOL_CAPACITY];
  uint32_t node_count;
} OctPool;

/*
 * Returns the octant (0 to 7) of a point relative to a center, deciding each
 * axis with a branch.
 */
uint32_t oct_octant_branch(uint32_t point_x, uint32_t point_y, uint32_t point_z,
                           uint32_t center_x, uint32_t center_y,
                           uint32_t center_z) {
  uint32_t octant = 0u;

  if (point_x >= center_x) {
    octant |= 0x1u;
  }

  if (point_y >= center_y) {
    octant |= 0x2u;
  }

  if (point_z >= center_z) {
    octant |= 0x4u;
  }

  return octant;
}

/*
 * Returns the octant (0 to 7) of a point relative to a center, computing each
 * axis bit without a branch.
 */
uint32_t oct_octant_branchless(uint32_t point_x, uint32_t point_y,
                               uint32_t point_z, uint32_t center_x,
                               uint32_t center_y, uint32_t center_z) {
  uint32_t x_bit = (uint32_t)(point_x >= center_x);
  uint32_t y_bit = (uint32_t)(point_y >= center_y);
  uint32_t z_bit = (uint32_t)(point_z >= center_z);

  return x_bit | (y_bit << 1u) | (z_bit << 2u);
}

/*
 * Allocates a node with the given center and half size, and no children.
 * Returns the node index, or -1 if the pool is full.
 */
int32_t oct_allocate_node(OctPool *pool, uint32_t center_x, uint32_t center_y,
                          uint32_t center_z, uint32_t half_size) {
  if (pool->node_count >= POOL_CAPACITY) {
    return -1;
  }

  uint32_t node_index = pool->node_count++;
  OctNode *node = &pool->nodes[node_index];

  node->center_x = center_x;
  node->center_y = center_y;
  node->center_z = center_z;
  node->half_size = half_size;

  for (size_t octant = 0u; octant < OCTANT_COUNT; ++octant) {
    node->child[octant] = -1;
  }

  node->count = 0u;
  node->sum = 0u;
  return (int32_t)node_index;
}

/*
 * Computes the center and half size of one child octant of a node.
 * Writes the results through the output pointers and returns nothing.
 */
void oct_child_bounds(const OctNode *parent, uint32_t octant,
                      uint32_t *child_center_x, uint32_t *child_center_y,
                      uint32_t *child_center_z, uint32_t *child_half_size) {
  uint32_t half_size = parent->half_size >> 1u;
  uint32_t offset = half_size > 0u ? half_size : 1u;

  *child_center_x =
      (octant & 0x1u) ? parent->center_x + offset : parent->center_x - offset;
  *child_center_y =
      (octant & 0x2u) ? parent->center_y + offset : parent->center_y - offset;
  *child_center_z =
      (octant & 0x4u) ? parent->center_z + offset : parent->center_z - offset;
  *child_half_size = half_size;
}

/*
 * Inserts a point by walking down from root_index without recursion, allocating
 * children as needed. Returns the index of the deepest node reached, or -1 if
 * allocation fails.
 */
int32_t oct_insert_iterative(OctPool *pool, int32_t root_index, OctPoint point,
                             uint32_t max_depth) {
  int32_t current_index = root_index;

  for (uint32_t depth = 0u; depth < max_depth && current_index >= 0; ++depth) {
    OctNode *node = &pool->nodes[current_index];

    node->count += 1u;
    node->sum += point.value;

    if (node->half_size <= 1u) {
      break;
    }

    uint32_t octant =
        oct_octant_branchless(point.x, point.y, point.z, node->center_x,
                              node->center_y, node->center_z);

    if (node->child[octant] < 0) {
      uint32_t child_center_x = 0u;
      uint32_t child_center_y = 0u;
      uint32_t child_center_z = 0u;
      uint32_t child_half_size = 0u;

      oct_child_bounds(node, octant, &child_center_x, &child_center_y,
                       &child_center_z, &child_half_size);

      int32_t child_index =
          oct_allocate_node(pool, child_center_x, child_center_y,
                            child_center_z, child_half_size);

      if (child_index < 0) {
        return -1;
      }

      pool->nodes[current_index].child[octant] = child_index;
    }

    current_index = pool->nodes[current_index].child[octant];
  }

  return current_index;
}

/*
 * Inserts a point by recursing down from node_index, allocating children as
 * needed. Returns the index of the deepest node reached, or -1 if allocation
 * fails.
 */
int32_t oct_insert_recursive(OctPool *pool, int32_t node_index, OctPoint point,
                             uint32_t depth_left) {
  if (node_index < 0) {
    return -1;
  }

  OctNode *node = &pool->nodes[node_index];

  node->count += 1u;
  node->sum += point.value;

  if (depth_left == 0u || node->half_size <= 1u) {
    return node_index;
  }

  uint32_t octant = oct_octant_branch(point.x, point.y, point.z, node->center_x,
                                      node->center_y, node->center_z);
  int32_t child_index = node->child[octant];

  if (child_index < 0) {
    uint32_t child_center_x = 0u;
    uint32_t child_center_y = 0u;
    uint32_t child_center_z = 0u;
    uint32_t child_half_size = 0u;

    oct_child_bounds(node, octant, &child_center_x, &child_center_y,
                     &child_center_z, &child_half_size);

    child_index = oct_allocate_node(pool, child_center_x, child_center_y,
                                    child_center_z, child_half_size);

    if (child_index < 0) {
      return -1;
    }

    pool->nodes[node_index].child[octant] = child_index;
  }

  return oct_insert_recursive(pool, child_index, point, depth_left - 1u);
}

/*
 * Checks whether a node's box overlaps the query box, using branches.
 * Returns 1 if they overlap, otherwise 0.
 */
int oct_box_overlaps_branch(const OctNode *node, OctBox box) {
  uint32_t node_min_x =
      node->center_x >= node->half_size ? node->center_x - node->half_size : 0u;
  uint32_t node_min_y =
      node->center_y >= node->half_size ? node->center_y - node->half_size : 0u;
  uint32_t node_min_z =
      node->center_z >= node->half_size ? node->center_z - node->half_size : 0u;

  if (node->center_x + node->half_size < box.min_x || node_min_x > box.max_x) {
    return 0;
  }

  if (node->center_y + node->half_size < box.min_y || node_min_y > box.max_y) {
    return 0;
  }

  if (node->center_z + node->half_size < box.min_z || node_min_z > box.max_z) {
    return 0;
  }

  return 1;
}

/*
 * Checks whether a node's box overlaps the query box, combining per-axis
 * results without branches. Returns 1 if they overlap, otherwise 0.
 */
int oct_box_overlaps_branchless(const OctNode *node, OctBox box) {
  uint32_t node_min_x =
      node->center_x >= node->half_size ? node->center_x - node->half_size : 0u;
  uint32_t node_min_y =
      node->center_y >= node->half_size ? node->center_y - node->half_size : 0u;
  uint32_t node_min_z =
      node->center_z >= node->half_size ? node->center_z - node->half_size : 0u;
  uint32_t overlap_x =
      (uint32_t)((node->center_x + node->half_size >= box.min_x) &
                 (node_min_x <= box.max_x));
  uint32_t overlap_y =
      (uint32_t)((node->center_y + node->half_size >= box.min_y) &
                 (node_min_y <= box.max_y));
  uint32_t overlap_z =
      (uint32_t)((node->center_z + node->half_size >= box.min_z) &
                 (node_min_z <= box.max_z));

  return (int)(overlap_x & overlap_y & overlap_z);
}

/*
 * Sums the node sums of leaves that overlap the box, visiting nodes with an
 * explicit stack. Returns the total sum.
 */
uint32_t oct_query_sum_stack(const OctPool *pool, int32_t root_index,
                             OctBox box) {
  int32_t stack[STACK_CAPACITY];
  size_t stack_top = 0u;
  uint32_t total_sum = 0u;

  if (root_index >= 0) {
    stack[stack_top++] = root_index;
  }

  while (stack_top > 0u) {
    int32_t node_index = stack[--stack_top];
    const OctNode *node = &pool->nodes[node_index];

    if (!oct_box_overlaps_branchless(node, box)) {
      continue;
    }

    int32_t has_child = 0;

    for (size_t octant = 0u; octant < OCTANT_COUNT; ++octant) {
      if (node->child[octant] >= 0) {
        if (stack_top < STACK_CAPACITY) {
          stack[stack_top++] = node->child[octant];
        }

        has_child = 1;
      }
    }

    if (!has_child) {
      total_sum += node->sum;
    }
  }

  return total_sum;
}

/*
 * Sums the node sums of leaves that overlap the box, visiting nodes in
 * breadth-first order with a queue. Returns the total sum.
 */
uint32_t oct_query_sum_queue(const OctPool *pool, int32_t root_index,
                             OctBox box) {
  int32_t queue[QUEUE_CAPACITY];
  size_t queue_head = 0u;
  size_t queue_tail = 0u;
  uint32_t total_sum = 0u;

  if (root_index >= 0) {
    queue[queue_tail++] = root_index;
  }

  while (queue_head < queue_tail) {
    int32_t node_index = queue[queue_head++];
    const OctNode *node = &pool->nodes[node_index];

    if (!oct_box_overlaps_branch(node, box)) {
      continue;
    }

    int32_t has_child = 0;

    for (size_t octant = 0u; octant < OCTANT_COUNT; ++octant) {
      if (node->child[octant] >= 0) {
        if (queue_tail < QUEUE_CAPACITY) {
          queue[queue_tail++] = node->child[octant];
        }

        has_child = 1;
      }
    }

    if (!has_child) {
      total_sum += node->sum;
    }
  }

  return total_sum;
}

/*
 * Sums the node sums of leaves that overlap the box, recursing through the
 * children. Returns the total sum for the subtree rooted at node_index.
 */
uint32_t oct_query_sum_recursive(const OctPool *pool, int32_t node_index,
                                 OctBox box) {
  if (node_index < 0) {
    return 0u;
  }

  const OctNode *node = &pool->nodes[node_index];

  if (!oct_box_overlaps_branch(node, box)) {
    return 0u;
  }

  uint32_t total_sum = 0u;
  int32_t has_child = 0;

  for (size_t octant = 0u; octant < OCTANT_COUNT; ++octant) {
    if (node->child[octant] >= 0) {
      total_sum += oct_query_sum_recursive(pool, node->child[octant], box);
      has_child = 1;
    }
  }

  return has_child ? total_sum : node->sum;
}

/*
 * Spreads the low 10 bits of a coordinate so that each bit is followed by two
 * zero bits. Returns the spread value.
 */
static uint32_t oct_spread_bits_10(uint32_t coordinate) {
  coordinate &= 0x000003ffu;
  coordinate = (coordinate | (coordinate << 16u)) & 0x030000ffu;
  coordinate = (coordinate | (coordinate << 8u)) & 0x0300f00fu;
  coordinate = (coordinate | (coordinate << 4u)) & 0x030c30c3u;
  coordinate = (coordinate | (coordinate << 2u)) & 0x09249249u;
  return coordinate;
}

/*
 * Interleaves the low 10 bits of three coordinates into one 3D Morton code.
 * Returns the interleaved code.
 */
uint32_t oct_morton_3d_interleave(uint32_t x_coordinate, uint32_t y_coordinate,
                                  uint32_t z_coordinate) {
  return oct_spread_bits_10(x_coordinate) |
         (oct_spread_bits_10(y_coordinate) << 1u) |
         (oct_spread_bits_10(z_coordinate) << 2u);
}

/*
 * Builds an octree from generated points, then runs every query and combines
 * the results. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  OctPool pool;

  pool.node_count = 0u;

  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  int32_t root_index = oct_allocate_node(&pool, ROOT_CENTER, ROOT_CENTER,
                                         ROOT_CENTER, ROOT_HALF_SIZE);
  uint32_t accumulator = 0u;

  for (uint32_t i = 0u; i < POINT_COUNT; ++i) {
    OctPoint point;

    point.x = (seed * 5u + i * 7u) & 0x1fu;
    point.y = (seed * 11u + i * 3u) & 0x1fu;
    point.z = (seed * 13u + i * 9u) & 0x1fu;
    point.value = i + 2u + (seed & 0x3u);

    if ((i & 0x1u) == 0u) {
      accumulator ^= (uint32_t)oct_insert_iterative(&pool, root_index, point,
                                                    MAX_INSERT_DEPTH);
    } else {
      accumulator ^= (uint32_t)oct_insert_recursive(&pool, root_index, point,
                                                    MAX_INSERT_DEPTH);
    }

    accumulator += oct_octant_branch(point.x, point.y, point.z, ROOT_CENTER,
                                     ROOT_CENTER, ROOT_CENTER);
    accumulator += oct_octant_branchless(point.x, point.y, point.z, ROOT_CENTER,
                                         ROOT_CENTER, ROOT_CENTER);
    accumulator ^= oct_morton_3d_interleave(point.x, point.y, point.z);
  }

  OctBox query;

  query.min_x = seed & 0x7u;
  query.min_y = (seed + 3u) & 0x7u;
  query.min_z = (seed + 5u) & 0x7u;
  query.max_x = query.min_x + 20u;
  query.max_y = query.min_y + 20u;
  query.max_z = query.min_z + 20u;

  accumulator += oct_query_sum_stack(&pool, root_index, query);
  accumulator += oct_query_sum_queue(&pool, root_index, query);
  accumulator += oct_query_sum_recursive(&pool, root_index, query);
  accumulator += (uint32_t)oct_box_overlaps_branch(&pool.nodes[0], query);
  accumulator += (uint32_t)oct_box_overlaps_branchless(&pool.nodes[0], query);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
