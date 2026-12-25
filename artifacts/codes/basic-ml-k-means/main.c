// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define POINT_COUNT 64
#define CLUSTER_COUNT 4
#define MAX_CLUSTER_COUNT 8
#define ITERATION_COUNT 3
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define COORDINATE_MASK 0xffu
#define COORDINATE_OFFSET 128
#define UNASSIGNED_LABEL 0xffu
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

struct Point2D {
  int32_t x;
  int32_t y;
};

/*
 * Returns the squared Euclidean distance between two points.
 * The result is computed in 64-bit integers so it cannot overflow for 32-bit
 * coordinates.
 */
int64_t squared_euclidean_distance(struct Point2D first_point,
                                   struct Point2D second_point) {
  int64_t delta_x = (int64_t)first_point.x - (int64_t)second_point.x;
  int64_t delta_y = (int64_t)first_point.y - (int64_t)second_point.y;

  return delta_x * delta_x + delta_y * delta_y;
}

/*
 * Returns the Manhattan distance between two points, using bit masks instead of
 * branches. The result is always non-negative.
 */
int64_t manhattan_distance_branchless(struct Point2D first_point,
                                      struct Point2D second_point) {
  int64_t delta_x = (int64_t)first_point.x - (int64_t)second_point.x;
  int64_t delta_y = (int64_t)first_point.y - (int64_t)second_point.y;

  // Each mask is all ones when its delta is negative, so (value ^ mask) - mask
  // negates it.
  uint64_t x_mask = (uint64_t)0 - (uint64_t)(delta_x < 0);
  uint64_t y_mask = (uint64_t)0 - (uint64_t)(delta_y < 0);
  uint64_t absolute_x = ((uint64_t)delta_x ^ x_mask) - x_mask;
  uint64_t absolute_y = ((uint64_t)delta_y ^ y_mask) - y_mask;

  return (int64_t)(absolute_x + absolute_y);
}

/*
 * Returns the Chebyshev distance between two points, the larger of the two
 * absolute differences.
 */
int64_t chebyshev_distance(struct Point2D first_point,
                           struct Point2D second_point) {
  int64_t delta_x = (int64_t)first_point.x - (int64_t)second_point.x;
  int64_t delta_y = (int64_t)first_point.y - (int64_t)second_point.y;
  int64_t absolute_delta_x = delta_x < 0 ? -delta_x : delta_x;
  int64_t absolute_delta_y = delta_y < 0 ? -delta_y : delta_y;

  return absolute_delta_x > absolute_delta_y ? absolute_delta_x
                                             : absolute_delta_y;
}

/*
 * Sets each centroid to an evenly spaced point from the input.
 * Returns nothing; the centroids array is filled in place.
 */
void init_centroids_strided(const struct Point2D *points, size_t count,
                            struct Point2D *centroids, size_t cluster_count) {
  size_t step = count / cluster_count;

  for (size_t cluster_index = 0; cluster_index < cluster_count;
       ++cluster_index) {
    centroids[cluster_index] = points[cluster_index * step];
  }
}

/*
 * Chooses each new centroid as the point farthest from all centroids chosen so
 * far. Returns the sum of the chosen point indices.
 */
size_t init_centroids_farthest(const struct Point2D *points, size_t count,
                               struct Point2D *centroids, size_t cluster_count,
                               size_t first_index) {
  centroids[0] = points[first_index % count];

  size_t chosen_index_sum = first_index % count;

  for (size_t cluster_index = 1; cluster_index < cluster_count;
       ++cluster_index) {
    int64_t best_min_distance = -1;
    size_t best_index = 0;

    for (size_t i = 0; i < count; ++i) {
      int64_t min_distance = INT64_MAX;

      for (size_t j = 0; j < cluster_index; ++j) {
        int64_t distance = squared_euclidean_distance(points[i], centroids[j]);

        if (distance < min_distance) {
          min_distance = distance;
        }
      }

      if (min_distance > best_min_distance) {
        best_min_distance = min_distance;
        best_index = i;
      }
    }

    centroids[cluster_index] = points[best_index];
    chosen_index_sum += best_index;
  }

  return chosen_index_sum;
}

/*
 * Assigns each point to its nearest centroid by squared Euclidean distance.
 * Returns the number of points whose label changed.
 */
size_t assign_points_to_nearest_centroid(const struct Point2D *points,
                                         size_t count,
                                         const struct Point2D *centroids,
                                         size_t cluster_count,
                                         uint8_t *labels) {
  size_t changed_count = 0;

  for (size_t i = 0; i < count; ++i) {
    int64_t best_distance = INT64_MAX;
    uint8_t best_cluster_id = 0;

    for (size_t cluster_index = 0; cluster_index < cluster_count;
         ++cluster_index) {
      int64_t distance =
          squared_euclidean_distance(points[i], centroids[cluster_index]);

      if (distance < best_distance) {
        best_distance = distance;
        best_cluster_id = (uint8_t)cluster_index;
      }
    }

    if (labels[i] != best_cluster_id) {
      labels[i] = best_cluster_id;
      ++changed_count;
    }
  }

  return changed_count;
}

/*
 * Assigns each point to its nearest centroid by Manhattan distance, reading
 * separate x and y arrays. Returns the number of points whose label changed.
 */
size_t assign_nearest_centroid_manhattan_structure_of_arrays(
    const int32_t *x_coordinates, const int32_t *y_coordinates, size_t count,
    const int32_t *centroid_x_coordinates,
    const int32_t *centroid_y_coordinates, size_t cluster_count,
    uint8_t *labels) {
  size_t changed_count = 0;

  for (size_t i = 0; i < count; ++i) {
    int64_t best_distance = INT64_MAX;
    uint8_t best_cluster_id = 0;

    for (size_t cluster_index = 0; cluster_index < cluster_count;
         ++cluster_index) {
      int64_t delta_x = (int64_t)x_coordinates[i] -
                        (int64_t)centroid_x_coordinates[cluster_index];
      int64_t delta_y = (int64_t)y_coordinates[i] -
                        (int64_t)centroid_y_coordinates[cluster_index];
      int64_t distance = (delta_x < 0 ? -delta_x : delta_x) +
                         (delta_y < 0 ? -delta_y : delta_y);

      if (distance < best_distance) {
        best_distance = distance;
        best_cluster_id = (uint8_t)cluster_index;
      }
    }

    changed_count += (size_t)(labels[i] != best_cluster_id);
    labels[i] = best_cluster_id;
  }

  return changed_count;
}

/*
 * Assigns each point to its nearest centroid, using the branch-free Manhattan
 * distance. Returns the number of points whose label changed.
 */
size_t assign_nearest_centroid_branchless(const struct Point2D *points,
                                          size_t count,
                                          const struct Point2D *centroids,
                                          size_t cluster_count,
                                          uint8_t *labels) {
  size_t changed_count = 0;

  for (size_t i = 0; i < count; ++i) {
    int64_t best_distance = squared_euclidean_distance(points[i], centroids[0]);
    uint8_t best_cluster_id = 0;

    for (size_t cluster_index = 1; cluster_index < cluster_count;
         ++cluster_index) {
      int64_t distance =
          squared_euclidean_distance(points[i], centroids[cluster_index]);
      int is_closer = distance < best_distance;

      best_distance = is_closer ? distance : best_distance;
      best_cluster_id = is_closer ? (uint8_t)cluster_index : best_cluster_id;
    }

    changed_count += (size_t)(labels[i] != best_cluster_id);
    labels[i] = best_cluster_id;
  }

  return changed_count;
}

/*
 * Assigns each point to its nearest centroid, walking the points and centroids
 * with pointers. Returns the number of points whose label changed.
 */
size_t assign_nearest_centroid_pointer_walk(const struct Point2D *points,
                                            size_t count,
                                            const struct Point2D *centroids,
                                            size_t cluster_count,
                                            uint8_t *labels) {
  size_t changed_count = 0;
  const struct Point2D *point_pointer = points;
  const struct Point2D *end_pointer = points + count;
  uint8_t *label_pointer = labels;

  while (point_pointer != end_pointer) {
    int64_t best_distance = INT64_MAX;
    uint8_t best_cluster_id = 0;
    const struct Point2D *centroid_pointer = centroids;

    for (size_t cluster_index = 0; cluster_index < cluster_count;
         ++cluster_index, ++centroid_pointer) {
      int64_t distance =
          squared_euclidean_distance(*point_pointer, *centroid_pointer);

      if (distance < best_distance) {
        best_distance = distance;
        best_cluster_id = (uint8_t)cluster_index;
      }
    }

    changed_count += (size_t)(*label_pointer != best_cluster_id);
    *label_pointer++ = best_cluster_id;
    ++point_pointer;
  }

  return changed_count;
}

/*
 * Assigns each point to its nearest centroid, skipping the search when the
 * Elkan bound proves it unnecessary. Returns the number of points skipped by
 * the bound.
 */
size_t assign_nearest_centroid_elkan_bounded(
    const struct Point2D *points, size_t count, const struct Point2D *centroids,
    size_t cluster_count, uint8_t *labels, int64_t *upper_bounds) {
  int64_t half_min_distances[MAX_CLUSTER_COUNT];

  for (size_t cluster_index = 0; cluster_index < cluster_count;
       ++cluster_index) {
    int64_t nearest_distance = INT64_MAX;

    for (size_t other_index = 0; other_index < cluster_count; ++other_index) {
      if (other_index == cluster_index) {
        continue;
      }

      int64_t distance = manhattan_distance_branchless(centroids[cluster_index],
                                                       centroids[other_index]);

      if (distance < nearest_distance) {
        nearest_distance = distance;
      }
    }

    half_min_distances[cluster_index] = nearest_distance / 2;
  }

  size_t skipped_count = 0;

  for (size_t i = 0; i < count; ++i) {
    uint8_t current_cluster_id = labels[i] < cluster_count ? labels[i] : 0;
    int64_t current_distance =
        manhattan_distance_branchless(points[i], centroids[current_cluster_id]);

    upper_bounds[i] = current_distance;

    // The point cannot move to a closer centroid if it is within half the
    // nearest centroid gap.
    if (current_distance <= half_min_distances[current_cluster_id]) {
      ++skipped_count;
      continue;
    }

    uint8_t best_cluster_id = current_cluster_id;
    int64_t best_distance = current_distance;

    for (size_t cluster_index = 0; cluster_index < cluster_count;
         ++cluster_index) {
      int64_t distance =
          manhattan_distance_branchless(points[i], centroids[cluster_index]);

      if (distance < best_distance) {
        best_distance = distance;
        best_cluster_id = (uint8_t)cluster_index;
      }
    }

    labels[i] = best_cluster_id;
    upper_bounds[i] = best_distance;
  }

  return skipped_count;
}

/*
 * Moves each centroid to the mean of its assigned points, truncating toward
 * zero. Returns the number of centroids whose coordinates changed.
 */
size_t update_centroids_batch(const struct Point2D *points, size_t count,
                              const uint8_t *labels, struct Point2D *centroids,
                              size_t cluster_count) {
  int64_t sum_x[MAX_CLUSTER_COUNT] = {0};
  int64_t sum_y[MAX_CLUSTER_COUNT] = {0};
  size_t counts[MAX_CLUSTER_COUNT] = {0};

  for (size_t i = 0; i < count; ++i) {
    size_t cluster_index = labels[i];

    sum_x[cluster_index] += points[i].x;
    sum_y[cluster_index] += points[i].y;
    ++counts[cluster_index];
  }

  size_t moved_count = 0;

  for (size_t cluster_index = 0; cluster_index < cluster_count;
       ++cluster_index) {
    if (counts[cluster_index] == 0) {
      continue;
    }

    int32_t new_x =
        (int32_t)(sum_x[cluster_index] / (int64_t)counts[cluster_index]);
    int32_t new_y =
        (int32_t)(sum_y[cluster_index] / (int64_t)counts[cluster_index]);

    moved_count += (size_t)(new_x != centroids[cluster_index].x ||
                            new_y != centroids[cluster_index].y);
    centroids[cluster_index].x = new_x;
    centroids[cluster_index].y = new_y;
  }

  return moved_count;
}

/*
 * Adds one point to its nearest centroid and moves that centroid to the new
 * mean. Returns the index of the centroid that received the point.
 */
size_t update_centroid_online(struct Point2D point, struct Point2D *centroids,
                              int64_t *sum_x, int64_t *sum_y, size_t *counts,
                              size_t cluster_count) {
  int64_t best_distance = INT64_MAX;
  size_t best_cluster = 0;

  for (size_t cluster_index = 0; cluster_index < cluster_count;
       ++cluster_index) {
    int64_t distance =
        squared_euclidean_distance(point, centroids[cluster_index]);

    if (distance < best_distance) {
      best_distance = distance;
      best_cluster = cluster_index;
    }
  }

  sum_x[best_cluster] += point.x;
  sum_y[best_cluster] += point.y;
  ++counts[best_cluster];
  centroids[best_cluster].x =
      (int32_t)(sum_x[best_cluster] / (int64_t)counts[best_cluster]);
  centroids[best_cluster].y =
      (int32_t)(sum_y[best_cluster] / (int64_t)counts[best_cluster]);

  return best_cluster;
}

/*
 * Runs every k-means variant on the same generated points and folds the results
 * into an exit code. Returns an exit code from 0 to 128, with 1 added when
 * argv[0] starts with a zero byte.
 */
int main(int argc, char **argv) {
  struct Point2D points[POINT_COUNT];
  int32_t x_coordinates[POINT_COUNT];
  int32_t y_coordinates[POINT_COUNT];
  struct Point2D centroids_array_of_structs[CLUSTER_COUNT];
  struct Point2D centroids_farthest[CLUSTER_COUNT];
  struct Point2D centroids_branchless[CLUSTER_COUNT];
  struct Point2D centroids_pointer_walk[CLUSTER_COUNT];
  struct Point2D centroids_online[CLUSTER_COUNT];
  int32_t centroid_x_coordinates[CLUSTER_COUNT];
  int32_t centroid_y_coordinates[CLUSTER_COUNT];
  uint8_t labels_array_of_structs[POINT_COUNT];
  uint8_t labels_structure_of_arrays[POINT_COUNT];
  uint8_t labels_branchless[POINT_COUNT];
  uint8_t labels_pointer_walk[POINT_COUNT];
  uint8_t labels_elkan[POINT_COUNT];
  int64_t upper_bounds[POINT_COUNT];
  int64_t sum_x[CLUSTER_COUNT] = {0};
  int64_t sum_y[CLUSTER_COUNT] = {0};
  size_t counts[CLUSTER_COUNT] = {0};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    int32_t point_x =
        (int32_t)((seed >> 16) & COORDINATE_MASK) - COORDINATE_OFFSET;

    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    int32_t point_y =
        (int32_t)((seed >> 16) & COORDINATE_MASK) - COORDINATE_OFFSET;

    points[i].x = point_x;
    points[i].y = point_y;
    x_coordinates[i] = point_x;
    y_coordinates[i] = point_y;
    labels_array_of_structs[i] = UNASSIGNED_LABEL;
    labels_structure_of_arrays[i] = UNASSIGNED_LABEL;
    labels_branchless[i] = UNASSIGNED_LABEL;
    labels_pointer_walk[i] = UNASSIGNED_LABEL;
    labels_elkan[i] = 0;
    upper_bounds[i] = 0;
  }

  init_centroids_strided(points, POINT_COUNT, centroids_array_of_structs,
                         CLUSTER_COUNT);

  size_t farthest_index_sum = init_centroids_farthest(
      points, POINT_COUNT, centroids_farthest, CLUSTER_COUNT, (size_t)argc);

  for (size_t cluster_index = 0; cluster_index < CLUSTER_COUNT;
       ++cluster_index) {
    centroids_branchless[cluster_index] = centroids_farthest[cluster_index];
    centroids_pointer_walk[cluster_index] =
        centroids_array_of_structs[cluster_index];
    centroids_online[cluster_index] = centroids_farthest[cluster_index];
    centroid_x_coordinates[cluster_index] =
        centroids_array_of_structs[cluster_index].x;
    centroid_y_coordinates[cluster_index] =
        centroids_array_of_structs[cluster_index].y;
    sum_x[cluster_index] = centroids_online[cluster_index].x;
    sum_y[cluster_index] = centroids_online[cluster_index].y;
    counts[cluster_index] = 1;
  }

  uint64_t digest = (uint64_t)farthest_index_sum;

  digest = digest * DIGEST_MULTIPLIER +
           (uint64_t)chebyshev_distance(points[0], points[17]);
  digest = digest * DIGEST_MULTIPLIER +
           (uint64_t)manhattan_distance_branchless(points[1], points[23]);

  for (size_t iteration = 0; iteration < ITERATION_COUNT; ++iteration) {
    digest = digest * DIGEST_MULTIPLIER +
             assign_points_to_nearest_centroid(
                 points, POINT_COUNT, centroids_array_of_structs, CLUSTER_COUNT,
                 labels_array_of_structs);
    digest =
        digest * DIGEST_MULTIPLIER +
        update_centroids_batch(points, POINT_COUNT, labels_array_of_structs,
                               centroids_array_of_structs, CLUSTER_COUNT);
    digest =
        digest * DIGEST_MULTIPLIER +
        assign_nearest_centroid_manhattan_structure_of_arrays(
            x_coordinates, y_coordinates, POINT_COUNT, centroid_x_coordinates,
            centroid_y_coordinates, CLUSTER_COUNT, labels_structure_of_arrays);
    digest = digest * DIGEST_MULTIPLIER + assign_nearest_centroid_branchless(
                                              points, POINT_COUNT,
                                              centroids_branchless,
                                              CLUSTER_COUNT, labels_branchless);
    digest = digest * DIGEST_MULTIPLIER +
             assign_nearest_centroid_pointer_walk(
                 points, POINT_COUNT, centroids_pointer_walk, CLUSTER_COUNT,
                 labels_pointer_walk);
    digest = digest * DIGEST_MULTIPLIER + assign_nearest_centroid_elkan_bounded(
                                              points, POINT_COUNT,
                                              centroids_farthest, CLUSTER_COUNT,
                                              labels_elkan, upper_bounds);
  }

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    digest = digest * DIGEST_MULTIPLIER +
             update_centroid_online(points[i], centroids_online, sum_x, sum_y,
                                    counts, CLUSTER_COUNT);
    digest = digest * DIGEST_MULTIPLIER + labels_array_of_structs[i] +
             labels_structure_of_arrays[i] + labels_branchless[i] +
             labels_pointer_walk[i] + labels_elkan[i];
  }

  for (size_t cluster_index = 0; cluster_index < CLUSTER_COUNT;
       ++cluster_index) {
    digest = digest * DIGEST_MULTIPLIER +
             (uint32_t)centroids_array_of_structs[cluster_index].x +
             (uint32_t)centroids_online[cluster_index].y;
  }

  return (int)(digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
