// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_NODE_COUNT 64
#define NODE_COUNT 16
#define MAX_EDGE_COUNT 64
#define HEAP_CAPACITY 256
#define HEAP_ARITY 4
#define DIAL_BUCKET_CAPACITY 32
#define DIAL_WEIGHT_BOUND 12u
#define TWO_LEVEL_BUCKET_WIDTH 16
#define EDGES_PER_NODE 3
#define WEIGHT_MODULUS 11u
#define TARGET_NODE 11
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  size_t node_count;
  const size_t *row_ptr;
  const uint32_t *column_indices;
  const uint32_t *weights;
} CsrGraph;

typedef struct {
  uint32_t node;
  uint32_t distance;
} HeapItem;

/*
 * Runs Dijkstra on the weight matrix, finding the closest node with a linear
 * scan. Returns the sum of the reachable distances.
 */
static uint32_t
run_dijkstra_matrix_with_linear_scan(const uint32_t *weight_matrix,
                                     size_t node_count, size_t source_node,
                                     uint32_t *distances) {
  uint8_t is_settled[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;

  for (size_t step = 0; step < node_count; ++step) {
    size_t closest_node = node_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < node_count; ++i) {
      if (!is_settled[i] && distances[i] < best_distance) {
        best_distance = distances[i];
        closest_node = i;
      }
    }

    if (closest_node == node_count) {
      break;
    }

    is_settled[closest_node] = 1u;

    for (size_t neighbor_node = 0; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t edge_weight =
          weight_matrix[closest_node * node_count + neighbor_node];

      if (edge_weight != UINT32_MAX &&
          best_distance <= UINT32_MAX - edge_weight &&
          best_distance + edge_weight < distances[neighbor_node]) {
        distances[neighbor_node] = best_distance + edge_weight;
      }
    }
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Runs Dijkstra on the weight matrix, relaxing every edge without branches.
 * Returns the sum of the reachable distances.
 */
static uint32_t
run_dijkstra_matrix_with_branchless_relax(const uint32_t *weight_matrix,
                                          size_t node_count, size_t source_node,
                                          uint32_t *distances) {
  uint8_t is_settled[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;

  for (size_t step = 0; step < node_count; ++step) {
    size_t closest_node = node_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < node_count; ++i) {
      if (!is_settled[i] && distances[i] < best_distance) {
        best_distance = distances[i];
        closest_node = i;
      }
    }

    if (closest_node == node_count) {
      break;
    }

    is_settled[closest_node] = 1u;

    for (size_t neighbor_node = 0; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t edge_weight =
          weight_matrix[closest_node * node_count + neighbor_node];
      uint64_t candidate_distance =
          (uint64_t)best_distance + (uint64_t)edge_weight;
      uint32_t bounded_distance = (candidate_distance < (uint64_t)UINT32_MAX)
                                      ? (uint32_t)candidate_distance
                                      : UINT32_MAX;
      uint32_t improvement_mask =
          0u - (uint32_t)(bounded_distance < distances[neighbor_node]);

      distances[neighbor_node] = (bounded_distance & improvement_mask) |
                                 (distances[neighbor_node] & ~improvement_mask);
    }
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Runs Dijkstra on the weight matrix and stops once the target node is settled.
 * Returns the distance to target_node.
 */
static uint32_t
run_dijkstra_matrix_with_early_stop(const uint32_t *weight_matrix,
                                    size_t node_count, size_t source_node,
                                    size_t target_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint8_t is_settled[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;

  for (size_t step = 0; step < node_count; ++step) {
    size_t closest_node = node_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < node_count; ++i) {
      if (!is_settled[i] && distances[i] < best_distance) {
        best_distance = distances[i];
        closest_node = i;
      }
    }

    if (closest_node == node_count || closest_node == target_node) {
      break;
    }

    is_settled[closest_node] = 1u;

    for (size_t neighbor_node = 0; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t edge_weight =
          weight_matrix[closest_node * node_count + neighbor_node];

      if (edge_weight != UINT32_MAX &&
          best_distance <= UINT32_MAX - edge_weight &&
          best_distance + edge_weight < distances[neighbor_node]) {
        distances[neighbor_node] = best_distance + edge_weight;
      }
    }
  }

  return distances[target_node];
}

/*
 * Runs Dijkstra on the weight matrix and counts the hops from the target back
 * to the source. Returns the hop count, or 0 if the source is not reached.
 */
static uint32_t
run_dijkstra_matrix_with_parent_path(const uint32_t *weight_matrix,
                                     size_t node_count, size_t source_node,
                                     size_t target_node) {
  uint32_t distances[MAX_NODE_COUNT], parents[MAX_NODE_COUNT];
  uint8_t is_settled[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = UINT32_MAX;
    parents[i] = (uint32_t)node_count;
  }

  distances[source_node] = 0u;

  for (size_t step = 0; step < node_count; ++step) {
    size_t closest_node = node_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < node_count; ++i) {
      if (!is_settled[i] && distances[i] < best_distance) {
        best_distance = distances[i];
        closest_node = i;
      }
    }

    if (closest_node == node_count || closest_node == target_node) {
      break;
    }

    is_settled[closest_node] = 1u;

    for (size_t neighbor_node = 0; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t edge_weight =
          weight_matrix[closest_node * node_count + neighbor_node];

      if (edge_weight != UINT32_MAX &&
          best_distance <= UINT32_MAX - edge_weight &&
          best_distance + edge_weight < distances[neighbor_node]) {
        distances[neighbor_node] = best_distance + edge_weight;
        parents[neighbor_node] = (uint32_t)closest_node;
      }
    }
  }

  uint32_t hop_count = 0u;

  for (size_t current_node = target_node;
       current_node != source_node && parents[current_node] < node_count &&
       hop_count < node_count;
       current_node = parents[current_node]) {
    ++hop_count;
  }

  return hop_count;
}

/*
 * Runs Dijkstra on the weight matrix, tracking unsettled nodes in a bitmask.
 * Returns the XOR of the reachable distances.
 */
static uint32_t
run_dijkstra_matrix_with_bitset_visited(const uint32_t *weight_matrix,
                                        size_t node_count, size_t source_node) {
  uint32_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;
  uint64_t unsettled_mask =
      (node_count >= 64u) ? UINT64_MAX : ((UINT64_C(1) << node_count) - 1u);

  while (unsettled_mask != 0u) {
    size_t closest_node = node_count;
    uint32_t best_distance = UINT32_MAX;
    uint64_t remaining_mask = unsettled_mask;

    for (size_t i = 0; remaining_mask != 0u && i < node_count;
         ++i, remaining_mask >>= 1u) {
      if ((remaining_mask & 1u) != 0u && distances[i] < best_distance) {
        best_distance = distances[i];
        closest_node = i;
      }
    }

    if (closest_node == node_count) {
      break;
    }

    unsettled_mask &= ~(UINT64_C(1) << closest_node);

    for (size_t neighbor_node = 0; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t edge_weight =
          weight_matrix[closest_node * node_count + neighbor_node];

      if (((unsettled_mask >> neighbor_node) & 1u) != 0u &&
          edge_weight != UINT32_MAX &&
          best_distance <= UINT32_MAX - edge_weight &&
          best_distance + edge_weight < distances[neighbor_node]) {
        distances[neighbor_node] = best_distance + edge_weight;
      }
    }
  }

  uint32_t distance_checksum = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    distance_checksum ^= (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_checksum;
}

/*
 * Runs Dijkstra on the CSR graph with a binary heap.
 * Returns the sum of the reachable distances.
 */
static uint32_t run_dijkstra_csr_with_binary_heap(const CsrGraph *graph,
                                                  size_t source_node,
                                                  uint32_t *distances) {
  HeapItem heap[HEAP_CAPACITY];
  size_t heap_size = 0;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;
  heap[heap_size++] = (HeapItem){(uint32_t)source_node, 0u};

  while (heap_size > 0) {
    HeapItem top_item = heap[0];
    heap[0] = heap[--heap_size];

    for (size_t i = 0;;) {
      size_t left_child = 2 * i + 1, right_child = 2 * i + 2, smallest = i;

      if (left_child < heap_size &&
          heap[left_child].distance < heap[smallest].distance) {
        smallest = left_child;
      }

      if (right_child < heap_size &&
          heap[right_child].distance < heap[smallest].distance) {
        smallest = right_child;
      }

      if (smallest == i) {
        break;
      }

      HeapItem swapped_item = heap[i];
      heap[i] = heap[smallest];
      heap[smallest] = swapped_item;
      i = smallest;
    }

    if (top_item.distance != distances[top_item.node]) {
      continue;
    }

    for (size_t edge_index = graph->row_ptr[top_item.node];
         edge_index < graph->row_ptr[top_item.node + 1]; ++edge_index) {
      uint32_t neighbor_node = graph->column_indices[edge_index];
      uint32_t edge_weight = graph->weights[edge_index];

      if (top_item.distance <= UINT32_MAX - edge_weight &&
          top_item.distance + edge_weight < distances[neighbor_node] &&
          heap_size < HEAP_CAPACITY) {
        distances[neighbor_node] = top_item.distance + edge_weight;
        size_t i = heap_size++;
        heap[i] = (HeapItem){neighbor_node, distances[neighbor_node]};

        while (i > 0 && heap[i].distance < heap[(i - 1) / 2].distance) {
          HeapItem swapped_item = heap[i];
          heap[i] = heap[(i - 1) / 2];
          heap[(i - 1) / 2] = swapped_item;
          i = (i - 1) / 2;
        }
      }
    }
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Runs Dijkstra on the CSR graph with a binary heap and stops once target_node
 * is popped. Returns the distance to target_node.
 */
static uint32_t run_dijkstra_csr_with_binary_heap_early_stop(
    const CsrGraph *graph, size_t source_node, size_t target_node) {
  uint32_t distances[MAX_NODE_COUNT];
  HeapItem heap[HEAP_CAPACITY];
  size_t heap_size = 0;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;
  heap[heap_size++] = (HeapItem){(uint32_t)source_node, 0u};

  while (heap_size > 0) {
    HeapItem top_item = heap[0];
    heap[0] = heap[--heap_size];

    for (size_t i = 0;;) {
      size_t left_child = 2 * i + 1, right_child = 2 * i + 2, smallest = i;

      if (left_child < heap_size &&
          heap[left_child].distance < heap[smallest].distance) {
        smallest = left_child;
      }

      if (right_child < heap_size &&
          heap[right_child].distance < heap[smallest].distance) {
        smallest = right_child;
      }

      if (smallest == i) {
        break;
      }

      HeapItem swapped_item = heap[i];
      heap[i] = heap[smallest];
      heap[smallest] = swapped_item;
      i = smallest;
    }

    if (top_item.distance != distances[top_item.node]) {
      continue;
    }

    if ((size_t)top_item.node == target_node) {
      return top_item.distance;
    }

    for (size_t edge_index = graph->row_ptr[top_item.node];
         edge_index < graph->row_ptr[top_item.node + 1]; ++edge_index) {
      uint32_t neighbor_node = graph->column_indices[edge_index];
      uint32_t edge_weight = graph->weights[edge_index];

      if (top_item.distance <= UINT32_MAX - edge_weight &&
          top_item.distance + edge_weight < distances[neighbor_node] &&
          heap_size < HEAP_CAPACITY) {
        distances[neighbor_node] = top_item.distance + edge_weight;
        size_t i = heap_size++;
        heap[i] = (HeapItem){neighbor_node, distances[neighbor_node]};

        while (i > 0 && heap[i].distance < heap[(i - 1) / 2].distance) {
          HeapItem swapped_item = heap[i];
          heap[i] = heap[(i - 1) / 2];
          heap[(i - 1) / 2] = swapped_item;
          i = (i - 1) / 2;
        }
      }
    }
  }

  return distances[target_node];
}

/*
 * Runs Dijkstra on the CSR graph with a four-ary heap.
 * Returns the sum of the reachable distances.
 */
static uint32_t run_dijkstra_csr_with_four_ary_heap(const CsrGraph *graph,
                                                    size_t source_node) {
  uint32_t distances[MAX_NODE_COUNT];
  HeapItem heap[HEAP_CAPACITY];
  size_t heap_size = 0;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;
  heap[heap_size++] = (HeapItem){(uint32_t)source_node, 0u};

  while (heap_size > 0) {
    HeapItem top_item = heap[0];
    heap[0] = heap[--heap_size];

    for (size_t i = 0;;) {
      size_t smallest = i;

      for (size_t k = 1; k <= HEAP_ARITY; ++k) {
        size_t child = HEAP_ARITY * i + k;

        if (child < heap_size &&
            heap[child].distance < heap[smallest].distance) {
          smallest = child;
        }
      }

      if (smallest == i) {
        break;
      }

      HeapItem swapped_item = heap[i];
      heap[i] = heap[smallest];
      heap[smallest] = swapped_item;
      i = smallest;
    }

    if (top_item.distance != distances[top_item.node]) {
      continue;
    }

    for (size_t edge_index = graph->row_ptr[top_item.node];
         edge_index < graph->row_ptr[top_item.node + 1]; ++edge_index) {
      uint32_t neighbor_node = graph->column_indices[edge_index];
      uint32_t edge_weight = graph->weights[edge_index];

      if (top_item.distance <= UINT32_MAX - edge_weight &&
          top_item.distance + edge_weight < distances[neighbor_node] &&
          heap_size < HEAP_CAPACITY) {
        distances[neighbor_node] = top_item.distance + edge_weight;
        size_t i = heap_size++;
        heap[i] = (HeapItem){neighbor_node, distances[neighbor_node]};

        while (i > 0 &&
               heap[i].distance < heap[(i - 1) / HEAP_ARITY].distance) {
          HeapItem swapped_item = heap[i];
          heap[i] = heap[(i - 1) / HEAP_ARITY];
          heap[(i - 1) / HEAP_ARITY] = swapped_item;
          i = (i - 1) / HEAP_ARITY;
        }
      }
    }
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Runs Dijkstra on the CSR graph with Dial's bucket queue, for edge weights up
 * to max_weight. Returns the sum of the reachable distances.
 */
static uint32_t run_dijkstra_csr_with_dial_buckets(const CsrGraph *graph,
                                                   size_t source_node,
                                                   uint32_t max_weight) {
  uint32_t distances[MAX_NODE_COUNT];
  int32_t head[DIAL_BUCKET_CAPACITY], next[MAX_NODE_COUNT];
  uint32_t bucket_span = (max_weight + 1u <= DIAL_BUCKET_CAPACITY)
                             ? (max_weight + 1u)
                             : DIAL_BUCKET_CAPACITY;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
    next[i] = -1;
  }

  for (uint32_t b = 0; b < bucket_span; ++b) {
    head[b] = -1;
  }

  distances[source_node] = 0u;
  head[0] = (int32_t)source_node;
  uint32_t current_distance = 0u;
  uint32_t remaining_count = 1u;

  while (remaining_count > 0u) {
    while (head[current_distance % bucket_span] == -1) {
      ++current_distance;
    }

    uint32_t closest_node = (uint32_t)head[current_distance % bucket_span];
    head[current_distance % bucket_span] = next[closest_node];
    next[closest_node] = -1;
    --remaining_count;

    if (distances[closest_node] != current_distance) {
      continue;
    }

    for (size_t edge_index = graph->row_ptr[closest_node];
         edge_index < graph->row_ptr[closest_node + 1]; ++edge_index) {
      uint32_t neighbor_node = graph->column_indices[edge_index];
      uint32_t edge_weight = graph->weights[edge_index];

      if (current_distance <= UINT32_MAX - edge_weight &&
          current_distance + edge_weight < distances[neighbor_node]) {
        distances[neighbor_node] = current_distance + edge_weight;
        uint32_t bucket_slot = distances[neighbor_node] % bucket_span;
        next[neighbor_node] = head[bucket_slot];
        head[bucket_slot] = (int32_t)neighbor_node;
        ++remaining_count;
      }
    }
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Runs Dijkstra on the CSR graph with two-level bucket queues.
 * Returns the sum of the reachable distances.
 */
static uint32_t run_dijkstra_csr_with_two_level_buckets(const CsrGraph *graph,
                                                        size_t source_node) {
  uint32_t distances[MAX_NODE_COUNT];
  int32_t fine_buckets[TWO_LEVEL_BUCKET_WIDTH], next[MAX_NODE_COUNT];
  uint8_t is_queued[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
    next[i] = -1;
  }

  distances[source_node] = 0u;
  is_queued[source_node] = 1u;
  uint32_t base_distance = 0u;
  uint32_t active_count = 1u;

  while (active_count > 0u) {
    for (size_t b = 0; b < TWO_LEVEL_BUCKET_WIDTH; ++b) {
      fine_buckets[b] = -1;
    }

    uint32_t next_base_distance = UINT32_MAX;

    for (size_t i = 0; i < graph->node_count; ++i) {
      if (!is_queued[i]) {
        continue;
      }

      if (distances[i] < base_distance + TWO_LEVEL_BUCKET_WIDTH) {
        uint32_t bucket_slot = distances[i] - base_distance;
        next[i] = fine_buckets[bucket_slot];
        fine_buckets[bucket_slot] = (int32_t)i;
      } else if (distances[i] < next_base_distance) {
        next_base_distance = distances[i];
      }
    }

    for (size_t b = 0; b < TWO_LEVEL_BUCKET_WIDTH; ++b) {
      while (fine_buckets[b] != -1) {
        uint32_t closest_node = (uint32_t)fine_buckets[b];
        fine_buckets[b] = next[closest_node];

        if (!is_queued[closest_node]) {
          continue;
        }

        is_queued[closest_node] = 0u;
        --active_count;

        for (size_t edge_index = graph->row_ptr[closest_node];
             edge_index < graph->row_ptr[closest_node + 1]; ++edge_index) {
          uint32_t neighbor_node = graph->column_indices[edge_index];
          uint32_t edge_weight = graph->weights[edge_index];

          if (distances[closest_node] <= UINT32_MAX - edge_weight &&
              distances[closest_node] + edge_weight <
                  distances[neighbor_node]) {
            distances[neighbor_node] = distances[closest_node] + edge_weight;

            if (!is_queued[neighbor_node]) {
              is_queued[neighbor_node] = 1u;
              ++active_count;
            }

            if (distances[neighbor_node] <
                base_distance + TWO_LEVEL_BUCKET_WIDTH) {
              uint32_t bucket_slot = distances[neighbor_node] - base_distance;
              next[neighbor_node] = fine_buckets[bucket_slot];
              fine_buckets[bucket_slot] = (int32_t)neighbor_node;
            }
          }
        }
      }
    }

    base_distance = (next_base_distance == UINT32_MAX)
                        ? (base_distance + TWO_LEVEL_BUCKET_WIDTH)
                        : next_base_distance;
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Counts the shortest paths from source_node to target_node modulo 1000000007.
 * Returns the path count for target_node.
 */
static uint32_t count_dijkstra_csr_shortest_paths(const CsrGraph *graph,
                                                  size_t source_node,
                                                  size_t target_node) {
  uint32_t distances[MAX_NODE_COUNT], path_counts[MAX_NODE_COUNT] = {0};
  uint8_t is_settled[MAX_NODE_COUNT] = {0};
  const uint32_t path_count_modulus = 1000000007u;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;
  path_counts[source_node] = 1u;

  for (size_t step = 0; step < graph->node_count; ++step) {
    size_t closest_node = graph->node_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < graph->node_count; ++i) {
      if (!is_settled[i] && distances[i] < best_distance) {
        best_distance = distances[i];
        closest_node = i;
      }
    }

    if (closest_node == graph->node_count) {
      break;
    }

    is_settled[closest_node] = 1u;

    for (size_t edge_index = graph->row_ptr[closest_node];
         edge_index < graph->row_ptr[closest_node + 1]; ++edge_index) {
      uint32_t neighbor_node = graph->column_indices[edge_index];
      uint32_t edge_weight = graph->weights[edge_index];

      if (best_distance <= UINT32_MAX - edge_weight) {
        uint32_t candidate_distance = best_distance + edge_weight;

        if (candidate_distance < distances[neighbor_node]) {
          distances[neighbor_node] = candidate_distance;
          path_counts[neighbor_node] = path_counts[closest_node];
        } else if (candidate_distance == distances[neighbor_node]) {
          path_counts[neighbor_node] =
              (path_counts[neighbor_node] + path_counts[closest_node]) %
              path_count_modulus;
        }
      }
    }
  }

  return path_counts[target_node];
}

/*
 * Runs Dijkstra from both ends, one forward and one reverse CSR graph.
 * Returns the shortest distance, or UINT32_MAX if the two searches never meet.
 */
static uint32_t run_dijkstra_csr_with_bidirectional_meet(
    const CsrGraph *forward_graph, const CsrGraph *reverse_graph,
    size_t source_node, size_t target_node) {
  uint32_t forward_distances[MAX_NODE_COUNT],
      backward_distances[MAX_NODE_COUNT];
  uint8_t is_forward_settled[MAX_NODE_COUNT] = {0},
          is_backward_settled[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < forward_graph->node_count; ++i) {
    forward_distances[i] = UINT32_MAX;
    backward_distances[i] = UINT32_MAX;
  }

  forward_distances[source_node] = 0u;
  backward_distances[target_node] = 0u;
  uint32_t best_meeting_distance = UINT32_MAX;

  for (size_t step = 0; step < forward_graph->node_count; ++step) {
    size_t forward_node = forward_graph->node_count;
    size_t backward_node = forward_graph->node_count;
    uint32_t forward_best_distance = UINT32_MAX;
    uint32_t backward_best_distance = UINT32_MAX;

    for (size_t i = 0; i < forward_graph->node_count; ++i) {
      if (!is_forward_settled[i] &&
          forward_distances[i] < forward_best_distance) {
        forward_best_distance = forward_distances[i];
        forward_node = i;
      }

      if (!is_backward_settled[i] &&
          backward_distances[i] < backward_best_distance) {
        backward_best_distance = backward_distances[i];
        backward_node = i;
      }
    }

    if (forward_node == forward_graph->node_count &&
        backward_node == forward_graph->node_count) {
      break;
    }

    if (forward_best_distance <= backward_best_distance &&
        forward_node != forward_graph->node_count) {
      is_forward_settled[forward_node] = 1u;

      for (size_t edge_index = forward_graph->row_ptr[forward_node];
           edge_index < forward_graph->row_ptr[forward_node + 1];
           ++edge_index) {
        uint32_t neighbor_node = forward_graph->column_indices[edge_index];
        uint32_t edge_weight = forward_graph->weights[edge_index];

        if (forward_best_distance <= UINT32_MAX - edge_weight &&
            forward_best_distance + edge_weight <
                forward_distances[neighbor_node]) {
          forward_distances[neighbor_node] =
              forward_best_distance + edge_weight;
        }

        if (backward_distances[neighbor_node] != UINT32_MAX &&
            forward_distances[neighbor_node] <=
                UINT32_MAX - backward_distances[neighbor_node] &&
            forward_distances[neighbor_node] +
                    backward_distances[neighbor_node] <
                best_meeting_distance) {
          best_meeting_distance = forward_distances[neighbor_node] +
                                  backward_distances[neighbor_node];
        }
      }
    } else if (backward_node != forward_graph->node_count) {
      is_backward_settled[backward_node] = 1u;

      for (size_t edge_index = reverse_graph->row_ptr[backward_node];
           edge_index < reverse_graph->row_ptr[backward_node + 1];
           ++edge_index) {
        uint32_t neighbor_node = reverse_graph->column_indices[edge_index];
        uint32_t edge_weight = reverse_graph->weights[edge_index];

        if (backward_best_distance <= UINT32_MAX - edge_weight &&
            backward_best_distance + edge_weight <
                backward_distances[neighbor_node]) {
          backward_distances[neighbor_node] =
              backward_best_distance + edge_weight;
        }

        if (forward_distances[neighbor_node] != UINT32_MAX &&
            forward_distances[neighbor_node] <=
                UINT32_MAX - backward_distances[neighbor_node] &&
            forward_distances[neighbor_node] +
                    backward_distances[neighbor_node] <
                best_meeting_distance) {
          best_meeting_distance = forward_distances[neighbor_node] +
                                  backward_distances[neighbor_node];
        }
      }
    }

    if (best_meeting_distance != UINT32_MAX &&
        forward_best_distance != UINT32_MAX &&
        backward_best_distance != UINT32_MAX &&
        forward_best_distance + backward_best_distance >=
            best_meeting_distance) {
      break;
    }
  }

  return best_meeting_distance;
}

/*
 * Runs Bellman-Ford over the CSR graph by sweeping every edge in rounds until
 * no distance changes. Returns the sum of the reachable distances.
 */
uint32_t run_bellman_ford_csr_with_relaxation_rounds(const CsrGraph *graph,
                                                     size_t source_node,
                                                     uint32_t *distances) {
  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = UINT32_MAX;
  }

  distances[source_node] = 0u;
  int is_distance_changed = 1;

  for (size_t sweep_count = 0;
       sweep_count + 1 < graph->node_count && is_distance_changed;
       ++sweep_count) {
    is_distance_changed = 0;

    for (size_t from_node = 0; from_node < graph->node_count; ++from_node) {
      if (distances[from_node] == UINT32_MAX) {
        continue;
      }

      for (size_t edge_index = graph->row_ptr[from_node];
           edge_index < graph->row_ptr[from_node + 1]; ++edge_index) {
        uint32_t to_node = graph->column_indices[edge_index];
        uint32_t edge_weight = graph->weights[edge_index];

        if (distances[from_node] <= UINT32_MAX - edge_weight &&
            distances[from_node] + edge_weight < distances[to_node]) {
          distances[to_node] = distances[from_node] + edge_weight;
          is_distance_changed = 1;
        }
      }
    }
  }

  uint32_t distance_sum = 0u;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] == UINT32_MAX) ? 0u : distances[i];
  }

  return distance_sum;
}

/*
 * Builds a sample graph, runs every Dijkstra variant on it, and combines their
 * results. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const size_t node_count = NODE_COUNT;
  uint32_t weight_matrix[NODE_COUNT * NODE_COUNT];
  uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL)
                                        ? (uint32_t)(unsigned char)argv[0][0]
                                        : 0u);

  for (size_t i = 0; i < node_count * node_count; ++i) {
    weight_matrix[i] = UINT32_MAX;
  }

  size_t row_ptr[NODE_COUNT + 1], reverse_row_ptr[NODE_COUNT + 1];
  uint32_t column_indices[MAX_EDGE_COUNT], weights[MAX_EDGE_COUNT];
  uint32_t reverse_column_indices[MAX_EDGE_COUNT],
      reverse_weights[MAX_EDGE_COUNT];
  size_t edge_count = 0, in_degrees[NODE_COUNT] = {0};

  for (size_t from_node = 0; from_node < node_count; ++from_node) {
    row_ptr[from_node] = edge_count;
    weight_matrix[from_node * node_count + from_node] = 0u;

    for (size_t k = 1; k <= EDGES_PER_NODE; ++k) {
      size_t to_node =
          (from_node + k + (size_t)((seed + (uint32_t)from_node) % 2u)) %
          node_count;
      uint32_t edge_weight =
          1u + ((seed + (uint32_t)(from_node * 3u + k * 5u)) % WEIGHT_MODULUS);

      if (to_node != from_node &&
          weight_matrix[from_node * node_count + to_node] == UINT32_MAX) {
        weight_matrix[from_node * node_count + to_node] = edge_weight;
        column_indices[edge_count] = (uint32_t)to_node;
        weights[edge_count] = edge_weight;
        ++edge_count;
        ++in_degrees[to_node];
      }
    }
  }

  row_ptr[node_count] = edge_count;
  reverse_row_ptr[0] = 0;

  for (size_t node = 0; node < node_count; ++node) {
    reverse_row_ptr[node + 1] = reverse_row_ptr[node] + in_degrees[node];
    in_degrees[node] = reverse_row_ptr[node];
  }

  for (size_t from_node = 0; from_node < node_count; ++from_node) {
    for (size_t edge_index = row_ptr[from_node];
         edge_index < row_ptr[from_node + 1]; ++edge_index) {
      size_t position = in_degrees[column_indices[edge_index]]++;
      reverse_column_indices[position] = (uint32_t)from_node;
      reverse_weights[position] = weights[edge_index];
    }
  }

  CsrGraph forward_graph = {node_count, row_ptr, column_indices, weights};
  CsrGraph reverse_graph = {node_count, reverse_row_ptr, reverse_column_indices,
                            reverse_weights};
  uint32_t distances_one[NODE_COUNT], distances_two[NODE_COUNT],
      distances_three[NODE_COUNT];
  uint32_t checksum = 0u;
  checksum ^= run_dijkstra_matrix_with_linear_scan(weight_matrix, node_count, 0,
                                                   distances_one);
  checksum ^= run_dijkstra_matrix_with_branchless_relax(
      weight_matrix, node_count, 0, distances_two);
  checksum ^= run_dijkstra_matrix_with_early_stop(weight_matrix, node_count, 0,
                                                  TARGET_NODE);
  checksum ^= run_dijkstra_matrix_with_parent_path(weight_matrix, node_count, 0,
                                                   TARGET_NODE);
  checksum ^=
      run_dijkstra_matrix_with_bitset_visited(weight_matrix, node_count, 0);
  checksum ^=
      run_dijkstra_csr_with_binary_heap(&forward_graph, 0, distances_three);
  checksum ^= run_dijkstra_csr_with_binary_heap_early_stop(&forward_graph, 0,
                                                           TARGET_NODE);
  checksum ^= run_dijkstra_csr_with_four_ary_heap(&forward_graph, 0);
  checksum ^=
      run_dijkstra_csr_with_dial_buckets(&forward_graph, 0, DIAL_WEIGHT_BOUND);
  checksum ^= run_dijkstra_csr_with_two_level_buckets(&forward_graph, 0);
  checksum ^= count_dijkstra_csr_shortest_paths(&forward_graph, 0, TARGET_NODE);
  checksum ^= run_dijkstra_csr_with_bidirectional_meet(
      &forward_graph, &reverse_graph, 0, TARGET_NODE);
  uint32_t distances_four[NODE_COUNT];
  checksum ^= run_bellman_ford_csr_with_relaxation_rounds(
      &forward_graph, (size_t)(seed % node_count), distances_four);
  checksum ^=
      (uint32_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);
  return (int)(checksum & EXIT_CODE_MASK);
}
