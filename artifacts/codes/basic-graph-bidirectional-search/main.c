// @esw loop array char struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BIDIRECTIONAL_MAX_NODE_COUNT 64u
#define BIDIRECTIONAL_INFINITY UINT32_MAX
#define DEMO_NODE_COUNT 16u
#define DEMO_EDGE_CAPACITY 96u
#define DEMO_CHORD_OFFSET 4u
#define DEMO_DESTINATION_BASE 8u
#define EXIT_CODE_MASK 0x7fu

struct CompressedSparseRow {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t node_count;
};

struct DirectedGraph {
  struct CompressedSparseRow forward;
  struct CompressedSparseRow reverse;
};

/*
 * Searches from both ends over an adjacency matrix, expanding one node per
 * turn. Returns the shortest path length, or BIDIRECTIONAL_INFINITY if no path
 * exists.
 */
static uint32_t bidirectional_search_matrix_alternating(
    const uint8_t *adjacency_matrix, uint32_t node_count, uint32_t source_node,
    uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  uint32_t turn = 0u;
  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t *current_queue = (turn == 0u) ? forward_queue : backward_queue;
    uint32_t *current_head = (turn == 0u) ? &forward_head : &backward_head;
    uint32_t *current_tail = (turn == 0u) ? &forward_tail : &backward_tail;
    uint32_t *current_distances =
        (turn == 0u) ? forward_distances : backward_distances;
    uint32_t *other_distances =
        (turn == 0u) ? backward_distances : forward_distances;
    uint32_t node = current_queue[(*current_head)++];
    size_t row_offset = (size_t)node * (size_t)node_count;

    for (uint32_t neighbor = 0u; neighbor < node_count; ++neighbor) {
      if (adjacency_matrix[row_offset + (size_t)neighbor] != 0u &&
          current_distances[neighbor] == BIDIRECTIONAL_INFINITY) {
        current_distances[neighbor] = current_distances[node] + 1u;
        if (other_distances[neighbor] != BIDIRECTIONAL_INFINITY) {
          return current_distances[neighbor] + other_distances[neighbor];
        }
        current_queue[(*current_tail)++] = neighbor;
      }
    }
    turn ^= 1u;
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches from both ends over an adjacency matrix, always expanding the
 * smaller frontier. Returns the shortest path length, or BIDIRECTIONAL_INFINITY
 * if no path exists.
 */
static uint32_t bidirectional_search_matrix_smaller_frontier(
    const uint8_t *adjacency_matrix, uint32_t node_count, uint32_t source_node,
    uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t side =
        ((forward_tail - forward_head) <= (backward_tail - backward_head)) ? 0u
                                                                           : 1u;
    uint32_t *current_queue = (side == 0u) ? forward_queue : backward_queue;
    uint32_t *current_head = (side == 0u) ? &forward_head : &backward_head;
    uint32_t *current_tail = (side == 0u) ? &forward_tail : &backward_tail;
    uint32_t *current_distances =
        (side == 0u) ? forward_distances : backward_distances;
    uint32_t *other_distances =
        (side == 0u) ? backward_distances : forward_distances;
    uint32_t node = current_queue[(*current_head)++];
    size_t row_offset = (size_t)node * (size_t)node_count;

    for (uint32_t neighbor = 0u; neighbor < node_count; ++neighbor) {
      if (adjacency_matrix[row_offset + (size_t)neighbor] != 0u &&
          current_distances[neighbor] == BIDIRECTIONAL_INFINITY) {
        current_distances[neighbor] = current_distances[node] + 1u;
        if (other_distances[neighbor] != BIDIRECTIONAL_INFINITY) {
          return current_distances[neighbor] + other_distances[neighbor];
        }
        current_queue[(*current_tail)++] = neighbor;
      }
    }
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Expands one node from the current queue along the graph's edges.
 * Returns the meeting distance sum when the other side is reached, or
 * BIDIRECTIONAL_INFINITY otherwise.
 */
static uint32_t bidirectional_search_csr_step(
    const struct CompressedSparseRow *graph, uint32_t *queue,
    uint32_t *queue_head, uint32_t *queue_tail, uint32_t *distances,
    const uint32_t *other_distances, uint32_t *meeting_node) {
  uint32_t node = queue[(*queue_head)++];

  for (uint32_t edge_index = graph->offsets[node];
       edge_index < graph->offsets[node + 1u]; ++edge_index) {
    uint32_t neighbor = graph->edges[edge_index];

    if (distances[neighbor] == BIDIRECTIONAL_INFINITY) {
      distances[neighbor] = distances[node] + 1u;
      if (other_distances[neighbor] != BIDIRECTIONAL_INFINITY) {
        *meeting_node = neighbor;
        return distances[neighbor] + other_distances[neighbor];
      }
      queue[(*queue_tail)++] = neighbor;
    }
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches from both ends over a graph in CSR form, expanding one node per
 * turn. Returns the shortest path length, or BIDIRECTIONAL_INFINITY if no path
 * exists.
 */
static uint32_t
bidirectional_search_csr_alternating(const struct CompressedSparseRow *graph,
                                     uint32_t source_node,
                                     uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = 0u;
  uint32_t turn = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t distance =
        (turn == 0u)
            ? bidirectional_search_csr_step(graph, forward_queue, &forward_head,
                                            &forward_tail, forward_distances,
                                            backward_distances, &meeting_node)
            : bidirectional_search_csr_step(
                  graph, backward_queue, &backward_head, &backward_tail,
                  backward_distances, forward_distances, &meeting_node);
    if (distance != BIDIRECTIONAL_INFINITY) {
      return distance;
    }
    turn ^= 1u;
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches from both ends over a graph in CSR form, always expanding the
 * smaller frontier. Returns the shortest path length, or BIDIRECTIONAL_INFINITY
 * if no path exists.
 */
static uint32_t bidirectional_search_csr_smaller_frontier(
    const struct CompressedSparseRow *graph, uint32_t source_node,
    uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t distance =
        ((forward_tail - forward_head) <= (backward_tail - backward_head))
            ? bidirectional_search_csr_step(graph, forward_queue, &forward_head,
                                            &forward_tail, forward_distances,
                                            backward_distances, &meeting_node)
            : bidirectional_search_csr_step(
                  graph, backward_queue, &backward_head, &backward_tail,
                  backward_distances, forward_distances, &meeting_node);
    if (distance != BIDIRECTIONAL_INFINITY) {
      return distance;
    }
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches a directed graph from both ends, expanding forward and reverse edges
 * in turns. Returns the shortest path length, or BIDIRECTIONAL_INFINITY if no
 * path exists.
 */
static uint32_t
bidirectional_search_digraph_alternating(const struct DirectedGraph *graph,
                                         uint32_t source_node,
                                         uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->forward.node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = 0u;
  uint32_t turn = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t distance =
        (turn == 0u)
            ? bidirectional_search_csr_step(
                  &graph->forward, forward_queue, &forward_head, &forward_tail,
                  forward_distances, backward_distances, &meeting_node)
            : bidirectional_search_csr_step(&graph->reverse, backward_queue,
                                            &backward_head, &backward_tail,
                                            backward_distances,
                                            forward_distances, &meeting_node);
    if (distance != BIDIRECTIONAL_INFINITY) {
      return distance;
    }
    turn ^= 1u;
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches a directed graph from both ends, always expanding the smaller
 * frontier. Returns the shortest path length, or BIDIRECTIONAL_INFINITY if no
 * path exists.
 */
static uint32_t
bidirectional_search_digraph_smaller_frontier(const struct DirectedGraph *graph,
                                              uint32_t source_node,
                                              uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->forward.node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t distance =
        ((forward_tail - forward_head) <= (backward_tail - backward_head))
            ? bidirectional_search_csr_step(
                  &graph->forward, forward_queue, &forward_head, &forward_tail,
                  forward_distances, backward_distances, &meeting_node)
            : bidirectional_search_csr_step(&graph->reverse, backward_queue,
                                            &backward_head, &backward_tail,
                                            backward_distances,
                                            forward_distances, &meeting_node);
    if (distance != BIDIRECTIONAL_INFINITY) {
      return distance;
    }
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches a graph in CSR form using visited bitsets, checking for overlap
 * before each step. Returns the number of steps taken, or 0 if the searches
 * never overlap.
 */
static uint32_t
bidirectional_search_csr_bitset_meet(const struct CompressedSparseRow *graph,
                                     uint32_t source_node,
                                     uint32_t destination_node) {
  uint64_t forward_visited = 1ull << source_node;
  uint64_t backward_visited = 1ull << destination_node;
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t step_count = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    if ((forward_visited & backward_visited) != 0ull) {
      return step_count;
    }

    uint32_t side = (step_count & 0x1u);
    uint32_t node = (side == 0u) ? forward_queue[forward_head++]
                                 : backward_queue[backward_head++];
    uint64_t *current_visited =
        (side == 0u) ? &forward_visited : &backward_visited;
    uint32_t *current_queue = (side == 0u) ? forward_queue : backward_queue;
    uint32_t *current_tail = (side == 0u) ? &forward_tail : &backward_tail;

    for (uint32_t edge_index = graph->offsets[node];
         edge_index < graph->offsets[node + 1u]; ++edge_index) {
      uint32_t neighbor = graph->edges[edge_index];

      if ((*current_visited & (1ull << neighbor)) == 0ull) {
        *current_visited |= (1ull << neighbor);
        current_queue[(*current_tail)++] = neighbor;
      }
    }
    ++step_count;
  }

  return 0u;
}

/*
 * Searches a graph in CSR form and reports the node where the two searches
 * meet. Returns the meeting node, or BIDIRECTIONAL_INFINITY if no path exists.
 */
static uint32_t
bidirectional_search_csr_meeting_node(const struct CompressedSparseRow *graph,
                                      uint32_t source_node,
                                      uint32_t destination_node) {
  if (source_node == destination_node) {
    return source_node;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = BIDIRECTIONAL_INFINITY;
  uint32_t turn = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t distance =
        (turn == 0u)
            ? bidirectional_search_csr_step(graph, forward_queue, &forward_head,
                                            &forward_tail, forward_distances,
                                            backward_distances, &meeting_node)
            : bidirectional_search_csr_step(
                  graph, backward_queue, &backward_head, &backward_tail,
                  backward_distances, forward_distances, &meeting_node);
    if (distance != BIDIRECTIONAL_INFINITY) {
      return meeting_node;
    }
    turn ^= 1u;
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches a graph in CSR form and returns the distance sum at the first touch
 * between the two searches. Returns the path length, or BIDIRECTIONAL_INFINITY
 * if no path exists.
 */
static uint32_t
bidirectional_search_csr_early_touch(const struct CompressedSparseRow *graph,
                                     uint32_t source_node,
                                     uint32_t destination_node) {
  if (source_node == destination_node) {
    return 0u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t forward_node = forward_queue[forward_head++];

    for (uint32_t edge_index = graph->offsets[forward_node];
         edge_index < graph->offsets[forward_node + 1u]; ++edge_index) {
      uint32_t neighbor = graph->edges[edge_index];

      if (backward_distances[neighbor] != BIDIRECTIONAL_INFINITY) {
        return forward_distances[forward_node] + 1u +
               backward_distances[neighbor];
      }
      if (forward_distances[neighbor] == BIDIRECTIONAL_INFINITY) {
        forward_distances[neighbor] = forward_distances[forward_node] + 1u;
        forward_queue[forward_tail++] = neighbor;
      }
    }

    uint32_t backward_node = backward_queue[backward_head++];

    for (uint32_t edge_index = graph->offsets[backward_node];
         edge_index < graph->offsets[backward_node + 1u]; ++edge_index) {
      uint32_t neighbor = graph->edges[edge_index];

      if (forward_distances[neighbor] != BIDIRECTIONAL_INFINITY) {
        return backward_distances[backward_node] + 1u +
               forward_distances[neighbor];
      }
      if (backward_distances[neighbor] == BIDIRECTIONAL_INFINITY) {
        backward_distances[neighbor] = backward_distances[backward_node] + 1u;
        backward_queue[backward_tail++] = neighbor;
      }
    }
  }

  return BIDIRECTIONAL_INFINITY;
}

/*
 * Searches a graph in CSR form, recording parents, and sums the node labels
 * along the found path. Returns the checksum of the path, or 0 if no path
 * exists.
 */
static uint32_t
bidirectional_search_csr_path_checksum(const struct CompressedSparseRow *graph,
                                       uint32_t source_node,
                                       uint32_t destination_node) {
  if (source_node == destination_node) {
    return source_node + 1u;
  }

  uint32_t forward_parents[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_parents[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_parents[i] = BIDIRECTIONAL_INFINITY;
    backward_parents[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = BIDIRECTIONAL_INFINITY;
  uint32_t turn = 0u;
  forward_parents[source_node] = source_node;
  backward_parents[destination_node] = destination_node;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail &&
         meeting_node == BIDIRECTIONAL_INFINITY) {
    uint32_t *current_queue = (turn == 0u) ? forward_queue : backward_queue;
    uint32_t *current_head = (turn == 0u) ? &forward_head : &backward_head;
    uint32_t *current_tail = (turn == 0u) ? &forward_tail : &backward_tail;
    uint32_t *current_parents =
        (turn == 0u) ? forward_parents : backward_parents;
    uint32_t *other_parents = (turn == 0u) ? backward_parents : forward_parents;
    uint32_t node = current_queue[(*current_head)++];

    for (uint32_t edge_index = graph->offsets[node];
         edge_index < graph->offsets[node + 1u]; ++edge_index) {
      uint32_t neighbor = graph->edges[edge_index];

      if (current_parents[neighbor] == BIDIRECTIONAL_INFINITY) {
        current_parents[neighbor] = node;
        if (other_parents[neighbor] != BIDIRECTIONAL_INFINITY) {
          meeting_node = neighbor;
          break;
        }
        current_queue[(*current_tail)++] = neighbor;
      }
    }
    turn ^= 1u;
  }

  if (meeting_node == BIDIRECTIONAL_INFINITY) {
    return 0u;
  }

  uint32_t checksum = meeting_node + 1u;
  for (uint32_t current_node = meeting_node; current_node != source_node;
       current_node = forward_parents[current_node]) {
    checksum += forward_parents[current_node] + 1u;
  }
  for (uint32_t current_node = meeting_node; current_node != destination_node;
       current_node = backward_parents[current_node]) {
    checksum += backward_parents[current_node] + 1u;
  }

  return checksum;
}

/*
 * Counts how many expansion steps the CSR search performs before it finishes.
 * Returns the expansion count, or 1 if the source and destination are equal.
 */
static uint32_t
bidirectional_search_csr_expanded_count(const struct CompressedSparseRow *graph,
                                        uint32_t source_node,
                                        uint32_t destination_node) {
  if (source_node == destination_node) {
    return 1u;
  }

  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  uint32_t forward_head = 0u;
  uint32_t forward_tail = 0u;
  uint32_t backward_head = 0u;
  uint32_t backward_tail = 0u;
  uint32_t meeting_node = 0u;
  uint32_t expansion_count = 0u;
  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  forward_queue[forward_tail++] = source_node;
  backward_queue[backward_tail++] = destination_node;

  while (forward_head < forward_tail && backward_head < backward_tail) {
    ++expansion_count;
    uint32_t distance =
        ((forward_tail - forward_head) <= (backward_tail - backward_head))
            ? bidirectional_search_csr_step(graph, forward_queue, &forward_head,
                                            &forward_tail, forward_distances,
                                            backward_distances, &meeting_node)
            : bidirectional_search_csr_step(
                  graph, backward_queue, &backward_head, &backward_tail,
                  backward_distances, forward_distances, &meeting_node);
    if (distance != BIDIRECTIONAL_INFINITY) {
      return expansion_count;
    }
  }

  return expansion_count;
}

/*
 * Searches a graph in CSR form using raw pointers into the queues and distance
 * arrays. Returns the shortest path length, or BIDIRECTIONAL_INFINITY if no
 * path exists.
 */
static uint32_t
bidirectional_search_csr_ptr_walk(const struct CompressedSparseRow *graph,
                                  uint32_t source_node,
                                  uint32_t destination_node) {
  uint32_t forward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_distances[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t forward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t backward_queue[BIDIRECTIONAL_MAX_NODE_COUNT];
  uint32_t *forward_head = forward_queue;
  uint32_t *forward_tail = forward_queue;
  uint32_t *backward_head = backward_queue;
  uint32_t *backward_tail = backward_queue;

  if (source_node == destination_node) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    forward_distances[i] = BIDIRECTIONAL_INFINITY;
    backward_distances[i] = BIDIRECTIONAL_INFINITY;
  }

  forward_distances[source_node] = 0u;
  backward_distances[destination_node] = 0u;
  *forward_tail++ = source_node;
  *backward_tail++ = destination_node;

  uint32_t turn = 0u;
  while (forward_head < forward_tail && backward_head < backward_tail) {
    uint32_t node = (turn == 0u) ? *forward_head++ : *backward_head++;
    uint32_t *current_distances =
        (turn == 0u) ? forward_distances : backward_distances;
    uint32_t *other_distances =
        (turn == 0u) ? backward_distances : forward_distances;
    uint32_t **current_tail_pointer =
        (turn == 0u) ? &forward_tail : &backward_tail;
    const uint32_t *edge_pointer = graph->edges + graph->offsets[node];
    const uint32_t *edge_end = graph->edges + graph->offsets[node + 1u];

    while (edge_pointer < edge_end) {
      uint32_t neighbor = *edge_pointer++;

      if (current_distances[neighbor] == BIDIRECTIONAL_INFINITY) {
        current_distances[neighbor] = current_distances[node] + 1u;
        if (other_distances[neighbor] != BIDIRECTIONAL_INFINITY) {
          return current_distances[neighbor] + other_distances[neighbor];
        }
        *(*current_tail_pointer)++ = neighbor;
      }
    }
    turn ^= 1u;
  }

  return BIDIRECTIONAL_INFINITY;
}

int main(int argc, char **argv) {
  bool has_program_name = (argc > 0 && argv != NULL && argv[0] != NULL);
  uint32_t program_name_character =
      has_program_name ? (uint32_t)(unsigned char)argv[0][0] : 0u;
  uint32_t seed = (uint32_t)argc ^ program_name_character;
  const uint32_t node_count = DEMO_NODE_COUNT;
  uint8_t adjacency_matrix[DEMO_NODE_COUNT * DEMO_NODE_COUNT];
  uint32_t forward_offsets[DEMO_NODE_COUNT + 1u];
  uint32_t reverse_offsets[DEMO_NODE_COUNT + 1u];
  uint32_t forward_edges[DEMO_EDGE_CAPACITY];
  uint32_t reverse_edges[DEMO_EDGE_CAPACITY];
  uint32_t forward_edge_count = 0u;
  uint32_t reverse_edge_count = 0u;

  for (uint32_t i = 0u; i < node_count * node_count; ++i) {
    adjacency_matrix[i] = 0u;
  }

  for (uint32_t node = 0u; node < node_count; ++node) {
    uint32_t ring_neighbor = (node + 1u) % node_count;
    uint32_t chord_neighbor =
        (node + DEMO_CHORD_OFFSET + (seed & 0x1u)) % node_count;

    adjacency_matrix[(size_t)node * node_count + ring_neighbor] = 1u;
    adjacency_matrix[(size_t)ring_neighbor * node_count + node] = 1u;
    adjacency_matrix[(size_t)node * node_count + chord_neighbor] = 1u;
    adjacency_matrix[(size_t)chord_neighbor * node_count + node] = 1u;
  }

  for (uint32_t node = 0u; node < node_count; ++node) {
    forward_offsets[node] = forward_edge_count;
    reverse_offsets[node] = reverse_edge_count;

    for (uint32_t neighbor = 0u; neighbor < node_count; ++neighbor) {
      if (adjacency_matrix[(size_t)node * node_count + neighbor] != 0u) {
        forward_edges[forward_edge_count++] = neighbor;
      }
      if (adjacency_matrix[(size_t)neighbor * node_count + node] != 0u) {
        reverse_edges[reverse_edge_count++] = neighbor;
      }
    }
  }
  forward_offsets[node_count] = forward_edge_count;
  reverse_offsets[node_count] = reverse_edge_count;

  struct CompressedSparseRow csr_graph = {forward_offsets, forward_edges,
                                          node_count};
  struct DirectedGraph directed_graph = {
      {forward_offsets, forward_edges, node_count},
      {reverse_offsets, reverse_edges, node_count}};
  uint32_t source_node = seed & 0x3u;
  uint32_t destination_node = DEMO_DESTINATION_BASE | (seed & 0x3u);

  uint32_t accumulator = 0u;
  accumulator ^= bidirectional_search_matrix_alternating(
      adjacency_matrix, node_count, source_node, destination_node);
  accumulator ^=
      bidirectional_search_matrix_smaller_frontier(
          adjacency_matrix, node_count, source_node, destination_node)
      << 1u;
  accumulator ^= bidirectional_search_csr_alternating(&csr_graph, source_node,
                                                      destination_node);
  accumulator ^= bidirectional_search_csr_smaller_frontier(
                     &csr_graph, source_node, destination_node)
                 << 2u;
  accumulator ^= bidirectional_search_digraph_alternating(
      &directed_graph, source_node, destination_node);
  accumulator ^= bidirectional_search_digraph_smaller_frontier(
                     &directed_graph, source_node, destination_node)
                 << 1u;
  accumulator ^= bidirectional_search_csr_bitset_meet(&csr_graph, source_node,
                                                      destination_node);
  accumulator ^= bidirectional_search_csr_meeting_node(&csr_graph, source_node,
                                                       destination_node);
  accumulator ^= bidirectional_search_csr_early_touch(&csr_graph, source_node,
                                                      destination_node);
  accumulator ^= bidirectional_search_csr_path_checksum(&csr_graph, source_node,
                                                        destination_node);
  accumulator ^= bidirectional_search_csr_expanded_count(
      &csr_graph, source_node, destination_node);
  accumulator ^= bidirectional_search_csr_ptr_walk(&csr_graph, source_node,
                                                   destination_node);
  accumulator ^= (has_program_name && argv[0][0] == 0) ? 1u : 0u;

  return (int)(accumulator & EXIT_CODE_MASK);
}
