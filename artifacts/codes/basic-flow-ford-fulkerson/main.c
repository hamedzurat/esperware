// @esw loop signed array struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_GRAPH_NODES 20
#define MAX_GRAPH_EDGES 256
#define MAX_MATRIX_CELLS 256
#define MAX_SEARCH_NODES 16
#define NO_INDEX UINT32_MAX
#define LARGE_CAPACITY (INT64_MAX / 4)
#define SOURCE_SINK_CAPACITY (INT64_MAX / 8)
#define ACCUMULATOR_MULTIPLIER 31
#define EXIT_CODE_MASK 0x7fu
#define MAIN_NODE_COUNT 10u

typedef struct {
  uint32_t target_node;
  uint32_t reverse_edge;
  uint32_t next_edge;
  int64_t capacity;
} FordFulkersonEdge;

typedef struct {
  size_t node_count;
  uint32_t first_edge[MAX_GRAPH_NODES];
  FordFulkersonEdge edges[MAX_GRAPH_EDGES];
  uint32_t edge_count;
} FordFulkersonGraph;

typedef struct {
  size_t node_count;
  uint32_t offsets[MAX_GRAPH_NODES + 1];
  uint32_t target_node[MAX_GRAPH_EDGES];
  uint32_t reverse_edge[MAX_GRAPH_EDGES];
  int64_t capacity[MAX_GRAPH_EDGES];
} FordFulkersonCsr;

/*
 * Clears the graph and sets its node count, with no edges.
 */
static void ford_fulkerson_graph_init(FordFulkersonGraph *graph,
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
static void ford_fulkerson_graph_add_edge(FordFulkersonGraph *graph,
                                          uint32_t from_node, uint32_t to_node,
                                          int64_t capacity) {
  uint32_t forward_index = graph->edge_count++;
  uint32_t backward_index = graph->edge_count++;

  graph->edges[forward_index] = (FordFulkersonEdge){
      to_node, backward_index, graph->first_edge[from_node], capacity};
  graph->edges[backward_index] = (FordFulkersonEdge){
      from_node, forward_index, graph->first_edge[to_node], 0};
  graph->first_edge[from_node] = forward_index;
  graph->first_edge[to_node] = backward_index;
}

/*
 * Copies the capacity matrix into the residual matrix.
 */
static void ford_fulkerson_load_matrix(const int64_t *capacity,
                                       size_t node_count,
                                       int64_t *residual_capacity) {
  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = capacity[i];
  }
}

/*
 * Pushes flow along one augmenting path with recursive DFS on the residual
 * matrix. Returns the pushed amount, or 0 if no path with enough capacity
 * exists.
 */
static int64_t
ford_fulkerson_recursive_step_matrix(int64_t *residual_capacity,
                                     size_t node_count, size_t current_node,
                                     size_t sink_node, int64_t pushed_flow,
                                     bool *is_visited, int64_t min_capacity) {
  if (current_node == sink_node) {
    return pushed_flow;
  }

  is_visited[current_node] = true;

  for (size_t next_node = 0u; next_node < node_count; next_node++) {
    int64_t capacity = residual_capacity[current_node * node_count + next_node];

    if (!is_visited[next_node] && capacity >= min_capacity && capacity > 0) {
      int64_t limit_capacity =
          (pushed_flow < capacity) ? pushed_flow : capacity;
      int64_t transferred_flow = ford_fulkerson_recursive_step_matrix(
          residual_capacity, node_count, next_node, sink_node, limit_capacity,
          is_visited, min_capacity);

      if (transferred_flow > 0) {
        residual_capacity[current_node * node_count + next_node] -=
            transferred_flow;
        residual_capacity[next_node * node_count + current_node] +=
            transferred_flow;
        return transferred_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow on the capacity matrix with recursive DFS
 * augmentation. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_recursive_matrix(const int64_t *capacity,
                                               size_t node_count,
                                               size_t source_node,
                                               size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  ford_fulkerson_load_matrix(capacity, node_count, residual_capacity);

  int64_t total_flow = 0;

  while (true) {
    bool is_visited[MAX_SEARCH_NODES] = {false};
    int64_t path_flow = ford_fulkerson_recursive_step_matrix(
        residual_capacity, node_count, source_node, sink_node, LARGE_CAPACITY,
        is_visited, 1);

    if (path_flow == 0) {
      break;
    }

    total_flow += path_flow;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on the capacity matrix with iterative DFS
 * augmentation. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_iterative_matrix(const int64_t *capacity,
                                               size_t node_count,
                                               size_t source_node,
                                               size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  ford_fulkerson_load_matrix(capacity, node_count, residual_capacity);

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent[MAX_SEARCH_NODES];
    uint32_t stack[MAX_SEARCH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    size_t stack_top = 0u;

    parent[source_node] = (uint32_t)source_node;
    stack[stack_top++] = (uint32_t)source_node;

    while (stack_top > 0u && parent[sink_node] == NO_INDEX) {
      size_t current_node = stack[--stack_top];

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        if (parent[next_node] == NO_INDEX &&
            residual_capacity[current_node * node_count + next_node] > 0) {
          parent[next_node] = (uint32_t)current_node;
          stack[stack_top++] = (uint32_t)next_node;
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
 * Pushes flow along one augmenting path with recursive DFS on an edge-list
 * graph. Returns the pushed amount, or 0 if no path with enough capacity
 * exists.
 */
static int64_t ford_fulkerson_recursive_step_edges(
    FordFulkersonGraph *graph, uint32_t current_node, uint32_t sink_node,
    int64_t pushed_flow, bool *is_visited, int64_t min_capacity) {
  if (current_node == sink_node) {
    return pushed_flow;
  }

  is_visited[current_node] = true;

  for (uint32_t edge_index = graph->first_edge[current_node];
       edge_index != NO_INDEX;
       edge_index = graph->edges[edge_index].next_edge) {
    uint32_t next_node = graph->edges[edge_index].target_node;
    int64_t capacity = graph->edges[edge_index].capacity;

    if (!is_visited[next_node] && capacity >= min_capacity && capacity > 0) {
      int64_t limit_capacity =
          (pushed_flow < capacity) ? pushed_flow : capacity;
      int64_t transferred_flow = ford_fulkerson_recursive_step_edges(
          graph, next_node, sink_node, limit_capacity, is_visited,
          min_capacity);

      if (transferred_flow > 0) {
        graph->edges[edge_index].capacity -= transferred_flow;
        graph->edges[graph->edges[edge_index].reverse_edge].capacity +=
            transferred_flow;
        return transferred_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow on an edge-list graph with recursive DFS
 * augmentation. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_recursive_edges(const int64_t *capacity,
                                              size_t node_count,
                                              size_t source_node,
                                              size_t sink_node) {
  FordFulkersonGraph graph;

  ford_fulkerson_graph_init(&graph, node_count);

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0) {
        ford_fulkerson_graph_add_edge(
            &graph, (uint32_t)from_node, (uint32_t)to_node,
            capacity[from_node * node_count + to_node]);
      }
    }
  }

  int64_t total_flow = 0;

  while (true) {
    bool is_visited[MAX_GRAPH_NODES] = {false};
    int64_t path_flow = ford_fulkerson_recursive_step_edges(
        &graph, (uint32_t)source_node, (uint32_t)sink_node, LARGE_CAPACITY,
        is_visited, 1);

    if (path_flow == 0) {
      break;
    }

    total_flow += path_flow;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on an edge-list graph with iterative DFS
 * augmentation. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_iterative_edges(const int64_t *capacity,
                                              size_t node_count,
                                              size_t source_node,
                                              size_t sink_node) {
  FordFulkersonGraph graph;

  ford_fulkerson_graph_init(&graph, node_count);

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0) {
        ford_fulkerson_graph_add_edge(
            &graph, (uint32_t)from_node, (uint32_t)to_node,
            capacity[from_node * node_count + to_node]);
      }
    }
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent_edge[MAX_GRAPH_NODES];
    uint32_t stack[MAX_GRAPH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent_edge[i] = NO_INDEX;
    }

    size_t stack_top = 0u;

    stack[stack_top++] = (uint32_t)source_node;

    while (stack_top > 0u && parent_edge[sink_node] == NO_INDEX) {
      uint32_t current_node = stack[--stack_top];

      for (uint32_t edge_index = graph.first_edge[current_node];
           edge_index != NO_INDEX;
           edge_index = graph.edges[edge_index].next_edge) {
        uint32_t next_node = graph.edges[edge_index].target_node;

        if (next_node != source_node && parent_edge[next_node] == NO_INDEX &&
            graph.edges[edge_index].capacity > 0) {
          parent_edge[next_node] = edge_index;
          stack[stack_top++] = next_node;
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
      int64_t path_capacity = graph.edges[parent_edge[node]].capacity;

      if (path_capacity < bottleneck_capacity) {
        bottleneck_capacity = path_capacity;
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
 * Computes the maximum flow on the capacity matrix with capacity scaling.
 * Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_scaling_matrix(const int64_t *capacity,
                                             size_t node_count,
                                             size_t source_node,
                                             size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];
  int64_t max_capacity = 0;

  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = capacity[i];

    if (capacity[i] > max_capacity) {
      max_capacity = capacity[i];
    }
  }

  int64_t delta = 1;

  while (delta <= max_capacity / 2) {
    delta *= 2;
  }

  int64_t total_flow = 0;

  while (delta > 0) {
    while (true) {
      bool is_visited[MAX_SEARCH_NODES] = {false};
      int64_t path_flow = ford_fulkerson_recursive_step_matrix(
          residual_capacity, node_count, source_node, sink_node, LARGE_CAPACITY,
          is_visited, delta);

      if (path_flow == 0) {
        break;
      }

      total_flow += path_flow;
    }

    delta /= 2;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on an edge-list graph with capacity scaling.
 * Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_scaling_edges(const int64_t *capacity,
                                            size_t node_count,
                                            size_t source_node,
                                            size_t sink_node) {
  FordFulkersonGraph graph;

  ford_fulkerson_graph_init(&graph, node_count);

  int64_t max_capacity = 0;

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0) {
        ford_fulkerson_graph_add_edge(
            &graph, (uint32_t)from_node, (uint32_t)to_node,
            capacity[from_node * node_count + to_node]);

        if (capacity[from_node * node_count + to_node] > max_capacity) {
          max_capacity = capacity[from_node * node_count + to_node];
        }
      }
    }
  }

  int64_t delta = 1;

  while (delta <= max_capacity / 2) {
    delta *= 2;
  }

  int64_t total_flow = 0;

  while (delta > 0) {
    while (true) {
      bool is_visited[MAX_GRAPH_NODES] = {false};
      int64_t path_flow = ford_fulkerson_recursive_step_edges(
          &graph, (uint32_t)source_node, (uint32_t)sink_node, LARGE_CAPACITY,
          is_visited, delta);

      if (path_flow == 0) {
        break;
      }

      total_flow += path_flow;
    }

    delta /= 2;
  }

  return total_flow;
}

/*
 * Computes the maximum flow on the capacity matrix by always augmenting the
 * fattest path. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_fattest_path_matrix(const int64_t *capacity,
                                                  size_t node_count,
                                                  size_t source_node,
                                                  size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  ford_fulkerson_load_matrix(capacity, node_count, residual_capacity);

  int64_t total_flow = 0;

  while (true) {
    int64_t best_capacity[MAX_SEARCH_NODES] = {0};
    uint32_t parent[MAX_SEARCH_NODES];
    bool is_used[MAX_SEARCH_NODES] = {false};

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    best_capacity[source_node] = LARGE_CAPACITY;

    for (size_t step = 0u; step < node_count; step++) {
      size_t current_node = node_count;

      for (size_t i = 0u; i < node_count; i++) {
        if (!is_used[i] && (current_node == node_count ||
                            best_capacity[i] > best_capacity[current_node])) {
          current_node = i;
        }
      }

      if (current_node == node_count || best_capacity[current_node] == 0) {
        break;
      }

      is_used[current_node] = true;

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        int64_t residual =
            residual_capacity[current_node * node_count + next_node];
        int64_t candidate_capacity = (best_capacity[current_node] < residual)
                                         ? best_capacity[current_node]
                                         : residual;

        if (candidate_capacity > best_capacity[next_node]) {
          best_capacity[next_node] = candidate_capacity;
          parent[next_node] = (uint32_t)current_node;
        }
      }
    }

    if (best_capacity[sink_node] == 0) {
      break;
    }

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      size_t from_node = parent[node];

      residual_capacity[from_node * node_count + node] -=
          best_capacity[sink_node];
      residual_capacity[node * node_count + from_node] +=
          best_capacity[sink_node];
    }

    total_flow += best_capacity[sink_node];
  }

  return total_flow;
}

/*
 * Computes the maximum flow on an edge-list graph by always augmenting the
 * fattest path. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_fattest_path_edges(const int64_t *capacity,
                                                 size_t node_count,
                                                 size_t source_node,
                                                 size_t sink_node) {
  FordFulkersonGraph graph;

  ford_fulkerson_graph_init(&graph, node_count);

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (capacity[from_node * node_count + to_node] > 0) {
        ford_fulkerson_graph_add_edge(
            &graph, (uint32_t)from_node, (uint32_t)to_node,
            capacity[from_node * node_count + to_node]);
      }
    }
  }

  int64_t total_flow = 0;

  while (true) {
    int64_t best_capacity[MAX_GRAPH_NODES] = {0};
    uint32_t parent_edge[MAX_GRAPH_NODES];
    bool is_used[MAX_GRAPH_NODES] = {false};

    for (size_t i = 0u; i < node_count; i++) {
      parent_edge[i] = NO_INDEX;
    }

    best_capacity[source_node] = LARGE_CAPACITY;

    for (size_t step = 0u; step < node_count; step++) {
      size_t current_node = node_count;

      for (size_t i = 0u; i < node_count; i++) {
        if (!is_used[i] && (current_node == node_count ||
                            best_capacity[i] > best_capacity[current_node])) {
          current_node = i;
        }
      }

      if (current_node == node_count || best_capacity[current_node] == 0) {
        break;
      }

      is_used[current_node] = true;

      for (uint32_t edge_index = graph.first_edge[current_node];
           edge_index != NO_INDEX;
           edge_index = graph.edges[edge_index].next_edge) {
        uint32_t next_node = graph.edges[edge_index].target_node;
        int64_t candidate_capacity =
            (best_capacity[current_node] < graph.edges[edge_index].capacity)
                ? best_capacity[current_node]
                : graph.edges[edge_index].capacity;

        if (candidate_capacity > best_capacity[next_node]) {
          best_capacity[next_node] = candidate_capacity;
          parent_edge[next_node] = edge_index;
        }
      }
    }

    if (best_capacity[sink_node] == 0) {
      break;
    }

    for (uint32_t node = (uint32_t)sink_node; node != source_node;
         node = graph.edges[graph.edges[parent_edge[node]].reverse_edge]
                    .target_node) {
      uint32_t edge_index = parent_edge[node];

      graph.edges[edge_index].capacity -= best_capacity[sink_node];
      graph.edges[graph.edges[edge_index].reverse_edge].capacity +=
          best_capacity[sink_node];
    }

    total_flow += best_capacity[sink_node];
  }

  return total_flow;
}

/*
 * Computes the maximum flow on a unit-capacity copy of the matrix.
 * Returns the number of augmenting paths found.
 */
static int64_t ford_fulkerson_unit_capacity_matrix(const int64_t *capacity,
                                                   size_t node_count,
                                                   size_t source_node,
                                                   size_t sink_node) {
  uint8_t residual_capacity[MAX_MATRIX_CELLS] = {0};

  for (size_t i = 0u; i < node_count * node_count; i++) {
    residual_capacity[i] = (capacity[i] > 0) ? 1u : 0u;
  }

  int64_t total_flow = 0;

  while (true) {
    uint32_t parent[MAX_SEARCH_NODES];
    uint32_t stack[MAX_SEARCH_NODES];

    for (size_t i = 0u; i < node_count; i++) {
      parent[i] = NO_INDEX;
    }

    size_t stack_top = 0u;

    parent[source_node] = (uint32_t)source_node;
    stack[stack_top++] = (uint32_t)source_node;

    while (stack_top > 0u && parent[sink_node] == NO_INDEX) {
      size_t current_node = stack[--stack_top];

      for (size_t next_node = 0u; next_node < node_count; next_node++) {
        if (parent[next_node] == NO_INDEX &&
            residual_capacity[current_node * node_count + next_node] != 0u) {
          parent[next_node] = (uint32_t)current_node;
          stack[stack_top++] = (uint32_t)next_node;
        }
      }
    }

    if (parent[sink_node] == NO_INDEX) {
      break;
    }

    for (size_t node = sink_node; node != source_node; node = parent[node]) {
      size_t from_node = parent[node];

      residual_capacity[from_node * node_count + node] = 0u;
      residual_capacity[node * node_count + from_node] = 1u;
    }

    total_flow += 1;
  }

  return total_flow;
}

/*
 * Computes the maximum flow from a set of source nodes to a set of sink nodes.
 * Returns the total flow through the extended network.
 */
static int64_t ford_fulkerson_multi_source_sink_matrix(const int64_t *capacity,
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

  return ford_fulkerson_iterative_matrix(extended_capacity, extended_node_count,
                                         node_count, node_count + 1u);
}

/*
 * Computes the minimum cut between source and sink on the capacity matrix.
 * Returns the total capacity of edges leaving the source side of the cut.
 */
static int64_t ford_fulkerson_min_cut_matrix(const int64_t *capacity,
                                             size_t node_count,
                                             size_t source_node,
                                             size_t sink_node) {
  int64_t residual_capacity[MAX_MATRIX_CELLS];

  ford_fulkerson_load_matrix(capacity, node_count, residual_capacity);

  while (true) {
    bool is_visited[MAX_SEARCH_NODES] = {false};

    if (ford_fulkerson_recursive_step_matrix(
            residual_capacity, node_count, source_node, sink_node,
            LARGE_CAPACITY, is_visited, 1) == 0) {
      break;
    }
  }

  bool is_reachable[MAX_SEARCH_NODES] = {false};
  uint32_t stack[MAX_SEARCH_NODES];
  size_t stack_top = 0u;

  is_reachable[source_node] = true;
  stack[stack_top++] = (uint32_t)source_node;

  while (stack_top > 0u) {
    size_t current_node = stack[--stack_top];

    for (size_t next_node = 0u; next_node < node_count; next_node++) {
      if (!is_reachable[next_node] &&
          residual_capacity[current_node * node_count + next_node] > 0) {
        is_reachable[next_node] = true;
        stack[stack_top++] = (uint32_t)next_node;
      }
    }
  }

  int64_t cut_capacity = 0;

  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      if (is_reachable[from_node] && !is_reachable[to_node]) {
        cut_capacity += capacity[from_node * node_count + to_node];
      }
    }
  }

  return cut_capacity;
}

/*
 * Pushes flow along one augmenting path with recursive DFS on a CSR graph.
 * Returns the pushed amount, or 0 if no path with capacity exists.
 */
static int64_t ford_fulkerson_csr_step(FordFulkersonCsr *graph,
                                       size_t current_node, size_t sink_node,
                                       int64_t pushed_flow, bool *is_visited) {
  if (current_node == sink_node) {
    return pushed_flow;
  }

  is_visited[current_node] = true;

  for (uint32_t edge_index = graph->offsets[current_node];
       edge_index < graph->offsets[current_node + 1u]; edge_index++) {
    uint32_t next_node = graph->target_node[edge_index];

    if (!is_visited[next_node] && graph->capacity[edge_index] > 0) {
      int64_t limit_capacity = (pushed_flow < graph->capacity[edge_index])
                                   ? pushed_flow
                                   : graph->capacity[edge_index];
      int64_t transferred_flow = ford_fulkerson_csr_step(
          graph, next_node, sink_node, limit_capacity, is_visited);

      if (transferred_flow > 0) {
        graph->capacity[edge_index] -= transferred_flow;
        graph->capacity[graph->reverse_edge[edge_index]] += transferred_flow;
        return transferred_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow on a compressed sparse row graph built from the
 * capacity matrix. Returns the total flow from source to sink.
 */
static int64_t ford_fulkerson_csr_flow(const int64_t *capacity,
                                       size_t node_count, size_t source_node,
                                       size_t sink_node) {
  FordFulkersonCsr graph = {0};

  graph.node_count = node_count;

  uint32_t reverse_edge_map[MAX_MATRIX_CELLS];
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
    bool is_visited[MAX_GRAPH_NODES] = {false};
    int64_t path_flow = ford_fulkerson_csr_step(&graph, source_node, sink_node,
                                                LARGE_CAPACITY, is_visited);

    if (path_flow == 0) {
      break;
    }

    total_flow += path_flow;
  }

  return total_flow;
}

/*
 * Checks that a flow stays within every capacity and that each node other than
 * the source and sink receives as much flow as it sends. Returns 1 if the flow
 * is feasible, otherwise 0.
 */
uint32_t ford_fulkerson_flow_is_feasible(const int64_t *capacity,
                                         const int64_t *flow, size_t node_count,
                                         size_t source_node, size_t sink_node) {
  for (size_t from_node = 0u; from_node < node_count; from_node++) {
    for (size_t to_node = 0u; to_node < node_count; to_node++) {
      int64_t edge_flow = flow[from_node * node_count + to_node];

      if (edge_flow < 0 ||
          edge_flow > capacity[from_node * node_count + to_node]) {
        return 0u;
      }
    }
  }

  for (size_t node = 0u; node < node_count; node++) {
    if (node == source_node || node == sink_node) {
      continue;
    }

    int64_t inflow = 0;
    int64_t outflow = 0;

    for (size_t other_node = 0u; other_node < node_count; other_node++) {
      int64_t incoming_flow = flow[other_node * node_count + node];
      int64_t outgoing_flow = flow[node * node_count + other_node];

      // Sums that would overflow cannot be a valid routing plan.
      if (incoming_flow > INT64_MAX - inflow ||
          outgoing_flow > INT64_MAX - outflow) {
        return 0u;
      }

      inflow += incoming_flow;
      outflow += outgoing_flow;
    }

    if (inflow != outflow) {
      return 0u;
    }
  }

  return 1u;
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
      uint32_t hash = (uint32_t)(from_node * 11u + to_node * 7u + seed);

      capacity[from_node * node_count + to_node] = (int64_t)(hash % 13u) + 1;
    }
  }

  size_t source_node = 0u;
  size_t sink_node = node_count - 1u;
  int64_t accumulator = 0;

  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_recursive_matrix(capacity, node_count,
                                                source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_iterative_matrix(capacity, node_count,
                                                source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_recursive_edges(capacity, node_count,
                                               source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_iterative_edges(capacity, node_count,
                                               source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_scaling_matrix(capacity, node_count, source_node,
                                              sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_scaling_edges(capacity, node_count, source_node,
                                             sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_fattest_path_matrix(capacity, node_count,
                                                   source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_fattest_path_edges(capacity, node_count,
                                                  source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_unit_capacity_matrix(capacity, node_count,
                                                    source_node, sink_node);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_multi_source_sink_matrix(
                    capacity, node_count, 3u,
                    (1u << (node_count - 1u)) | (1u << (node_count - 2u)));
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                ford_fulkerson_min_cut_matrix(capacity, node_count, source_node,
                                              sink_node);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      ford_fulkerson_csr_flow(capacity, node_count, source_node, sink_node);

  // A single path 0 -> 1 -> ... -> n-1 carrying one unit on each hop.
  int64_t routed_flow[MAIN_NODE_COUNT * MAIN_NODE_COUNT] = {0};

  for (size_t hop_node = 0u; hop_node + 1u < node_count; hop_node++) {
    routed_flow[hop_node * node_count + hop_node + 1u] = 1;
  }

  uint32_t routed_flow_is_feasible = ford_fulkerson_flow_is_feasible(
      capacity, routed_flow, node_count, source_node, sink_node);

  bool is_first_argument_empty =
      argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0;
  uint64_t output_value =
      (uint64_t)accumulator ^ (is_first_argument_empty ? 1u : 0u);

  return (int)((output_value ^ routed_flow_is_feasible) & EXIT_CODE_MASK);
}
