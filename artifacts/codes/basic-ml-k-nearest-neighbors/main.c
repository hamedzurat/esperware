// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define TRAIN_COUNT 48
#define DIMENSION 4
#define MAX_NEIGHBOR_COUNT 7
#define NEIGHBOR_COUNT 5
#define CLASS_COUNT 4
#define LABEL_MASK 0x3u
#define VALUE_MASK 0x7fu
#define VALUE_OFFSET 64
#define LABEL_BIAS 128
#define LABEL_DIVISOR 64
#define WEIGHT_SCALE 1000000u
#define Q12_SCALE 4096
#define PROBE_COUNT 4
#define PROBE_STEP 7
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

struct Neighbor {
  int64_t distance;
  uint8_t label;
};

/*
 * Returns the squared Euclidean distance between two vectors, walking them with
 * pointers. Returns the sum of squared differences.
 */
int64_t squared_euclidean_distance_pointer(const int32_t *first_pointer,
                                           const int32_t *second_pointer,
                                           size_t dimension_count) {
  int64_t sum = 0;
  const int32_t *end_pointer = first_pointer + dimension_count;

  while (first_pointer != end_pointer) {
    int64_t difference = (int64_t)*first_pointer++ - (int64_t)*second_pointer++;

    sum += difference * difference;
  }

  return sum;
}

/*
 * Returns the squared Euclidean distance between two 4-dimensional vectors,
 * with the loop unrolled.
 */
int64_t squared_euclidean_distance_unrolled_four(const int32_t *first_vector,
                                                 const int32_t *second_vector) {
  int64_t first_difference =
      (int64_t)first_vector[0] - (int64_t)second_vector[0];
  int64_t second_difference =
      (int64_t)first_vector[1] - (int64_t)second_vector[1];
  int64_t third_difference =
      (int64_t)first_vector[2] - (int64_t)second_vector[2];
  int64_t fourth_difference =
      (int64_t)first_vector[3] - (int64_t)second_vector[3];

  return first_difference * first_difference +
         second_difference * second_difference +
         third_difference * third_difference +
         fourth_difference * fourth_difference;
}

/*
 * Returns the Manhattan distance between two vectors, reading them by index.
 * Returns the sum of absolute differences.
 */
int64_t manhattan_distance_indexed(const int32_t *first_vector,
                                   const int32_t *second_vector,
                                   size_t dimension_count) {
  int64_t sum = 0;

  for (size_t dimension_index = 0; dimension_index < dimension_count;
       ++dimension_index) {
    int64_t difference = (int64_t)first_vector[dimension_index] -
                         (int64_t)second_vector[dimension_index];

    sum += difference < 0 ? -difference : difference;
  }

  return sum;
}

/*
 * Returns the Chebyshev distance between two vectors, the largest absolute
 * difference.
 */
int64_t chebyshev_distance(const int32_t *first_vector,
                           const int32_t *second_vector,
                           size_t dimension_count) {
  int64_t best = 0;

  for (size_t dimension_index = 0; dimension_index < dimension_count;
       ++dimension_index) {
    int64_t difference = (int64_t)first_vector[dimension_index] -
                         (int64_t)second_vector[dimension_index];
    int64_t absolute_difference = difference < 0 ? -difference : difference;

    best = absolute_difference > best ? absolute_difference : best;
  }

  return best;
}

/*
 * Returns the negated cosine similarity of two vectors in Q12 fixed point.
 * Returns a value that is more negative for more similar vectors.
 */
int64_t negative_cosine_distance_q12(const int32_t *first_vector,
                                     const int32_t *second_vector,
                                     size_t dimension_count) {
  int64_t dot_product = 0;
  int64_t norm_a_squared = 0;
  int64_t norm_b_squared = 0;

  for (size_t dimension_index = 0; dimension_index < dimension_count;
       ++dimension_index) {
    dot_product += (int64_t)first_vector[dimension_index] *
                   (int64_t)second_vector[dimension_index];
    norm_a_squared += (int64_t)first_vector[dimension_index] *
                      (int64_t)first_vector[dimension_index];
    norm_b_squared += (int64_t)second_vector[dimension_index] *
                      (int64_t)second_vector[dimension_index];
  }

  int64_t denominator = norm_a_squared * norm_b_squared + 1;
  int64_t absolute_dot_product = dot_product < 0 ? -dot_product : dot_product;
  int64_t scaled_square =
      absolute_dot_product * absolute_dot_product * Q12_SCALE;

  return dot_product >= 0 ? -(scaled_square / denominator)
                          : (scaled_square / denominator);
}

/*
 * Restores the max-heap property below root by swapping with the larger child.
 * Returns nothing; the heap is updated in place.
 */
void max_heap_sift_down(struct Neighbor *heap, size_t size, size_t root) {
  while (root * 2 + 1 < size) {
    size_t child = root * 2 + 1;

    if (child + 1 < size && heap[child + 1].distance > heap[child].distance) {
      ++child;
    }

    if (heap[root].distance >= heap[child].distance) {
      break;
    }

    struct Neighbor swap_neighbor = heap[root];

    heap[root] = heap[child];
    heap[child] = swap_neighbor;
    root = child;
  }
}

/*
 * Predicts a label by keeping the k nearest neighbors in a sorted insertion
 * list. Returns the label with the most votes among the kept neighbors.
 */
uint8_t knn_predict_with_insertion_sort(const int32_t *train_features,
                                        const uint8_t *train_labels,
                                        size_t train_count,
                                        size_t dimension_count,
                                        const int32_t *query,
                                        size_t neighbor_count) {
  struct Neighbor best_neighbors[MAX_NEIGHBOR_COUNT];

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    best_neighbors[neighbor_index].distance = INT64_MAX;
    best_neighbors[neighbor_index].label = 0;
  }

  for (size_t i = 0; i < train_count; ++i) {
    int64_t distance = squared_euclidean_distance_pointer(
        train_features + i * dimension_count, query, dimension_count);

    if (distance >= best_neighbors[neighbor_count - 1].distance) {
      continue;
    }

    size_t insert_position = neighbor_count - 1;

    while (insert_position > 0 &&
           distance < best_neighbors[insert_position - 1].distance) {
      best_neighbors[insert_position] = best_neighbors[insert_position - 1];
      --insert_position;
    }

    best_neighbors[insert_position].distance = distance;
    best_neighbors[insert_position].label = train_labels[i];
  }

  uint32_t vote_counts[CLASS_COUNT] = {0};

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    ++vote_counts[best_neighbors[neighbor_index].label & LABEL_MASK];
  }

  uint8_t winning_label = 0;

  for (uint8_t label_index = 1; label_index < CLASS_COUNT; ++label_index) {
    if (vote_counts[label_index] > vote_counts[winning_label]) {
      winning_label = label_index;
    }
  }

  return winning_label;
}

/*
 * Predicts a label by keeping the k nearest neighbors, replacing the current
 * worst one when beaten. Returns the label with the most votes among the kept
 * neighbors.
 */
uint8_t knn_predict_with_worst_replacement(const int32_t *train_features,
                                           const uint8_t *train_labels,
                                           size_t train_count,
                                           size_t dimension_count,
                                           const int32_t *query,
                                           size_t neighbor_count) {
  struct Neighbor best_neighbors[MAX_NEIGHBOR_COUNT];

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    best_neighbors[neighbor_index].distance = INT64_MAX;
    best_neighbors[neighbor_index].label = 0;
  }

  for (size_t i = 0; i < train_count; ++i) {
    int64_t distance = manhattan_distance_indexed(
        train_features + i * dimension_count, query, dimension_count);
    size_t worst_index = 0;

    for (size_t neighbor_index = 1; neighbor_index < neighbor_count;
         ++neighbor_index) {
      if (best_neighbors[neighbor_index].distance >
          best_neighbors[worst_index].distance) {
        worst_index = neighbor_index;
      }
    }

    if (distance < best_neighbors[worst_index].distance) {
      best_neighbors[worst_index].distance = distance;
      best_neighbors[worst_index].label = train_labels[i];
    }
  }

  uint32_t vote_counts[CLASS_COUNT] = {0};

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    ++vote_counts[best_neighbors[neighbor_index].label & LABEL_MASK];
  }

  uint8_t winning_label = 0;

  for (uint8_t label_index = 1; label_index < CLASS_COUNT; ++label_index) {
    if (vote_counts[label_index] > vote_counts[winning_label]) {
      winning_label = label_index;
    }
  }

  return winning_label;
}

/*
 * Predicts a label by keeping the k nearest neighbors in a max-heap keyed by
 * Chebyshev distance. Returns the label with the most votes among the kept
 * neighbors.
 */
uint8_t knn_predict_with_max_heap(const int32_t *train_features,
                                  const uint8_t *train_labels,
                                  size_t train_count, size_t dimension_count,
                                  const int32_t *query, size_t neighbor_count) {
  struct Neighbor heap[MAX_NEIGHBOR_COUNT];

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    heap[neighbor_index].distance =
        chebyshev_distance(train_features + neighbor_index * dimension_count,
                           query, dimension_count);
    heap[neighbor_index].label = train_labels[neighbor_index];
  }

  for (size_t neighbor_index = neighbor_count / 2; neighbor_index > 0;
       --neighbor_index) {
    max_heap_sift_down(heap, neighbor_count, neighbor_index - 1);
  }

  for (size_t i = neighbor_count; i < train_count; ++i) {
    int64_t distance = chebyshev_distance(train_features + i * dimension_count,
                                          query, dimension_count);

    if (distance < heap[0].distance) {
      heap[0].distance = distance;
      heap[0].label = train_labels[i];
      max_heap_sift_down(heap, neighbor_count, 0);
    }
  }

  uint32_t vote_counts[CLASS_COUNT] = {0};

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    ++vote_counts[heap[neighbor_index].label & LABEL_MASK];
  }

  uint8_t winning_label = 0;

  for (uint8_t label_index = 1; label_index < CLASS_COUNT; ++label_index) {
    if (vote_counts[label_index] > vote_counts[winning_label]) {
      winning_label = label_index;
    }
  }

  return winning_label;
}

/*
 * Predicts a label by sorting all training points by cosine distance and taking
 * the first k. Returns the label with the most votes among the kept neighbors.
 */
uint8_t knn_predict_with_full_sort(const int32_t *train_features,
                                   const uint8_t *train_labels,
                                   size_t train_count, size_t dimension_count,
                                   const int32_t *query,
                                   size_t neighbor_count) {
  struct Neighbor all_neighbors[TRAIN_COUNT];

  for (size_t i = 0; i < train_count; ++i) {
    all_neighbors[i].distance = negative_cosine_distance_q12(
        train_features + i * dimension_count, query, dimension_count);
    all_neighbors[i].label = train_labels[i];
  }

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    size_t minimum_index = neighbor_index;

    for (size_t i = neighbor_index + 1; i < train_count; ++i) {
      if (all_neighbors[i].distance < all_neighbors[minimum_index].distance) {
        minimum_index = i;
      }
    }

    struct Neighbor swap_neighbor = all_neighbors[neighbor_index];

    all_neighbors[neighbor_index] = all_neighbors[minimum_index];
    all_neighbors[minimum_index] = swap_neighbor;
  }

  uint32_t vote_counts[CLASS_COUNT] = {0};

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    ++vote_counts[all_neighbors[neighbor_index].label & LABEL_MASK];
  }

  uint8_t winning_label = 0;

  for (uint8_t label_index = 1; label_index < CLASS_COUNT; ++label_index) {
    if (vote_counts[label_index] > vote_counts[winning_label]) {
      winning_label = label_index;
    }
  }

  return winning_label;
}

/*
 * Predicts a label by weighting each kept neighbor's vote by the inverse of its
 * distance. Returns the label with the largest total weight.
 */
uint8_t knn_predict_with_weighted_votes(const int32_t *train_features,
                                        const uint8_t *train_labels,
                                        size_t train_count,
                                        const int32_t *query,
                                        size_t neighbor_count) {
  struct Neighbor best_neighbors[MAX_NEIGHBOR_COUNT];

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    best_neighbors[neighbor_index].distance = INT64_MAX;
    best_neighbors[neighbor_index].label = 0;
  }

  for (size_t i = 0; i < train_count; ++i) {
    int64_t distance = squared_euclidean_distance_unrolled_four(
        train_features + i * DIMENSION, query);
    size_t insert_position = neighbor_count;

    while (insert_position > 0 &&
           distance < best_neighbors[insert_position - 1].distance) {
      --insert_position;
    }

    if (insert_position == neighbor_count) {
      continue;
    }

    for (size_t shift_index = neighbor_count - 1; shift_index > insert_position;
         --shift_index) {
      best_neighbors[shift_index] = best_neighbors[shift_index - 1];
    }

    best_neighbors[insert_position].distance = distance;
    best_neighbors[insert_position].label = train_labels[i];
  }

  uint64_t vote_weights[CLASS_COUNT] = {0};

  for (size_t neighbor_index = 0; neighbor_index < neighbor_count;
       ++neighbor_index) {
    uint64_t denominator =
        (uint64_t)(best_neighbors[neighbor_index].distance < 0
                       ? 0
                       : best_neighbors[neighbor_index].distance) +
        1u;

    vote_weights[best_neighbors[neighbor_index].label & LABEL_MASK] +=
        WEIGHT_SCALE / denominator;
  }

  uint8_t winning_label = 0;

  for (uint8_t label_index = 1; label_index < CLASS_COUNT; ++label_index) {
    if (vote_weights[label_index] > vote_weights[winning_label]) {
      winning_label = label_index;
    }
  }

  return winning_label;
}

/*
 * Returns the label of the nearest training point, reading the four feature
 * columns as separate arrays. Returns 0 when there are no training points.
 */
uint8_t knn_predict_nearest_structure_of_arrays(
    const int32_t *first_feature_column, const int32_t *second_feature_column,
    const int32_t *third_feature_column, const int32_t *fourth_feature_column,
    const uint8_t *train_labels, size_t train_count, const int32_t *query) {
  int64_t best_distance = INT64_MAX;
  uint8_t best_label = 0;

  for (size_t i = 0; i < train_count; ++i) {
    int64_t first_difference =
        (int64_t)first_feature_column[i] - (int64_t)query[0];
    int64_t second_difference =
        (int64_t)second_feature_column[i] - (int64_t)query[1];
    int64_t third_difference =
        (int64_t)third_feature_column[i] - (int64_t)query[2];
    int64_t fourth_difference =
        (int64_t)fourth_feature_column[i] - (int64_t)query[3];
    int64_t distance = first_difference * first_difference +
                       second_difference * second_difference +
                       third_difference * third_difference +
                       fourth_difference * fourth_difference;
    int is_closer = distance < best_distance;

    best_distance = is_closer ? distance : best_distance;
    best_label = is_closer ? train_labels[i] : best_label;
  }

  return best_label;
}

/*
 * Runs every k-nearest-neighbors variant on the same generated data and folds
 * the results into an exit code. Returns an exit code from 0 to 128, with 1
 * added when argv[0] starts with a zero byte.
 */
int main(int argc, char **argv) {
  int32_t train_features[TRAIN_COUNT * DIMENSION];
  int32_t first_feature_column[TRAIN_COUNT];
  int32_t second_feature_column[TRAIN_COUNT];
  int32_t third_feature_column[TRAIN_COUNT];
  int32_t fourth_feature_column[TRAIN_COUNT];
  uint8_t train_labels[TRAIN_COUNT];
  int32_t query[DIMENSION];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TRAIN_COUNT; ++i) {
    for (size_t dimension_index = 0; dimension_index < DIMENSION;
         ++dimension_index) {
      seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
      train_features[i * DIMENSION + dimension_index] =
          (int32_t)((seed >> 16) & VALUE_MASK) - VALUE_OFFSET;
    }

    first_feature_column[i] = train_features[i * DIMENSION];
    second_feature_column[i] = train_features[i * DIMENSION + 1];
    third_feature_column[i] = train_features[i * DIMENSION + 2];
    fourth_feature_column[i] = train_features[i * DIMENSION + 3];
    train_labels[i] =
        (uint8_t)((train_features[i * DIMENSION] +
                   train_features[i * DIMENSION + 1] + LABEL_BIAS) /
                  LABEL_DIVISOR) &
        LABEL_MASK;
  }

  for (size_t dimension_index = 0; dimension_index < DIMENSION;
       ++dimension_index) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    query[dimension_index] =
        (int32_t)((seed >> 16) & VALUE_MASK) - VALUE_OFFSET;
  }

  uint64_t digest = (uint64_t)squared_euclidean_distance_pointer(
      train_features, query, DIMENSION);

  digest = digest * DIGEST_MULTIPLIER +
           (uint64_t)manhattan_distance_indexed(train_features + DIMENSION,
                                                query, DIMENSION);
  digest = digest * DIGEST_MULTIPLIER +
           (uint64_t)chebyshev_distance(train_features + 2 * DIMENSION, query,
                                        DIMENSION);
  digest = digest * DIGEST_MULTIPLIER +
           (uint64_t)negative_cosine_distance_q12(
               train_features + 3 * DIMENSION, query, DIMENSION);

  for (size_t probe_index = 0; probe_index < PROBE_COUNT; ++probe_index) {
    int32_t probe[DIMENSION];

    for (size_t dimension_index = 0; dimension_index < DIMENSION;
         ++dimension_index) {
      probe[dimension_index] =
          query[dimension_index] + (int32_t)probe_index * PROBE_STEP;
    }

    digest = digest * DIGEST_MULTIPLIER +
             knn_predict_with_insertion_sort(train_features, train_labels,
                                             TRAIN_COUNT, DIMENSION, probe,
                                             NEIGHBOR_COUNT);
    digest = digest * DIGEST_MULTIPLIER +
             knn_predict_with_worst_replacement(train_features, train_labels,
                                                TRAIN_COUNT, DIMENSION, probe,
                                                NEIGHBOR_COUNT);
    digest =
        digest * DIGEST_MULTIPLIER +
        knn_predict_with_max_heap(train_features, train_labels, TRAIN_COUNT,
                                  DIMENSION, probe, NEIGHBOR_COUNT);
    digest =
        digest * DIGEST_MULTIPLIER +
        knn_predict_with_full_sort(train_features, train_labels, TRAIN_COUNT,
                                   DIMENSION, probe, NEIGHBOR_COUNT);
    digest =
        digest * DIGEST_MULTIPLIER +
        knn_predict_with_weighted_votes(train_features, train_labels,
                                        TRAIN_COUNT, probe, NEIGHBOR_COUNT);
    digest =
        digest * DIGEST_MULTIPLIER +
        knn_predict_nearest_structure_of_arrays(
            first_feature_column, second_feature_column, third_feature_column,
            fourth_feature_column, train_labels, TRAIN_COUNT, probe);
  }

  return (int)(digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
