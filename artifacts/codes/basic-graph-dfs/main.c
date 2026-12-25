// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_NODE_COUNT 64u
#define MAX_STACK_DEPTH (MAX_NODE_COUNT * 4u)
#define NO_INDEX UINT32_MAX
#define SAMPLE_NODE_COUNT 16u
#define SAMPLE_EDGE_CAPACITY 64u
#define SEED_SELECTOR_MASK 0x3u
#define TARGET_NODE_BASE 12u
#define EXIT_CODE_MASK 0x7fu

struct CsrGraph {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t node_count;
};

struct ListGraph {
  const uint32_t *first_edges;
  const uint32_t *edge_targets;
  const uint32_t *next_edges;
  uint32_t node_count;
};

/*
 * Visits the subtree under node recursively in preorder and returns a weighted
 * sum of the visit ticks. Returns the weighted sum accumulated from this node
 * and its unvisited descendants.
 */
static uint32_t visit_dfs_csr_preorder_recursively(const struct CsrGraph *graph,
                                                   uint32_t node, uint8_t *seen,
                                                   uint32_t *tick) {
  seen[node] = 1u;

  uint32_t checksum = (*tick) * (node + 1u);

  ++(*tick);

  for (uint32_t edge_index = graph->offsets[node];
       edge_index < graph->offsets[node + 1u]; ++edge_index) {
    uint32_t neighbor = graph->edges[edge_index];

    if (seen[neighbor] == 0u) {
      checksum +=
          visit_dfs_csr_preorder_recursively(graph, neighbor, seen, tick);
    }
  }

  return checksum;
}

/*
 * Computes a checksum of a recursive preorder depth-first search from
 * source_node. Returns the weighted sum of visit ticks over all reached nodes.
 */
static uint32_t
compute_dfs_csr_recursive_preorder_checksum(const struct CsrGraph *graph,
                                            uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t tick = 1u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  return visit_dfs_csr_preorder_recursively(graph, source_node, seen, &tick);
}

/*
 * Visits the subtree under node recursively in postorder and returns a weighted
 * sum of the visit ticks. Returns the weighted sum accumulated from this node
 * and its unvisited descendants.
 */
static uint32_t
visit_dfs_csr_postorder_recursively(const struct CsrGraph *graph, uint32_t node,
                                    uint8_t *seen, uint32_t *tick) {
  seen[node] = 1u;

  uint32_t checksum = 0u;

  for (uint32_t edge_index = graph->offsets[node];
       edge_index < graph->offsets[node + 1u]; ++edge_index) {
    uint32_t neighbor = graph->edges[edge_index];

    if (seen[neighbor] == 0u) {
      checksum +=
          visit_dfs_csr_postorder_recursively(graph, neighbor, seen, tick);
    }
  }

  checksum += (*tick) * (node + 1u);
  ++(*tick);

  return checksum;
}

/*
 * Computes a checksum of a recursive postorder depth-first search from
 * source_node. Returns the weighted sum of visit ticks over all reached nodes.
 */
static uint32_t
compute_dfs_csr_recursive_postorder_checksum(const struct CsrGraph *graph,
                                             uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t tick = 1u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  return visit_dfs_csr_postorder_recursively(graph, source_node, seen, &tick);
}

/*
 * Computes a checksum of an explicit-stack preorder depth-first search from
 * source_node. Returns the weighted sum of visit ticks over all reached nodes.
 */
static uint32_t
compute_dfs_csr_stack_preorder_checksum(const struct CsrGraph *graph,
                                        uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t stack[MAX_STACK_DEPTH];
  uint32_t stack_top = 0u;
  uint32_t tick = 1u;
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  stack[stack_top++] = source_node;

  while (stack_top > 0u) {
    uint32_t node = stack[--stack_top];

    if (seen[node] != 0u) {
      continue;
    }

    seen[node] = 1u;
    checksum += tick * (node + 1u);
    ++tick;

    uint32_t begin_edge = graph->offsets[node];
    uint32_t end_edge = graph->offsets[node + 1u];

    // Push neighbors in reverse so the first neighbor is visited first.
    for (uint32_t edge_index = end_edge; edge_index > begin_edge;
         --edge_index) {
      uint32_t neighbor = graph->edges[edge_index - 1u];

      if (seen[neighbor] == 0u) {
        stack[stack_top++] = neighbor;
      }
    }
  }

  return checksum;
}

/*
 * Computes a checksum of an explicit-stack postorder depth-first search from
 * source_node. Returns the weighted sum of finish ticks over all reached nodes.
 */
static uint32_t
compute_dfs_csr_stack_postorder_checksum(const struct CsrGraph *graph,
                                         uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t stack_nodes[MAX_NODE_COUNT];
  uint32_t stack_edges[MAX_NODE_COUNT];
  uint32_t stack_top = 0u;
  uint32_t tick = 1u;
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  stack_nodes[stack_top] = source_node;
  stack_edges[stack_top] = graph->offsets[source_node];
  ++stack_top;

  while (stack_top > 0u) {
    uint32_t frame_index = stack_top - 1u;
    uint32_t node = stack_nodes[frame_index];

    if (stack_edges[frame_index] < graph->offsets[node + 1u]) {
      uint32_t neighbor = graph->edges[stack_edges[frame_index]];

      ++stack_edges[frame_index];

      if (seen[neighbor] == 0u) {
        seen[neighbor] = 1u;
        stack_nodes[stack_top] = neighbor;
        stack_edges[stack_top] = graph->offsets[neighbor];
        ++stack_top;
      }
    } else {
      checksum += tick * (node + 1u);
      ++tick;
      --stack_top;
    }
  }

  return checksum;
}

/*
 * Counts the nodes reachable from source_node in an adjacency matrix with an
 * explicit stack. Returns the number of nodes popped from the stack.
 */
static uint32_t
count_dfs_matrix_stack_reachable_nodes(const uint8_t *adjacency_matrix,
                                       uint32_t node_count,
                                       uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t stack[MAX_NODE_COUNT];
  uint32_t stack_top = 0u;
  uint32_t visit_count = 0u;

  for (uint32_t i = 0u; i < node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  stack[stack_top++] = source_node;

  while (stack_top > 0u) {
    uint32_t node = stack[--stack_top];

    ++visit_count;

    size_t row_offset = (size_t)node * (size_t)node_count;

    for (uint32_t neighbor = node_count; neighbor > 0u; --neighbor) {
      uint32_t neighbor_index = neighbor - 1u;

      if (adjacency_matrix[row_offset + (size_t)neighbor_index] != 0u &&
          seen[neighbor_index] == 0u) {
        seen[neighbor_index] = 1u;
        stack[stack_top++] = neighbor_index;
      }
    }
  }

  return visit_count;
}

/*
 * Checks whether target_node is reachable from source_node, tracking visited
 * nodes in a 64-bit bitset. Returns 1 if target_node is reached, otherwise 0.
 */
static uint32_t is_dfs_matrix_bitset_reachable(const uint8_t *adjacency_matrix,
                                               uint32_t node_count,
                                               uint32_t source_node,
                                               uint32_t target_node) {
  uint64_t visited = UINT64_C(1) << source_node;
  uint32_t stack[MAX_NODE_COUNT];
  uint32_t stack_top = 0u;

  stack[stack_top++] = source_node;

  while (stack_top > 0u) {
    uint32_t node = stack[--stack_top];

    if (node == target_node) {
      return 1u;
    }

    size_t row_offset = (size_t)node * (size_t)node_count;

    for (uint32_t neighbor = 0u; neighbor < node_count; ++neighbor) {
      uint64_t neighbor_bit = UINT64_C(1) << neighbor;

      if (adjacency_matrix[row_offset + (size_t)neighbor] != 0u &&
          (visited & neighbor_bit) == UINT64_C(0)) {
        visited |= neighbor_bit;
        stack[stack_top++] = neighbor;
      }
    }
  }

  return 0u;
}

/*
 * Walks the CSR edge list with per-frame edge pointers and computes a checksum
 * of reached nodes. Returns the sum of the reached nodes' (index + 1) values,
 * starting from source_node + 1.
 */
static uint32_t
compute_dfs_csr_pointer_walk_checksum(const struct CsrGraph *graph,
                                      uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  const uint32_t *current_edge_pointers[MAX_NODE_COUNT];
  const uint32_t *end_edge_pointers[MAX_NODE_COUNT];
  uint32_t stack_top = 0u;
  uint32_t sum = source_node + 1u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  current_edge_pointers[stack_top] = graph->edges + graph->offsets[source_node];
  end_edge_pointers[stack_top] =
      graph->edges + graph->offsets[source_node + 1u];
  ++stack_top;

  while (stack_top > 0u) {
    uint32_t frame_index = stack_top - 1u;

    if (current_edge_pointers[frame_index] < end_edge_pointers[frame_index]) {
      uint32_t neighbor = *current_edge_pointers[frame_index];

      ++current_edge_pointers[frame_index];

      if (seen[neighbor] == 0u) {
        seen[neighbor] = 1u;
        sum += neighbor + 1u;
        current_edge_pointers[stack_top] =
            graph->edges + graph->offsets[neighbor];
        end_edge_pointers[stack_top] =
            graph->edges + graph->offsets[neighbor + 1u];
        ++stack_top;
      }
    } else {
      --stack_top;
    }
  }

  return sum;
}

/*
 * Walks a linked-list adjacency structure with an explicit stack and folds
 * visited nodes into a hash. Returns the hash of the visit order.
 */
static uint32_t compute_dfs_list_stack_checksum(const struct ListGraph *graph,
                                                uint32_t source_node) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t stack[MAX_NODE_COUNT];
  uint32_t stack_top = 0u;
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  stack[stack_top++] = source_node;

  while (stack_top > 0u) {
    uint32_t node = stack[--stack_top];

    checksum = (checksum * 3u) ^ (node + 1u);

    for (uint32_t edge_index = graph->first_edges[node]; edge_index != NO_INDEX;
         edge_index = graph->next_edges[edge_index]) {
      uint32_t neighbor = graph->edge_targets[edge_index];

      if (seen[neighbor] == 0u) {
        seen[neighbor] = 1u;
        stack[stack_top++] = neighbor;
      }
    }
  }

  return checksum;
}

/*
 * Detects a cycle in a directed CSR graph using three-color iterative
 * depth-first search. Returns 1 if a back edge is found, otherwise 0.
 */
static uint32_t detect_dfs_csr_cycle(const struct CsrGraph *graph) {
  uint8_t color[MAX_NODE_COUNT];
  uint32_t stack_nodes[MAX_NODE_COUNT];
  uint32_t stack_edges[MAX_NODE_COUNT];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    color[i] = 0u;
  }

  for (uint32_t start_node = 0u; start_node < graph->node_count; ++start_node) {
    if (color[start_node] != 0u) {
      continue;
    }

    uint32_t stack_top = 0u;

    color[start_node] = 1u;
    stack_nodes[stack_top] = start_node;
    stack_edges[stack_top] = graph->offsets[start_node];
    ++stack_top;

    while (stack_top > 0u) {
      uint32_t frame_index = stack_top - 1u;
      uint32_t node = stack_nodes[frame_index];

      if (stack_edges[frame_index] < graph->offsets[node + 1u]) {
        uint32_t neighbor = graph->edges[stack_edges[frame_index]];

        ++stack_edges[frame_index];

        // Reaching a gray node (still on the stack) means the graph has a
        // cycle.
        if (color[neighbor] == 1u) {
          return 1u;
        }

        if (color[neighbor] == 0u) {
          color[neighbor] = 1u;
          stack_nodes[stack_top] = neighbor;
          stack_edges[stack_top] = graph->offsets[neighbor];
          ++stack_top;
        }
      } else {
        color[node] = 2u;
        --stack_top;
      }
    }
  }

  return 0u;
}

/*
 * Measures the number of parent links from target_node back to source_node in a
 * depth-first search tree. Returns the path length, or 0 if target_node is not
 * reachable.
 */
static uint32_t measure_dfs_csr_path_length(const struct CsrGraph *graph,
                                            uint32_t source_node,
                                            uint32_t target_node) {
  uint32_t parent[MAX_NODE_COUNT];
  uint32_t stack[MAX_NODE_COUNT];
  uint32_t stack_top = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    parent[i] = NO_INDEX;
  }

  parent[source_node] = source_node;
  stack[stack_top++] = source_node;

  while (stack_top > 0u) {
    uint32_t node = stack[--stack_top];

    if (node == target_node) {
      break;
    }

    for (uint32_t edge_index = graph->offsets[node];
         edge_index < graph->offsets[node + 1u]; ++edge_index) {
      uint32_t neighbor = graph->edges[edge_index];

      if (parent[neighbor] == NO_INDEX) {
        parent[neighbor] = node;
        stack[stack_top++] = neighbor;
      }
    }
  }

  if (parent[target_node] == NO_INDEX) {
    return 0u;
  }

  uint32_t path_length = 0u;

  for (uint32_t current = target_node; current != source_node;
       current = parent[current]) {
    ++path_length;
  }

  return path_length;
}

/*
 * Counts flood fills over a CSR graph, starting a new fill from each node not
 * yet seen. Returns the number of flood fills, which equals the number of
 * components for undirected graphs.
 */
static uint32_t count_dfs_csr_components(const struct CsrGraph *graph) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t stack[MAX_NODE_COUNT];
  uint32_t component_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  for (uint32_t start_node = 0u; start_node < graph->node_count; ++start_node) {
    if (seen[start_node] != 0u) {
      continue;
    }

    ++component_count;

    uint32_t stack_top = 0u;

    seen[start_node] = 1u;
    stack[stack_top++] = start_node;

    while (stack_top > 0u) {
      uint32_t node = stack[--stack_top];

      for (uint32_t edge_index = graph->offsets[node];
           edge_index < graph->offsets[node + 1u]; ++edge_index) {
        uint32_t neighbor = graph->edges[edge_index];

        if (seen[neighbor] == 0u) {
          seen[neighbor] = 1u;
          stack[stack_top++] = neighbor;
        }
      }
    }
  }

  return component_count;
}

/*
 * Computes a checksum of a topological order from a postorder traversal of a
 * CSR graph. Returns the weighted sum of reverse finish positions over all
 * nodes.
 */
static uint32_t
compute_dfs_csr_topological_order_checksum(const struct CsrGraph *graph) {
  uint8_t seen[MAX_NODE_COUNT];
  uint32_t stack_nodes[MAX_NODE_COUNT];
  uint32_t stack_edges[MAX_NODE_COUNT];
  uint32_t order_position = graph->node_count;
  uint32_t checksum = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  for (uint32_t start_node = 0u; start_node < graph->node_count; ++start_node) {
    if (seen[start_node] != 0u) {
      continue;
    }

    uint32_t stack_top = 0u;

    seen[start_node] = 1u;
    stack_nodes[stack_top] = start_node;
    stack_edges[stack_top] = graph->offsets[start_node];
    ++stack_top;

    while (stack_top > 0u) {
      uint32_t frame_index = stack_top - 1u;
      uint32_t node = stack_nodes[frame_index];

      if (stack_edges[frame_index] < graph->offsets[node + 1u]) {
        uint32_t neighbor = graph->edges[stack_edges[frame_index]];

        ++stack_edges[frame_index];

        if (seen[neighbor] == 0u) {
          seen[neighbor] = 1u;
          stack_nodes[stack_top] = neighbor;
          stack_edges[stack_top] = graph->offsets[neighbor];
          ++stack_top;
        }
      } else {
        --order_position;
        checksum += (order_position + 1u) * (node + 1u);
        --stack_top;
      }
    }
  }

  return checksum;
}

/*
 * Counts the articulation points of an undirected CSR graph with Tarjan's
 * low-link depth-first search, which are the nodes whose removal splits their
 * component. Expects every edge to appear in both directions. Returns the
 * number of articulation points.
 */
uint32_t count_dfs_csr_articulation_points(const struct CsrGraph *graph) {
  uint8_t is_articulation[MAX_NODE_COUNT] = {0};
  uint32_t discovery_time[MAX_NODE_COUNT] = {0};
  uint32_t low_time[MAX_NODE_COUNT];
  uint32_t parent_node[MAX_NODE_COUNT];
  uint32_t stack_nodes[MAX_NODE_COUNT];
  uint32_t stack_edges[MAX_NODE_COUNT];
  uint32_t next_time = 1u;
  uint32_t articulation_count = 0u;

  for (uint32_t start_node = 0u; start_node < graph->node_count; ++start_node) {
    if (discovery_time[start_node] != 0u) {
      continue;
    }

    uint32_t root_child_count = 0u;
    uint32_t stack_top = 0u;

    discovery_time[start_node] = next_time;
    low_time[start_node] = next_time;
    ++next_time;
    parent_node[start_node] = NO_INDEX;
    stack_nodes[stack_top] = start_node;
    stack_edges[stack_top] = graph->offsets[start_node];
    ++stack_top;

    while (stack_top > 0u) {
      uint32_t frame_index = stack_top - 1u;
      uint32_t node = stack_nodes[frame_index];

      if (stack_edges[frame_index] < graph->offsets[node + 1u]) {
        uint32_t neighbor = graph->edges[stack_edges[frame_index]];

        ++stack_edges[frame_index];

        if (discovery_time[neighbor] == 0u) {
          discovery_time[neighbor] = next_time;
          low_time[neighbor] = next_time;
          ++next_time;
          parent_node[neighbor] = node;
          stack_nodes[stack_top] = neighbor;
          stack_edges[stack_top] = graph->offsets[neighbor];
          ++stack_top;
        } else if (neighbor != parent_node[node] &&
                   discovery_time[neighbor] < low_time[node]) {
          // A back edge lets this node reach an earlier-discovered node.
          low_time[node] = discovery_time[neighbor];
        }
      } else {
        uint32_t parent = parent_node[node];

        --stack_top;

        if (parent == NO_INDEX) {
          continue;
        }

        if (low_time[node] < low_time[parent]) {
          low_time[parent] = low_time[node];
        }

        if (parent == start_node) {
          ++root_child_count;
        } else if (low_time[node] >= discovery_time[parent]) {
          is_articulation[parent] = 1u;
        }
      }
    }

    // The DFS root is an articulation point only if it has two or more
    // children.
    if (root_child_count >= 2u) {
      is_articulation[start_node] = 1u;
    }
  }

  for (uint32_t node = 0u; node < graph->node_count; ++node) {
    if (is_articulation[node] != 0u) {
      ++articulation_count;
    }
  }

  return articulation_count;
}

/*
 * Runs every depth-first search variant on a generated graph.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint32_t seed =
      (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u);
  const uint32_t node_count = SAMPLE_NODE_COUNT;
  uint8_t adjacency_matrix[SAMPLE_NODE_COUNT * SAMPLE_NODE_COUNT];
  uint32_t offsets[SAMPLE_NODE_COUNT + 1u];
  uint32_t edges[SAMPLE_EDGE_CAPACITY];
  uint32_t first_edges[SAMPLE_NODE_COUNT];
  uint32_t edge_targets[SAMPLE_EDGE_CAPACITY];
  uint32_t next_edges[SAMPLE_EDGE_CAPACITY];
  uint32_t edge_count = 0u;

  for (uint32_t i = 0u; i < node_count * node_count; ++i) {
    adjacency_matrix[i] = 0u;
  }

  for (uint32_t node = 0u; node < node_count; ++node) {
    first_edges[node] = NO_INDEX;
    offsets[node] = edge_count;

    uint32_t first_neighbor = (node + 1u) % node_count;
    uint32_t second_neighbor =
        (node + 2u + (seed & SEED_SELECTOR_MASK)) % node_count;
    uint32_t neighbors[2] = {first_neighbor, second_neighbor};

    for (uint32_t k = 0u; k < 2u; ++k) {
      uint32_t neighbor = neighbors[k];

      if (neighbor != node &&
          adjacency_matrix[(size_t)node * node_count + neighbor] == 0u) {
        adjacency_matrix[(size_t)node * node_count + neighbor] = 1u;
        edges[edge_count] = neighbor;
        edge_targets[edge_count] = neighbor;
        next_edges[edge_count] = first_edges[node];
        first_edges[node] = edge_count;
        ++edge_count;
      }
    }
  }

  offsets[node_count] = edge_count;

  struct CsrGraph csr_graph = {offsets, edges, node_count};
  struct ListGraph list_graph = {first_edges, edge_targets, next_edges,
                                 node_count};
  uint32_t source_node = seed & SEED_SELECTOR_MASK;
  uint32_t target_node = TARGET_NODE_BASE | (seed & SEED_SELECTOR_MASK);
  uint32_t checksum = 0u;

  checksum ^=
      compute_dfs_csr_recursive_preorder_checksum(&csr_graph, source_node);
  checksum ^=
      compute_dfs_csr_recursive_postorder_checksum(&csr_graph, source_node);
  checksum ^= compute_dfs_csr_stack_preorder_checksum(&csr_graph, source_node);
  checksum ^= compute_dfs_csr_stack_postorder_checksum(&csr_graph, source_node);
  checksum ^= count_dfs_matrix_stack_reachable_nodes(adjacency_matrix,
                                                     node_count, source_node);
  checksum ^= is_dfs_matrix_bitset_reachable(adjacency_matrix, node_count,
                                             source_node, target_node);
  checksum ^= compute_dfs_csr_pointer_walk_checksum(&csr_graph, source_node);
  checksum ^= compute_dfs_list_stack_checksum(&list_graph, source_node);
  checksum ^= detect_dfs_csr_cycle(&csr_graph);
  checksum ^= measure_dfs_csr_path_length(&csr_graph, source_node, target_node);
  checksum ^= count_dfs_csr_components(&csr_graph);
  checksum ^= compute_dfs_csr_topological_order_checksum(&csr_graph);
  checksum ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0)
                  ? 1u
                  : 0u;

  uint8_t mesh_adjacency[SAMPLE_NODE_COUNT * SAMPLE_NODE_COUNT];
  uint32_t mesh_offsets[SAMPLE_NODE_COUNT + 1u];
  uint32_t mesh_targets[SAMPLE_NODE_COUNT * SAMPLE_NODE_COUNT];
  uint32_t mesh_edge_count = 0u;

  for (uint32_t row = 0u; row < node_count; ++row) {
    for (uint32_t column = 0u; column < node_count; ++column) {
      mesh_adjacency[(size_t)row * node_count + column] =
          (adjacency_matrix[(size_t)row * node_count + column] != 0u ||
           adjacency_matrix[(size_t)column * node_count + row] != 0u)
              ? 1u
              : 0u;
    }
  }

  for (uint32_t row = 0u; row < node_count; ++row) {
    mesh_offsets[row] = mesh_edge_count;

    for (uint32_t column = 0u; column < node_count; ++column) {
      if (mesh_adjacency[(size_t)row * node_count + column] != 0u) {
        mesh_targets[mesh_edge_count] = column;
        ++mesh_edge_count;
      }
    }
  }

  mesh_offsets[node_count] = mesh_edge_count;

  struct CsrGraph mesh_graph = {mesh_offsets, mesh_targets, node_count};
  uint32_t articulation_point_count =
      count_dfs_csr_articulation_points(&mesh_graph);

  return (int)((checksum ^ articulation_point_count) & EXIT_CODE_MASK);
}
