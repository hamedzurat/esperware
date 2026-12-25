// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_VERTEX_COUNT 64u
#define VERTEX_COUNT 16u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t vertex_count;
  const uint32_t *offsets;
  const uint32_t *targets;
} CompressedSparseRowGraph;

/*
 * Counts strongly connected components with Kosaraju's algorithm on an
 * adjacency matrix. Writes each vertex's component index to component_ids and
 * returns the component count.
 */
uint32_t scc_kosaraju_adjacency_matrix(const uint8_t *adjacency_matrix,
                                       uint32_t vertex_count,
                                       uint32_t *component_ids) {
  uint8_t visited[MAX_VERTEX_COUNT] = {0};
  uint32_t dfs_stack[MAX_VERTEX_COUNT];
  uint32_t next_candidate_index[MAX_VERTEX_COUNT];
  uint32_t finish_order[MAX_VERTEX_COUNT];
  uint32_t finish_count = 0u;
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < vertex_count;
       ++start_vertex) {
    if (visited[start_vertex] != 0u) {
      continue;
    }

    uint32_t dfs_stack_top = 0u;

    visited[start_vertex] = 1u;
    next_candidate_index[start_vertex] = 0u;
    dfs_stack[dfs_stack_top++] = start_vertex;

    while (dfs_stack_top > 0u) {
      uint32_t current_vertex = dfs_stack[dfs_stack_top - 1u];
      uint32_t neighbor_vertex = next_candidate_index[current_vertex];

      while (neighbor_vertex < vertex_count &&
             (adjacency_matrix[(size_t)current_vertex * vertex_count +
                               neighbor_vertex] == 0u ||
              visited[neighbor_vertex] != 0u)) {
        ++neighbor_vertex;
      }

      if (neighbor_vertex == vertex_count) {
        finish_order[finish_count++] = current_vertex;
        --dfs_stack_top;
      } else {
        next_candidate_index[current_vertex] = neighbor_vertex + 1u;
        visited[neighbor_vertex] = 1u;
        next_candidate_index[neighbor_vertex] = 0u;
        dfs_stack[dfs_stack_top++] = neighbor_vertex;
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    component_ids[i] = UINT32_MAX;
  }

  for (uint32_t order_index = vertex_count; order_index > 0u; --order_index) {
    uint32_t start_vertex = finish_order[order_index - 1u];

    if (component_ids[start_vertex] != UINT32_MAX) {
      continue;
    }

    uint32_t dfs_stack_top = 0u;

    component_ids[start_vertex] = component_count;
    dfs_stack[dfs_stack_top++] = start_vertex;

    while (dfs_stack_top > 0u) {
      uint32_t current_vertex = dfs_stack[--dfs_stack_top];

      for (uint32_t neighbor_vertex = 0u; neighbor_vertex < vertex_count;
           ++neighbor_vertex) {
        if (adjacency_matrix[(size_t)neighbor_vertex * vertex_count +
                             current_vertex] != 0u &&
            component_ids[neighbor_vertex] == UINT32_MAX) {
          component_ids[neighbor_vertex] = component_count;
          dfs_stack[dfs_stack_top++] = neighbor_vertex;
        }
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Counts strongly connected components with Kosaraju's algorithm on a
 * compressed sparse row graph. Writes each vertex's component index to
 * component_ids and returns the component count.
 */
uint32_t
scc_kosaraju_compressed_sparse_row(const CompressedSparseRowGraph *graph,
                                   uint32_t *component_ids) {
  uint8_t visited[MAX_VERTEX_COUNT] = {0};
  uint32_t dfs_stack[MAX_VERTEX_COUNT];
  uint32_t next_edge_index[MAX_VERTEX_COUNT];
  uint32_t finish_order[MAX_VERTEX_COUNT];
  uint32_t finish_count = 0u;
  uint32_t component_count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < graph->vertex_count;
       ++start_vertex) {
    if (visited[start_vertex] != 0u) {
      continue;
    }

    uint32_t dfs_stack_top = 0u;

    visited[start_vertex] = 1u;
    next_edge_index[start_vertex] = graph->offsets[start_vertex];
    dfs_stack[dfs_stack_top++] = start_vertex;

    while (dfs_stack_top > 0u) {
      uint32_t current_vertex = dfs_stack[dfs_stack_top - 1u];

      if (next_edge_index[current_vertex] ==
          graph->offsets[current_vertex + 1u]) {
        finish_order[finish_count++] = current_vertex;
        --dfs_stack_top;
      } else {
        uint32_t neighbor_vertex =
            graph->targets[next_edge_index[current_vertex]++];

        if (visited[neighbor_vertex] == 0u) {
          visited[neighbor_vertex] = 1u;
          next_edge_index[neighbor_vertex] = graph->offsets[neighbor_vertex];
          dfs_stack[dfs_stack_top++] = neighbor_vertex;
        }
      }
    }
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    component_ids[i] = UINT32_MAX;
  }

  for (uint32_t order_index = graph->vertex_count; order_index > 0u;
       --order_index) {
    uint32_t start_vertex = finish_order[order_index - 1u];

    if (component_ids[start_vertex] != UINT32_MAX) {
      continue;
    }

    uint32_t dfs_stack_top = 0u;

    component_ids[start_vertex] = component_count;
    dfs_stack[dfs_stack_top++] = start_vertex;

    while (dfs_stack_top > 0u) {
      uint32_t current_vertex = dfs_stack[--dfs_stack_top];

      for (uint32_t neighbor_vertex = 0u; neighbor_vertex < graph->vertex_count;
           ++neighbor_vertex) {
        if (component_ids[neighbor_vertex] != UINT32_MAX) {
          continue;
        }

        for (uint32_t edge_index = graph->offsets[neighbor_vertex];
             edge_index < graph->offsets[neighbor_vertex + 1u]; ++edge_index) {
          if (graph->targets[edge_index] == current_vertex) {
            component_ids[neighbor_vertex] = component_count;
            dfs_stack[dfs_stack_top++] = neighbor_vertex;
            break;
          }
        }
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Counts strongly connected components with iterative Tarjan's algorithm on an
 * adjacency matrix. Writes each vertex's component index to component_ids and
 * returns the component count.
 */
uint32_t scc_tarjan_iterative_adjacency_matrix(const uint8_t *adjacency_matrix,
                                               uint32_t vertex_count,
                                               uint32_t *component_ids) {
  uint32_t discovery_index[MAX_VERTEX_COUNT] = {0};
  uint32_t low_link[MAX_VERTEX_COUNT] = {0};
  uint32_t call_stack[MAX_VERTEX_COUNT];
  uint32_t next_candidate_index[MAX_VERTEX_COUNT];
  uint32_t tarjan_stack[MAX_VERTEX_COUNT];
  uint64_t on_stack_mask = 0u;
  uint32_t discovery_timer = 0u;
  uint32_t tarjan_stack_top = 0u;
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < vertex_count;
       ++start_vertex) {
    if (discovery_index[start_vertex] != 0u) {
      continue;
    }

    uint32_t call_stack_top = 0u;

    ++discovery_timer;
    discovery_index[start_vertex] = discovery_timer;
    low_link[start_vertex] = discovery_timer;
    next_candidate_index[start_vertex] = 0u;
    tarjan_stack[tarjan_stack_top++] = start_vertex;
    on_stack_mask |= UINT64_C(1) << start_vertex;
    call_stack[call_stack_top++] = start_vertex;

    while (call_stack_top > 0u) {
      uint32_t current_vertex = call_stack[call_stack_top - 1u];
      uint32_t neighbor_vertex = next_candidate_index[current_vertex];

      while (neighbor_vertex < vertex_count &&
             adjacency_matrix[(size_t)current_vertex * vertex_count +
                              neighbor_vertex] == 0u) {
        ++neighbor_vertex;
      }

      if (neighbor_vertex < vertex_count) {
        next_candidate_index[current_vertex] = neighbor_vertex + 1u;

        if (discovery_index[neighbor_vertex] == 0u) {
          ++discovery_timer;
          discovery_index[neighbor_vertex] = discovery_timer;
          low_link[neighbor_vertex] = discovery_timer;
          next_candidate_index[neighbor_vertex] = 0u;
          tarjan_stack[tarjan_stack_top++] = neighbor_vertex;
          on_stack_mask |= UINT64_C(1) << neighbor_vertex;
          call_stack[call_stack_top++] = neighbor_vertex;
        } else if (((on_stack_mask >> neighbor_vertex) & 1u) != 0u &&
                   discovery_index[neighbor_vertex] <
                       low_link[current_vertex]) {
          low_link[current_vertex] = discovery_index[neighbor_vertex];
        }
      } else {
        --call_stack_top;

        if (low_link[current_vertex] == discovery_index[current_vertex]) {
          uint32_t popped_vertex;

          do {
            popped_vertex = tarjan_stack[--tarjan_stack_top];
            on_stack_mask &= ~(UINT64_C(1) << popped_vertex);
            component_ids[popped_vertex] = component_count;
          } while (popped_vertex != current_vertex);

          ++component_count;
        }

        if (call_stack_top > 0u &&
            low_link[current_vertex] <
                low_link[call_stack[call_stack_top - 1u]]) {
          low_link[call_stack[call_stack_top - 1u]] = low_link[current_vertex];
        }
      }
    }
  }

  return component_count;
}

/*
 * Counts strongly connected components with iterative Tarjan's algorithm on a
 * compressed sparse row graph. Writes each vertex's component index to
 * component_ids and returns the component count.
 */
uint32_t scc_tarjan_iterative_compressed_sparse_row(
    const CompressedSparseRowGraph *graph, uint32_t *component_ids) {
  uint32_t discovery_index[MAX_VERTEX_COUNT] = {0};
  uint32_t low_link[MAX_VERTEX_COUNT] = {0};
  uint32_t call_stack[MAX_VERTEX_COUNT];
  uint32_t next_edge_index[MAX_VERTEX_COUNT];
  uint32_t tarjan_stack[MAX_VERTEX_COUNT];
  uint64_t on_stack_mask = 0u;
  uint32_t discovery_timer = 0u;
  uint32_t tarjan_stack_top = 0u;
  uint32_t component_count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < graph->vertex_count;
       ++start_vertex) {
    if (discovery_index[start_vertex] != 0u) {
      continue;
    }

    uint32_t call_stack_top = 0u;

    ++discovery_timer;
    discovery_index[start_vertex] = discovery_timer;
    low_link[start_vertex] = discovery_timer;
    next_edge_index[start_vertex] = graph->offsets[start_vertex];
    tarjan_stack[tarjan_stack_top++] = start_vertex;
    on_stack_mask |= UINT64_C(1) << start_vertex;
    call_stack[call_stack_top++] = start_vertex;

    while (call_stack_top > 0u) {
      uint32_t current_vertex = call_stack[call_stack_top - 1u];

      if (next_edge_index[current_vertex] <
          graph->offsets[current_vertex + 1u]) {
        uint32_t neighbor_vertex =
            graph->targets[next_edge_index[current_vertex]++];

        if (discovery_index[neighbor_vertex] == 0u) {
          ++discovery_timer;
          discovery_index[neighbor_vertex] = discovery_timer;
          low_link[neighbor_vertex] = discovery_timer;
          next_edge_index[neighbor_vertex] = graph->offsets[neighbor_vertex];
          tarjan_stack[tarjan_stack_top++] = neighbor_vertex;
          on_stack_mask |= UINT64_C(1) << neighbor_vertex;
          call_stack[call_stack_top++] = neighbor_vertex;
        } else if (((on_stack_mask >> neighbor_vertex) & 1u) != 0u &&
                   discovery_index[neighbor_vertex] <
                       low_link[current_vertex]) {
          low_link[current_vertex] = discovery_index[neighbor_vertex];
        }
      } else {
        --call_stack_top;

        if (low_link[current_vertex] == discovery_index[current_vertex]) {
          uint32_t popped_vertex;

          do {
            popped_vertex = tarjan_stack[--tarjan_stack_top];
            on_stack_mask &= ~(UINT64_C(1) << popped_vertex);
            component_ids[popped_vertex] = component_count;
          } while (popped_vertex != current_vertex);

          ++component_count;
        }

        if (call_stack_top > 0u &&
            low_link[current_vertex] <
                low_link[call_stack[call_stack_top - 1u]]) {
          low_link[call_stack[call_stack_top - 1u]] = low_link[current_vertex];
        }
      }
    }
  }

  return component_count;
}

/*
 * Counts strongly connected components with iterative Gabow's path-based
 * algorithm on an adjacency matrix. Writes each vertex's component index to
 * component_ids and returns the component count.
 */
uint32_t scc_gabow_iterative_adjacency_matrix(const uint8_t *adjacency_matrix,
                                              uint32_t vertex_count,
                                              uint32_t *component_ids) {
  uint32_t preorder_number[MAX_VERTEX_COUNT] = {0};
  uint32_t call_stack[MAX_VERTEX_COUNT];
  uint32_t next_candidate_index[MAX_VERTEX_COUNT];
  uint32_t vertex_stack[MAX_VERTEX_COUNT];
  uint32_t boundary_stack[MAX_VERTEX_COUNT];
  uint32_t preorder_counter = 0u;
  uint32_t vertex_stack_top = 0u;
  uint32_t boundary_stack_top = 0u;
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    component_ids[i] = UINT32_MAX;
  }

  for (uint32_t root_vertex = 0u; root_vertex < vertex_count; ++root_vertex) {
    if (preorder_number[root_vertex] != 0u) {
      continue;
    }

    uint32_t call_stack_top = 0u;

    ++preorder_counter;
    preorder_number[root_vertex] = preorder_counter;
    next_candidate_index[root_vertex] = 0u;
    vertex_stack[vertex_stack_top++] = root_vertex;
    boundary_stack[boundary_stack_top++] = root_vertex;
    call_stack[call_stack_top++] = root_vertex;

    while (call_stack_top > 0u) {
      uint32_t current_vertex = call_stack[call_stack_top - 1u];
      uint32_t neighbor_vertex = next_candidate_index[current_vertex];

      while (neighbor_vertex < vertex_count &&
             adjacency_matrix[(size_t)current_vertex * vertex_count +
                              neighbor_vertex] == 0u) {
        ++neighbor_vertex;
      }

      if (neighbor_vertex < vertex_count) {
        next_candidate_index[current_vertex] = neighbor_vertex + 1u;

        if (preorder_number[neighbor_vertex] == 0u) {
          ++preorder_counter;
          preorder_number[neighbor_vertex] = preorder_counter;
          next_candidate_index[neighbor_vertex] = 0u;
          vertex_stack[vertex_stack_top++] = neighbor_vertex;
          boundary_stack[boundary_stack_top++] = neighbor_vertex;
          call_stack[call_stack_top++] = neighbor_vertex;
        } else if (component_ids[neighbor_vertex] == UINT32_MAX) {
          while (boundary_stack_top > 0u &&
                 preorder_number[boundary_stack[boundary_stack_top - 1u]] >
                     preorder_number[neighbor_vertex]) {
            --boundary_stack_top;
          }
        }
      } else {
        --call_stack_top;

        if (boundary_stack_top > 0u &&
            boundary_stack[boundary_stack_top - 1u] == current_vertex) {
          uint32_t popped_vertex;

          --boundary_stack_top;

          do {
            popped_vertex = vertex_stack[--vertex_stack_top];
            component_ids[popped_vertex] = component_count;
          } while (popped_vertex != current_vertex);

          ++component_count;
        }
      }
    }
  }

  return component_count;
}

/*
 * Counts strongly connected components with iterative Gabow's path-based
 * algorithm on a compressed sparse row graph. Writes each vertex's component
 * index to component_ids and returns the component count.
 */
uint32_t
scc_gabow_iterative_compressed_sparse_row(const CompressedSparseRowGraph *graph,
                                          uint32_t *component_ids) {
  uint32_t preorder_number[MAX_VERTEX_COUNT] = {0};
  uint32_t call_stack[MAX_VERTEX_COUNT];
  uint32_t next_edge_index[MAX_VERTEX_COUNT];
  uint32_t vertex_stack[MAX_VERTEX_COUNT];
  uint32_t boundary_stack[MAX_VERTEX_COUNT];
  uint32_t preorder_counter = 0u;
  uint32_t vertex_stack_top = 0u;
  uint32_t boundary_stack_top = 0u;
  uint32_t component_count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    component_ids[i] = UINT32_MAX;
  }

  for (uint32_t root_vertex = 0u; root_vertex < graph->vertex_count;
       ++root_vertex) {
    if (preorder_number[root_vertex] != 0u) {
      continue;
    }

    uint32_t call_stack_top = 0u;

    ++preorder_counter;
    preorder_number[root_vertex] = preorder_counter;
    next_edge_index[root_vertex] = graph->offsets[root_vertex];
    vertex_stack[vertex_stack_top++] = root_vertex;
    boundary_stack[boundary_stack_top++] = root_vertex;
    call_stack[call_stack_top++] = root_vertex;

    while (call_stack_top > 0u) {
      uint32_t current_vertex = call_stack[call_stack_top - 1u];

      if (next_edge_index[current_vertex] <
          graph->offsets[current_vertex + 1u]) {
        uint32_t neighbor_vertex =
            graph->targets[next_edge_index[current_vertex]++];

        if (preorder_number[neighbor_vertex] == 0u) {
          ++preorder_counter;
          preorder_number[neighbor_vertex] = preorder_counter;
          next_edge_index[neighbor_vertex] = graph->offsets[neighbor_vertex];
          vertex_stack[vertex_stack_top++] = neighbor_vertex;
          boundary_stack[boundary_stack_top++] = neighbor_vertex;
          call_stack[call_stack_top++] = neighbor_vertex;
        } else if (component_ids[neighbor_vertex] == UINT32_MAX) {
          while (boundary_stack_top > 0u &&
                 preorder_number[boundary_stack[boundary_stack_top - 1u]] >
                     preorder_number[neighbor_vertex]) {
            --boundary_stack_top;
          }
        }
      } else {
        --call_stack_top;

        if (boundary_stack_top > 0u &&
            boundary_stack[boundary_stack_top - 1u] == current_vertex) {
          uint32_t popped_vertex;

          --boundary_stack_top;

          do {
            popped_vertex = vertex_stack[--vertex_stack_top];
            component_ids[popped_vertex] = component_count;
          } while (popped_vertex != current_vertex);

          ++component_count;
        }
      }
    }
  }

  return component_count;
}

/*
 * Counts strongly connected components by computing the transitive closure of
 * adjacency bit rows. Writes each vertex's component index to component_ids and
 * returns the component count.
 */
uint32_t scc_bitset_closure(const uint64_t *adjacency_rows,
                            uint32_t vertex_count, uint32_t *component_ids) {
  uint64_t reachable_rows[MAX_VERTEX_COUNT];
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    reachable_rows[i] = adjacency_rows[i] | (UINT64_C(1) << i);
    component_ids[i] = UINT32_MAX;
  }

  for (uint32_t k = 0u; k < vertex_count; ++k) {
    for (uint32_t i = 0u; i < vertex_count; ++i) {
      if (((reachable_rows[i] >> k) & 1u) != 0u) {
        reachable_rows[i] |= reachable_rows[k];
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    if (component_ids[i] != UINT32_MAX) {
      continue;
    }

    for (uint32_t j = i; j < vertex_count; ++j) {
      if (((reachable_rows[i] >> j) & 1u) != 0u &&
          ((reachable_rows[j] >> i) & 1u) != 0u) {
        component_ids[j] = component_count;
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Counts strongly connected components with forward and backward bitset
 * reachability searches. Writes each vertex's component index to component_ids
 * and returns the component count.
 */
uint32_t scc_forward_backward_bitset(const uint64_t *adjacency_rows,
                                     uint32_t vertex_count,
                                     uint32_t *component_ids) {
  uint64_t reverse_rows[MAX_VERTEX_COUNT] = {0};
  uint64_t remaining_mask = (vertex_count >= MAX_VERTEX_COUNT)
                                ? ~UINT64_C(0)
                                : ((UINT64_C(1) << vertex_count) - 1u);
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (((adjacency_rows[source_vertex] >> target_vertex) & 1u) != 0u) {
        reverse_rows[target_vertex] |= UINT64_C(1) << source_vertex;
      }
    }
  }

  while (remaining_mask != 0u) {
    uint32_t pivot_vertex = 0u;

    while (((remaining_mask >> pivot_vertex) & 1u) == 0u) {
      ++pivot_vertex;
    }

    uint64_t forward_reach = UINT64_C(1) << pivot_vertex;
    uint64_t backward_reach = forward_reach;
    uint64_t frontier = forward_reach;

    while (frontier != 0u) {
      uint64_t next_frontier = 0u;

      for (uint32_t current_vertex = 0u; current_vertex < vertex_count;
           ++current_vertex) {
        if (((frontier >> current_vertex) & 1u) != 0u) {
          next_frontier |= adjacency_rows[current_vertex] & remaining_mask;
        }
      }

      frontier = next_frontier & ~forward_reach;
      forward_reach |= frontier;
    }

    frontier = UINT64_C(1) << pivot_vertex;

    while (frontier != 0u) {
      uint64_t next_frontier = 0u;

      for (uint32_t current_vertex = 0u; current_vertex < vertex_count;
           ++current_vertex) {
        if (((frontier >> current_vertex) & 1u) != 0u) {
          next_frontier |= reverse_rows[current_vertex] & remaining_mask;
        }
      }

      frontier = next_frontier & ~backward_reach;
      backward_reach |= frontier;
    }

    uint64_t component_mask = forward_reach & backward_reach;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      if (((component_mask >> vertex) & 1u) != 0u) {
        component_ids[vertex] = component_count;
      }
    }

    remaining_mask &= ~component_mask;
    ++component_count;
  }

  return component_count;
}

/*
 * Counts the distinct edges between different components, ignoring duplicate
 * component pairs. Returns the number of condensation edges.
 */
uint32_t scc_condensation_edges_adjacency_matrix(
    const uint8_t *adjacency_matrix, uint32_t vertex_count,
    const uint32_t *component_ids, uint32_t component_count) {
  uint64_t seen_component_pairs[MAX_VERTEX_COUNT] = {0};
  uint32_t edge_count = 0u;

  if (component_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    uint32_t source_component = component_ids[source_vertex];

    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      uint32_t target_component = component_ids[target_vertex];

      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u &&
          source_component != target_component &&
          ((seen_component_pairs[source_component] >> target_component) & 1u) ==
              0u) {
        seen_component_pairs[source_component] |= UINT64_C(1)
                                                  << target_component;
        ++edge_count;
      }
    }
  }

  return edge_count;
}

/*
 * Returns the number of vertices in the largest strongly connected component.
 * Returns 0 if the graph has no vertices.
 */
uint32_t
scc_largest_size_compressed_sparse_row(const CompressedSparseRowGraph *graph) {
  uint32_t component_ids[MAX_VERTEX_COUNT] = {0};
  uint32_t component_size[MAX_VERTEX_COUNT] = {0};
  uint32_t component_count =
      scc_tarjan_iterative_compressed_sparse_row(graph, component_ids);
  uint32_t largest_component_size = 0u;

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    uint32_t component_id = component_ids[i];

    if (component_id >= component_count) {
      continue;
    }

    ++component_size[component_id];

    if (component_size[component_id] > largest_component_size) {
      largest_component_size = component_size[component_id];
    }
  }

  return largest_component_size;
}

/*
 * Counts the sink components, which have no edge to any other component.
 * Returns the sink component count.
 */
uint32_t scc_sink_components_adjacency_matrix(const uint8_t *adjacency_matrix,
                                              uint32_t vertex_count,
                                              const uint32_t *component_ids,
                                              uint32_t component_count) {
  uint64_t outgoing_component_mask = 0u;
  uint32_t sink_count = 0u;

  if (component_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u &&
          component_ids[source_vertex] != component_ids[target_vertex]) {
        outgoing_component_mask |= UINT64_C(1) << component_ids[source_vertex];
      }
    }
  }

  for (uint32_t component_index = 0u; component_index < component_count;
       ++component_index) {
    if (((outgoing_component_mask >> component_index) & 1u) == 0u) {
      ++sink_count;
    }
  }

  return sink_count;
}

/*
 * Counts the source components, which have no edge from any other component.
 * Returns the source component count.
 */
uint32_t scc_source_components_adjacency_matrix(const uint8_t *adjacency_matrix,
                                                uint32_t vertex_count,
                                                const uint32_t *component_ids,
                                                uint32_t component_count) {
  uint64_t incoming_component_mask = 0u;
  uint32_t source_count = 0u;

  if (component_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u &&
          component_ids[source_vertex] != component_ids[target_vertex]) {
        incoming_component_mask |= UINT64_C(1) << component_ids[target_vertex];
      }
    }
  }

  for (uint32_t component_index = 0u; component_index < component_count;
       ++component_index) {
    if (((incoming_component_mask >> component_index) & 1u) == 0u) {
      ++source_count;
    }
  }

  return source_count;
}

/*
 * Runs every strongly connected component variant on the same generated graph.
 * Returns an exit code derived from the weighted sum of the results.
 */
int main(int argc, char **argv) {
  const uint32_t vertex_count = VERTEX_COUNT;
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
  seed ^= (uint32_t)argc * 23u;

  uint8_t adjacency_matrix[VERTEX_COUNT * VERTEX_COUNT] = {0};
  uint64_t adjacency_rows[VERTEX_COUNT] = {0};
  uint32_t offsets[VERTEX_COUNT + 1u] = {0};
  uint32_t targets[VERTEX_COUNT * VERTEX_COUNT];
  uint32_t edge_count = 0u;

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    offsets[source_vertex] = edge_count;

    for (uint32_t target_vertex = 0u; target_vertex < vertex_count;
         ++target_vertex) {
      if (source_vertex != target_vertex &&
          ((source_vertex * 7u + target_vertex * 11u + seed) % 6u == 0u ||
           (target_vertex == (source_vertex + 1u) % vertex_count &&
            (source_vertex % 4u) != 3u))) {
        adjacency_matrix[(size_t)source_vertex * vertex_count + target_vertex] =
            1u;
        adjacency_rows[source_vertex] |= UINT64_C(1) << target_vertex;
        targets[edge_count++] = target_vertex;
      }
    }
  }

  offsets[vertex_count] = edge_count;

  CompressedSparseRowGraph compressed_graph = {vertex_count, offsets, targets};

  uint32_t component_ids[VERTEX_COUNT] = {0};
  uint32_t weighted_sum = 0u;

  uint32_t kosaraju_component_count = scc_kosaraju_adjacency_matrix(
      adjacency_matrix, vertex_count, component_ids);
  weighted_sum += kosaraju_component_count * 3u;
  weighted_sum += scc_condensation_edges_adjacency_matrix(
                      adjacency_matrix, vertex_count, component_ids,
                      kosaraju_component_count) *
                  5u;
  weighted_sum += scc_sink_components_adjacency_matrix(
                      adjacency_matrix, vertex_count, component_ids,
                      kosaraju_component_count) *
                  7u;
  weighted_sum += scc_source_components_adjacency_matrix(
                      adjacency_matrix, vertex_count, component_ids,
                      kosaraju_component_count) *
                  11u;
  weighted_sum +=
      scc_kosaraju_compressed_sparse_row(&compressed_graph, component_ids) *
      13u;
  weighted_sum += scc_tarjan_iterative_adjacency_matrix(
                      adjacency_matrix, vertex_count, component_ids) *
                  17u;
  weighted_sum += scc_tarjan_iterative_compressed_sparse_row(&compressed_graph,
                                                             component_ids) *
                  19u;
  weighted_sum += scc_gabow_iterative_adjacency_matrix(
                      adjacency_matrix, vertex_count, component_ids) *
                  23u;
  weighted_sum += scc_gabow_iterative_compressed_sparse_row(&compressed_graph,
                                                            component_ids) *
                  29u;
  weighted_sum +=
      scc_bitset_closure(adjacency_rows, vertex_count, component_ids) * 31u;
  weighted_sum +=
      scc_forward_backward_bitset(adjacency_rows, vertex_count, component_ids) *
      37u;
  weighted_sum +=
      scc_largest_size_compressed_sparse_row(&compressed_graph) * 41u;
  weighted_sum += (uint32_t)(argv[0][0] == 0);

  return (int)(weighted_sum & EXIT_CODE_MASK);
}
