// @esw loop signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define ITEM_COUNT 16u
#define GROUP_COUNT 4u
#define CHILDREN_PER_NODE 4u
#define FIRST_GROUP_NODE_INDEX 16u
#define ROOT_NODE_INDEX 20u
#define TREE_NODE_COUNT 21u
#define RTREE_MAX_NODES 64u
#define SEARCH_STACK_CAPACITY 64u

typedef struct {
  int32_t min_x;
  int32_t min_y;
  int32_t max_x;
  int32_t max_y;
} RTreeBox;

typedef struct {
  RTreeBox box;
  int32_t children[CHILDREN_PER_NODE];
  uint32_t child_count;
  uint32_t is_leaf;
} RTreeNode;

typedef struct {
  RTreeNode nodes[RTREE_MAX_NODES];
  uint32_t node_count;
} RTree;

/*
 * Returns the area of the box, or 0 if the box has no width or no height.
 */
uint64_t rtree_box_area(RTreeBox box) {
  int64_t width = (int64_t)box.max_x - (int64_t)box.min_x;
  int64_t height = (int64_t)box.max_y - (int64_t)box.min_y;

  if (width <= 0 || height <= 0) {
    return 0;
  }

  return (uint64_t)width * (uint64_t)height;
}

/*
 * Returns the smallest box that contains both input boxes.
 */
RTreeBox rtree_box_union(RTreeBox first, RTreeBox second) {
  RTreeBox result;

  result.min_x = first.min_x < second.min_x ? first.min_x : second.min_x;
  result.min_y = first.min_y < second.min_y ? first.min_y : second.min_y;
  result.max_x = first.max_x > second.max_x ? first.max_x : second.max_x;
  result.max_y = first.max_y > second.max_y ? first.max_y : second.max_y;

  return result;
}

/*
 * Returns the smallest box that contains both input boxes, selecting each edge
 * with bit masks.
 */
RTreeBox rtree_box_union_branchless(RTreeBox first, RTreeBox second) {
  RTreeBox result;
  uint32_t min_x_mask = (uint32_t)-(int32_t)(first.min_x < second.min_x);
  uint32_t min_y_mask = (uint32_t)-(int32_t)(first.min_y < second.min_y);
  uint32_t max_x_mask = (uint32_t)-(int32_t)(first.max_x > second.max_x);
  uint32_t max_y_mask = (uint32_t)-(int32_t)(first.max_y > second.max_y);

  result.min_x = (int32_t)(((uint32_t)first.min_x & min_x_mask) |
                           ((uint32_t)second.min_x & ~min_x_mask));
  result.min_y = (int32_t)(((uint32_t)first.min_y & min_y_mask) |
                           ((uint32_t)second.min_y & ~min_y_mask));
  result.max_x = (int32_t)(((uint32_t)first.max_x & max_x_mask) |
                           ((uint32_t)second.max_x & ~max_x_mask));
  result.max_y = (int32_t)(((uint32_t)first.max_y & max_y_mask) |
                           ((uint32_t)second.max_y & ~max_y_mask));

  return result;
}

/*
 * Returns 1 if the two boxes overlap or touch, or 0 if they do not.
 */
uint32_t rtree_boxes_overlap(RTreeBox first, RTreeBox second) {
  if (first.max_x < second.min_x || second.max_x < first.min_x) {
    return 0;
  }

  if (first.max_y < second.min_y || second.max_y < first.min_y) {
    return 0;
  }

  return 1;
}

/*
 * Returns the area added to base_box when it grows to contain added_box.
 */
uint64_t rtree_box_enlargement(RTreeBox base_box, RTreeBox added_box) {
  RTreeBox merged_box = rtree_box_union(base_box, added_box);
  uint64_t merged_area = rtree_box_area(merged_box);
  uint64_t base_area = rtree_box_area(base_box);

  return merged_area > base_area ? merged_area - base_area : 0;
}

/*
 * Returns the area where the two boxes overlap, or 0 if they do not overlap.
 */
uint64_t rtree_box_overlap_area(RTreeBox first, RTreeBox second) {
  int32_t overlap_min_x =
      first.min_x > second.min_x ? first.min_x : second.min_x;
  int32_t overlap_max_x =
      first.max_x < second.max_x ? first.max_x : second.max_x;
  int32_t overlap_min_y =
      first.min_y > second.min_y ? first.min_y : second.min_y;
  int32_t overlap_max_y =
      first.max_y < second.max_y ? first.max_y : second.max_y;
  int64_t width = (int64_t)overlap_max_x - (int64_t)overlap_min_x;
  int64_t height = (int64_t)overlap_max_y - (int64_t)overlap_min_y;

  if (width <= 0 || height <= 0) {
    return 0;
  }

  return (uint64_t)width * (uint64_t)height;
}

/*
 * Returns the sum of the box width and height, or 0 for each side that has no
 * length.
 */
uint64_t rtree_box_margin(RTreeBox box) {
  int64_t width = (int64_t)box.max_x - (int64_t)box.min_x;
  int64_t height = (int64_t)box.max_y - (int64_t)box.min_y;
  uint64_t positive_width = width > 0 ? (uint64_t)width : 0;
  uint64_t positive_height = height > 0 ? (uint64_t)height : 0;

  return positive_width + positive_height;
}

/*
 * Returns the squared distance from the point to the nearest part of the box,
 * or 0 if the point is inside.
 */
uint64_t rtree_box_min_squared_distance(RTreeBox box, int32_t point_x,
                                        int32_t point_y) {
  int64_t gap_x = 0;
  int64_t gap_y = 0;

  if (point_x < box.min_x) {
    gap_x = (int64_t)box.min_x - (int64_t)point_x;
  } else if (point_x > box.max_x) {
    gap_x = (int64_t)point_x - (int64_t)box.max_x;
  }

  if (point_y < box.min_y) {
    gap_y = (int64_t)box.min_y - (int64_t)point_y;
  } else if (point_y > box.max_y) {
    gap_y = (int64_t)point_y - (int64_t)box.max_y;
  }

  return (uint64_t)gap_x * (uint64_t)gap_x + (uint64_t)gap_y * (uint64_t)gap_y;
}

/*
 * Returns the child of the node that needs the least enlargement to hold the
 * item. Ties are broken by the smaller area.
 */
uint32_t rtree_choose_min_enlargement(const RTree *tree, uint32_t node_index,
                                      RTreeBox item) {
  const RTreeNode *node = &tree->nodes[node_index];
  uint32_t best_child_index = 0;
  uint64_t best_enlargement = UINT64_MAX;
  uint64_t best_area = UINT64_MAX;

  for (uint32_t i = 0; i < node->child_count; ++i) {
    uint32_t child_index = (uint32_t)node->children[i];
    uint64_t enlargement =
        rtree_box_enlargement(tree->nodes[child_index].box, item);
    uint64_t area = rtree_box_area(tree->nodes[child_index].box);

    if (enlargement < best_enlargement ||
        (enlargement == best_enlargement && area < best_area)) {
      best_enlargement = enlargement;
      best_area = area;
      best_child_index = child_index;
    }
  }

  return best_child_index;
}

/*
 * Returns the child of the node that adds the least overlap with its siblings
 * when it takes the item. Ties are broken by the smaller enlargement.
 */
uint32_t rtree_choose_min_overlap(const RTree *tree, uint32_t node_index,
                                  RTreeBox item) {
  const RTreeNode *node = &tree->nodes[node_index];
  uint32_t best_child_index = 0;
  uint64_t best_overlap_increase = UINT64_MAX;
  uint64_t best_enlargement = UINT64_MAX;

  for (uint32_t i = 0; i < node->child_count; ++i) {
    uint32_t child_index = (uint32_t)node->children[i];
    RTreeBox original_box = tree->nodes[child_index].box;
    RTreeBox grown_box = rtree_box_union(original_box, item);
    uint64_t overlap_increase = 0;

    for (uint32_t j = 0; j < node->child_count; ++j) {
      if (i == j) {
        continue;
      }

      RTreeBox sibling_box = tree->nodes[(uint32_t)node->children[j]].box;
      uint64_t overlap_after = rtree_box_overlap_area(grown_box, sibling_box);
      uint64_t overlap_before =
          rtree_box_overlap_area(original_box, sibling_box);

      overlap_increase +=
          overlap_after > overlap_before ? overlap_after - overlap_before : 0;
    }

    uint64_t enlargement =
        rtree_box_area(grown_box) - rtree_box_area(original_box);

    if (overlap_increase < best_overlap_increase ||
        (overlap_increase == best_overlap_increase &&
         enlargement < best_enlargement)) {
      best_overlap_increase = overlap_increase;
      best_enlargement = enlargement;
      best_child_index = child_index;
    }
  }

  return best_child_index;
}

/*
 * Picks the pair of items that would waste the most area if placed in one box.
 * Returns the wasted area, and writes the pair's indexes to the seed outputs.
 */
uint64_t rtree_split_quadratic_seeds(const RTreeBox *items, uint32_t count,
                                     uint32_t *first_seed_index,
                                     uint32_t *second_seed_index) {
  uint64_t max_waste = 0;
  uint32_t best_first_index = 0;
  uint32_t best_second_index = count > 1 ? 1u : 0u;

  for (uint32_t i = 0; i < count; ++i) {
    uint64_t first_area = rtree_box_area(items[i]);

    for (uint32_t j = i + 1; j < count; ++j) {
      uint64_t combined_area =
          rtree_box_area(rtree_box_union(items[i], items[j]));
      uint64_t second_area = rtree_box_area(items[j]);
      uint64_t parts_area = first_area + second_area;
      uint64_t waste =
          combined_area > parts_area ? combined_area - parts_area : 0;

      if (waste > max_waste) {
        max_waste = waste;
        best_first_index = i;
        best_second_index = j;
      }
    }
  }

  *first_seed_index = best_first_index;
  *second_seed_index = best_second_index;

  return max_waste;
}

/*
 * Counts the entries in leaf nodes that overlap the query box, visiting nodes
 * with a stack. Returns the hit count.
 */
uint32_t rtree_search_with_stack(const RTree *tree, uint32_t root_index,
                                 RTreeBox query_box) {
  uint32_t stack[SEARCH_STACK_CAPACITY];
  uint32_t stack_size = 0;
  uint32_t hit_count = 0;

  if (root_index >= tree->node_count) {
    return 0;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    uint32_t node_index = stack[--stack_size];
    const RTreeNode *node = &tree->nodes[node_index];

    if (!rtree_boxes_overlap(node->box, query_box)) {
      continue;
    }

    if (node->is_leaf) {
      hit_count += node->child_count;
    } else {
      for (uint32_t i = 0;
           i < node->child_count && stack_size < SEARCH_STACK_CAPACITY; ++i) {
        stack[stack_size++] = (uint32_t)node->children[i];
      }
    }
  }

  return hit_count;
}

/*
 * Finds the smallest squared distance from the point to any leaf box, visiting
 * nodes with a stack. Returns the squared distance, or UINT64_MAX if no leaf is
 * reached.
 */
uint64_t rtree_nearest_squared_distance_with_stack(const RTree *tree,
                                                   uint32_t root_index,
                                                   int32_t point_x,
                                                   int32_t point_y) {
  uint32_t stack[SEARCH_STACK_CAPACITY];
  uint32_t stack_size = 0;
  uint64_t best_squared_distance = UINT64_MAX;

  if (root_index >= tree->node_count) {
    return best_squared_distance;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    uint32_t node_index = stack[--stack_size];
    const RTreeNode *node = &tree->nodes[node_index];
    uint64_t squared_distance =
        rtree_box_min_squared_distance(node->box, point_x, point_y);

    if (squared_distance >= best_squared_distance) {
      continue;
    }

    if (node->is_leaf) {
      best_squared_distance = squared_distance;
    } else {
      for (uint32_t i = 0;
           i < node->child_count && stack_size < SEARCH_STACK_CAPACITY; ++i) {
        stack[stack_size++] = (uint32_t)node->children[i];
      }
    }
  }

  return best_squared_distance;
}

/*
 * Builds a small R-tree from generated boxes, runs every query, and returns an
 * exit code derived from the checksum.
 */
int main(int argc, char **argv) {
  RTreeBox items[ITEM_COUNT];
  RTree tree;
  uint32_t first_seed_index = 0;
  uint32_t second_seed_index = 0;
  int32_t origin_offset = (int32_t)(argc & 0xf) - 4;

  for (uint32_t i = 0; i < ITEM_COUNT; ++i) {
    int32_t x = (int32_t)((i * 7u + (uint32_t)argc) & 0x1fu) + origin_offset;
    int32_t y =
        (int32_t)((i * 11u + (uint32_t)argc * 3u) & 0x1fu) + origin_offset;

    items[i].min_x = x;
    items[i].min_y = y;
    items[i].max_x = x + (int32_t)((i & 0x3u) + 2u);
    items[i].max_y = y + (int32_t)(((i + 1u) & 0x3u) + 2u);
  }

  tree.node_count = TREE_NODE_COUNT;

  for (uint32_t i = 0; i < ITEM_COUNT; ++i) {
    tree.nodes[i].box = items[i];
    tree.nodes[i].child_count = 1;
    tree.nodes[i].is_leaf = 1;

    for (uint32_t child_slot = 0; child_slot < CHILDREN_PER_NODE;
         ++child_slot) {
      tree.nodes[i].children[child_slot] = -1;
    }
  }

  for (uint32_t group_index = 0; group_index < GROUP_COUNT; ++group_index) {
    uint32_t node_index = FIRST_GROUP_NODE_INDEX + group_index;
    RTreeBox group_box = items[group_index * CHILDREN_PER_NODE];

    for (uint32_t child_slot = 0; child_slot < CHILDREN_PER_NODE;
         ++child_slot) {
      uint32_t item_index = group_index * CHILDREN_PER_NODE + child_slot;

      group_box = rtree_box_union(group_box, items[item_index]);
      tree.nodes[node_index].children[child_slot] = (int32_t)item_index;
    }

    tree.nodes[node_index].box = group_box;
    tree.nodes[node_index].child_count = CHILDREN_PER_NODE;
    tree.nodes[node_index].is_leaf = 0;
  }

  RTreeBox root_box = tree.nodes[FIRST_GROUP_NODE_INDEX].box;

  for (uint32_t group_index = 0; group_index < GROUP_COUNT; ++group_index) {
    root_box = rtree_box_union_branchless(
        root_box, tree.nodes[FIRST_GROUP_NODE_INDEX + group_index].box);
    tree.nodes[ROOT_NODE_INDEX].children[group_index] =
        (int32_t)(FIRST_GROUP_NODE_INDEX + group_index);
  }

  tree.nodes[ROOT_NODE_INDEX].box = root_box;
  tree.nodes[ROOT_NODE_INDEX].child_count = GROUP_COUNT;
  tree.nodes[ROOT_NODE_INDEX].is_leaf = 0;

  RTreeBox query_box = {origin_offset + 4, origin_offset + 4,
                        origin_offset + 20, origin_offset + 18};
  uint64_t checksum = 0;

  checksum += rtree_box_area(root_box);
  checksum +=
      rtree_box_enlargement(tree.nodes[FIRST_GROUP_NODE_INDEX].box, query_box);
  checksum +=
      rtree_box_overlap_area(tree.nodes[FIRST_GROUP_NODE_INDEX].box,
                             tree.nodes[FIRST_GROUP_NODE_INDEX + 1u].box);
  checksum += rtree_box_margin(root_box);
  checksum +=
      rtree_boxes_overlap(tree.nodes[FIRST_GROUP_NODE_INDEX].box, query_box);
  checksum += rtree_box_min_squared_distance(query_box, origin_offset + 2,
                                             origin_offset + 25);
  checksum += rtree_choose_min_enlargement(&tree, ROOT_NODE_INDEX, query_box);
  checksum += rtree_choose_min_overlap(&tree, ROOT_NODE_INDEX, query_box);
  checksum += rtree_split_quadratic_seeds(items, ITEM_COUNT, &first_seed_index,
                                          &second_seed_index);
  checksum += first_seed_index + second_seed_index;
  checksum += rtree_search_with_stack(&tree, ROOT_NODE_INDEX, query_box);
  checksum += rtree_nearest_squared_distance_with_stack(
      &tree, ROOT_NODE_INDEX, origin_offset + 9, origin_offset + 13);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
