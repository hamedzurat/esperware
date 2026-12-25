// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define POINT_COUNT 48
#define EPSILON_SQUARED 225
#define EPSILON_MANHATTAN 18
#define EPSILON_CHEBYSHEV 14
#define MIN_POINTS 3
#define GRID_COLUMN_COUNT 3
#define GRID_COLUMN_SPACING 40
#define GRID_ROW_LENGTH 16
#define GRID_ROW_SPACING 30
#define JITTER_MASK 0x1fu
#define JITTER_OFFSET 16
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu
#define UNVISITED_LABEL -1
#define NOISE_LABEL 0

struct Point2D {
  int32_t x;
  int32_t y;
};

struct DisjointSet {
  uint8_t parent[POINT_COUNT];
  uint8_t rank[POINT_COUNT];
};

/*
 * Counts the set bits in a 64-bit mask.
 * Returns the number of bits set to 1.
 */
uint32_t count_set_bits(uint64_t mask) {
  uint32_t count = 0;

  while (mask != 0u) {
    mask &= mask - 1u;
    ++count;
  }

  return count;
}

/*
 * Collects the indices of points within the Euclidean radius of the center
 * point. Returns the number of neighbors written to neighbors.
 */
size_t region_query_euclidean_array_of_structs(const struct Point2D *points,
                                               size_t count,
                                               size_t center_index,
                                               int64_t epsilon_squared,
                                               uint8_t *neighbors) {
  size_t found_count = 0;
  int64_t center_x = points[center_index].x;
  int64_t center_y = points[center_index].y;

  for (size_t i = 0; i < count; ++i) {
    int64_t delta_x = (int64_t)points[i].x - center_x;
    int64_t delta_y = (int64_t)points[i].y - center_y;

    if (delta_x * delta_x + delta_y * delta_y <= epsilon_squared) {
      neighbors[found_count++] = (uint8_t)i;
    }
  }

  return found_count;
}

/*
 * Collects the indices of points within the Manhattan distance of the center
 * point. Returns the number of neighbors written to neighbors.
 */
size_t region_query_manhattan_array_of_structs(const struct Point2D *points,
                                               size_t count,
                                               size_t center_index,
                                               int64_t epsilon,
                                               uint8_t *neighbors) {
  size_t found_count = 0;
  int64_t center_x = points[center_index].x;
  int64_t center_y = points[center_index].y;

  for (size_t i = 0; i < count; ++i) {
    int64_t delta_x = (int64_t)points[i].x - center_x;
    int64_t delta_y = (int64_t)points[i].y - center_y;
    int64_t distance =
        (delta_x < 0 ? -delta_x : delta_x) + (delta_y < 0 ? -delta_y : delta_y);

    if (distance <= epsilon) {
      neighbors[found_count++] = (uint8_t)i;
    }
  }

  return found_count;
}

/*
 * Collects the indices of points within the Chebyshev distance of the center
 * point. Returns the number of neighbors written to neighbors.
 */
size_t region_query_chebyshev(const struct Point2D *points, size_t count,
                              size_t center_index, int64_t epsilon,
                              uint8_t *neighbors) {
  size_t found_count = 0;
  int64_t center_x = points[center_index].x;
  int64_t center_y = points[center_index].y;

  for (size_t i = 0; i < count; ++i) {
    int64_t delta_x = (int64_t)points[i].x - center_x;
    int64_t delta_y = (int64_t)points[i].y - center_y;
    int64_t absolute_delta_x = delta_x < 0 ? -delta_x : delta_x;
    int64_t absolute_delta_y = delta_y < 0 ? -delta_y : delta_y;

    if ((absolute_delta_x > absolute_delta_y ? absolute_delta_x
                                             : absolute_delta_y) <= epsilon) {
      neighbors[found_count++] = (uint8_t)i;
    }
  }

  return found_count;
}

/*
 * Collects the indices of points within the Euclidean radius, reading separate
 * x and y arrays. Returns the number of neighbors written to neighbors.
 */
size_t region_query_euclidean_structure_of_arrays(
    const int32_t *x_coordinates, const int32_t *y_coordinates, size_t count,
    size_t center_index, int64_t epsilon_squared, uint8_t *neighbors) {
  size_t found_count = 0;
  int64_t center_x = x_coordinates[center_index];
  int64_t center_y = y_coordinates[center_index];

  for (size_t i = 0; i < count; ++i) {
    int64_t delta_x = (int64_t)x_coordinates[i] - center_x;
    int64_t delta_y = (int64_t)y_coordinates[i] - center_y;

    if (delta_x * delta_x + delta_y * delta_y <= epsilon_squared) {
      neighbors[found_count++] = (uint8_t)i;
    }
  }

  return found_count;
}

/*
 * Builds one neighbor bitset per point, using the squared Euclidean radius.
 * Returns the total number of neighbor pairs, counting each point's own bit.
 */
size_t build_adjacency_bitsets(const struct Point2D *points, size_t count,
                               int64_t epsilon_squared,
                               uint64_t *adjacency_bitsets) {
  size_t edge_count = 0;

  for (size_t i = 0; i < count; ++i) {
    uint64_t neighbor_mask = 0;

    for (size_t j = 0; j < count; ++j) {
      int64_t delta_x = (int64_t)points[i].x - (int64_t)points[j].x;
      int64_t delta_y = (int64_t)points[i].y - (int64_t)points[j].y;

      if (delta_x * delta_x + delta_y * delta_y <= epsilon_squared) {
        neighbor_mask |= (uint64_t)1u << j;
      }
    }

    adjacency_bitsets[i] = neighbor_mask;
    edge_count += count_set_bits(neighbor_mask);
  }

  return edge_count;
}

/*
 * Expands a cluster from the start point using a breadth-first queue.
 * Returns the number of points assigned to the cluster.
 */
size_t expand_cluster_bfs(const struct Point2D *points, size_t count,
                          size_t start_index, int64_t epsilon_squared,
                          size_t min_points, int8_t *labels,
                          int8_t cluster_id) {
  uint8_t queue[POINT_COUNT];
  uint8_t neighbors[POINT_COUNT];
  size_t head = 0;
  size_t tail = 0;
  size_t cluster_size = 1;

  labels[start_index] = cluster_id;
  queue[tail++] = (uint8_t)start_index;

  while (head < tail) {
    size_t current_index = queue[head++];
    size_t neighbor_count = region_query_euclidean_array_of_structs(
        points, count, current_index, epsilon_squared, neighbors);

    if (neighbor_count < min_points) {
      continue;
    }

    for (size_t j = 0; j < neighbor_count; ++j) {
      size_t neighbor_index = neighbors[j];

      if (labels[neighbor_index] == UNVISITED_LABEL) {
        labels[neighbor_index] = cluster_id;
        queue[tail++] = (uint8_t)neighbor_index;
        ++cluster_size;
      } else if (labels[neighbor_index] == NOISE_LABEL) {
        labels[neighbor_index] = cluster_id;
        ++cluster_size;
      }
    }
  }

  return cluster_size;
}

/*
 * Expands a cluster from the start point using an explicit stack.
 * Returns the number of points assigned to the cluster.
 */
size_t expand_cluster_stack_dfs(const struct Point2D *points, size_t count,
                                size_t start_index, int64_t epsilon,
                                size_t min_points, int8_t *labels,
                                int8_t cluster_id) {
  uint8_t stack[POINT_COUNT];
  uint8_t neighbors[POINT_COUNT];
  size_t stack_top = 0;
  size_t cluster_size = 1;

  labels[start_index] = cluster_id;
  stack[stack_top++] = (uint8_t)start_index;

  while (stack_top > 0) {
    size_t current_index = stack[--stack_top];
    size_t neighbor_count = region_query_manhattan_array_of_structs(
        points, count, current_index, epsilon, neighbors);

    if (neighbor_count < min_points) {
      continue;
    }

    for (size_t j = 0; j < neighbor_count; ++j) {
      size_t neighbor_index = neighbors[j];

      if (labels[neighbor_index] == UNVISITED_LABEL) {
        labels[neighbor_index] = cluster_id;
        stack[stack_top++] = (uint8_t)neighbor_index;
        ++cluster_size;
      } else if (labels[neighbor_index] == NOISE_LABEL) {
        labels[neighbor_index] = cluster_id;
        ++cluster_size;
      }
    }
  }

  return cluster_size;
}

/*
 * Expands a cluster from the current point by recursing into each unvisited
 * neighbor. Returns the number of points assigned to the cluster.
 */
size_t expand_cluster_recursive_dfs(const struct Point2D *points, size_t count,
                                    size_t current_index, int64_t epsilon,
                                    size_t min_points, int8_t *labels,
                                    int8_t cluster_id) {
  uint8_t neighbors[POINT_COUNT];
  size_t cluster_size = 1;

  labels[current_index] = cluster_id;

  size_t neighbor_count =
      region_query_chebyshev(points, count, current_index, epsilon, neighbors);

  if (neighbor_count < min_points) {
    return cluster_size;
  }

  for (size_t j = 0; j < neighbor_count; ++j) {
    size_t neighbor_index = neighbors[j];

    if (labels[neighbor_index] == UNVISITED_LABEL) {
      cluster_size +=
          expand_cluster_recursive_dfs(points, count, neighbor_index, epsilon,
                                       min_points, labels, cluster_id);
    } else if (labels[neighbor_index] == NOISE_LABEL) {
      labels[neighbor_index] = cluster_id;
      ++cluster_size;
    }
  }

  return cluster_size;
}

/*
 * Expands a cluster from the start point by moving whole frontier bitsets at
 * once. Returns the number of points assigned to the cluster.
 */
size_t expand_cluster_bitset(const uint64_t *adjacency_bitsets, size_t count,
                             size_t start_index, size_t min_points,
                             int8_t *labels, int8_t cluster_id) {
  uint64_t frontier = (uint64_t)1u << start_index;
  uint64_t visited = frontier;
  size_t cluster_size = 1;

  labels[start_index] = cluster_id;

  while (frontier != 0u) {
    uint64_t next_frontier = 0;

    for (size_t i = 0; i < count; ++i) {
      if ((frontier & ((uint64_t)1u << i)) == 0u) {
        continue;
      }

      if (count_set_bits(adjacency_bitsets[i]) < min_points) {
        continue;
      }

      uint64_t fresh_mask = adjacency_bitsets[i] & ~visited;

      next_frontier |= fresh_mask;
      visited |= fresh_mask;
    }

    for (size_t j = 0; j < count; ++j) {
      if (next_frontier & ((uint64_t)1u << j)) {
        if (labels[j] <= NOISE_LABEL) {
          labels[j] = cluster_id;
          ++cluster_size;
        }
      }
    }

    frontier = next_frontier;
  }

  return cluster_size;
}

/*
 * Finds the root of a node and points every node on the path directly at it.
 * Returns the root index.
 */
uint8_t find_root_with_path_compression(struct DisjointSet *disjoint_set,
                                        uint8_t node) {
  if (disjoint_set->parent[node] != node) {
    disjoint_set->parent[node] = find_root_with_path_compression(
        disjoint_set, disjoint_set->parent[node]);
  }

  return disjoint_set->parent[node];
}

/*
 * Clusters core points by merging adjacent core points with a disjoint set.
 * Returns the number of clusters found and writes each core point's cluster id
 * to labels.
 */
size_t dbscan_union_find(const uint64_t *adjacency_bitsets, size_t count,
                         size_t min_points, int8_t *labels) {
  struct DisjointSet disjoint_set;
  uint8_t is_core[POINT_COUNT];

  for (size_t i = 0; i < count; ++i) {
    disjoint_set.parent[i] = (uint8_t)i;
    disjoint_set.rank[i] = 0;
    is_core[i] = (uint8_t)(count_set_bits(adjacency_bitsets[i]) >= min_points);
    labels[i] = 0;
  }

  for (size_t i = 0; i < count; ++i) {
    if (!is_core[i]) {
      continue;
    }

    for (size_t j = i + 1; j < count; ++j) {
      if (!is_core[j] || (adjacency_bitsets[i] & ((uint64_t)1u << j)) == 0u) {
        continue;
      }

      uint8_t root_i =
          find_root_with_path_compression(&disjoint_set, (uint8_t)i);
      uint8_t root_j =
          find_root_with_path_compression(&disjoint_set, (uint8_t)j);

      if (root_i == root_j) {
        continue;
      }

      // Union by rank keeps the trees shallow.
      if (disjoint_set.rank[root_i] < disjoint_set.rank[root_j]) {
        disjoint_set.parent[root_i] = root_j;
      } else if (disjoint_set.rank[root_i] > disjoint_set.rank[root_j]) {
        disjoint_set.parent[root_j] = root_i;
      } else {
        disjoint_set.parent[root_j] = root_i;
        ++disjoint_set.rank[root_i];
      }
    }
  }

  int8_t root_to_cluster_id[POINT_COUNT] = {0};
  size_t cluster_count = 0;

  for (size_t i = 0; i < count; ++i) {
    if (!is_core[i]) {
      continue;
    }

    uint8_t root = find_root_with_path_compression(&disjoint_set, (uint8_t)i);

    if (root_to_cluster_id[root] == 0) {
      root_to_cluster_id[root] = (int8_t)(++cluster_count);
    }

    labels[i] = root_to_cluster_id[root];
  }

  return cluster_count;
}

/*
 * Finds the cluster with the most points and writes the integer center of those
 * points to center. Ties go to the lower cluster id. Returns the winning
 * cluster id, or 0 when no point belongs to a cluster; point_count must not
 * exceed POINT_COUNT.
 */
int8_t find_densest_cluster_center(const struct Point2D *points,
                                   const int8_t *labels, size_t point_count,
                                   struct Point2D *center) {
  size_t member_counts[POINT_COUNT + 1] = {0};
  int64_t sum_x[POINT_COUNT + 1] = {0};
  int64_t sum_y[POINT_COUNT + 1] = {0};

  center->x = 0;
  center->y = 0;

  if (point_count > POINT_COUNT) {
    return 0;
  }

  for (size_t i = 0; i < point_count; ++i) {
    // Label 0 marks noise, and labels above POINT_COUNT cannot be indexed.
    if (labels[i] <= 0 || labels[i] > POINT_COUNT) {
      continue;
    }

    size_t cluster_index = (size_t)labels[i];

    ++member_counts[cluster_index];
    sum_x[cluster_index] += points[i].x;
    sum_y[cluster_index] += points[i].y;
  }

  size_t best_cluster_index = 0;
  size_t best_member_count = 0;

  for (size_t cluster_index = 1; cluster_index <= POINT_COUNT;
       ++cluster_index) {
    if (member_counts[cluster_index] > best_member_count) {
      best_member_count = member_counts[cluster_index];
      best_cluster_index = cluster_index;
    }
  }

  if (best_member_count == 0) {
    return 0;
  }

  center->x = (int32_t)(sum_x[best_cluster_index] / (int64_t)best_member_count);
  center->y = (int32_t)(sum_y[best_cluster_index] / (int64_t)best_member_count);

  return (int8_t)best_cluster_index;
}

/*
 * Runs every DBSCAN variant on the same generated points and folds the results
 * into an exit code. Returns an exit code from 0 to 128, with 1 added when
 * argv[0] starts with a zero byte.
 */
int main(int argc, char **argv) {
  struct Point2D points[POINT_COUNT];
  int32_t x_coordinates[POINT_COUNT];
  int32_t y_coordinates[POINT_COUNT];
  uint64_t adjacency_bitsets[POINT_COUNT];
  int8_t labels_bfs[POINT_COUNT];
  int8_t labels_stack_dfs[POINT_COUNT];
  int8_t labels_recursive_dfs[POINT_COUNT];
  int8_t labels_bitset[POINT_COUNT];
  int8_t labels_union_find[POINT_COUNT];
  uint8_t neighbor_probe[POINT_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    int32_t point_x = (int32_t)((i % GRID_COLUMN_COUNT) * GRID_COLUMN_SPACING) -
                      GRID_COLUMN_SPACING +
                      (int32_t)((seed >> 16) & JITTER_MASK) - JITTER_OFFSET;

    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    int32_t point_y = (int32_t)((i / GRID_ROW_LENGTH) * GRID_ROW_SPACING) -
                      GRID_ROW_SPACING + (int32_t)((seed >> 16) & JITTER_MASK) -
                      JITTER_OFFSET;

    points[i].x = point_x;
    points[i].y = point_y;
    x_coordinates[i] = point_x;
    y_coordinates[i] = point_y;
    labels_bfs[i] = UNVISITED_LABEL;
    labels_stack_dfs[i] = UNVISITED_LABEL;
    labels_recursive_dfs[i] = UNVISITED_LABEL;
    labels_bitset[i] = UNVISITED_LABEL;
    labels_union_find[i] = 0;
  }

  size_t edge_count = build_adjacency_bitsets(
      points, POINT_COUNT, EPSILON_SQUARED, adjacency_bitsets);
  uint32_t digest = (uint32_t)edge_count;

  digest = digest * DIGEST_MULTIPLIER +
           (uint32_t)region_query_euclidean_structure_of_arrays(
               x_coordinates, y_coordinates, POINT_COUNT,
               (size_t)argc % POINT_COUNT, EPSILON_SQUARED, neighbor_probe);

  int8_t bfs_cluster_id = 0;
  int8_t stack_cluster_id = 0;
  int8_t recursive_cluster_id = 0;
  int8_t bitset_cluster_id = 0;

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    if (labels_bfs[i] == UNVISITED_LABEL &&
        region_query_euclidean_array_of_structs(points, POINT_COUNT, i,
                                                EPSILON_SQUARED,
                                                neighbor_probe) >= MIN_POINTS) {
      digest = digest * DIGEST_MULTIPLIER +
               (uint32_t)expand_cluster_bfs(points, POINT_COUNT, i,
                                            EPSILON_SQUARED, MIN_POINTS,
                                            labels_bfs, ++bfs_cluster_id);
    }

    if (labels_stack_dfs[i] == UNVISITED_LABEL &&
        region_query_manhattan_array_of_structs(points, POINT_COUNT, i,
                                                EPSILON_MANHATTAN,
                                                neighbor_probe) >= MIN_POINTS) {
      digest = digest * DIGEST_MULTIPLIER +
               (uint32_t)expand_cluster_stack_dfs(
                   points, POINT_COUNT, i, EPSILON_MANHATTAN, MIN_POINTS,
                   labels_stack_dfs, ++stack_cluster_id);
    }

    if (labels_recursive_dfs[i] == UNVISITED_LABEL &&
        region_query_chebyshev(points, POINT_COUNT, i, EPSILON_CHEBYSHEV,
                               neighbor_probe) >= MIN_POINTS) {
      digest = digest * DIGEST_MULTIPLIER +
               (uint32_t)expand_cluster_recursive_dfs(
                   points, POINT_COUNT, i, EPSILON_CHEBYSHEV, MIN_POINTS,
                   labels_recursive_dfs, ++recursive_cluster_id);
    }

    if (labels_bitset[i] == UNVISITED_LABEL &&
        count_set_bits(adjacency_bitsets[i]) >= MIN_POINTS) {
      digest = digest * DIGEST_MULTIPLIER +
               (uint32_t)expand_cluster_bitset(adjacency_bitsets, POINT_COUNT,
                                               i, MIN_POINTS, labels_bitset,
                                               ++bitset_cluster_id);
    }
  }

  digest = digest * DIGEST_MULTIPLIER +
           (uint32_t)dbscan_union_find(adjacency_bitsets, POINT_COUNT,
                                       MIN_POINTS, labels_union_find);

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    digest = digest * DIGEST_MULTIPLIER + (uint32_t)(uint8_t)labels_bfs[i] +
             (uint32_t)(uint8_t)labels_stack_dfs[i] +
             (uint32_t)(uint8_t)labels_recursive_dfs[i] +
             (uint32_t)(uint8_t)labels_bitset[i] +
             (uint32_t)(uint8_t)labels_union_find[i];
  }

  struct Point2D densest_center;
  int8_t densest_cluster_id = find_densest_cluster_center(
      points, labels_union_find, POINT_COUNT, &densest_center);

  digest = digest * DIGEST_MULTIPLIER + (uint32_t)densest_cluster_id +
           (uint32_t)densest_center.x + (uint32_t)densest_center.y;

  return (int)(digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
