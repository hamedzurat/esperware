// @esw loop signed array struct char
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_GRAPH_NODES 20
#define MAX_GRAPH_EDGES 256
#define MAX_MATRIX_CELLS 256
#define MAX_SEARCH_NODES 16
#define QUEUE_INDEX_MASK 15u
#define NO_INDEX UINT32_MAX
#define LARGE_CAPACITY (INT64_MAX / 4)
#define SOURCE_SINK_CAPACITY (INT64_MAX / 8)
#define ACCUMULATOR_MULTIPLIER 31
#define EXIT_CODE_MASK 0x7fu
#define MAIN_NODE_COUNT 10u
#define MAIN_LEFT_COUNT 5u
#define MAIN_RIGHT_COUNT 5u

typedef struct {
  uint32_t target_node;
  uint32_t reverse_edge;
  uint32_t next_edge;
  int64_t capacity;
} EdmondsKarpEdge;

typedef struct {
  size_t node_count;
  uint32_t first_edge[MAX_GRAPH_NODES];
  EdmondsKarpEdge edges[MAX_GRAPH_EDGES];
  uint32_t edge_count;
} EdmondsKarpGraph;

typedef struct {
  size_t node_count;
  uint32_t offsets[MAX_GRAPH_NODES + 1];
  uint32_t target_node[MAX_GRAPH_EDGES];
  uint32_t reverse_edge[MAX_GRAPH_EDGES];
  int64_t capacity[MAX_GRAPH_EDGES];
} EdmondsKarpCsr;

/*
 * Clears the graph and sets its node count, with no edges.
 */
static void edmonds_karp_graph_init(EdmondsKarpGraph *graph,
                                    size_t node_count) {
  graph->node_count = node_count;
  graph->edge_count = 0u;

  for (size_t i = 0u; i < node_count; i++) {
    graph->first_edge[i] = NO_INDEX;
  }
}

/*
 * Adds a forward edge with the given capacity and its zero-capacity reverse
 * edge.
 */
static void edmonds_karp_graph_add_edge(EdmondsKarpGraph *graph,
                                        uint32_t from_node, uint32_t to_node,
                                        int64_t capacity) {
  uint32_t forward_index = graph->edge_count++;
  uint32_t backward_index = graph->edge_count++;

  graph->edges[forward_index] = (EdmondsKarpEdge){
      to_node, backward_index, graph->first_edge[from_node], capacity};
  graph->edges[backward_index] = (EdmondsKarpEdge){
      from_node, forward_index, graph->first_edge[to_node], 0};
  graph->first_edge[from_node] = forward_index;
  graph->first_edge[to_node] = backward_index;
}

/*
 * Builds an edge-list graph from every positive entry of the capacity matrix.
 */
static void edmonds_karp_build_graph(const int64_t *capacity, size_t node_count,
                                     EdmondsKarpGraph *graph) {
  edmonds_karp_graph_init(graph, node_count);

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0) {
        edmonds_karp_graph_add_edge(graph, (uint32_t)from_node,
                                    (uint32_t)to_node,
                                    capacity[from_node * node_count + to_node]);
      }
    }
  }
}

/*
 * Computes the maximum flow on the capacity matrix with a flat array queue.
 * Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_matrix_flat_queue(const int64_t *capacity,
                                              size_t node_count,
                                              size_t source_node,
                                              size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = capacity[i];
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent[MAX_SEARCH_NODES];
    uint32_t queue[MAX_SEARCH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    parent[source_node] = (uint32_t)source_node;
    queue[tail++] = (uint32_t)source_node;

    while (head < tail && parent[sink_node] == NO_INDEX) {
      size_t current_node = queue[head++];

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        if (parent[next_node] == NO_INDEX &&
            residual_capacity[current_node * node_count + next_node] > 0) {
          parent[next_node] = (uint32_t)current_node;
          queue[tail++] = (uint32_t)next_node;
        }
      }
    }

    if (parent[sink_node] == NO_INDEX) {
      break;
    }

    int64_t bottleneck_capacity = LARGE_CAPACITY;

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      int64_t path_capacity =
          residual_capacity[(size_t)parent[node] * node_count + node];

      if (path_capacity < bottleneck_capacity) {
        bottleneck_capacity = path_capacity;
      }
    }

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      size_t from_node = parent[node];

      residual_capacity[from_node * node_count + node] -= bottleneck_capacity;
      residual_capacity[node * node_count + from_node] += bottleneck_capacity;
    }

    total_flow += bottleneck_capacity;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on the capacity matrix with a ring-buffer queue.
 * Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_matrix_ring_queue(const int64_t *capacity,
                                              size_t node_count,
                                              size_t source_node,
                                              size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = capacity[i];
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent[MAX_SEARCH_NODES];
    uint32_t queue[MAX_SEARCH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    parent[source_node] = (uint32_t)source_node;
    queue[tail] = (uint32_t)source_node;
    tail = (tail + 1u) & QUEUE_INDEX_MASK;

    while (head != tail && parent[sink_node] == NO_INDEX) {
      size_t current_node = queue[head];

      head = (head + 1u) & QUEUE_INDEX_MASK;

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        if (parent[next_node] == NO_INDEX &&
            residual_capacity[current_node * node_count + next_node] > 0) {
          parent[next_node] = (uint32_t)current_node;
          queue[tail] = (uint32_t)next_node;
          tail = (tail + 1u) & QUEUE_INDEX_MASK;
        }
      }
    }

    if (parent[sink_node] == NO_INDEX) {
      break;
    }

    int64_t bottleneck_capacity = LARGE_CAPACITY;

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      int64_t path_capacity =
          residual_capacity[(size_t)parent[node] * node_count + node];

      if (path_capacity < bottleneck_capacity) {
        bottleneck_capacity = path_capacity;
      }
    }

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      size_t from_node = parent[node];

      residual_capacity[from_node * node_count + node] -= bottleneck_capacity;
      residual_capacity[node * node_count + from_node] += bottleneck_capacity;
    }

    total_flow += bottleneck_capacity;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on an edge-list graph, storing parent node and
 * parent edge. Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_edges_parent_edge(const int64_t *capacity,
                                              size_t node_count,
                                              size_t source_node,
                                              size_t sink_node) {
  EdmondsKarpGraph graph;

  edmonds_karp_build_graph(capacity, node_count, &graph);

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent_node[MAX_GRAPH_NODES];
    uint32_t parent_edge[MAX_GRAPH_NODES];
    uint32_t queue[MAX_GRAPH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent_node[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    parent_node[source_node] = (uint32_t)source_node;
    queue[tail++] = (uint32_t)source_node;

    while (head < tail && parent_node[sink_node] == NO_INDEX) {
      uint32_t current_node = queue[head++];

      for (uint32_t edge_index = graph.first_edge[current_node];
           edge_index != NO_INDEX;
           edge_index = graph.edges[edge_index].next_edge) {
        uint32_t next_node = graph.edges[edge_index].target_node;

        if (parent_node[next_node] == NO_INDEX &&
            graph.edges[edge_index].capacity > 0) {
          parent_node[next_node] = current_node;
          parent_edge[next_node] = edge_index;
          queue[tail++] = next_node;
        }
      }
    }

    if (parent_node[sink_node] == NO_INDEX) {
      break;
    }

    int64_t bottleneck_capacity = LARGE_CAPACITY;

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = parent_node[node]) {
      if (graph.edges[parent_edge[node]].capacity < bottleneck_capacity) {
        bottleneck_capacity = graph.edges[parent_edge[node]].capacity;
      }
    }

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = parent_node[node]) {
      uint32_t edge_index = parent_edge[node];

      graph.edges[edge_index].capacity -= bottleneck_capacity;
      graph.edges[graph.edges[edge_index].reverse_edge].capacity +=
          bottleneck_capacity;
    }

    total_flow += bottleneck_capacity;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on an edge-list graph, storing only the parent
 * edge. Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_edges_parent_only(const int64_t *capacity,
                                              size_t node_count,
                                              size_t source_node,
                                              size_t sink_node) {
  EdmondsKarpGraph graph;

  edmonds_karp_build_graph(capacity, node_count, &graph);

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent_edge[MAX_GRAPH_NODES];
    uint32_t queue[MAX_GRAPH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent_edge[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    queue[tail++] = (uint32_t)source_node;

    while (head < tail && parent_edge[sink_node] == NO_INDEX) {
      uint32_t current_node = queue[head++];

      for (uint32_t edge_index = graph.first_edge[current_node];
           edge_index != NO_INDEX;
           edge_index = graph.edges[edge_index].next_edge) {
        uint32_t next_node = graph.edges[edge_index].target_node;

        if (next_node != source_node && parent_edge[next_node] == NO_INDEX &&
            graph.edges[edge_index].capacity > 0) {
          parent_edge[next_node] = edge_index;
          queue[tail++] = next_node;
        }
      }
    }

    if (parent_edge[sink_node] == NO_INDEX) {
      break;
    }

    int64_t bottleneck_capacity = LARGE_CAPACITY;

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = graph.edges[graph.edges[parent_edge[node]].reverse_edge]
                    .target_node) {
      if (graph.edges[parent_edge[node]].capacity < bottleneck_capacity) {
        bottleneck_capacity = graph.edges[parent_edge[node]].capacity;
      }
    }

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = graph.edges[graph.edges[parent_edge[node]].reverse_edge]
                    .target_node) {
      uint32_t edge_index = parent_edge[node];

      graph.edges[edge_index].capacity -= bottleneck_capacity;
      graph.edges[graph.edges[edge_index].reverse_edge].capacity +=
          bottleneck_capacity;
    }

    total_flow += bottleneck_capacity;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on a compressed sparse row graph built from the
 * capacity matrix. Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_csr_bfs_flow(const int64_t *capacity,
                                         size_t node_count, size_t source_node,
                                         size_t sink_node) {
  EdmondsKarpCsr graph = {0};

  graph.node_count = node_count;

  uint32_t reverse_edge_map[MAX_MATRIX_CELLS] = {0};
  uint32_t position = 0u;

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    graph.offsets[from_node] = position;

    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0 ||
          capacity[to_node * node_count + from_node] > 0) {
        reverse_edge_map[from_node * node_count + to_node] = position;
        graph.target_node[position] = (uint32_t)to_node;
        graph.capacity[position] = capacity[from_node * node_count + to_node];
        position++;
      }
    }
  }

  graph.offsets[node_count] = position;

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (uint32_t edge_index = graph.offsets[from_node];
         edge_index < graph.offsets[from_node + 1u]; edge_index++) {
      graph.reverse_edge[edge_index] =
          reverse_edge_map[(size_t)graph.target_node[edge_index] * node_count +
                           from_node];
    }
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent_edge[MAX_GRAPH_NODES];
    uint32_t queue[MAX_GRAPH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent_edge[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    queue[tail++] = (uint32_t)source_node;

    while (head < tail && parent_edge[sink_node] == NO_INDEX) {
      uint32_t current_node = queue[head++];

      for (uint32_t edge_index = graph.offsets[current_node];
           edge_index < graph.offsets[current_node + 1u]; edge_index++) {
        uint32_t next_node = graph.target_node[edge_index];

        if (next_node != source_node && parent_edge[next_node] == NO_INDEX &&
            graph.capacity[edge_index] > 0) {
          parent_edge[next_node] = edge_index;
          queue[tail++] = next_node;
        }
      }
    }

    if (parent_edge[sink_node] == NO_INDEX) {
      break;
    }

    int64_t bottleneck_capacity = LARGE_CAPACITY;

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = graph.target_node[graph.reverse_edge[parent_edge[node]]]) {
      if (graph.capacity[parent_edge[node]] < bottleneck_capacity) {
        bottleneck_capacity = graph.capacity[parent_edge[node]];
      }
    }

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = graph.target_node[graph.reverse_edge[parent_edge[node]]]) {
      uint32_t edge_index = parent_edge[node];

      graph.capacity[edge_index] -= bottleneck_capacity;
      graph.capacity[graph.reverse_edge[edge_index]] += bottleneck_capacity;
    }

    total_flow += bottleneck_capacity;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on the capacity matrix, tracking the bottleneck
 * during the search. Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_bottleneck_tracked(const int64_t *capacity,
                                               size_t node_count,
                                               size_t source_node,
                                               size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = capacity[i];
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent[MAX_SEARCH_NODES];
    int64_t pushed_flow[MAX_SEARCH_NODES] = {0};
    uint32_t queue[MAX_SEARCH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    parent[source_node] = (uint32_t)source_node;
    pushed_flow[source_node] = LARGE_CAPACITY;
    queue[tail++] = (uint32_t)source_node;

    while (head < tail && pushed_flow[sink_node] == 0) {
      size_t current_node = queue[head++];

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        if (parent[next_node] == NO_INDEX &&
            residual_capacity[current_node * node_count + next_node] > 0) {
          parent[next_node] = (uint32_t)current_node;
          pushed_flow[next_node] =
              (pushed_flow[current_node] <
               residual_capacity[current_node * node_count + next_node])
                  ? pushed_flow[current_node]
                  : residual_capacity[current_node * node_count + next_node];
          queue[tail++] = (uint32_t)next_node;
        }
      }
    }

    if (pushed_flow[sink_node] == 0) {
      break;
    }

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      size_t from_node = parent[node];

      residual_capacity[from_node * node_count + node] -=
          pushed_flow[sink_node];
      residual_capacity[node * node_count + from_node] +=
          pushed_flow[sink_node];
    }

    total_flow += pushed_flow[sink_node];
  }

  return total_flow;
}

/*
 * Computes the maximum flow on an edge-list graph where every edge has unit
 * capacity. Returns the total flow from source to sink.
 */
static int64_t edmonds_karp_unit_capacity_edges(const int64_t *capacity,
                                                size_t node_count,
                                                size_t source_node,
                                                size_t sink_node) {
  EdmondsKarpGraph graph;

  edmonds_karp_graph_init(&graph, node_count);

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0) {
        edmonds_karp_graph_add_edge(&graph, (uint32_t)from_node,
                                    (uint32_t)to_node, 1);
      }
    }
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent_edge[MAX_GRAPH_NODES];
    uint32_t queue[MAX_GRAPH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent_edge[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    queue[tail++] = (uint32_t)source_node;

    while (head < tail && parent_edge[sink_node] == NO_INDEX) {
      uint32_t current_node = queue[head++];

      for (uint32_t edge_index = graph.first_edge[current_node];
           edge_index != NO_INDEX;
           edge_index = graph.edges[edge_index].next_edge) {
        uint32_t next_node = graph.edges[edge_index].target_node;

        if (next_node != source_node && parent_edge[next_node] == NO_INDEX &&
            graph.edges[edge_index].capacity > 0) {
          parent_edge[next_node] = edge_index;
          queue[tail++] = next_node;
        }
      }
    }

    if (parent_edge[sink_node] == NO_INDEX) {
      break;
    }

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = graph.edges[graph.edges[parent_edge[node]].reverse_edge]
                    .target_node) {
      uint32_t edge_index = parent_edge[node];

      graph.edges[edge_index].capacity -= 1;
      graph.edges[graph.edges[edge_index].reverse_edge].capacity += 1;
    }

    total_flow += 1;
  }

  return total_flow;
}

/*
 * Computes the maximum flow from a set of source nodes to a set of sink nodes.
 * Returns the total flow through the extended network.
 */
static int64_t edmonds_karp_multi_source_sink(const int64_t *capacity,
                                              size_t node_count,
                                              uint32_t source_mask,
                                              uint32_t sink_mask) {
  size_t extended_node_count = node_count + 2u;
  int64_t extended_capacity[MAX_MATRIX_CELLS] = {0};

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    if (((source_mask >> from_node) & 1u) != 0u) {
      extended_capacity[node_count * extended_node_count + from_node] =
          SOURCE_SINK_CAPACITY;
    }

    if (((sink_mask >> from_node) & 1u) != 0u) {
      extended_capacity[from_node * extended_node_count + (node_count + 1u)] =
          SOURCE_SINK_CAPACITY;
    }

    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      extended_capacity[from_node * extended_node_count + to_node] =
          capacity[from_node * node_count + to_node];
    }
  }

  return edmonds_karp_matrix_flat_queue(extended_capacity, extended_node_count,
                                        node_count, node_count + 1u);
}

/*
 * Computes the maximum bipartite matching size using a unit-capacity flow
 * network. Returns the number of matched pairs.
 */
static int64_t edmonds_karp_bipartite_match(const uint8_t *bipartite_edges,
                                            size_t left_count,
                                            size_t right_count) {
  size_t node_count = left_count + right_count + 2u;
  size_t source_node = left_count + right_count;
  size_t sink_node = source_node + 1u;
  int64_t capacity[MAX_MATRIX_CELLS] = {0};

  for (size_t left_index = 0u; left_index < left_count; left_index++) {
    capacity[source_node * node_count + left_index] = 1;

    for (size_t right_index = 0u; right_index < right_count; right_index++) {
      if (bipartite_edges[left_index * right_count + right_index] != 0u) {
        capacity[left_index * node_count + (left_count + right_index)] = 1;
      }
    }
  }

  for (size_t right_index = 0u; right_index < right_count; right_index++) {
    capacity[(left_count + right_index) * node_count + sink_node] = 1;
  }

  return edmonds_karp_unit_capacity_edges(capacity, node_count, source_node,
                                          sink_node);
}

/*
 * Computes the minimum cut and returns the mask of nodes on the source side.
 */
static uint32_t edmonds_karp_min_cut_mask(const int64_t *capacity,
                                          size_t node_count, size_t source_node,
                                          size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = capacity[i];
  }

  while (true) {
    uint32_t parent[MAX_SEARCH_NODES];
    uint32_t queue[MAX_SEARCH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    size_t head = 0u;
    size_t tail = 0u;

    parent[source_node] = (uint32_t)source_node;
    queue[tail++] = (uint32_t)source_node;

    while (head < tail && parent[sink_node] == NO_INDEX) {
      size_t current_node = queue[head++];

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        if (parent[next_node] == NO_INDEX &&
            residual_capacity[current_node * node_count + next_node] > 0) {
          parent[next_node] = (uint32_t)current_node;
          queue[tail++] = (uint32_t)next_node;
        }
      }
    }

    if (parent[sink_node] == NO_INDEX) {
      uint32_t reachable_mask = 0u;

      for (size_t i = 0u; i < node_count; i++) {
        if (parent[i] != NO_INDEX) {
          reachable_mask |= (1u << i);
        }
      }

      return reachable_mask;
    }

    int64_t bottleneck_capacity = LARGE_CAPACITY;

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      if (residual_capacity[(size_t)parent[node] * node_count + node] <
          bottleneck_capacity) {
        bottleneck_capacity =
            residual_capacity[(size_t)parent[node] * node_count + node];
      }
    }

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      size_t from_node = parent[node];

      residual_capacity[from_node * node_count + node] -= bottleneck_capacity;
      residual_capacity[node * node_count + from_node] += bottleneck_capacity;
    }
  }
}

/*
 * Counts the edge-disjoint paths by running the ring-queue flow on a
 * unit-capacity copy. Returns the number of edge-disjoint paths.
 */
static int64_t edmonds_karp_edge_disjoint_paths(const int64_t *capacity,
                                                size_t node_count,
                                                size_t source_node,
                                                size_t sink_node) {
  int64_t unit_capacity[MAX_MATRIX_CELLS] = {0};

  for (size_t i = 0u; i < node_count * node_count; i++) {
    unit_capacity[i] = (capacity[i] > 0) ? 1 : 0;
  }

  return edmonds_karp_matrix_ring_queue(unit_capacity, node_count, source_node,
                                        sink_node);
}

/*
 * Returns the flow if it reaches the target, otherwise 0.
 */
static int64_t edmonds_karp_feasible_target(const int64_t *capacity,
                                            size_t node_count,
                                            size_t source_node,
                                            size_t sink_node, int64_t target) {
  int64_t total_flow = edmonds_karp_bottleneck_tracked(capacity, node_count,
                                                       source_node, sink_node);

  return (total_flow >= target) ? total_flow : 0;
}

/*
 * Runs every max-flow variant on a fixed graph and returns a checksum-based
 * exit code.
 */
int main(int argc, char **argv) {
  const size_t node_count = MAIN_NODE_COUNT;
  uint32_t seed = (uint32_t)argc;

  if (argc > 0 && argv != NULL && argv[0] != NULL) {
    seed ^= (uint32_t)(unsigned char)argv[0][0];
  }

  int64_t capacity[MAIN_NODE_COUNT * MAIN_NODE_COUNT] = {0};

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = from_node + 1u;
         to_node < node_count && to_node <= from_node + 3u; to_node++) {
      uint32_t hash = (uint32_t)(from_node * 13u + to_node * 5u + seed);

      capacity[from_node * node_count + to_node] = (int64_t)(hash % 15u) + 1;
    }
  }

  uint8_t bipartite_edges[MAIN_LEFT_COUNT * MAIN_RIGHT_COUNT] = {0};

  for (size_t left_index = 0u; left_index < MAIN_LEFT_COUNT; left_index++) {
    for (size_t right_index = 0u; right_index < MAIN_RIGHT_COUNT;
         right_index++) {
      bipartite_edges[left_index * MAIN_RIGHT_COUNT + right_index] =
          (uint8_t)(((left_index * 7u + right_index * 3u + seed) % 3u) == 0u);
    }
  }

  size_t source_node = 0u;
  size_t sink_node = node_count - 1u;
  int64_t accumulator = 0;

  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_matrix_flat_queue(capacity, node_count,
                                               source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_matrix_ring_queue(capacity, node_count,
                                               source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_edges_parent_edge(capacity, node_count,
                                               source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_edges_parent_only(capacity, node_count,
                                               source_node, sink_node);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      edmonds_karp_csr_bfs_flow(capacity, node_count, source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_bottleneck_tracked(capacity, node_count,
                                                source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_unit_capacity_edges(capacity, node_count,
                                                 source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_multi_source_sink(capacity, node_count, 3u,
                                               (1u << (node_count - 1u)) |
                                                   (1u << (node_count - 2u)));
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_bipartite_match(bipartite_edges, MAIN_LEFT_COUNT,
                                             MAIN_RIGHT_COUNT);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                (int64_t)edmonds_karp_min_cut_mask(capacity, node_count,
                                                   source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_edge_disjoint_paths(capacity, node_count,
                                                 source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                edmonds_karp_feasible_target(capacity, node_count, source_node,
                                             sink_node, 1);

  bool is_first_argument_empty =
      argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0;
  uint64_t output_value =
      (uint64_t)accumulator ^ (is_first_argument_empty ? 1u : 0u);

  return (int)(output_value & EXIT_CODE_MASK);
}
