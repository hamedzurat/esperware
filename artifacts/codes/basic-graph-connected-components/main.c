// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_VERTEX_COUNT 64u
#define UNLABELED_COMPONENT UINT32_MAX
#define SAMPLE_VERTEX_COUNT 20u
#define SAMPLE_EDGE_CAPACITY (SAMPLE_VERTEX_COUNT * 10u)
#define SAMPLE_GROUP_SIZE 4u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t vertex_count;
  uint32_t edge_count;
  const uint32_t *edge_sources;
  const uint32_t *edge_targets;
} EdgeList;

typedef struct {
  uint32_t vertex_count;
  const uint32_t *offsets;
  const uint32_t *targets;
} CsrGraph;

/*
 * Labels connected components with breadth-first search over an adjacency
 * matrix. Returns the number of components, or 0 if the graph has too many
 * vertices.
 */
uint32_t
label_connected_components_bfs_adjacency(const uint8_t *adjacency_matrix,
                                         uint32_t vertex_count,
                                         uint32_t *component_labels) {
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    component_labels[i] = UNLABELED_COMPONENT;
  }

  for (uint32_t start_vertex = 0u; start_vertex < vertex_count;
       ++start_vertex) {
    if (component_labels[start_vertex] != UNLABELED_COMPONENT) {
      continue;
    }

    uint32_t queue_head = 0u;
    uint32_t queue_tail = 0u;

    component_labels[start_vertex] = component_count;
    queue[queue_tail++] = start_vertex;

    while (queue_head < queue_tail) {
      uint32_t vertex = queue[queue_head++];
      const uint8_t *adjacency_row =
          &adjacency_matrix[(size_t)vertex * vertex_count];

      for (uint32_t neighbor = 0u; neighbor < vertex_count; ++neighbor) {
        if (adjacency_row[neighbor] != 0u &&
            component_labels[neighbor] == UNLABELED_COMPONENT) {
          component_labels[neighbor] = component_count;
          queue[queue_tail++] = neighbor;
        }
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Labels connected components with an explicit-stack depth-first search over an
 * adjacency matrix. Returns the number of components, or 0 if the graph has too
 * many vertices.
 */
uint32_t label_connected_components_iterative_dfs_adjacency(
    const uint8_t *adjacency_matrix, uint32_t vertex_count,
    uint32_t *component_labels) {
  uint32_t stack[MAX_VERTEX_COUNT];
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    component_labels[i] = UNLABELED_COMPONENT;
  }

  for (uint32_t start_vertex = 0u; start_vertex < vertex_count;
       ++start_vertex) {
    if (component_labels[start_vertex] != UNLABELED_COMPONENT) {
      continue;
    }

    uint32_t stack_top = 0u;

    component_labels[start_vertex] = component_count;
    stack[stack_top++] = start_vertex;

    while (stack_top > 0u) {
      uint32_t vertex = stack[--stack_top];
      const uint8_t *adjacency_row =
          &adjacency_matrix[(size_t)vertex * vertex_count];

      for (uint32_t neighbor = 0u; neighbor < vertex_count; ++neighbor) {
        if (adjacency_row[neighbor] != 0u &&
            component_labels[neighbor] == UNLABELED_COMPONENT) {
          component_labels[neighbor] = component_count;
          stack[stack_top++] = neighbor;
        }
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Labels connected components with breadth-first search over a compressed
 * sparse row graph. Returns the number of components, or 0 if the graph has too
 * many vertices.
 */
uint32_t label_connected_components_bfs_csr(const CsrGraph *graph,
                                            uint32_t *component_labels) {
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t component_count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    component_labels[i] = UNLABELED_COMPONENT;
  }

  for (uint32_t start_vertex = 0u; start_vertex < graph->vertex_count;
       ++start_vertex) {
    if (component_labels[start_vertex] != UNLABELED_COMPONENT) {
      continue;
    }

    uint32_t queue_head = 0u;
    uint32_t queue_tail = 0u;

    component_labels[start_vertex] = component_count;
    queue[queue_tail++] = start_vertex;

    while (queue_head < queue_tail) {
      uint32_t vertex = queue[queue_head++];

      for (uint32_t edge_index = graph->offsets[vertex];
           edge_index < graph->offsets[vertex + 1u]; ++edge_index) {
        uint32_t neighbor = graph->targets[edge_index];

        if (component_labels[neighbor] == UNLABELED_COMPONENT) {
          component_labels[neighbor] = component_count;
          queue[queue_tail++] = neighbor;
        }
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Labels connected components with an explicit-stack depth-first search over a
 * compressed sparse row graph. Returns the number of components, or 0 if the
 * graph has too many vertices.
 */
uint32_t
label_connected_components_iterative_dfs_csr(const CsrGraph *graph,
                                             uint32_t *component_labels) {
  uint32_t stack[MAX_VERTEX_COUNT];
  uint32_t component_count = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < graph->vertex_count; ++i) {
    component_labels[i] = UNLABELED_COMPONENT;
  }

  for (uint32_t start_vertex = 0u; start_vertex < graph->vertex_count;
       ++start_vertex) {
    if (component_labels[start_vertex] != UNLABELED_COMPONENT) {
      continue;
    }

    uint32_t stack_top = 0u;

    component_labels[start_vertex] = component_count;
    stack[stack_top++] = start_vertex;

    while (stack_top > 0u) {
      uint32_t vertex = stack[--stack_top];

      for (uint32_t edge_index = graph->offsets[vertex];
           edge_index < graph->offsets[vertex + 1u]; ++edge_index) {
        uint32_t neighbor = graph->targets[edge_index];

        if (component_labels[neighbor] == UNLABELED_COMPONENT) {
          component_labels[neighbor] = component_count;
          stack[stack_top++] = neighbor;
        }
      }
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Counts connected components with union-find using path compression and union
 * by rank. Returns the number of components, or 0 if the graph has too many
 * vertices.
 */
uint32_t
count_connected_components_dsu_path_compression_rank(const EdgeList *edge_list,
                                                     uint32_t *parent) {
  uint8_t rank[MAX_VERTEX_COUNT] = {0};
  uint32_t component_count = edge_list->vertex_count;

  if (edge_list->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_list->vertex_count; ++i) {
    parent[i] = i;
  }

  for (uint32_t edge_index = 0u; edge_index < edge_list->edge_count;
       ++edge_index) {
    uint32_t root_u = edge_list->edge_sources[edge_index];
    uint32_t root_v = edge_list->edge_targets[edge_index];

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    // Point every vertex on the path directly at the root.
    uint32_t vertex = edge_list->edge_sources[edge_index];

    while (vertex != root_u) {
      uint32_t next_vertex = parent[vertex];

      parent[vertex] = root_u;
      vertex = next_vertex;
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    vertex = edge_list->edge_targets[edge_index];

    while (vertex != root_v) {
      uint32_t next_vertex = parent[vertex];

      parent[vertex] = root_v;
      vertex = next_vertex;
    }

    if (root_u != root_v) {
      if (rank[root_u] < rank[root_v]) {
        uint32_t swapped_root = root_u;

        root_u = root_v;
        root_v = swapped_root;
      }

      parent[root_v] = root_u;

      if (rank[root_u] == rank[root_v]) {
        ++rank[root_u];
      }

      --component_count;
    }
  }

  return component_count;
}

/*
 * Counts connected components with union-find using path halving and union by
 * size. Returns the number of components, or 0 if the graph has too many
 * vertices.
 */
uint32_t
count_connected_components_dsu_path_halving_size(const EdgeList *edge_list,
                                                 uint32_t *parent) {
  uint32_t component_size[MAX_VERTEX_COUNT];
  uint32_t component_count = edge_list->vertex_count;

  if (edge_list->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_list->vertex_count; ++i) {
    parent[i] = i;
    component_size[i] = 1u;
  }

  for (uint32_t edge_index = 0u; edge_index < edge_list->edge_count;
       ++edge_index) {
    uint32_t root_u = edge_list->edge_sources[edge_index];
    uint32_t root_v = edge_list->edge_targets[edge_index];

    while (parent[root_u] != root_u) {
      parent[root_u] = parent[parent[root_u]];
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      parent[root_v] = parent[parent[root_v]];
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      if (component_size[root_u] < component_size[root_v]) {
        uint32_t swapped_root = root_u;

        root_u = root_v;
        root_v = swapped_root;
      }

      parent[root_v] = root_u;
      component_size[root_u] += component_size[root_v];
      --component_count;
    }
  }

  return component_count;
}

/*
 * Counts connected components with union-find using path splitting and union by
 * index. Returns the number of components, or 0 if the graph has too many
 * vertices.
 */
uint32_t
count_connected_components_dsu_path_splitting(const EdgeList *edge_list,
                                              uint32_t *parent) {
  uint32_t component_count = edge_list->vertex_count;

  if (edge_list->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_list->vertex_count; ++i) {
    parent[i] = i;
  }

  for (uint32_t edge_index = 0u; edge_index < edge_list->edge_count;
       ++edge_index) {
    uint32_t root_u = edge_list->edge_sources[edge_index];
    uint32_t root_v = edge_list->edge_targets[edge_index];

    while (parent[root_u] != root_u) {
      uint32_t next_vertex = parent[root_u];

      parent[root_u] = parent[next_vertex];
      root_u = next_vertex;
    }

    while (parent[root_v] != root_v) {
      uint32_t next_vertex = parent[root_v];

      parent[root_v] = parent[next_vertex];
      root_v = next_vertex;
    }

    if (root_u != root_v) {
      if (root_u < root_v) {
        parent[root_v] = root_u;
      } else {
        parent[root_u] = root_v;
      }

      --component_count;
    }
  }

  return component_count;
}

/*
 * Counts connected components with union-find over the upper triangle of an
 * adjacency matrix. Returns the number of components, or 0 if the graph has too
 * many vertices.
 */
uint32_t
count_connected_components_dsu_upper_matrix(const uint8_t *adjacency_matrix,
                                            uint32_t vertex_count) {
  uint32_t parent[MAX_VERTEX_COUNT];
  uint32_t component_count = vertex_count;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = source_vertex + 1u;
         target_vertex < vertex_count; ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] == 0u) {
        continue;
      }

      uint32_t root_u = source_vertex;
      uint32_t root_v = target_vertex;

      while (parent[root_u] != root_u) {
        root_u = parent[root_u];
      }

      while (parent[root_v] != root_v) {
        root_v = parent[root_v];
      }

      if (root_u != root_v) {
        parent[root_v] = root_u;
        --component_count;
      }
    }
  }

  return component_count;
}

/*
 * Labels connected components by expanding whole frontiers as 64-bit bitsets.
 * Returns the number of components, or 0 if the graph has too many vertices.
 */
uint32_t label_connected_components_bitset_bfs(const uint64_t *adjacency_rows,
                                               uint32_t vertex_count,
                                               uint32_t *component_labels) {
  // Sets one bit per unvisited vertex, using all 64 bits when vertex_count
  // is 64.
  uint64_t unvisited = (vertex_count >= 64u)
                           ? ~UINT64_C(0)
                           : ((UINT64_C(1) << vertex_count) - 1u);
  uint32_t component_count = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  while (unvisited != 0u) {
    uint32_t start_vertex = 0u;

    while (((unvisited >> start_vertex) & 1u) == 0u) {
      ++start_vertex;
    }

    uint64_t frontier = UINT64_C(1) << start_vertex;

    unvisited &= ~frontier;

    while (frontier != 0u) {
      uint64_t next_frontier = 0u;

      for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
        if (((frontier >> vertex) & 1u) != 0u) {
          component_labels[vertex] = component_count;
          next_frontier |= adjacency_rows[vertex];
        }
      }

      frontier = next_frontier & unvisited;
      unvisited &= ~frontier;
    }

    ++component_count;
  }

  return component_count;
}

/*
 * Labels connected components by repeatedly copying the smallest neighboring
 * label. Returns the number of components, or 0 if the graph has too many
 * vertices.
 */
uint32_t
label_connected_components_by_propagation(const uint8_t *adjacency_matrix,
                                          uint32_t vertex_count,
                                          uint32_t *component_labels) {
  uint32_t has_changed = 1u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    component_labels[i] = i;
  }

  while (has_changed != 0u) {
    has_changed = 0u;

    for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
      uint32_t smallest_label = component_labels[vertex];

      for (uint32_t neighbor = 0u; neighbor < vertex_count; ++neighbor) {
        if (adjacency_matrix[(size_t)vertex * vertex_count + neighbor] != 0u &&
            component_labels[neighbor] < smallest_label) {
          smallest_label = component_labels[neighbor];
        }
      }

      if (smallest_label < component_labels[vertex]) {
        component_labels[vertex] = smallest_label;
        has_changed = 1u;
      }
    }
  }

  uint32_t component_count = 0u;

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    // A vertex whose label is its own index is the representative of its
    // component.
    if (component_labels[i] == i) {
      ++component_count;
    }
  }

  return component_count;
}

/*
 * Finds the size of the largest connected component in a compressed sparse row
 * graph. Returns that size, or 0 if the graph has too many vertices.
 */
uint32_t find_largest_connected_component_size_csr(const CsrGraph *graph) {
  uint8_t visited[MAX_VERTEX_COUNT] = {0};
  uint32_t queue[MAX_VERTEX_COUNT];
  uint32_t largest_size = 0u;

  if (graph->vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t start_vertex = 0u; start_vertex < graph->vertex_count;
       ++start_vertex) {
    if (visited[start_vertex] != 0u) {
      continue;
    }

    uint32_t queue_head = 0u;
    uint32_t queue_tail = 0u;

    visited[start_vertex] = 1u;
    queue[queue_tail++] = start_vertex;

    while (queue_head < queue_tail) {
      uint32_t vertex = queue[queue_head++];

      for (uint32_t edge_index = graph->offsets[vertex];
           edge_index < graph->offsets[vertex + 1u]; ++edge_index) {
        uint32_t neighbor = graph->targets[edge_index];

        if (visited[neighbor] == 0u) {
          visited[neighbor] = 1u;
          queue[queue_tail++] = neighbor;
        }
      }
    }

    if (queue_tail > largest_size) {
      largest_size = queue_tail;
    }
  }

  return largest_size;
}

/*
 * Renumbers component labels in order of first appearance, starting from 0.
 * Returns the number of distinct components, or 0 if the graph has too many
 * vertices.
 */
uint32_t canonicalize_component_labels(uint32_t *component_labels,
                                       uint32_t vertex_count) {
  uint32_t relabel_map[MAX_VERTEX_COUNT];
  uint32_t next_label = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    relabel_map[i] = UNLABELED_COMPONENT;
  }

  for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
    uint32_t old_label = component_labels[vertex];

    if (old_label < vertex_count) {
      if (relabel_map[old_label] == UNLABELED_COMPONENT) {
        relabel_map[old_label] = next_label++;
      }

      component_labels[vertex] = relabel_map[old_label];
    }
  }

  return next_label;
}

/*
 * Sums the link costs of a minimum spanning forest, growing one tree per
 * component with Prim's rule. A link cost of 0 means there is no link. Returns
 * the total cost, or 0 if the graph has too many vertices.
 */
uint32_t sum_minimum_spanning_forest_link_costs(const uint32_t *link_costs,
                                                uint32_t vertex_count) {
  uint8_t is_in_tree[MAX_VERTEX_COUNT] = {0};
  uint32_t cheapest_link_cost[MAX_VERTEX_COUNT];
  uint32_t unreachable_cost = UINT32_MAX;
  uint32_t total_cost = 0u;

  if (vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    cheapest_link_cost[i] = unreachable_cost;
  }

  for (uint32_t root_vertex = 0u; root_vertex < vertex_count; ++root_vertex) {
    if (is_in_tree[root_vertex] != 0u) {
      continue;
    }

    // A cost of 0 makes the root the first vertex added to its new tree.
    cheapest_link_cost[root_vertex] = 0u;

    uint32_t has_added_vertex = 1u;

    while (has_added_vertex != 0u) {
      uint32_t next_vertex = vertex_count;
      uint32_t next_cost = unreachable_cost;

      has_added_vertex = 0u;

      for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
        if (is_in_tree[vertex] == 0u &&
            cheapest_link_cost[vertex] < next_cost) {
          next_cost = cheapest_link_cost[vertex];
          next_vertex = vertex;
        }
      }

      if (next_vertex != vertex_count) {
        is_in_tree[next_vertex] = 1u;
        total_cost += next_cost;
        has_added_vertex = 1u;

        for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
          uint32_t link_cost =
              link_costs[(size_t)next_vertex * vertex_count + vertex];

          if (is_in_tree[vertex] == 0u && link_cost != 0u &&
              link_cost < cheapest_link_cost[vertex]) {
            cheapest_link_cost[vertex] = link_cost;
          }
        }
      }
    }
  }

  return total_cost;
}

/*
 * Runs every connected components variant on a generated graph.
 * Returns an exit code derived from the component counts and labels.
 */
int main(int argc, char **argv) {
  const uint32_t vertex_count = SAMPLE_VERTEX_COUNT;
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;

  seed ^= (uint32_t)argc * 19u;

  uint8_t adjacency_matrix[SAMPLE_VERTEX_COUNT * SAMPLE_VERTEX_COUNT] = {0};
  uint64_t adjacency_rows[SAMPLE_VERTEX_COUNT] = {0};
  uint32_t edge_sources[SAMPLE_EDGE_CAPACITY];
  uint32_t edge_targets[SAMPLE_EDGE_CAPACITY];
  uint32_t edge_count = 0u;

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = source_vertex + 1u;
         target_vertex < vertex_count; ++target_vertex) {
      if ((source_vertex % SAMPLE_GROUP_SIZE) ==
              (target_vertex % SAMPLE_GROUP_SIZE) &&
          ((source_vertex + target_vertex + seed) % 2u) == 0u) {
        adjacency_matrix[(size_t)source_vertex * vertex_count + target_vertex] =
            1u;
        adjacency_matrix[(size_t)target_vertex * vertex_count + source_vertex] =
            1u;
        adjacency_rows[source_vertex] |= UINT64_C(1) << target_vertex;
        adjacency_rows[target_vertex] |= UINT64_C(1) << source_vertex;
        edge_sources[edge_count] = source_vertex;
        edge_targets[edge_count] = target_vertex;
        ++edge_count;
      }
    }
  }

  uint32_t offsets[SAMPLE_VERTEX_COUNT + 1u] = {0};
  uint32_t targets[SAMPLE_VERTEX_COUNT * SAMPLE_VERTEX_COUNT];
  uint32_t csr_edge_count = 0u;

  for (uint32_t vertex = 0u; vertex < vertex_count; ++vertex) {
    offsets[vertex] = csr_edge_count;

    for (uint32_t neighbor = 0u; neighbor < vertex_count; ++neighbor) {
      if (adjacency_matrix[(size_t)vertex * vertex_count + neighbor] != 0u) {
        targets[csr_edge_count] = neighbor;
        ++csr_edge_count;
      }
    }
  }

  offsets[vertex_count] = csr_edge_count;

  CsrGraph csr_graph = {vertex_count, offsets, targets};
  EdgeList edge_list = {vertex_count, edge_count, edge_sources, edge_targets};

  uint32_t component_labels[SAMPLE_VERTEX_COUNT] = {0};
  uint32_t checksum = 0u;

  checksum += label_connected_components_bfs_adjacency(
                  adjacency_matrix, vertex_count, component_labels) *
                  3u +
              component_labels[vertex_count - 1u];
  checksum += label_connected_components_iterative_dfs_adjacency(
                  adjacency_matrix, vertex_count, component_labels) *
                  5u +
              component_labels[1];
  checksum +=
      label_connected_components_bfs_csr(&csr_graph, component_labels) * 7u +
      component_labels[2];
  checksum += label_connected_components_iterative_dfs_csr(&csr_graph,
                                                           component_labels) *
                  11u +
              component_labels[3];
  checksum += count_connected_components_dsu_path_compression_rank(
                  &edge_list, component_labels) *
              13u;
  checksum += count_connected_components_dsu_path_halving_size(
                  &edge_list, component_labels) *
              17u;
  checksum += count_connected_components_dsu_path_splitting(&edge_list,
                                                            component_labels) *
              19u;
  checksum += count_connected_components_dsu_upper_matrix(adjacency_matrix,
                                                          vertex_count) *
              23u;
  checksum += label_connected_components_bitset_bfs(
                  adjacency_rows, vertex_count, component_labels) *
                  29u +
              component_labels[4];
  checksum += label_connected_components_by_propagation(
                  adjacency_matrix, vertex_count, component_labels) *
                  31u +
              component_labels[5];
  checksum +=
      canonicalize_component_labels(component_labels, vertex_count) * 37u +
      component_labels[vertex_count - 1u];
  checksum += find_largest_connected_component_size_csr(&csr_graph) * 41u;
  checksum += (uint32_t)(argv[0][0] == 0);

  uint32_t link_costs[SAMPLE_VERTEX_COUNT * SAMPLE_VERTEX_COUNT] = {0};

  for (uint32_t source_vertex = 0u; source_vertex < vertex_count;
       ++source_vertex) {
    for (uint32_t target_vertex = source_vertex + 1u;
         target_vertex < vertex_count; ++target_vertex) {
      if (adjacency_matrix[(size_t)source_vertex * vertex_count +
                           target_vertex] != 0u) {
        uint32_t link_cost =
            1u + (source_vertex * 7u + target_vertex * 3u + seed) % 9u;

        link_costs[(size_t)source_vertex * vertex_count + target_vertex] =
            link_cost;
        link_costs[(size_t)target_vertex * vertex_count + source_vertex] =
            link_cost;
      }
    }
  }

  uint32_t minimum_spanning_forest_cost =
      sum_minimum_spanning_forest_link_costs(link_costs, vertex_count);

  return (int)((checksum ^ minimum_spanning_forest_cost) & EXIT_CODE_MASK);
}
