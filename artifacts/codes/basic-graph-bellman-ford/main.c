// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_NODE_COUNT 64
#define MAX_EDGE_COUNT 64
#define QUEUE_CAPACITY 64u
#define NODE_COUNT 16
#define OUT_DEGREE 3
#define WEIGHT_MODULUS 13u

typedef struct {
  uint32_t from;
  uint32_t to;
  int64_t weight;
} Edge;

typedef struct {
  size_t node_count;
  const size_t *row_ptr;
  const uint32_t *column_indices;
  const int64_t *edge_weights;
} CompressedSparseRowSigned;

/*
 * Runs Bellman-Ford over the edge list, doing a full sweep of every edge on
 * each pass. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_edge_list_basic(size_t node_count,
                                            const Edge *edges,
                                            size_t edge_count,
                                            size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index].weight <
              distances[to_node]) {
        distances[to_node] = distances[from_node] + edges[edge_index].weight;
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs Bellman-Ford over the edge list, stopping early once a pass makes no
 * change. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_edge_list_with_early_exit(size_t node_count,
                                                      const Edge *edges,
                                                      size_t edge_count,
                                                      size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    uint8_t has_changed = 0u;

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index].weight <
              distances[to_node]) {
        distances[to_node] = distances[from_node] + edges[edge_index].weight;
        has_changed = 1u;
      }
    }

    if (!has_changed) {
      break;
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs Bellman-Ford over the edge list, scanning the edges from last to first
 * on each pass. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_edge_list_with_reverse_order(size_t node_count,
                                                         const Edge *edges,
                                                         size_t edge_count,
                                                         size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    uint8_t has_changed = 0u;

    for (size_t edge_index = edge_count; edge_index > 0; --edge_index) {
      uint32_t from_node = edges[edge_index - 1].from;
      uint32_t to_node = edges[edge_index - 1].to;

      if (distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index - 1].weight <
              distances[to_node]) {
        distances[to_node] =
            distances[from_node] + edges[edge_index - 1].weight;
        has_changed = 1u;
      }
    }

    if (!has_changed) {
      break;
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs Bellman-Ford over the edge list, relaxing each edge with a branchless
 * mask select. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_edge_list_with_branchless_relax(
    size_t node_count, const Edge *edges, size_t edge_count,
    size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;
      int64_t candidate_distance =
          (distances[from_node] < infinite_distance)
              ? (distances[from_node] + edges[edge_index].weight)
              : infinite_distance;
      uint64_t improved_mask =
          0u - (uint64_t)(candidate_distance < distances[to_node]);

      distances[to_node] =
          (int64_t)(((uint64_t)candidate_distance & improved_mask) |
                    ((uint64_t)distances[to_node] & ~improved_mask));
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs Bellman-Ford over the edge list, then checks whether any edge can still
 * be relaxed. Returns 1 if a negative cycle is reachable, otherwise 0.
 */
static uint32_t bellman_ford_edge_list_detect_negative_cycle(
    size_t node_count, const Edge *edges, size_t edge_count,
    size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index].weight <
              distances[to_node]) {
        distances[to_node] = distances[from_node] + edges[edge_index].weight;
      }
    }
  }

  for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
    uint32_t from_node = edges[edge_index].from;
    uint32_t to_node = edges[edge_index].to;

    if (distances[from_node] < infinite_distance &&
        distances[from_node] + edges[edge_index].weight < distances[to_node]) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Runs Bellman-Ford over the edge list, then counts the parent links from
 * destination back to source. Returns the number of hops on that path, capped
 * at node_count.
 */
static uint32_t bellman_ford_edge_list_with_parent_reconstruction(
    size_t node_count, const Edge *edges, size_t edge_count, size_t source_node,
    size_t destination_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];
  uint32_t parents[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
    parents[i] = (uint32_t)node_count;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    uint8_t has_changed = 0u;

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index].weight <
              distances[to_node]) {
        distances[to_node] = distances[from_node] + edges[edge_index].weight;
        parents[to_node] = from_node;
        has_changed = 1u;
      }
    }

    if (!has_changed) {
      break;
    }
  }

  uint32_t hop_count = 0u;

  for (size_t current_node = destination_node;
       current_node != source_node && parents[current_node] < node_count &&
       hop_count < node_count;
       current_node = parents[current_node]) {
    ++hop_count;
  }

  return hop_count;
}

/*
 * Runs Bellman-Ford over the edge list, reading distances from the previous
 * pass and writing the next. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_edge_list_with_double_buffer(size_t node_count,
                                                         const Edge *edges,
                                                         size_t edge_count,
                                                         size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t previous_distances[MAX_NODE_COUNT];
  int64_t current_distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    previous_distances[i] = infinite_distance;
  }

  previous_distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    for (size_t i = 0; i < node_count; ++i) {
      current_distances[i] = previous_distances[i];
    }

    uint8_t has_changed = 0u;

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (previous_distances[from_node] < infinite_distance &&
          previous_distances[from_node] + edges[edge_index].weight <
              current_distances[to_node]) {
        current_distances[to_node] =
            previous_distances[from_node] + edges[edge_index].weight;
        has_changed = 1u;
      }
    }

    for (size_t i = 0; i < node_count; ++i) {
      previous_distances[i] = current_distances[i];
    }

    if (!has_changed) {
      break;
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum +=
        (previous_distances[i] < infinite_distance) ? previous_distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs at most max_hops passes of Bellman-Ford over the edge list.
 * Returns the distance to destination_node, or -1 if it is still unreachable.
 */
static int64_t bellman_ford_edge_list_with_hop_bound(
    size_t node_count, const Edge *edges, size_t edge_count, size_t source_node,
    size_t destination_node, size_t max_hops) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t previous_distances[MAX_NODE_COUNT];
  int64_t current_distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    previous_distances[i] = infinite_distance;
  }

  previous_distances[source_node] = 0;

  for (size_t hop_index = 0; hop_index < max_hops; ++hop_index) {
    for (size_t i = 0; i < node_count; ++i) {
      current_distances[i] = previous_distances[i];
    }

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (previous_distances[from_node] < infinite_distance &&
          previous_distances[from_node] + edges[edge_index].weight <
              current_distances[to_node]) {
        current_distances[to_node] =
            previous_distances[from_node] + edges[edge_index].weight;
      }
    }

    for (size_t i = 0; i < node_count; ++i) {
      previous_distances[i] = current_distances[i];
    }
  }

  return (previous_distances[destination_node] < infinite_distance)
             ? previous_distances[destination_node]
             : -1;
}

/*
 * Runs Bellman-Ford over the edge list, alternating a forward sweep with a
 * backward sweep on each pass. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_edge_list_with_alternating_sweeps(
    size_t node_count, const Edge *edges, size_t edge_count,
    size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];

  for (size_t i = 0; i < node_count; ++i) {
    distances[i] = infinite_distance;
  }

  distances[source_node] = 0;

  for (size_t pass_index = 1; pass_index < node_count; ++pass_index) {
    uint8_t has_changed = 0u;

    for (size_t edge_index = 0; edge_index < edge_count; ++edge_index) {
      uint32_t from_node = edges[edge_index].from;
      uint32_t to_node = edges[edge_index].to;

      if (from_node < to_node && distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index].weight <
              distances[to_node]) {
        distances[to_node] = distances[from_node] + edges[edge_index].weight;
        has_changed = 1u;
      }
    }

    for (size_t edge_index = edge_count; edge_index > 0; --edge_index) {
      uint32_t from_node = edges[edge_index - 1].from;
      uint32_t to_node = edges[edge_index - 1].to;

      if (from_node >= to_node && distances[from_node] < infinite_distance &&
          distances[from_node] + edges[edge_index - 1].weight <
              distances[to_node]) {
        distances[to_node] =
            distances[from_node] + edges[edge_index - 1].weight;
        has_changed = 1u;
      }
    }

    if (!has_changed) {
      break;
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs SPFA over the compressed sparse row graph with a first-in, first-out
 * queue. Returns the sum of the finite distances.
 */
static int64_t bellman_ford_compressed_sparse_row_spfa_fifo(
    const CompressedSparseRowSigned *graph, size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];
  uint32_t node_queue[QUEUE_CAPACITY];
  uint8_t in_queue[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = infinite_distance;
  }

  size_t queue_head = 0;
  size_t queue_tail = 0;

  distances[source_node] = 0;
  node_queue[queue_tail++] = (uint32_t)source_node;
  in_queue[source_node] = 1u;

  while (queue_head != queue_tail) {
    uint32_t current_node = node_queue[queue_head];

    queue_head = (queue_head + 1u) % QUEUE_CAPACITY;
    in_queue[current_node] = 0u;

    for (size_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (distances[current_node] + graph->edge_weights[edge_index] <
          distances[target_node]) {
        distances[target_node] =
            distances[current_node] + graph->edge_weights[edge_index];

        if (!in_queue[target_node]) {
          node_queue[queue_tail] = target_node;
          queue_tail = (queue_tail + 1u) % QUEUE_CAPACITY;
          in_queue[target_node] = 1u;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs SPFA over the compressed sparse row graph, putting a node at the front
 * of the queue when its distance is smaller than the front node's distance.
 * Returns the sum of the finite distances.
 */
static int64_t bellman_ford_compressed_sparse_row_spfa_smallest_label_first(
    const CompressedSparseRowSigned *graph, size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];
  uint32_t deque_nodes[QUEUE_CAPACITY];
  uint8_t in_queue[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = infinite_distance;
  }

  size_t queue_head = 0;
  size_t queue_tail = 0;

  distances[source_node] = 0;
  deque_nodes[queue_tail++] = (uint32_t)source_node;
  in_queue[source_node] = 1u;

  while (queue_head != queue_tail) {
    uint32_t current_node = deque_nodes[queue_head];

    queue_head = (queue_head + 1u) % QUEUE_CAPACITY;
    in_queue[current_node] = 0u;

    for (size_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (distances[current_node] + graph->edge_weights[edge_index] <
          distances[target_node]) {
        distances[target_node] =
            distances[current_node] + graph->edge_weights[edge_index];

        if (!in_queue[target_node]) {
          if (queue_head != queue_tail &&
              distances[target_node] < distances[deque_nodes[queue_head]]) {
            queue_head = (queue_head + (QUEUE_CAPACITY - 1u)) % QUEUE_CAPACITY;
            deque_nodes[queue_head] = target_node;
          } else {
            deque_nodes[queue_tail] = target_node;
            queue_tail = (queue_tail + 1u) % QUEUE_CAPACITY;
          }

          in_queue[target_node] = 1u;
        }
      }
    }
  }

  int64_t distance_sum = 0;

  for (size_t i = 0; i < graph->node_count; ++i) {
    distance_sum += (distances[i] < infinite_distance) ? distances[i] : 0;
  }

  return distance_sum;
}

/*
 * Runs SPFA over the compressed sparse row graph and stops when a node is
 * relaxed too many times. Returns 1 if a negative cycle is detected, otherwise
 * 0.
 */
static uint32_t bellman_ford_compressed_sparse_row_spfa_detect_negative_cycle(
    const CompressedSparseRowSigned *graph, size_t source_node) {
  const int64_t infinite_distance = INT64_MAX / 4;
  int64_t distances[MAX_NODE_COUNT];
  uint32_t node_queue[QUEUE_CAPACITY];
  uint32_t visit_counts[MAX_NODE_COUNT] = {0};
  uint8_t in_queue[MAX_NODE_COUNT] = {0};

  for (size_t i = 0; i < graph->node_count; ++i) {
    distances[i] = infinite_distance;
  }

  size_t queue_head = 0;
  size_t queue_tail = 0;

  distances[source_node] = 0;
  node_queue[queue_tail++] = (uint32_t)source_node;
  in_queue[source_node] = 1u;
  visit_counts[source_node] = 1u;

  while (queue_head != queue_tail) {
    uint32_t current_node = node_queue[queue_head];

    queue_head = (queue_head + 1u) % QUEUE_CAPACITY;
    in_queue[current_node] = 0u;

    for (size_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (distances[current_node] + graph->edge_weights[edge_index] <
          distances[target_node]) {
        distances[target_node] =
            distances[current_node] + graph->edge_weights[edge_index];

        if (!in_queue[target_node]) {
          if (++visit_counts[target_node] >= graph->node_count) {
            return 1u;
          }

          node_queue[queue_tail] = target_node;
          queue_tail = (queue_tail + 1u) % QUEUE_CAPACITY;
          in_queue[target_node] = 1u;
        }
      }
    }
  }

  return 0u;
}

/*
 * Merges a neighbor's advertised distance vector into this node's routing
 * table. A route changes only when going through the neighbor is strictly
 * shorter. Returns the number of routes that changed.
 */
uint32_t bellman_ford_merge_distance_vector(int64_t *table_distances,
                                            uint32_t *table_next_hops,
                                            const int64_t *advertised_distances,
                                            size_t destination_count,
                                            uint32_t neighbor_node,
                                            int64_t link_cost) {
  const int64_t infinite_distance = INT64_MAX / 4;
  uint32_t changed_route_count = 0u;

  for (size_t destination = 0; destination < destination_count; ++destination) {
    if (advertised_distances[destination] >= infinite_distance) {
      continue;
    }

    int64_t candidate_distance = advertised_distances[destination] + link_cost;

    if (candidate_distance < table_distances[destination]) {
      table_distances[destination] = candidate_distance;
      table_next_hops[destination] = neighbor_node;
      ++changed_route_count;
    }
  }

  return changed_route_count;
}

int main(int argc, char **argv) {
  const size_t node_count = NODE_COUNT;
  uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL)
                                        ? (uint32_t)(unsigned char)argv[0][0]
                                        : 0u);
  Edge edges[MAX_EDGE_COUNT];
  size_t row_ptr[NODE_COUNT + 1];
  size_t edge_count = 0;
  uint32_t column_indices[MAX_EDGE_COUNT];
  int64_t edge_weights[MAX_EDGE_COUNT];

  for (size_t node_index = 0; node_index < node_count; ++node_index) {
    row_ptr[node_index] = edge_count;

    for (size_t neighbor_offset = 1; neighbor_offset <= OUT_DEGREE;
         ++neighbor_offset) {
      size_t target_node = (node_index + neighbor_offset) % node_count;
      int64_t weight =
          (int64_t)((seed +
                     (uint32_t)(node_index * 5u + neighbor_offset * 7u)) %
                    WEIGHT_MODULUS) +
          ((neighbor_offset == OUT_DEGREE && node_index % 4 == 0) ? -1 : 1);

      edges[edge_count] =
          (Edge){(uint32_t)node_index, (uint32_t)target_node, weight};
      column_indices[edge_count] = (uint32_t)target_node;
      edge_weights[edge_count] = weight;
      ++edge_count;
    }
  }

  row_ptr[node_count] = edge_count;

  CompressedSparseRowSigned graph = {node_count, row_ptr, column_indices,
                                     edge_weights};
  uint64_t accumulator = 0u;

  accumulator ^=
      (uint64_t)bellman_ford_edge_list_basic(node_count, edges, edge_count, 0);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_early_exit(
      node_count, edges, edge_count, 0);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_reverse_order(
      node_count, edges, edge_count, 0);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_branchless_relax(
      node_count, edges, edge_count, 0);
  accumulator ^= (uint64_t)bellman_ford_edge_list_detect_negative_cycle(
      node_count, edges, edge_count, 0);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_parent_reconstruction(
      node_count, edges, edge_count, 0, 12);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_double_buffer(
      node_count, edges, edge_count, 0);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_hop_bound(
      node_count, edges, edge_count, 0, 12, 6);
  accumulator ^= (uint64_t)bellman_ford_edge_list_with_alternating_sweeps(
      node_count, edges, edge_count, 0);
  accumulator ^=
      (uint64_t)bellman_ford_compressed_sparse_row_spfa_fifo(&graph, 0);
  accumulator ^=
      (uint64_t)bellman_ford_compressed_sparse_row_spfa_smallest_label_first(
          &graph, 0);
  accumulator ^=
      (uint64_t)bellman_ford_compressed_sparse_row_spfa_detect_negative_cycle(
          &graph, 0);
  accumulator ^=
      (uint64_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);

  int64_t routing_distances[NODE_COUNT];
  uint32_t routing_next_hops[NODE_COUNT];
  int64_t neighbor_distances[NODE_COUNT];

  for (size_t destination = 0; destination < node_count; ++destination) {
    routing_distances[destination] = INT64_MAX / 4;
    routing_next_hops[destination] = 0u;
    neighbor_distances[destination] =
        (int64_t)destination * 3 + (int64_t)(seed % 5u);
  }

  routing_distances[0] = 0;
  uint32_t merged_route_count =
      bellman_ford_merge_distance_vector(routing_distances, routing_next_hops,
                                         neighbor_distances, node_count, 1u, 2);

  return (int)((accumulator ^ merged_route_count) & 0x7fu);
}
