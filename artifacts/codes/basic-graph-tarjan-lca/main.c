// @esw loop array enum struct
#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t first_vertex;
  uint32_t second_vertex;
} LcaQuery;

typedef struct {
  const uint32_t *first_edge;
  const uint32_t *target_vertex;
  const uint32_t *next_edge;
} CompressedSparseRowTree;

typedef struct {
  const uint32_t *first_query_edge;
  const uint32_t *other_vertex;
  const uint32_t *query_id;
  const uint32_t *next_query_edge;
} QueryGraph;

/*
 * Returns the root of the set containing vertex, pointing every vertex on the
 * path directly at the root.
 */
static uint32_t disjoint_set_find_with_compression(uint32_t *set_parent,
                                                   uint32_t vertex) {
  uint32_t root_vertex = vertex;

  while (set_parent[root_vertex] != root_vertex) {
    root_vertex = set_parent[root_vertex];
  }

  while (set_parent[vertex] != root_vertex) {
    uint32_t next_vertex = set_parent[vertex];

    set_parent[vertex] = root_vertex;
    vertex = next_vertex;
  }

  return root_vertex;
}

/*
 * Returns the root of the set containing vertex, compressing the path by
 * halving.
 */
static uint32_t disjoint_set_find_with_halving(uint32_t *set_parent,
                                               uint32_t vertex) {
  while (set_parent[vertex] != vertex) {
    set_parent[vertex] = set_parent[set_parent[vertex]];
    vertex = set_parent[vertex];
  }

  return vertex;
}

/*
 * Merges the sets of first_vertex and second_vertex, attaching the lower rank
 * root under the higher one. Returns the root of the merged set.
 */
static uint32_t disjoint_set_union_by_rank(uint32_t *set_parent,
                                           uint32_t *set_rank,
                                           uint32_t first_vertex,
                                           uint32_t second_vertex) {
  uint32_t root_a =
      disjoint_set_find_with_compression(set_parent, first_vertex);
  uint32_t root_b =
      disjoint_set_find_with_compression(set_parent, second_vertex);

  if (root_a == root_b) {
    return root_a;
  }

  if (set_rank[root_a] < set_rank[root_b]) {
    set_parent[root_a] = root_b;
    return root_b;
  }

  if (set_rank[root_a] > set_rank[root_b]) {
    set_parent[root_b] = root_a;
    return root_a;
  }

  set_parent[root_b] = root_a;
  set_rank[root_a] += 1u;
  return root_a;
}

/*
 * Merges the sets of first_vertex and second_vertex, attaching the smaller set
 * under the larger one. Returns the root of the merged set.
 */
static uint32_t disjoint_set_union_by_size(uint32_t *set_parent,
                                           uint32_t *set_size,
                                           uint32_t first_vertex,
                                           uint32_t second_vertex) {
  uint32_t root_a = disjoint_set_find_with_halving(set_parent, first_vertex);
  uint32_t root_b = disjoint_set_find_with_halving(set_parent, second_vertex);

  if (root_a == root_b) {
    return root_a;
  }

  if (set_size[root_a] < set_size[root_b]) {
    uint32_t swapped_root = root_a;

    root_a = root_b;
    root_b = swapped_root;
  }

  set_parent[root_b] = root_a;
  set_size[root_a] += set_size[root_b];
  return root_a;
}

/*
 * Runs Tarjan's offline LCA recursively from current_vertex, with path
 * compression in the set structure. Writes each answered query into answers.
 */
static void tarjan_lca_recursive_with_compression(
    uint32_t current_vertex, uint32_t parent_vertex,
    const CompressedSparseRowTree *tree, const QueryGraph *query_graph,
    uint32_t *set_parent, uint32_t *ancestor, uint8_t *visited,
    uint32_t *answers) {
  set_parent[current_vertex] = current_vertex;
  ancestor[current_vertex] = current_vertex;

  for (uint32_t edge_index = tree->first_edge[current_vertex];
       edge_index != UINT32_MAX; edge_index = tree->next_edge[edge_index]) {
    uint32_t child_vertex = tree->target_vertex[edge_index];

    if (child_vertex != parent_vertex) {
      tarjan_lca_recursive_with_compression(child_vertex, current_vertex, tree,
                                            query_graph, set_parent, ancestor,
                                            visited, answers);
      set_parent[child_vertex] = current_vertex;
      ancestor[disjoint_set_find_with_compression(set_parent, current_vertex)] =
          current_vertex;
    }
  }

  visited[current_vertex] = 1u;

  for (uint32_t query_edge = query_graph->first_query_edge[current_vertex];
       query_edge != UINT32_MAX;
       query_edge = query_graph->next_query_edge[query_edge]) {
    uint32_t other_vertex = query_graph->other_vertex[query_edge];

    if (visited[other_vertex]) {
      answers[query_graph->query_id[query_edge]] =
          ancestor[disjoint_set_find_with_compression(set_parent,
                                                      other_vertex)];
    }
  }
}

/*
 * Runs Tarjan's offline LCA recursively from current_vertex, with path halving
 * in the set structure. Writes each answered query into answers.
 */
static void tarjan_lca_recursive_with_halving(
    uint32_t current_vertex, uint32_t parent_vertex,
    const CompressedSparseRowTree *tree, const QueryGraph *query_graph,
    uint32_t *set_parent, uint32_t *ancestor, uint8_t *visited,
    uint32_t *answers) {
  set_parent[current_vertex] = current_vertex;
  ancestor[current_vertex] = current_vertex;

  for (uint32_t edge_index = tree->first_edge[current_vertex];
       edge_index != UINT32_MAX; edge_index = tree->next_edge[edge_index]) {
    uint32_t child_vertex = tree->target_vertex[edge_index];

    if (child_vertex != parent_vertex) {
      tarjan_lca_recursive_with_halving(child_vertex, current_vertex, tree,
                                        query_graph, set_parent, ancestor,
                                        visited, answers);
      set_parent[child_vertex] = current_vertex;
      ancestor[disjoint_set_find_with_halving(set_parent, current_vertex)] =
          current_vertex;
    }
  }

  visited[current_vertex] = 1u;

  for (uint32_t query_edge = query_graph->first_query_edge[current_vertex];
       query_edge != UINT32_MAX;
       query_edge = query_graph->next_query_edge[query_edge]) {
    uint32_t other_vertex = query_graph->other_vertex[query_edge];

    if (visited[other_vertex]) {
      answers[query_graph->query_id[query_edge]] =
          ancestor[disjoint_set_find_with_halving(set_parent, other_vertex)];
    }
  }
}

/*
 * Runs Tarjan's offline LCA with an explicit stack from root_vertex.
 * Returns the sum of all answers.
 */
static uint32_t tarjan_lca_iterative_dfs(
    uint32_t root_vertex, size_t vertex_count,
    const CompressedSparseRowTree *tree, const QueryGraph *query_graph,
    uint32_t *set_parent, uint32_t *ancestor, uint8_t *visited,
    uint32_t *answers, uint32_t *stack_vertex, uint32_t *stack_parent,
    uint32_t *stack_edge, size_t query_count) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    set_parent[i] = (uint32_t)i;
    ancestor[i] = (uint32_t)i;
    visited[i] = 0u;
  }

  size_t stack_top = 1u;

  stack_vertex[0] = root_vertex;
  stack_parent[0] = UINT32_MAX;
  stack_edge[0] = tree->first_edge[root_vertex];

  while (stack_top > 0u) {
    uint32_t current_vertex = stack_vertex[stack_top - 1u];
    uint32_t parent_vertex = stack_parent[stack_top - 1u];
    uint32_t edge_index = stack_edge[stack_top - 1u];

    if (edge_index != UINT32_MAX) {
      stack_edge[stack_top - 1u] = tree->next_edge[edge_index];

      uint32_t child_vertex = tree->target_vertex[edge_index];

      if (child_vertex != parent_vertex) {
        stack_vertex[stack_top] = child_vertex;
        stack_parent[stack_top] = current_vertex;
        stack_edge[stack_top++] = tree->first_edge[child_vertex];
      }

      continue;
    }

    visited[current_vertex] = 1u;

    for (uint32_t query_edge = query_graph->first_query_edge[current_vertex];
         query_edge != UINT32_MAX;
         query_edge = query_graph->next_query_edge[query_edge]) {
      if (visited[query_graph->other_vertex[query_edge]]) {
        answers[query_graph->query_id[query_edge]] =
            ancestor[disjoint_set_find_with_compression(
                set_parent, query_graph->other_vertex[query_edge])];
      }
    }

    if (parent_vertex != UINT32_MAX) {
      set_parent[current_vertex] = parent_vertex;
      ancestor[disjoint_set_find_with_compression(set_parent, parent_vertex)] =
          parent_vertex;
    }

    stack_top -= 1u;
  }

  uint32_t answer_sum = 0u;

  for (size_t i = 0u; i < query_count; ++i) {
    answer_sum += answers[i];
  }

  return answer_sum;
}

/*
 * Runs Tarjan's offline LCA recursively from current_vertex, scanning the flat
 * query array for each vertex. Writes each answered query into answers.
 */
static void
tarjan_lca_with_flat_queries(uint32_t current_vertex, uint32_t parent_vertex,
                             const CompressedSparseRowTree *tree,
                             const LcaQuery *queries, size_t query_count,
                             uint32_t *set_parent, uint32_t *ancestor,
                             uint8_t *visited, uint32_t *answers) {
  set_parent[current_vertex] = current_vertex;
  ancestor[current_vertex] = current_vertex;

  for (uint32_t edge_index = tree->first_edge[current_vertex];
       edge_index != UINT32_MAX; edge_index = tree->next_edge[edge_index]) {
    uint32_t child_vertex = tree->target_vertex[edge_index];

    if (child_vertex != parent_vertex) {
      tarjan_lca_with_flat_queries(child_vertex, current_vertex, tree, queries,
                                   query_count, set_parent, ancestor, visited,
                                   answers);
      set_parent[child_vertex] = current_vertex;
      ancestor[disjoint_set_find_with_compression(set_parent, current_vertex)] =
          current_vertex;
    }
  }

  visited[current_vertex] = 1u;

  for (size_t i = 0u; i < query_count; ++i) {
    if (queries[i].first_vertex == current_vertex &&
        visited[queries[i].second_vertex]) {
      answers[i] = ancestor[disjoint_set_find_with_compression(
          set_parent, queries[i].second_vertex)];
    } else if (queries[i].second_vertex == current_vertex &&
               visited[queries[i].first_vertex]) {
      answers[i] = ancestor[disjoint_set_find_with_compression(
          set_parent, queries[i].first_vertex)];
    }
  }
}

/*
 * Runs Tarjan's offline LCA recursively with union by rank.
 * Returns the number of queries answered in this subtree.
 */
static uint32_t
tarjan_lca_with_rank_union(uint32_t current_vertex, uint32_t parent_vertex,
                           const CompressedSparseRowTree *tree,
                           const QueryGraph *query_graph, uint32_t *set_parent,
                           uint32_t *set_rank, uint32_t *ancestor,
                           uint8_t *visited, uint32_t *answers) {
  set_parent[current_vertex] = current_vertex;
  set_rank[current_vertex] = 0u;
  ancestor[current_vertex] = current_vertex;

  uint32_t resolved_count = 0u;

  for (uint32_t edge_index = tree->first_edge[current_vertex];
       edge_index != UINT32_MAX; edge_index = tree->next_edge[edge_index]) {
    uint32_t child_vertex = tree->target_vertex[edge_index];

    if (child_vertex != parent_vertex) {
      resolved_count += tarjan_lca_with_rank_union(
          child_vertex, current_vertex, tree, query_graph, set_parent, set_rank,
          ancestor, visited, answers);

      uint32_t merged_root = disjoint_set_union_by_rank(
          set_parent, set_rank, current_vertex, child_vertex);

      ancestor[merged_root] = current_vertex;
    }
  }

  visited[current_vertex] = 1u;

  for (uint32_t query_edge = query_graph->first_query_edge[current_vertex];
       query_edge != UINT32_MAX;
       query_edge = query_graph->next_query_edge[query_edge]) {
    uint32_t other_vertex = query_graph->other_vertex[query_edge];

    if (visited[other_vertex]) {
      answers[query_graph->query_id[query_edge]] =
          ancestor[disjoint_set_find_with_compression(set_parent,
                                                      other_vertex)];
      resolved_count += 1u;
    }
  }

  return resolved_count;
}

/*
 * Finds the lowest common ancestor by walking parent links up from both
 * vertices. Returns the lowest common ancestor.
 */
static uint32_t lca_parent_walk(const uint32_t *parent, const uint32_t *depth,
                                uint32_t first_vertex, uint32_t second_vertex) {
  while (depth[first_vertex] > depth[second_vertex]) {
    first_vertex = parent[first_vertex];
  }

  while (depth[second_vertex] > depth[first_vertex]) {
    second_vertex = parent[second_vertex];
  }

  while (first_vertex != second_vertex) {
    first_vertex = parent[first_vertex];
    second_vertex = parent[second_vertex];
  }

  return first_vertex;
}

/*
 * Fills the binary lifting table, where entry k * vertex_count + i is the
 * 2^k-th ancestor of i. Returns the checksum of the levels above zero.
 */
static uint32_t lca_binary_lift_build(const uint32_t *parent,
                                      size_t vertex_count,
                                      uint32_t *ancestor_table,
                                      size_t level_count) {
  for (size_t i = 0u; i < vertex_count; ++i) {
    ancestor_table[i] = parent[i];
  }

  uint32_t checksum = 0u;

  for (size_t level = 1u; level < level_count; ++level) {
    for (size_t i = 0u; i < vertex_count; ++i) {
      uint32_t middle_ancestor =
          ancestor_table[(level - 1u) * vertex_count + i];

      ancestor_table[level * vertex_count + i] =
          ancestor_table[(level - 1u) * vertex_count + middle_ancestor];
      checksum += ancestor_table[level * vertex_count + i];
    }
  }

  return checksum;
}

/*
 * Finds the lowest common ancestor using the binary lifting table.
 * Returns the lowest common ancestor.
 */
static uint32_t lca_binary_lift_query(const uint32_t *ancestor_table,
                                      const uint32_t *depth,
                                      size_t vertex_count, size_t level_count,
                                      uint32_t first_vertex,
                                      uint32_t second_vertex) {
  if (depth[first_vertex] < depth[second_vertex]) {
    uint32_t swapped_vertex = first_vertex;

    first_vertex = second_vertex;
    second_vertex = swapped_vertex;
  }

  uint32_t depth_difference = depth[first_vertex] - depth[second_vertex];

  for (size_t level = 0u; level < level_count; ++level) {
    if ((depth_difference >> (uint32_t)level) & 1u) {
      first_vertex = ancestor_table[level * vertex_count + first_vertex];
    }
  }

  if (first_vertex == second_vertex) {
    return first_vertex;
  }

  for (size_t level = level_count; level > 0u; --level) {
    size_t level_index = level - 1u;

    if (ancestor_table[level_index * vertex_count + first_vertex] !=
        ancestor_table[level_index * vertex_count + second_vertex]) {
      first_vertex = ancestor_table[level_index * vertex_count + first_vertex];
      second_vertex =
          ancestor_table[level_index * vertex_count + second_vertex];
    }
  }

  return ancestor_table[first_vertex];
}

/*
 * Writes the tree path from first_vertex up to the lowest common ancestor and
 * down to second_vertex. Returns the number of vertices written, or 0 if
 * route_path cannot hold the whole path.
 */
uint32_t lca_route_path_between(const uint32_t *parent, const uint32_t *depth,
                                uint32_t first_vertex, uint32_t second_vertex,
                                uint32_t *route_path, uint32_t route_capacity) {
  uint32_t lowest_common_ancestor =
      lca_parent_walk(parent, depth, first_vertex, second_vertex);
  uint32_t hop_count = depth[first_vertex] + depth[second_vertex] -
                       2u * depth[lowest_common_ancestor];
  uint32_t path_length = hop_count + 1u;
  uint32_t front_index = 0u;
  uint32_t back_index = path_length;
  uint32_t current_vertex = first_vertex;

  if (path_length > route_capacity) {
    return 0u;
  }

  while (current_vertex != lowest_common_ancestor) {
    route_path[front_index++] = current_vertex;
    current_vertex = parent[current_vertex];
  }

  route_path[front_index] = lowest_common_ancestor;

  current_vertex = second_vertex;

  while (current_vertex != lowest_common_ancestor) {
    route_path[--back_index] = current_vertex;
    current_vertex = parent[current_vertex];
  }

  return path_length;
}

/*
 * Runs every LCA variant on the same generated tree and queries.
 * Returns an exit code derived from the weighted sum of the answers.
 */
int main(int argc, char **argv) {
  enum { VERTEX_COUNT = 16, QUERY_COUNT = 12, LIFT_LEVEL_COUNT = 5 };

  uint32_t seed = (uint32_t)argc;
  uint32_t first_char = (argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u;
  uint32_t parent[VERTEX_COUNT];
  uint32_t depth[VERTEX_COUNT];
  uint32_t ancestor_table[LIFT_LEVEL_COUNT * VERTEX_COUNT];
  uint32_t tree_first_edge[VERTEX_COUNT];
  uint32_t tree_target_vertex[2 * (VERTEX_COUNT - 1)];
  uint32_t tree_next_edge[2 * (VERTEX_COUNT - 1)];
  uint32_t query_first_edge[VERTEX_COUNT];
  uint32_t query_other_vertex[2 * QUERY_COUNT];
  uint32_t query_id[2 * QUERY_COUNT];
  uint32_t query_next_edge[2 * QUERY_COUNT];
  uint32_t set_parent[VERTEX_COUNT];
  uint32_t set_rank[VERTEX_COUNT];
  uint32_t set_size[VERTEX_COUNT];
  uint32_t ancestor[VERTEX_COUNT];
  uint32_t answers[QUERY_COUNT];
  uint32_t stack_vertex[VERTEX_COUNT];
  uint32_t stack_parent[VERTEX_COUNT];
  uint32_t stack_edge[VERTEX_COUNT];
  uint8_t visited[VERTEX_COUNT];
  LcaQuery queries[QUERY_COUNT];

  for (size_t i = 0u; i < VERTEX_COUNT; ++i) {
    tree_first_edge[i] = UINT32_MAX;
    query_first_edge[i] = UINT32_MAX;
    set_parent[i] = (uint32_t)i;
    set_rank[i] = 0u;
    set_size[i] = 1u;
  }

  parent[0] = 0u;
  depth[0] = 0u;

  uint32_t tree_edge_count = 0u;

  for (uint32_t i = 1u; i < VERTEX_COUNT; ++i) {
    uint32_t parent_vertex = (i - 1u + (seed + first_char) % 2u) % i;

    parent[i] = parent_vertex;
    depth[i] = depth[parent_vertex] + 1u;

    tree_target_vertex[tree_edge_count] = i;
    tree_next_edge[tree_edge_count] = tree_first_edge[parent_vertex];
    tree_first_edge[parent_vertex] = tree_edge_count++;

    tree_target_vertex[tree_edge_count] = parent_vertex;
    tree_next_edge[tree_edge_count] = tree_first_edge[i];
    tree_first_edge[i] = tree_edge_count++;
  }

  uint32_t query_edge_count = 0u;

  for (uint32_t i = 0u; i < QUERY_COUNT; ++i) {
    queries[i].first_vertex = (i * 3u + seed) % VERTEX_COUNT;
    queries[i].second_vertex = (i * 5u + first_char) % VERTEX_COUNT;

    query_other_vertex[query_edge_count] = queries[i].second_vertex;
    query_id[query_edge_count] = i;
    query_next_edge[query_edge_count] =
        query_first_edge[queries[i].first_vertex];
    query_first_edge[queries[i].first_vertex] = query_edge_count++;

    query_other_vertex[query_edge_count] = queries[i].first_vertex;
    query_id[query_edge_count] = i;
    query_next_edge[query_edge_count] =
        query_first_edge[queries[i].second_vertex];
    query_first_edge[queries[i].second_vertex] = query_edge_count++;
  }

  CompressedSparseRowTree tree = {tree_first_edge, tree_target_vertex,
                                  tree_next_edge};
  QueryGraph query_graph = {query_first_edge, query_other_vertex, query_id,
                            query_next_edge};
  uint32_t weighted_sum = 0u;

  for (size_t i = 0u; i < VERTEX_COUNT; ++i) {
    visited[i] = 0u;
  }

  tarjan_lca_recursive_with_compression(0u, UINT32_MAX, &tree, &query_graph,
                                        set_parent, ancestor, visited, answers);

  for (size_t i = 0u; i < QUERY_COUNT; ++i) {
    weighted_sum += answers[i];
    visited[i] = 0u;
  }

  for (size_t i = QUERY_COUNT; i < VERTEX_COUNT; ++i) {
    visited[i] = 0u;
  }

  tarjan_lca_recursive_with_halving(0u, UINT32_MAX, &tree, &query_graph,
                                    set_parent, ancestor, visited, answers);
  weighted_sum += answers[0];
  weighted_sum += tarjan_lca_iterative_dfs(
      0u, VERTEX_COUNT, &tree, &query_graph, set_parent, ancestor, visited,
      answers, stack_vertex, stack_parent, stack_edge, QUERY_COUNT);

  for (size_t i = 0u; i < VERTEX_COUNT; ++i) {
    visited[i] = 0u;
  }

  tarjan_lca_with_flat_queries(0u, UINT32_MAX, &tree, queries, QUERY_COUNT,
                               set_parent, ancestor, visited, answers);
  weighted_sum += answers[QUERY_COUNT - 1u];

  for (size_t i = 0u; i < VERTEX_COUNT; ++i) {
    visited[i] = 0u;
  }

  weighted_sum += tarjan_lca_with_rank_union(0u, UINT32_MAX, &tree,
                                             &query_graph, set_parent, set_rank,
                                             ancestor, visited, answers);
  weighted_sum += disjoint_set_union_by_size(set_parent, set_size, 0u, 1u);
  weighted_sum += lca_parent_walk(parent, depth, queries[0].first_vertex,
                                  queries[0].second_vertex);
  weighted_sum += lca_binary_lift_build(parent, VERTEX_COUNT, ancestor_table,
                                        LIFT_LEVEL_COUNT);
  weighted_sum += lca_binary_lift_query(
      ancestor_table, depth, VERTEX_COUNT, LIFT_LEVEL_COUNT,
      queries[0].first_vertex, queries[0].second_vertex);
  weighted_sum += (first_char == 0u) ? 1u : 0u;

  uint32_t route_path[VERTEX_COUNT];
  uint32_t route_path_length = lca_route_path_between(
      parent, depth, queries[0].first_vertex, queries[0].second_vertex,
      route_path, VERTEX_COUNT);

  return (int)((weighted_sum ^ route_path_length) & 0x7fu);
}
