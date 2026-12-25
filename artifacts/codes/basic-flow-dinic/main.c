// @esw loop signed array char struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VERTEX_LIMIT_MATRIX 16
#define VERTEX_LIMIT_EDGES 20
#define CELL_LIMIT 256
#define CSR_OFFSET_LIMIT 21
#define INFINITE_PUSH (INT64_MAX / 4)
#define SAMPLE_VERTEX_COUNT 10
#define SAMPLE_CAPACITY_LIMIT 100
#define SAMPLE_MAX_EDGE_SPAN 3u
#define SAMPLE_CAPACITY_ROW_STRIDE 19u
#define SAMPLE_CAPACITY_COLUMN_STRIDE 3u
#define SAMPLE_CAPACITY_MODULUS 17u
#define BIPARTITE_SIDE_COUNT 5
#define BIPARTITE_CELL_LIMIT 25
#define BIPARTITE_COLUMN_STRIDE 7u
#define BIPARTITE_MODULUS 3u
#define CHECKSUM_MULTIPLIER 31
#define PHASE_FLOW_MULTIPLIER 7
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t to;
  uint32_t reverse_edge;
  uint32_t next_edge;
  int64_t capacity;
} DinicEdge;

typedef struct {
  size_t vertex_count;
  uint32_t head[VERTEX_LIMIT_EDGES];
  DinicEdge edges[CELL_LIMIT];
  uint32_t edge_count;
} DinicGraph;

typedef struct {
  size_t vertex_count;
  uint32_t offsets[CSR_OFFSET_LIMIT];
  uint32_t to[CELL_LIMIT];
  uint32_t reverse_edge[CELL_LIMIT];
  int64_t capacity[CELL_LIMIT];
} DinicCsrGraph;

/*
 * Builds the edge-list graph, with a forward and a backward edge for each
 * positive capacity.
 */
static void build_dinic_graph(const int64_t *capacity_matrix,
                              size_t vertex_count, DinicGraph *graph) {
  graph->vertex_count = vertex_count;
  graph->edge_count = 0u;

  for (size_t i = 0u; i < vertex_count; i++) {
    graph->head[i] = UINT32_MAX;
  }

  for (size_t from_vertex = 0u; from_vertex < vertex_count; from_vertex++) {
    for (size_t to_vertex = 0u; to_vertex < vertex_count; to_vertex++) {
      if (capacity_matrix[from_vertex * vertex_count + to_vertex] > 0) {
        uint32_t forward_edge = graph->edge_count++;
        uint32_t backward_edge = graph->edge_count++;

        graph->edges[forward_edge] = (DinicEdge){
            (uint32_t)to_vertex, backward_edge, graph->head[from_vertex],
            capacity_matrix[from_vertex * vertex_count + to_vertex]};
        graph->edges[backward_edge] = (DinicEdge){
            (uint32_t)from_vertex, forward_edge, graph->head[to_vertex], 0};
        graph->head[from_vertex] = forward_edge;
        graph->head[to_vertex] = backward_edge;
      }
    }
  }
}

/*
 * Assigns BFS levels over the residual matrix, using edges with at least
 * min_capacity. Returns true if the sink is reachable.
 */
static bool assign_bfs_levels_matrix(const int64_t *residual_matrix,
                                     size_t vertex_count, size_t source,
                                     size_t sink, int32_t *levels,
                                     int64_t min_capacity) {
  uint32_t queue[VERTEX_LIMIT_MATRIX];

  for (size_t i = 0u; i < vertex_count; i++) {
    levels[i] = -1;
  }

  size_t queue_head = 0u;
  size_t queue_tail = 0u;

  levels[source] = 0;
  queue[queue_tail++] = (uint32_t)source;

  while (queue_head < queue_tail) {
    size_t from_vertex = queue[queue_head++];

    for (size_t to_vertex = 0u; to_vertex < vertex_count; to_vertex++) {
      if (levels[to_vertex] < 0 &&
          residual_matrix[from_vertex * vertex_count + to_vertex] >=
              min_capacity &&
          residual_matrix[from_vertex * vertex_count + to_vertex] > 0) {
        levels[to_vertex] = levels[from_vertex] + 1;
        queue[queue_tail++] = (uint32_t)to_vertex;
      }
    }
  }

  return levels[sink] >= 0;
}

/*
 * Assigns BFS levels over the edge list, using edges with at least
 * min_capacity. Returns true if the sink is reachable.
 */
static bool assign_bfs_levels_edges(const DinicGraph *graph, size_t source,
                                    size_t sink, int32_t *levels,
                                    int64_t min_capacity) {
  uint32_t queue[VERTEX_LIMIT_EDGES];

  for (size_t i = 0u; i < graph->vertex_count; i++) {
    levels[i] = -1;
  }

  size_t queue_head = 0u;
  size_t queue_tail = 0u;

  levels[source] = 0;
  queue[queue_tail++] = (uint32_t)source;

  while (queue_head < queue_tail) {
    uint32_t from_vertex = queue[queue_head++];

    for (uint32_t edge_index = graph->head[from_vertex];
         edge_index != UINT32_MAX;
         edge_index = graph->edges[edge_index].next_edge) {
      uint32_t to_vertex = graph->edges[edge_index].to;

      if (levels[to_vertex] < 0 &&
          graph->edges[edge_index].capacity >= min_capacity &&
          graph->edges[edge_index].capacity > 0) {
        levels[to_vertex] = levels[from_vertex] + 1;
        queue[queue_tail++] = to_vertex;
      }
    }
  }

  return levels[sink] >= 0;
}

/*
 * Pushes one augmenting path through the residual matrix, scanning every vertex
 * at each step. Returns the amount pushed, or 0 if no path was found.
 */
static int64_t push_flow_matrix_without_arc_pointers(
    int64_t *residual_matrix, size_t vertex_count, size_t from_vertex,
    size_t sink, int64_t pushed, const int32_t *levels, int64_t min_capacity) {
  if (pushed == 0 || from_vertex == sink) {
    return pushed;
  }

  for (size_t to_vertex = 0u; to_vertex < vertex_count; to_vertex++) {
    int64_t residual = residual_matrix[from_vertex * vertex_count + to_vertex];

    if (levels[to_vertex] == levels[from_vertex] + 1 &&
        residual >= min_capacity && residual > 0) {
      int64_t pushable_limit = (pushed < residual) ? pushed : residual;
      int64_t pushed_flow = push_flow_matrix_without_arc_pointers(
          residual_matrix, vertex_count, to_vertex, sink, pushable_limit,
          levels, min_capacity);

      if (pushed_flow > 0) {
        residual_matrix[from_vertex * vertex_count + to_vertex] -= pushed_flow;
        residual_matrix[to_vertex * vertex_count + from_vertex] += pushed_flow;
        return pushed_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow on a capacity matrix, without remembering arc
 * positions. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_matrix_without_arc_pointers(const int64_t *capacity_matrix,
                                             size_t vertex_count, size_t source,
                                             size_t sink) {
  int64_t residual_matrix[CELL_LIMIT];
  int32_t levels[VERTEX_LIMIT_MATRIX];

  for (size_t i = 0u; i < vertex_count * vertex_count; i++) {
    residual_matrix[i] = capacity_matrix[i];
  }

  int64_t flow = 0;

  while (assign_bfs_levels_matrix(residual_matrix, vertex_count, source, sink,
                                  levels, 1)) {
    for (;;) {
      int64_t pushed_flow = push_flow_matrix_without_arc_pointers(
          residual_matrix, vertex_count, source, sink, INFINITE_PUSH, levels,
          1);

      if (pushed_flow == 0) {
        break;
      }

      flow += pushed_flow;
    }
  }

  return flow;
}

/*
 * Pushes one augmenting path through the residual matrix, resuming each vertex
 * from its saved arc. Returns the amount pushed, or 0 if no path was found.
 */
static int64_t push_flow_matrix_with_arc_pointers(
    int64_t *residual_matrix, size_t vertex_count, size_t from_vertex,
    size_t sink, int64_t pushed, const int32_t *levels, size_t *arc_pointers,
    int64_t min_capacity) {
  if (pushed == 0 || from_vertex == sink) {
    return pushed;
  }

  for (; arc_pointers[from_vertex] < vertex_count;
       arc_pointers[from_vertex]++) {
    size_t to_vertex = arc_pointers[from_vertex];
    int64_t residual = residual_matrix[from_vertex * vertex_count + to_vertex];

    if (levels[to_vertex] == levels[from_vertex] + 1 &&
        residual >= min_capacity && residual > 0) {
      int64_t pushable_limit = (pushed < residual) ? pushed : residual;
      int64_t pushed_flow = push_flow_matrix_with_arc_pointers(
          residual_matrix, vertex_count, to_vertex, sink, pushable_limit,
          levels, arc_pointers, min_capacity);

      if (pushed_flow > 0) {
        residual_matrix[from_vertex * vertex_count + to_vertex] -= pushed_flow;
        residual_matrix[to_vertex * vertex_count + from_vertex] += pushed_flow;
        return pushed_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow on a capacity matrix, using a current-arc pointer
 * per vertex. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_matrix_with_current_arc(const int64_t *capacity_matrix,
                                         size_t vertex_count, size_t source,
                                         size_t sink) {
  int64_t residual_matrix[CELL_LIMIT];
  int32_t levels[VERTEX_LIMIT_MATRIX];

  for (size_t i = 0u; i < vertex_count * vertex_count; i++) {
    residual_matrix[i] = capacity_matrix[i];
  }

  int64_t flow = 0;

  while (assign_bfs_levels_matrix(residual_matrix, vertex_count, source, sink,
                                  levels, 1)) {
    size_t arc_pointers[VERTEX_LIMIT_MATRIX] = {0};

    for (;;) {
      int64_t pushed_flow = push_flow_matrix_with_arc_pointers(
          residual_matrix, vertex_count, source, sink, INFINITE_PUSH, levels,
          arc_pointers, 1);

      if (pushed_flow == 0) {
        break;
      }

      flow += pushed_flow;
    }
  }

  return flow;
}

/*
 * Pushes one augmenting path through the edge list, scanning all edges of each
 * vertex. Returns the amount pushed, or 0 if no path was found.
 */
static int64_t push_flow_edges_without_arc_pointers(
    DinicGraph *graph, uint32_t from_vertex, uint32_t sink, int64_t pushed,
    const int32_t *levels, int64_t min_capacity) {
  if (pushed == 0 || from_vertex == sink) {
    return pushed;
  }

  for (uint32_t edge_index = graph->head[from_vertex]; edge_index != UINT32_MAX;
       edge_index = graph->edges[edge_index].next_edge) {
    uint32_t to_vertex = graph->edges[edge_index].to;
    int64_t residual = graph->edges[edge_index].capacity;

    if (levels[to_vertex] == levels[from_vertex] + 1 &&
        residual >= min_capacity && residual > 0) {
      int64_t pushable_limit = (pushed < residual) ? pushed : residual;
      int64_t pushed_flow = push_flow_edges_without_arc_pointers(
          graph, to_vertex, sink, pushable_limit, levels, min_capacity);

      if (pushed_flow > 0) {
        graph->edges[edge_index].capacity -= pushed_flow;
        graph->edges[graph->edges[edge_index].reverse_edge].capacity +=
            pushed_flow;
        return pushed_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow on an edge list, without remembering arc positions.
 * Returns the maximum flow value.
 */
static int64_t
compute_max_flow_edges_without_arc_pointers(const int64_t *capacity_matrix,
                                            size_t vertex_count, size_t source,
                                            size_t sink) {
  DinicGraph graph;

  build_dinic_graph(capacity_matrix, vertex_count, &graph);

  int32_t levels[VERTEX_LIMIT_EDGES];
  int64_t flow = 0;

  while (assign_bfs_levels_edges(&graph, source, sink, levels, 1)) {
    for (;;) {
      int64_t pushed_flow = push_flow_edges_without_arc_pointers(
          &graph, (uint32_t)source, (uint32_t)sink, INFINITE_PUSH, levels, 1);

      if (pushed_flow == 0) {
        break;
      }

      flow += pushed_flow;
    }
  }

  return flow;
}

/*
 * Pushes one augmenting path through the edge list, resuming each vertex from
 * its saved arc. Returns the amount pushed, or 0 if no path was found.
 */
static int64_t push_flow_edges_with_arc_pointers(
    DinicGraph *graph, uint32_t from_vertex, uint32_t sink, int64_t pushed,
    const int32_t *levels, uint32_t *arc_pointers, int64_t min_capacity) {
  if (pushed == 0 || from_vertex == sink) {
    return pushed;
  }

  for (uint32_t edge_index = arc_pointers[from_vertex];
       edge_index != UINT32_MAX;
       edge_index = graph->edges[edge_index].next_edge) {
    arc_pointers[from_vertex] = edge_index;

    uint32_t to_vertex = graph->edges[edge_index].to;
    int64_t residual = graph->edges[edge_index].capacity;

    if (levels[to_vertex] == levels[from_vertex] + 1 &&
        residual >= min_capacity && residual > 0) {
      int64_t pushable_limit = (pushed < residual) ? pushed : residual;
      int64_t pushed_flow = push_flow_edges_with_arc_pointers(
          graph, to_vertex, sink, pushable_limit, levels, arc_pointers,
          min_capacity);

      if (pushed_flow > 0) {
        graph->edges[edge_index].capacity -= pushed_flow;
        graph->edges[graph->edges[edge_index].reverse_edge].capacity +=
            pushed_flow;
        return pushed_flow;
      }
    }
  }

  arc_pointers[from_vertex] = UINT32_MAX;
  return 0;
}

/*
 * Computes the maximum flow on an edge list, using a current-arc pointer per
 * vertex. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_edges_with_current_arc(const int64_t *capacity_matrix,
                                        size_t vertex_count, size_t source,
                                        size_t sink) {
  DinicGraph graph;

  build_dinic_graph(capacity_matrix, vertex_count, &graph);

  int32_t levels[VERTEX_LIMIT_EDGES];
  uint32_t arc_pointers[VERTEX_LIMIT_EDGES];
  int64_t flow = 0;

  while (assign_bfs_levels_edges(&graph, source, sink, levels, 1)) {
    for (size_t i = 0u; i < vertex_count; i++) {
      arc_pointers[i] = graph.head[i];
    }

    for (;;) {
      int64_t pushed_flow = push_flow_edges_with_arc_pointers(
          &graph, (uint32_t)source, (uint32_t)sink, INFINITE_PUSH, levels,
          arc_pointers, 1);

      if (pushed_flow == 0) {
        break;
      }

      flow += pushed_flow;
    }
  }

  return flow;
}

/*
 * Computes the maximum flow on an edge list with an explicit stack instead of
 * recursion. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_edges_with_iterative_dfs(const int64_t *capacity_matrix,
                                          size_t vertex_count, size_t source,
                                          size_t sink) {
  DinicGraph graph;

  build_dinic_graph(capacity_matrix, vertex_count, &graph);

  int32_t levels[VERTEX_LIMIT_EDGES];
  uint32_t arc_pointers[VERTEX_LIMIT_EDGES];
  int64_t flow = 0;

  while (assign_bfs_levels_edges(&graph, source, sink, levels, 1)) {
    for (size_t i = 0u; i < vertex_count; i++) {
      arc_pointers[i] = graph.head[i];
    }

    uint32_t path_edges[VERTEX_LIMIT_EDGES];
    uint32_t path_vertices[VERTEX_LIMIT_EDGES];
    size_t path_top = 0u;

    path_vertices[path_top] = (uint32_t)source;

    for (;;) {
      uint32_t from_vertex = path_vertices[path_top];

      if (from_vertex == sink) {
        int64_t bottleneck = INFINITE_PUSH;

        for (size_t i = 0u; i < path_top; i++) {
          if (graph.edges[path_edges[i]].capacity < bottleneck) {
            bottleneck = graph.edges[path_edges[i]].capacity;
          }
        }

        for (size_t i = 0u; i < path_top; i++) {
          uint32_t edge_index = path_edges[i];

          graph.edges[edge_index].capacity -= bottleneck;
          graph.edges[graph.edges[edge_index].reverse_edge].capacity +=
              bottleneck;
        }

        flow += bottleneck;
        path_top = 0u;
        continue;
      }

      uint32_t edge_index = arc_pointers[from_vertex];

      while (edge_index != UINT32_MAX &&
             !(levels[graph.edges[edge_index].to] == levels[from_vertex] + 1 &&
               graph.edges[edge_index].capacity > 0)) {
        edge_index = graph.edges[edge_index].next_edge;
      }

      arc_pointers[from_vertex] = edge_index;

      if (edge_index != UINT32_MAX) {
        path_edges[path_top] = edge_index;
        path_vertices[++path_top] = graph.edges[edge_index].to;
      } else {
        levels[from_vertex] = -1;

        if (path_top == 0u) {
          break;
        }

        path_top--;
      }
    }
  }

  return flow;
}

/*
 * Pushes one augmenting path through the compressed sparse row graph, using arc
 * pointers. Returns the amount pushed, or 0 if no path was found.
 */
static int64_t push_flow_csr_with_arc_pointers(DinicCsrGraph *graph,
                                               uint32_t from_vertex,
                                               uint32_t sink, int64_t pushed,
                                               const int32_t *levels,
                                               uint32_t *arc_pointers) {
  if (pushed == 0 || from_vertex == sink) {
    return pushed;
  }

  for (; arc_pointers[from_vertex] < graph->offsets[from_vertex + 1u];
       arc_pointers[from_vertex]++) {
    uint32_t arc = arc_pointers[from_vertex];
    uint32_t to_vertex = graph->to[arc];

    if (levels[to_vertex] == levels[from_vertex] + 1 &&
        graph->capacity[arc] > 0) {
      int64_t pushable_limit =
          (pushed < graph->capacity[arc]) ? pushed : graph->capacity[arc];
      int64_t pushed_flow = push_flow_csr_with_arc_pointers(
          graph, to_vertex, sink, pushable_limit, levels, arc_pointers);

      if (pushed_flow > 0) {
        graph->capacity[arc] -= pushed_flow;
        graph->capacity[graph->reverse_edge[arc]] += pushed_flow;
        return pushed_flow;
      }
    }
  }

  return 0;
}

/*
 * Computes the maximum flow using a compressed sparse row graph and a
 * current-arc pointer per vertex. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_csr_with_current_arc(const int64_t *capacity_matrix,
                                      size_t vertex_count, size_t source,
                                      size_t sink) {
  DinicCsrGraph graph = {0};

  graph.vertex_count = vertex_count;

  uint32_t reverse_slot_map[CELL_LIMIT] = {0};
  uint32_t slot_position = 0u;

  for (size_t from_vertex = 0u; from_vertex < vertex_count; from_vertex++) {
    graph.offsets[from_vertex] = slot_position;

    for (size_t to_vertex = 0u; to_vertex < vertex_count; to_vertex++) {
      if (capacity_matrix[from_vertex * vertex_count + to_vertex] > 0 ||
          capacity_matrix[to_vertex * vertex_count + from_vertex] > 0) {
        reverse_slot_map[from_vertex * vertex_count + to_vertex] =
            slot_position;
        graph.to[slot_position] = (uint32_t)to_vertex;
        graph.capacity[slot_position] =
            capacity_matrix[from_vertex * vertex_count + to_vertex];
        slot_position++;
      }
    }
  }

  graph.offsets[vertex_count] = slot_position;

  for (size_t from_vertex = 0u; from_vertex < vertex_count; from_vertex++) {
    for (uint32_t arc = graph.offsets[from_vertex];
         arc < graph.offsets[from_vertex + 1u]; arc++) {
      graph.reverse_edge[arc] =
          reverse_slot_map[(size_t)graph.to[arc] * vertex_count + from_vertex];
    }
  }

  int32_t levels[VERTEX_LIMIT_EDGES];
  uint32_t arc_pointers[VERTEX_LIMIT_EDGES];
  uint32_t queue[VERTEX_LIMIT_EDGES];
  int64_t flow = 0;

  for (;;) {
    for (size_t i = 0u; i < vertex_count; i++) {
      levels[i] = -1;
      arc_pointers[i] = graph.offsets[i];
    }

    size_t queue_head = 0u;
    size_t queue_tail = 0u;

    levels[source] = 0;
    queue[queue_tail++] = (uint32_t)source;

    while (queue_head < queue_tail) {
      uint32_t from_vertex = queue[queue_head++];

      for (uint32_t arc = graph.offsets[from_vertex];
           arc < graph.offsets[from_vertex + 1u]; arc++) {
        uint32_t to_vertex = graph.to[arc];

        if (levels[to_vertex] < 0 && graph.capacity[arc] > 0) {
          levels[to_vertex] = levels[from_vertex] + 1;
          queue[queue_tail++] = to_vertex;
        }
      }
    }

    if (levels[sink] < 0) {
      break;
    }

    for (;;) {
      int64_t pushed_flow = push_flow_csr_with_arc_pointers(
          &graph, (uint32_t)source, (uint32_t)sink, INFINITE_PUSH, levels,
          arc_pointers);

      if (pushed_flow == 0) {
        break;
      }

      flow += pushed_flow;
    }
  }

  return flow;
}

/*
 * Computes the maximum flow on an edge list by capacity scaling, from the
 * largest power of two down. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_edges_with_capacity_scaling(const int64_t *capacity_matrix,
                                             size_t vertex_count, size_t source,
                                             size_t sink) {
  DinicGraph graph;

  build_dinic_graph(capacity_matrix, vertex_count, &graph);

  int64_t max_capacity = 0;

  for (size_t i = 0u; i < vertex_count * vertex_count; i++) {
    if (capacity_matrix[i] > max_capacity) {
      max_capacity = capacity_matrix[i];
    }
  }

  int64_t scaling_delta = 1;

  while (scaling_delta <= max_capacity / 2) {
    scaling_delta *= 2;
  }

  int32_t levels[VERTEX_LIMIT_EDGES];
  uint32_t arc_pointers[VERTEX_LIMIT_EDGES];
  int64_t flow = 0;

  while (scaling_delta > 0) {
    while (
        assign_bfs_levels_edges(&graph, source, sink, levels, scaling_delta)) {
      for (size_t i = 0u; i < vertex_count; i++) {
        arc_pointers[i] = graph.head[i];
      }

      for (;;) {
        int64_t pushed_flow = push_flow_edges_with_arc_pointers(
            &graph, (uint32_t)source, (uint32_t)sink, INFINITE_PUSH, levels,
            arc_pointers, scaling_delta);

        if (pushed_flow == 0) {
          break;
        }

        flow += pushed_flow;
      }
    }

    scaling_delta /= 2;
  }

  return flow;
}

/*
 * Computes the maximum flow on a capacity matrix by capacity scaling.
 * Returns the maximum flow value.
 */
static int64_t
compute_max_flow_matrix_with_capacity_scaling(const int64_t *capacity_matrix,
                                              size_t vertex_count,
                                              size_t source, size_t sink) {
  int64_t residual_matrix[CELL_LIMIT];
  int64_t max_capacity = 0;

  for (size_t i = 0u; i < vertex_count * vertex_count; i++) {
    residual_matrix[i] = capacity_matrix[i];

    if (capacity_matrix[i] > max_capacity) {
      max_capacity = capacity_matrix[i];
    }
  }

  int64_t scaling_delta = 1;

  while (scaling_delta <= max_capacity / 2) {
    scaling_delta *= 2;
  }

  int32_t levels[VERTEX_LIMIT_MATRIX];
  int64_t flow = 0;

  while (scaling_delta > 0) {
    while (assign_bfs_levels_matrix(residual_matrix, vertex_count, source, sink,
                                    levels, scaling_delta)) {
      size_t arc_pointers[VERTEX_LIMIT_MATRIX] = {0};

      for (;;) {
        int64_t pushed_flow = push_flow_matrix_with_arc_pointers(
            residual_matrix, vertex_count, source, sink, INFINITE_PUSH, levels,
            arc_pointers, scaling_delta);

        if (pushed_flow == 0) {
          break;
        }

        flow += pushed_flow;
      }
    }

    scaling_delta /= 2;
  }

  return flow;
}

/*
 * Computes the maximum flow on a unit-capacity version of the network, where
 * each positive capacity becomes 1. Returns the maximum flow value.
 */
static int64_t
compute_max_flow_unit_network_edges(const int64_t *capacity_matrix,
                                    size_t vertex_count, size_t source,
                                    size_t sink) {
  int64_t unit_capacities[CELL_LIMIT] = {0};

  for (size_t i = 0u; i < vertex_count * vertex_count; i++) {
    unit_capacities[i] = (capacity_matrix[i] > 0) ? 1 : 0;
  }

  return compute_max_flow_edges_with_current_arc(unit_capacities, vertex_count,
                                                 source, sink);
}

/*
 * Computes the maximum bipartite matching size by building a unit-capacity flow
 * network. Returns the number of matched pairs.
 */
static int64_t compute_bipartite_matching_flow(const uint8_t *adjacency,
                                               size_t left_count,
                                               size_t right_count) {
  size_t vertex_count = left_count + right_count + 2u;
  size_t source = left_count + right_count;
  size_t sink = source + 1u;
  int64_t capacity_matrix[CELL_LIMIT] = {0};

  for (size_t from_vertex = 0u; from_vertex < left_count; from_vertex++) {
    capacity_matrix[source * vertex_count + from_vertex] = 1;

    for (size_t to_vertex = 0u; to_vertex < right_count; to_vertex++) {
      if (adjacency[from_vertex * right_count + to_vertex] != 0u) {
        capacity_matrix[from_vertex * vertex_count + (left_count + to_vertex)] =
            1;
      }
    }
  }

  for (size_t to_vertex = 0u; to_vertex < right_count; to_vertex++) {
    capacity_matrix[(left_count + to_vertex) * vertex_count + sink] = 1;
  }

  return compute_max_flow_edges_with_current_arc(capacity_matrix, vertex_count,
                                                 source, sink);
}

/*
 * Computes the min-cut capacity from the residual graph after the maximum flow
 * is pushed. Returns the total capacity of edges leaving the reachable side of
 * the cut.
 */
static int64_t compute_min_cut_capacity(const int64_t *capacity_matrix,
                                        size_t vertex_count, size_t source,
                                        size_t sink) {
  int64_t residual_matrix[CELL_LIMIT];
  int32_t levels[VERTEX_LIMIT_MATRIX];

  for (size_t i = 0u; i < vertex_count * vertex_count; i++) {
    residual_matrix[i] = capacity_matrix[i];
  }

  while (assign_bfs_levels_matrix(residual_matrix, vertex_count, source, sink,
                                  levels, 1)) {
    size_t arc_pointers[VERTEX_LIMIT_MATRIX] = {0};

    while (push_flow_matrix_with_arc_pointers(residual_matrix, vertex_count,
                                              source, sink, INFINITE_PUSH,
                                              levels, arc_pointers, 1) > 0) {
    }
  }

  int64_t cut = 0;

  for (size_t from_vertex = 0u; from_vertex < vertex_count; from_vertex++) {
    for (size_t to_vertex = 0u; to_vertex < vertex_count; to_vertex++) {
      if (levels[from_vertex] >= 0 && levels[to_vertex] < 0) {
        cut += capacity_matrix[from_vertex * vertex_count + to_vertex];
      }
    }
  }

  return cut;
}

/*
 * Computes the maximum flow on an edge list and combines it with the number of
 * augmenting phases. Returns the flow times 7 plus the phase count.
 */
static int64_t
compute_max_flow_with_phase_statistics(const int64_t *capacity_matrix,
                                       size_t vertex_count, size_t source,
                                       size_t sink) {
  DinicGraph graph;

  build_dinic_graph(capacity_matrix, vertex_count, &graph);

  int32_t levels[VERTEX_LIMIT_EDGES];
  uint32_t arc_pointers[VERTEX_LIMIT_EDGES];
  int64_t flow = 0;
  int64_t phase_count = 0;

  while (assign_bfs_levels_edges(&graph, source, sink, levels, 1)) {
    phase_count++;

    for (size_t i = 0u; i < vertex_count; i++) {
      arc_pointers[i] = graph.head[i];
    }

    for (;;) {
      int64_t pushed_flow = push_flow_edges_with_arc_pointers(
          &graph, (uint32_t)source, (uint32_t)sink, INFINITE_PUSH, levels,
          arc_pointers, 1);

      if (pushed_flow == 0) {
        break;
      }

      flow += pushed_flow;
    }
  }

  return flow * PHASE_FLOW_MULTIPLIER + phase_count;
}

int main(int argc, char **argv) {
  const size_t vertex_count = SAMPLE_VERTEX_COUNT;
  uint32_t seed = (uint32_t)argc;

  if (argc > 0 && argv != NULL && argv[0] != NULL) {
    seed ^= (uint32_t)(unsigned char)argv[0][0];
  }

  int64_t capacity_matrix[SAMPLE_CAPACITY_LIMIT] = {0};

  for (size_t from_vertex = 0u; from_vertex < vertex_count; from_vertex++) {
    size_t last_to_vertex = from_vertex + SAMPLE_MAX_EDGE_SPAN;

    for (size_t to_vertex = from_vertex + 1u;
         to_vertex < vertex_count && to_vertex <= last_to_vertex; to_vertex++) {
      uint32_t hash_value =
          (uint32_t)(from_vertex * SAMPLE_CAPACITY_ROW_STRIDE +
                     to_vertex * SAMPLE_CAPACITY_COLUMN_STRIDE + seed);

      capacity_matrix[from_vertex * vertex_count + to_vertex] =
          (int64_t)(hash_value % SAMPLE_CAPACITY_MODULUS) + 1;
    }
  }

  uint8_t adjacency[BIPARTITE_CELL_LIMIT] = {0};

  for (size_t left_index = 0u; left_index < BIPARTITE_SIDE_COUNT;
       left_index++) {
    for (size_t right_index = 0u; right_index < BIPARTITE_SIDE_COUNT;
         right_index++) {
      adjacency[left_index * BIPARTITE_SIDE_COUNT + right_index] =
          (uint8_t)(((left_index * BIPARTITE_SIDE_COUNT +
                      right_index * BIPARTITE_COLUMN_STRIDE + seed) %
                     BIPARTITE_MODULUS) == 0u);
    }
  }

  int64_t checksum = 0;

  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_matrix_without_arc_pointers(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_matrix_with_current_arc(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_edges_without_arc_pointers(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_edges_with_current_arc(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_edges_with_iterative_dfs(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_csr_with_current_arc(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_edges_with_capacity_scaling(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_matrix_with_capacity_scaling(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_unit_network_edges(capacity_matrix, vertex_count,
                                                 0u, vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_bipartite_matching_flow(adjacency, 5u, 5u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_min_cut_capacity(capacity_matrix, vertex_count, 0u,
                                      vertex_count - 1u);
  checksum = checksum * CHECKSUM_MULTIPLIER +
             compute_max_flow_with_phase_statistics(
                 capacity_matrix, vertex_count, 0u, vertex_count - 1u);

  uint64_t exit_value =
      (uint64_t)checksum ^
      ((argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u
                                                                        : 0u);

  return (int)(exit_value & EXIT_CODE_MASK);
}
