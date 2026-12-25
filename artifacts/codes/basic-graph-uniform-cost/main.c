// @esw loop array char struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_NODE_COUNT 64u
#define MAX_HEAP_CAPACITY 128u
#define INFINITE_DISTANCE UINT32_MAX
#define NODE_COUNT 16u
#define MAX_EDGE_CAPACITY 64u
#define DIAL_BUCKET_COUNT 64u
#define DIAL_BUCKET_CAPACITY 16u
#define DIAL_BUCKET_MASK 0x3fu

struct CompressedSparseRowGraph {
  const uint32_t *offsets;
  const uint32_t *edges;
  const uint32_t *weights;
  uint32_t node_count;
};

struct HeapItem {
  uint32_t node;
  uint32_t distance;
};

/*
 * Pushes an item onto the binary min-heap, ordered by distance.
 */
static void uniform_cost_search_heap_push(struct HeapItem *heap,
                                          uint32_t *heap_size, uint32_t node,
                                          uint32_t distance) {
  uint32_t index = (*heap_size)++;

  while (index > 0u) {
    uint32_t parent_index = (index - 1u) / 2u;

    if (heap[parent_index].distance <= distance) {
      break;
    }

    heap[index] = heap[parent_index];
    index = parent_index;
  }

  heap[index].node = node;
  heap[index].distance = distance;
}

/*
 * Removes and returns the item with the smallest distance from the binary
 * min-heap. The heap must not be empty.
 */
static struct HeapItem uniform_cost_search_heap_pop(struct HeapItem *heap,
                                                    uint32_t *heap_size) {
  struct HeapItem top_item = heap[0];
  struct HeapItem last_item = heap[--(*heap_size)];
  uint32_t index = 0u;

  while (2u * index + 1u < *heap_size) {
    uint32_t child_index = 2u * index + 1u;

    if (child_index + 1u < *heap_size &&
        heap[child_index + 1u].distance < heap[child_index].distance) {
      ++child_index;
    }

    if (last_item.distance <= heap[child_index].distance) {
      break;
    }

    heap[index] = heap[child_index];
    index = child_index;
  }

  if (*heap_size > 0u) {
    heap[index] = last_item;
  }

  return top_item;
}

/*
 * Finds the shortest distance on a weight matrix by scanning all nodes for the
 * minimum. Returns the distance to destination_node, or INFINITE_DISTANCE if it
 * is unreachable.
 */
static uint32_t uniform_cost_search_matrix_linear_scan(
    const uint32_t *weight_matrix, uint32_t node_count, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint8_t settled[MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
    settled[i] = 0u;
  }

  distances[source_node] = 0u;

  for (uint32_t iteration_index = 0u; iteration_index < node_count;
       ++iteration_index) {
    uint32_t current_node = INFINITE_DISTANCE;

    for (uint32_t i = 0u; i < node_count; ++i) {
      if (settled[i] == 0u && distances[i] != INFINITE_DISTANCE &&
          (current_node == INFINITE_DISTANCE ||
           distances[i] < distances[current_node])) {
        current_node = i;
      }
    }

    if (current_node == INFINITE_DISTANCE || current_node == destination_node) {
      break;
    }

    settled[current_node] = 1u;

    size_t row = (size_t)current_node * (size_t)node_count;

    for (uint32_t neighbor_node = 0u; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t weight = weight_matrix[row + (size_t)neighbor_node];

      if (weight != INFINITE_DISTANCE && settled[neighbor_node] == 0u &&
          distances[current_node] + weight < distances[neighbor_node]) {
        distances[neighbor_node] = distances[current_node] + weight;
      }
    }
  }

  return distances[destination_node];
}

/*
 * Runs the full single-source shortest paths on a weight matrix and sums every
 * reachable distance. Returns the sum of the distances from source_node to all
 * reachable nodes.
 */
static uint32_t uniform_cost_search_matrix_full_single_source_shortest_paths(
    const uint32_t *weight_matrix, uint32_t node_count, uint32_t source_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint8_t settled[MAX_NODE_COUNT];
  uint32_t distance_sum = 0u;

  for (uint32_t i = 0u; i < node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
    settled[i] = 0u;
  }

  distances[source_node] = 0u;

  for (uint32_t iteration_index = 0u; iteration_index < node_count;
       ++iteration_index) {
    uint32_t current_node = INFINITE_DISTANCE;

    for (uint32_t i = 0u; i < node_count; ++i) {
      if (settled[i] == 0u && distances[i] != INFINITE_DISTANCE &&
          (current_node == INFINITE_DISTANCE ||
           distances[i] < distances[current_node])) {
        current_node = i;
      }
    }

    if (current_node == INFINITE_DISTANCE) {
      break;
    }

    settled[current_node] = 1u;
    distance_sum += distances[current_node];

    size_t row = (size_t)current_node * (size_t)node_count;

    for (uint32_t neighbor_node = 0u; neighbor_node < node_count;
         ++neighbor_node) {
      uint32_t weight = weight_matrix[row + (size_t)neighbor_node];

      if (weight != INFINITE_DISTANCE && settled[neighbor_node] == 0u &&
          distances[current_node] + weight < distances[neighbor_node]) {
        distances[neighbor_node] = distances[current_node] + weight;
      }
    }
  }

  return distance_sum;
}

/*
 * Finds the shortest distance on a compressed sparse row graph by scanning all
 * nodes for the minimum. Returns the distance to destination_node, or
 * INFINITE_DISTANCE if it is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_linear_scan(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint8_t settled[MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
    settled[i] = 0u;
  }

  distances[source_node] = 0u;

  for (uint32_t iteration_index = 0u; iteration_index < graph->node_count;
       ++iteration_index) {
    uint32_t current_node = INFINITE_DISTANCE;

    for (uint32_t i = 0u; i < graph->node_count; ++i) {
      if (settled[i] == 0u && distances[i] != INFINITE_DISTANCE &&
          (current_node == INFINITE_DISTANCE ||
           distances[i] < distances[current_node])) {
        current_node = i;
      }
    }

    if (current_node == INFINITE_DISTANCE || current_node == destination_node) {
      break;
    }

    settled[current_node] = 1u;

    for (uint32_t edge_index = graph->offsets[current_node];
         edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          distances[current_node] + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node]) {
        distances[neighbor_node] = candidate_distance;
      }
    }
  }

  return distances[destination_node];
}

/*
 * Finds the shortest distance on a compressed sparse row graph with a binary
 * heap. Returns the distance to destination_node, or INFINITE_DISTANCE if it is
 * unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_heap(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  struct HeapItem heap[MAX_HEAP_CAPACITY];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;
  uniform_cost_search_heap_push(heap, &heap_size, source_node, 0u);

  while (heap_size > 0u) {
    struct HeapItem current = uniform_cost_search_heap_pop(heap, &heap_size);

    if (current.distance > distances[current.node]) {
      continue;
    }

    if (current.node == destination_node) {
      return current.distance;
    }

    for (uint32_t edge_index = graph->offsets[current.node];
         edge_index < graph->offsets[current.node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          current.distance + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node] &&
          heap_size < MAX_HEAP_CAPACITY) {
        distances[neighbor_node] = candidate_distance;
        uniform_cost_search_heap_push(heap, &heap_size, neighbor_node,
                                      candidate_distance);
      }
    }
  }

  return INFINITE_DISTANCE;
}

/*
 * Runs the full shortest paths on a compressed sparse row graph with a binary
 * heap. Returns the sum of the distances from source_node to all reachable
 * nodes.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_heap_distance_sum(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node) {
  uint32_t distances[MAX_NODE_COUNT];
  struct HeapItem heap[MAX_HEAP_CAPACITY];
  uint32_t heap_size = 0u;
  uint32_t distance_sum = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;
  uniform_cost_search_heap_push(heap, &heap_size, source_node, 0u);

  while (heap_size > 0u) {
    struct HeapItem current = uniform_cost_search_heap_pop(heap, &heap_size);

    if (current.distance > distances[current.node]) {
      continue;
    }

    for (uint32_t edge_index = graph->offsets[current.node];
         edge_index < graph->offsets[current.node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          current.distance + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node] &&
          heap_size < MAX_HEAP_CAPACITY) {
        distances[neighbor_node] = candidate_distance;
        uniform_cost_search_heap_push(heap, &heap_size, neighbor_node,
                                      candidate_distance);
      }
    }
  }

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    if (distances[i] != INFINITE_DISTANCE) {
      distance_sum += distances[i];
    }
  }

  return distance_sum;
}

/*
 * Finds the shortest path to destination_node with a binary heap and sums its
 * node indices and distances. Returns 0 if the destination is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_heap_parent_path_sum(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint32_t parents[MAX_NODE_COUNT];
  struct HeapItem heap[MAX_HEAP_CAPACITY];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
    parents[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;
  parents[source_node] = source_node;
  uniform_cost_search_heap_push(heap, &heap_size, source_node, 0u);

  while (heap_size > 0u) {
    struct HeapItem current = uniform_cost_search_heap_pop(heap, &heap_size);

    if (current.distance > distances[current.node]) {
      continue;
    }

    if (current.node == destination_node) {
      break;
    }

    for (uint32_t edge_index = graph->offsets[current.node];
         edge_index < graph->offsets[current.node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          current.distance + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node] &&
          heap_size < MAX_HEAP_CAPACITY) {
        distances[neighbor_node] = candidate_distance;
        parents[neighbor_node] = current.node;
        uniform_cost_search_heap_push(heap, &heap_size, neighbor_node,
                                      candidate_distance);
      }
    }
  }

  if (parents[destination_node] == INFINITE_DISTANCE) {
    return 0u;
  }

  uint32_t path_sum = 0u;

  for (uint32_t path_node = destination_node; path_node != source_node;
       path_node = parents[path_node]) {
    path_sum += path_node + distances[path_node];
  }

  return path_sum;
}

/*
 * Finds the shortest distance to destination_node with a sorted array used as a
 * priority list. Returns the distance to destination_node, or INFINITE_DISTANCE
 * if it is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_sorted_array(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  struct HeapItem sorted_items[MAX_HEAP_CAPACITY];
  uint32_t item_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;
  sorted_items[0].node = source_node;
  sorted_items[0].distance = 0u;
  item_count = 1u;

  while (item_count > 0u) {
    struct HeapItem current = sorted_items[--item_count];

    if (current.distance > distances[current.node]) {
      continue;
    }

    if (current.node == destination_node) {
      return current.distance;
    }

    for (uint32_t edge_index = graph->offsets[current.node];
         edge_index < graph->offsets[current.node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          current.distance + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node] &&
          item_count < MAX_HEAP_CAPACITY) {
        distances[neighbor_node] = candidate_distance;

        uint32_t insert_index = item_count++;

        while (insert_index > 0u &&
               sorted_items[insert_index - 1u].distance < candidate_distance) {
          sorted_items[insert_index] = sorted_items[insert_index - 1u];
          --insert_index;
        }

        sorted_items[insert_index].node = neighbor_node;
        sorted_items[insert_index].distance = candidate_distance;
      }
    }
  }

  return INFINITE_DISTANCE;
}

/*
 * Finds the shortest distance to destination_node with dial buckets indexed by
 * distance. Returns the distance to destination_node, or INFINITE_DISTANCE if
 * it is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_dial_buckets(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint32_t buckets[DIAL_BUCKET_COUNT][DIAL_BUCKET_CAPACITY];
  uint32_t bucket_sizes[DIAL_BUCKET_COUNT];

  for (uint32_t i = 0u; i < DIAL_BUCKET_COUNT; ++i) {
    bucket_sizes[i] = 0u;
  }

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;
  buckets[0][bucket_sizes[0]++] = source_node;

  uint32_t current_distance = 0u;
  uint32_t remaining_count = 1u;

  while (remaining_count > 0u) {
    uint32_t bucket_index = current_distance & DIAL_BUCKET_MASK;

    if (bucket_sizes[bucket_index] == 0u) {
      ++current_distance;
      continue;
    }

    uint32_t current_node = buckets[bucket_index][--bucket_sizes[bucket_index]];
    --remaining_count;

    if (distances[current_node] != current_distance) {
      continue;
    }

    if (current_node == destination_node) {
      return current_distance;
    }

    for (uint32_t edge_index = graph->offsets[current_node];
         edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          current_distance + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node] &&
          bucket_sizes[candidate_distance & DIAL_BUCKET_MASK] <
              DIAL_BUCKET_CAPACITY) {
        distances[neighbor_node] = candidate_distance;
        buckets[candidate_distance & DIAL_BUCKET_MASK]
               [bucket_sizes[candidate_distance & DIAL_BUCKET_MASK]++] =
                   neighbor_node;
        ++remaining_count;
      }
    }
  }

  return INFINITE_DISTANCE;
}

/*
 * Finds the shortest distance to destination_node with a binary heap, walking
 * edges by pointer. Returns the distance to destination_node, or
 * INFINITE_DISTANCE if it is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_pointer_walk(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  struct HeapItem heap[MAX_HEAP_CAPACITY];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;
  uniform_cost_search_heap_push(heap, &heap_size, source_node, 0u);

  while (heap_size > 0u) {
    struct HeapItem current = uniform_cost_search_heap_pop(heap, &heap_size);

    if (current.distance > distances[current.node]) {
      continue;
    }

    if (current.node == destination_node) {
      return current.distance;
    }

    const uint32_t *edge_pointer = graph->edges + graph->offsets[current.node];
    const uint32_t *weight_pointer =
        graph->weights + graph->offsets[current.node];
    const uint32_t *edge_end = graph->edges + graph->offsets[current.node + 1u];

    while (edge_pointer < edge_end) {
      uint32_t neighbor_node = *edge_pointer++;
      uint32_t candidate_distance = current.distance + *weight_pointer++;

      if (candidate_distance < distances[neighbor_node] &&
          heap_size < MAX_HEAP_CAPACITY) {
        distances[neighbor_node] = candidate_distance;
        uniform_cost_search_heap_push(heap, &heap_size, neighbor_node,
                                      candidate_distance);
      }
    }
  }

  return INFINITE_DISTANCE;
}

/*
 * Finds the shortest distance to destination_node by scanning nodes with a
 * 64-bit settled bitset. Returns the distance to destination_node, or
 * INFINITE_DISTANCE if it is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_bitset_closed(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint64_t closed_nodes = 0ull;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;

  for (uint32_t iteration_index = 0u; iteration_index < graph->node_count;
       ++iteration_index) {
    uint32_t current_node = INFINITE_DISTANCE;

    for (uint32_t i = 0u; i < graph->node_count; ++i) {
      if ((closed_nodes & (1ull << i)) == 0ull &&
          distances[i] != INFINITE_DISTANCE &&
          (current_node == INFINITE_DISTANCE ||
           distances[i] < distances[current_node])) {
        current_node = i;
      }
    }

    if (current_node == INFINITE_DISTANCE || current_node == destination_node) {
      break;
    }

    closed_nodes |= (1ull << current_node);

    for (uint32_t edge_index = graph->offsets[current_node];
         edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          distances[current_node] + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node]) {
        distances[neighbor_node] = candidate_distance;
      }
    }
  }

  return distances[destination_node];
}

/*
 * Counts the shortest paths to destination_node on a compressed sparse row
 * graph with a binary heap. Returns the number of shortest paths from
 * source_node to destination_node.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_count_min_paths(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t distances[MAX_NODE_COUNT];
  uint32_t path_counts[MAX_NODE_COUNT];
  struct HeapItem heap[MAX_HEAP_CAPACITY];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
    path_counts[i] = 0u;
  }

  distances[source_node] = 0u;
  path_counts[source_node] = 1u;
  uniform_cost_search_heap_push(heap, &heap_size, source_node, 0u);

  while (heap_size > 0u) {
    struct HeapItem current = uniform_cost_search_heap_pop(heap, &heap_size);

    if (current.distance > distances[current.node]) {
      continue;
    }

    for (uint32_t edge_index = graph->offsets[current.node];
         edge_index < graph->offsets[current.node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t candidate_distance =
          current.distance + graph->weights[edge_index];

      if (candidate_distance < distances[neighbor_node] &&
          heap_size < MAX_HEAP_CAPACITY) {
        distances[neighbor_node] = candidate_distance;
        path_counts[neighbor_node] = path_counts[current.node];
        uniform_cost_search_heap_push(heap, &heap_size, neighbor_node,
                                      candidate_distance);
      } else if (candidate_distance == distances[neighbor_node]) {
        path_counts[neighbor_node] += path_counts[current.node];
      }
    }
  }

  return path_counts[destination_node];
}

/*
 * Finds the minimax path cost (smallest largest edge weight) to
 * destination_node with a binary heap. Returns the bottleneck cost to
 * destination_node, or INFINITE_DISTANCE if it is unreachable.
 */
static uint32_t uniform_cost_search_compressed_sparse_row_bottleneck(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node) {
  uint32_t bottleneck_costs[MAX_NODE_COUNT];
  struct HeapItem heap[MAX_HEAP_CAPACITY];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    bottleneck_costs[i] = INFINITE_DISTANCE;
  }

  bottleneck_costs[source_node] = 0u;
  uniform_cost_search_heap_push(heap, &heap_size, source_node, 0u);

  while (heap_size > 0u) {
    struct HeapItem current = uniform_cost_search_heap_pop(heap, &heap_size);

    if (current.distance > bottleneck_costs[current.node]) {
      continue;
    }

    if (current.node == destination_node) {
      return current.distance;
    }

    for (uint32_t edge_index = graph->offsets[current.node];
         edge_index < graph->offsets[current.node + 1u]; ++edge_index) {
      uint32_t neighbor_node = graph->edges[edge_index];
      uint32_t edge_weight = graph->weights[edge_index];
      uint32_t candidate_cost =
          current.distance > edge_weight ? current.distance : edge_weight;

      if (candidate_cost < bottleneck_costs[neighbor_node] &&
          heap_size < MAX_HEAP_CAPACITY) {
        bottleneck_costs[neighbor_node] = candidate_cost;
        uniform_cost_search_heap_push(heap, &heap_size, neighbor_node,
                                      candidate_cost);
      }
    }
  }

  return INFINITE_DISTANCE;
}

/*
 * Finds the shortest distance to destination_node using at most max_hops edges,
 * by relaxing every edge once per hop (Bellman-Ford). Returns the distance, or
 * INFINITE_DISTANCE if no path fits within max_hops.
 */
uint32_t shortest_distance_within_hop_limit(
    const struct CompressedSparseRowGraph *graph, uint32_t source_node,
    uint32_t destination_node, uint32_t max_hops) {
  uint32_t distances[MAX_NODE_COUNT];
  uint32_t next_distances[MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    distances[i] = INFINITE_DISTANCE;
  }

  distances[source_node] = 0u;

  for (uint32_t hop_index = 0u; hop_index < max_hops; ++hop_index) {
    bool has_changed = false;

    for (uint32_t i = 0u; i < graph->node_count; ++i) {
      next_distances[i] = distances[i];
    }

    for (uint32_t current_node = 0u; current_node < graph->node_count;
         ++current_node) {
      if (distances[current_node] == INFINITE_DISTANCE) {
        continue;
      }

      for (uint32_t edge_index = graph->offsets[current_node];
           edge_index < graph->offsets[current_node + 1u]; ++edge_index) {
        uint32_t neighbor_node = graph->edges[edge_index];
        uint32_t candidate_distance =
            distances[current_node] + graph->weights[edge_index];

        if (candidate_distance < next_distances[neighbor_node]) {
          next_distances[neighbor_node] = candidate_distance;
          has_changed = true;
        }
      }
    }

    for (uint32_t i = 0u; i < graph->node_count; ++i) {
      distances[i] = next_distances[i];
    }

    if (!has_changed) {
      break;
    }
  }

  return distances[destination_node];
}

int main(int argc, char **argv) {
  bool is_argv0_valid = argc > 0 && argv != NULL && argv[0] != NULL;
  uint32_t seed = (uint32_t)argc ^
                  (is_argv0_valid ? (uint32_t)(unsigned char)argv[0][0] : 0u);
  const uint32_t node_count = NODE_COUNT;
  uint32_t weight_matrix[NODE_COUNT * NODE_COUNT];
  uint32_t offsets[NODE_COUNT + 1u];
  uint32_t edges[MAX_EDGE_CAPACITY];
  uint32_t weights[MAX_EDGE_CAPACITY];
  uint32_t edge_count = 0u;

  for (uint32_t i = 0u; i < node_count * node_count; ++i) {
    weight_matrix[i] = INFINITE_DISTANCE;
  }

  for (uint32_t u = 0u; u < node_count; ++u) {
    offsets[u] = edge_count;

    uint32_t first_neighbor = (u + 1u) % node_count;
    uint32_t second_neighbor = (u + 3u + (seed & 0x1u)) % node_count;
    uint32_t third_neighbor = (u + 5u) % node_count;
    uint32_t neighbors[3] = {first_neighbor, second_neighbor, third_neighbor};

    for (uint32_t k = 0u; k < 3u; ++k) {
      uint32_t neighbor_node = neighbors[k];

      if (neighbor_node != u &&
          weight_matrix[(size_t)u * node_count + neighbor_node] ==
              INFINITE_DISTANCE) {
        uint32_t weight = 1u + ((u * 3u + k + seed) & 0x7u);

        weight_matrix[(size_t)u * node_count + neighbor_node] = weight;
        edges[edge_count] = neighbor_node;
        weights[edge_count++] = weight;
      }
    }
  }

  offsets[node_count] = edge_count;

  struct CompressedSparseRowGraph graph = {offsets, edges, weights, node_count};
  uint32_t source_node = seed & 0x3u;
  uint32_t destination_node = 12u | (seed & 0x3u);

  uint32_t combined_result = 0u;
  combined_result ^= uniform_cost_search_matrix_linear_scan(
      weight_matrix, node_count, source_node, destination_node);
  combined_result ^=
      uniform_cost_search_matrix_full_single_source_shortest_paths(
          weight_matrix, node_count, source_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_linear_scan(
      &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_heap(
                         &graph, source_node, destination_node)
                     << 1u;
  combined_result ^=
      uniform_cost_search_compressed_sparse_row_heap_distance_sum(&graph,
                                                                  source_node);
  combined_result ^=
      uniform_cost_search_compressed_sparse_row_heap_parent_path_sum(
          &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_sorted_array(
      &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_dial_buckets(
      &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_pointer_walk(
      &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_bitset_closed(
      &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_count_min_paths(
      &graph, source_node, destination_node);
  combined_result ^= uniform_cost_search_compressed_sparse_row_bottleneck(
      &graph, source_node, destination_node);
  combined_result ^= (is_argv0_valid && argv[0][0] == 0) ? 1u : 0u;

  combined_result ^= shortest_distance_within_hop_limit(
      &graph, source_node, destination_node, 2u + (seed & 0x3u));

  return (int)(combined_result & 0x7fu);
}
