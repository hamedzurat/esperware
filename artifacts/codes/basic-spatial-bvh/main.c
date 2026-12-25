// @esw loop switch signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define PRIMITIVE_COUNT 16u
#define INTERNAL_NODE_COUNT 15u
#define TREE_NODE_COUNT 31u
#define NODE_CAPACITY 64u
#define STACK_CAPACITY 64u

typedef struct {
  int32_t min_x;
  int32_t min_y;
  int32_t min_z;
  int32_t max_x;
  int32_t max_y;
  int32_t max_z;
} Aabb;

typedef struct {
  Aabb bounds;
  int32_t left;
  int32_t right;
  int32_t primitive_index;
} BvhNode;

typedef struct {
  BvhNode nodes[NODE_CAPACITY];
  uint32_t node_count;
} BvhTree;

/*
 * Returns the smallest box that contains both input boxes.
 */
Aabb aabb_union(Aabb left, Aabb right) {
  Aabb combined_box;

  combined_box.min_x = left.min_x < right.min_x ? left.min_x : right.min_x;
  combined_box.min_y = left.min_y < right.min_y ? left.min_y : right.min_y;
  combined_box.min_z = left.min_z < right.min_z ? left.min_z : right.min_z;
  combined_box.max_x = left.max_x > right.max_x ? left.max_x : right.max_x;
  combined_box.max_y = left.max_y > right.max_y ? left.max_y : right.max_y;
  combined_box.max_z = left.max_z > right.max_z ? left.max_z : right.max_z;
  return combined_box;
}

/*
 * Returns the surface area of a box, treating any negative extent as zero.
 */
uint64_t aabb_surface_area(Aabb box) {
  int64_t extent_x = (int64_t)box.max_x - (int64_t)box.min_x;
  int64_t extent_y = (int64_t)box.max_y - (int64_t)box.min_y;
  int64_t extent_z = (int64_t)box.max_z - (int64_t)box.min_z;
  uint64_t clamped_extent_x = extent_x > 0 ? (uint64_t)extent_x : 0;
  uint64_t clamped_extent_y = extent_y > 0 ? (uint64_t)extent_y : 0;
  uint64_t clamped_extent_z = extent_z > 0 ? (uint64_t)extent_z : 0;

  return clamped_extent_x * clamped_extent_y +
         clamped_extent_y * clamped_extent_z +
         clamped_extent_z * clamped_extent_x;
}

/*
 * Returns the longest axis of a box: 0 for x, 1 for y, and 2 for z.
 * Ties favor the earlier axis.
 */
uint32_t aabb_longest_axis(Aabb box) {
  int64_t extent_x = (int64_t)box.max_x - (int64_t)box.min_x;
  int64_t extent_y = (int64_t)box.max_y - (int64_t)box.min_y;
  int64_t extent_z = (int64_t)box.max_z - (int64_t)box.min_z;

  if (extent_x >= extent_y && extent_x >= extent_z) {
    return 0;
  }

  if (extent_y >= extent_z) {
    return 1;
  }

  return 2;
}

/*
 * Returns twice the box center along an axis: 0 selects x, 1 selects y, and any
 * other value selects z.
 */
int64_t aabb_centroid_coord(Aabb box, uint32_t axis) {
  switch (axis) {
  case 0:
    return (int64_t)box.min_x + (int64_t)box.max_x;

  case 1:
    return (int64_t)box.min_y + (int64_t)box.max_y;

  default:
    return (int64_t)box.min_z + (int64_t)box.max_z;
  }
}

/*
 * Checks whether two boxes overlap on all three axes.
 * Returns 1 if they overlap, otherwise 0.
 */
uint32_t aabb_overlaps(Aabb first, Aabb second) {
  if (first.max_x < second.min_x || second.max_x < first.min_x) {
    return 0;
  }

  if (first.max_y < second.min_y || second.max_y < first.min_y) {
    return 0;
  }

  if (first.max_z < second.min_z || second.max_z < first.min_z) {
    return 0;
  }

  return 1;
}

/*
 * Checks whether a ray hits a box within the allowed parameter range, using the
 * slab method. Returns 1 if the ray hits the box, otherwise 0.
 */
uint32_t aabb_ray_hit(Aabb box, int32_t origin_x, int32_t origin_y,
                      int32_t origin_z, int32_t direction_x,
                      int32_t direction_y, int32_t direction_z,
                      int64_t max_ray_parameter) {
  int32_t origin[3] = {origin_x, origin_y, origin_z};
  int32_t direction[3] = {direction_x, direction_y, direction_z};
  int32_t box_min[3] = {box.min_x, box.min_y, box.min_z};
  int32_t box_max[3] = {box.max_x, box.max_y, box.max_z};
  int64_t entry_t = 0;
  int64_t exit_t = max_ray_parameter;

  for (uint32_t axis = 0; axis < 3; ++axis) {
    if (direction[axis] == 0) {
      if (origin[axis] < box_min[axis] || origin[axis] > box_max[axis]) {
        return 0;
      }

      continue;
    }

    int64_t near_t = ((int64_t)box_min[axis] - (int64_t)origin[axis]) /
                     (int64_t)direction[axis];
    int64_t far_t = ((int64_t)box_max[axis] - (int64_t)origin[axis]) /
                    (int64_t)direction[axis];

    if (near_t > far_t) {
      int64_t swapped_t = near_t;

      near_t = far_t;
      far_t = swapped_t;
    }

    if (near_t > entry_t) {
      entry_t = near_t;
    }

    if (far_t < exit_t) {
      exit_t = far_t;
    }

    if (entry_t > exit_t) {
      return 0;
    }
  }

  return 1;
}

/*
 * Spreads the low 10 bits of a coordinate so that each bit is followed by two
 * zero bits. Returns the spread value.
 */
uint32_t morton_split_bits(uint32_t coordinate) {
  coordinate &= 0x000003ffu;
  coordinate = (coordinate | (coordinate << 16)) & 0x030000ffu;
  coordinate = (coordinate | (coordinate << 8)) & 0x0300f00fu;
  coordinate = (coordinate | (coordinate << 4)) & 0x030c30c3u;
  coordinate = (coordinate | (coordinate << 2)) & 0x09249249u;
  return coordinate;
}

/*
 * Interleaves the low 10 bits of three coordinates into one 3D Morton code.
 * Returns the interleaved code.
 */
uint32_t morton_encode_3d(uint32_t x_coordinate, uint32_t y_coordinate,
                          uint32_t z_coordinate) {
  return morton_split_bits(x_coordinate) |
         (morton_split_bits(y_coordinate) << 1) |
         (morton_split_bits(z_coordinate) << 2);
}

/*
 * Returns the surface area heuristic cost of splitting the boxes before
 * split_index. Returns UINT64_MAX if either side would be empty.
 */
uint64_t bvh_sah_split_cost(const Aabb *boxes, uint32_t count,
                            uint32_t split_index) {
  if (split_index == 0 || split_index >= count) {
    return UINT64_MAX;
  }

  Aabb left_box = boxes[0];

  for (uint32_t i = 1; i < split_index; ++i) {
    left_box = aabb_union(left_box, boxes[i]);
  }

  Aabb right_box = boxes[split_index];

  for (uint32_t i = split_index + 1; i < count; ++i) {
    right_box = aabb_union(right_box, boxes[i]);
  }

  uint64_t left_cost = (uint64_t)split_index * aabb_surface_area(left_box);
  uint64_t right_cost =
      (uint64_t)(count - split_index) * aabb_surface_area(right_box);

  return left_cost + right_cost;
}

/*
 * Moves boxes whose centroid is below the doubled midpoint to the front, with
 * their indices. Returns the number of boxes moved to the front.
 */
uint32_t bvh_partition_midpoint(Aabb *boxes, uint32_t *indices, uint32_t count,
                                uint32_t axis, int64_t doubled_midpoint) {
  uint32_t left_count = 0;

  for (uint32_t i = 0; i < count; ++i) {
    if (aabb_centroid_coord(boxes[i], axis) < doubled_midpoint) {
      Aabb swapped_box = boxes[left_count];
      uint32_t swapped_index = indices[left_count];

      boxes[left_count] = boxes[i];
      indices[left_count] = indices[i];
      boxes[i] = swapped_box;
      indices[i] = swapped_index;
      ++left_count;
    }
  }

  return left_count;
}

/*
 * Recomputes node bounds from the last node to the first, so children are
 * updated before parents. Leaves take their bounds from the primitive boxes.
 */
void bvh_refit_bottom_up(BvhTree *tree, const Aabb *boxes) {
  for (uint32_t i = tree->node_count; i > 0; --i) {
    uint32_t node_index = i - 1;
    BvhNode *node = &tree->nodes[node_index];

    if (node->primitive_index >= 0) {
      node->bounds = boxes[(uint32_t)node->primitive_index];
    } else if (node->left >= 0 && node->right >= 0) {
      node->bounds = aabb_union(tree->nodes[(uint32_t)node->left].bounds,
                                tree->nodes[(uint32_t)node->right].bounds);
    }
  }
}

/*
 * Walks the tree from root_index with an explicit stack and counts leaves whose
 * boxes overlap the query. Returns the number of overlapping leaves.
 */
uint32_t bvh_query_aabb_stack(const BvhTree *tree, uint32_t root_index,
                              Aabb query) {
  uint32_t stack[STACK_CAPACITY];
  uint32_t stack_top = 0;
  uint32_t hit_count = 0;

  if (root_index >= tree->node_count) {
    return 0;
  }

  stack[stack_top++] = root_index;

  while (stack_top > 0) {
    const BvhNode *node = &tree->nodes[stack[--stack_top]];

    if (!aabb_overlaps(node->bounds, query)) {
      continue;
    }

    if (node->primitive_index >= 0) {
      ++hit_count;
    } else {
      if (node->left >= 0 && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = (uint32_t)node->left;
      }

      if (node->right >= 0 && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = (uint32_t)node->right;
      }
    }
  }

  return hit_count;
}

/*
 * Walks the tree from root_index with an explicit stack and counts leaves whose
 * boxes the ray hits. Returns the number of leaves hit.
 */
uint32_t bvh_query_ray_stack(const BvhTree *tree, uint32_t root_index,
                             int32_t origin_x, int32_t origin_y,
                             int32_t origin_z, int32_t direction_x,
                             int32_t direction_y, int32_t direction_z,
                             int64_t max_ray_parameter) {
  uint32_t stack[STACK_CAPACITY];
  uint32_t stack_top = 0;
  uint32_t hit_count = 0;

  if (root_index >= tree->node_count) {
    return 0;
  }

  stack[stack_top++] = root_index;

  while (stack_top > 0) {
    const BvhNode *node = &tree->nodes[stack[--stack_top]];

    if (!aabb_ray_hit(node->bounds, origin_x, origin_y, origin_z, direction_x,
                      direction_y, direction_z, max_ray_parameter)) {
      continue;
    }

    if (node->primitive_index >= 0) {
      ++hit_count;
    } else {
      if (node->left >= 0 && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = (uint32_t)node->left;
      }

      if (node->right >= 0 && stack_top < STACK_CAPACITY) {
        stack[stack_top++] = (uint32_t)node->right;
      }
    }
  }

  return hit_count;
}

/*
 * Builds a BVH from generated boxes, then runs every query and combines the
 * results. Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  Aabb boxes[PRIMITIVE_COUNT];
  uint32_t indices[PRIMITIVE_COUNT];
  BvhTree tree;
  int32_t base = (int32_t)(argc & 0xf) - 4;

  for (uint32_t i = 0; i < PRIMITIVE_COUNT; ++i) {
    int32_t min_x = (int32_t)((i * 5u + (uint32_t)argc) & 0x1fu) + base;
    int32_t min_y = (int32_t)((i * 9u + (uint32_t)argc * 3u) & 0x1fu) + base;
    int32_t min_z = (int32_t)((i * 13u + (uint32_t)argc * 5u) & 0x1fu) + base;

    boxes[i].min_x = min_x;
    boxes[i].min_y = min_y;
    boxes[i].min_z = min_z;
    boxes[i].max_x = min_x + (int32_t)((i & 0x3u) + 3u);
    boxes[i].max_y = min_y + (int32_t)(((i + 1u) & 0x3u) + 3u);
    boxes[i].max_z = min_z + (int32_t)(((i + 2u) & 0x3u) + 3u);
    indices[i] = i;
  }

  // Heap-indexed layout keeps parents before children for bottom-up refit.
  tree.node_count = TREE_NODE_COUNT;

  for (uint32_t i = 0; i < INTERNAL_NODE_COUNT; ++i) {
    tree.nodes[i].left = (int32_t)(i * 2u + 1u);
    tree.nodes[i].right = (int32_t)(i * 2u + 2u);
    tree.nodes[i].primitive_index = -1;
    tree.nodes[i].bounds = boxes[0];
  }

  for (uint32_t i = 0; i < PRIMITIVE_COUNT; ++i) {
    tree.nodes[INTERNAL_NODE_COUNT + i].left = -1;
    tree.nodes[INTERNAL_NODE_COUNT + i].right = -1;
    tree.nodes[INTERNAL_NODE_COUNT + i].primitive_index = (int32_t)i;
    tree.nodes[INTERNAL_NODE_COUNT + i].bounds = boxes[i];
  }

  bvh_refit_bottom_up(&tree, boxes);

  Aabb query = {base + 2, base + 2, base + 2, base + 22, base + 20, base + 24};
  uint64_t accumulator = 0;

  accumulator += aabb_surface_area(tree.nodes[0].bounds);
  accumulator += aabb_longest_axis(tree.nodes[0].bounds);
  accumulator +=
      (uint64_t)(aabb_centroid_coord(tree.nodes[0].bounds, 1) & 0xff);
  accumulator += aabb_overlaps(tree.nodes[1].bounds, query);
  accumulator +=
      aabb_ray_hit(tree.nodes[0].bounds, base, base, base, 1, 1, 1, 100);
  accumulator += morton_encode_3d((uint32_t)argc, (uint32_t)argc + 5u,
                                  (uint32_t)argc + 9u);
  accumulator += bvh_sah_split_cost(boxes, PRIMITIVE_COUNT, 8);
  accumulator += bvh_query_aabb_stack(&tree, 0, query);
  accumulator += bvh_query_ray_stack(&tree, 0, base, base, base, 1, 1, 1, 100);
  accumulator += bvh_partition_midpoint(
      boxes, indices, PRIMITIVE_COUNT, aabb_longest_axis(tree.nodes[0].bounds),
      aabb_centroid_coord(tree.nodes[0].bounds,
                          aabb_longest_axis(tree.nodes[0].bounds)));
  accumulator += indices[0] + indices[PRIMITIVE_COUNT - 1];

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
