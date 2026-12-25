// @esw loop array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define ADJACENCY_MAX_NODES 32u
#define ADJACENCY_MAX_EDGES 128u
#define ADJACENCY_NIL UINT32_MAX

struct adjacency_node {
  uint32_t target_node;
  uint32_t weight;
  struct adjacency_node *next_node;
};

struct adjacency_pool {
  uint32_t head[ADJACENCY_MAX_NODES];
  uint32_t target_node[ADJACENCY_MAX_EDGES];
  uint32_t weight[ADJACENCY_MAX_EDGES];
  uint32_t next_edge[ADJACENCY_MAX_EDGES];
  uint32_t edge_count;
};

/*
 * Adds a node to the front of the list, allocating it on the heap.
 * Returns 1 on success, or 0 if the allocation failed.
 */
static uint32_t adjacency_node_push_front(struct adjacency_node **head,
                                          uint32_t target_node,
                                          uint32_t weight) {
  struct adjacency_node *new_node =
      (struct adjacency_node *)malloc(sizeof(*new_node));

  if (new_node == NULL) {
    return 0u;
  }

  new_node->target_node = target_node;
  new_node->weight = weight;
  new_node->next_node = *head;
  *head = new_node;

  return 1u;
}

/*
 * Frees every node in the lists for the first node_count sources and clears
 * their heads. Returns the number of nodes freed.
 */
static uint32_t adjacency_list_free(struct adjacency_node **heads,
                                    uint32_t node_count) {
  uint32_t freed_count = 0u;

  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    struct adjacency_node *current_node = heads[source_node];

    while (current_node != NULL) {
      struct adjacency_node *next_node = current_node->next_node;

      free(current_node);
      current_node = next_node;
      ++freed_count;
    }

    heads[source_node] = NULL;
  }

  return freed_count;
}

/*
 * Checks whether the list for source_node contains an edge to target_node.
 * Returns 1 if the edge exists, otherwise 0.
 */
static uint32_t adjacency_list_has_edge(struct adjacency_node *const *heads,
                                        uint32_t source_node,
                                        uint32_t target_node) {
  for (const struct adjacency_node *current_node = heads[source_node];
       current_node != NULL; current_node = current_node->next_node) {
    if (current_node->target_node == target_node) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Counts the edges in the list for source_node.
 * Returns the out-degree of source_node.
 */
static uint32_t adjacency_list_out_degree(struct adjacency_node *const *heads,
                                          uint32_t source_node) {
  uint32_t degree = 0u;

  for (const struct adjacency_node *current_node = heads[source_node];
       current_node != NULL; current_node = current_node->next_node) {
    ++degree;
  }

  return degree;
}

/*
 * Finds the largest edge weight in the list for source_node.
 * Returns the maximum weight, or 0 if the list is empty.
 */
static uint32_t adjacency_list_max_weight(struct adjacency_node *const *heads,
                                          uint32_t source_node) {
  uint32_t maximum_weight = 0u;

  for (const struct adjacency_node *current_node = heads[source_node];
       current_node != NULL; current_node = current_node->next_node) {
    if (current_node->weight > maximum_weight) {
      maximum_weight = current_node->weight;
    }
  }

  return maximum_weight;
}

/*
 * Removes the first edge from source_node to target_node and frees its node.
 * Returns 1 if an edge was removed, otherwise 0.
 */
static uint32_t adjacency_list_remove_edge(struct adjacency_node **heads,
                                           uint32_t source_node,
                                           uint32_t target_node) {
  struct adjacency_node **link_pointer = &heads[source_node];

  while (*link_pointer != NULL) {
    if ((*link_pointer)->target_node == target_node) {
      struct adjacency_node *removed_node = *link_pointer;

      *link_pointer = removed_node->next_node;
      free(removed_node);

      return 1u;
    }

    link_pointer = &(*link_pointer)->next_node;
  }

  return 0u;
}

/*
 * Reverses the order of the nodes in the list for source_node.
 * Returns the target of the new first node plus 1, or 0 if the list is empty.
 */
static uint32_t adjacency_list_reverse_bucket(struct adjacency_node **heads,
                                              uint32_t source_node) {
  struct adjacency_node *previous_node = NULL;
  struct adjacency_node *current_node = heads[source_node];

  while (current_node != NULL) {
    struct adjacency_node *next_node = current_node->next_node;

    current_node->next_node = previous_node;
    previous_node = current_node;
    current_node = next_node;
  }

  heads[source_node] = previous_node;

  return previous_node != NULL ? previous_node->target_node + 1u : 0u;
}

/*
 * Adds an edge to the pool at the front of the list for source_node.
 * Returns 1 on success, or 0 if the pool is full.
 */
static uint32_t adjacency_pool_add_edge(struct adjacency_pool *pool,
                                        uint32_t source_node,
                                        uint32_t target_node,
                                        uint32_t edge_weight) {
  if (pool->edge_count >= ADJACENCY_MAX_EDGES) {
    return 0u;
  }

  uint32_t edge_id = pool->edge_count++;

  pool->target_node[edge_id] = target_node;
  pool->weight[edge_id] = edge_weight;
  pool->next_edge[edge_id] = pool->head[source_node];
  pool->head[source_node] = edge_id;

  return 1u;
}

/*
 * Checks whether the pool list for source_node contains an edge to target_node.
 * Returns 1 if the edge exists, otherwise 0.
 */
static uint32_t adjacency_pool_has_edge(const struct adjacency_pool *pool,
                                        uint32_t source_node,
                                        uint32_t target_node) {
  for (uint32_t edge_id = pool->head[source_node]; edge_id != ADJACENCY_NIL;
       edge_id = pool->next_edge[edge_id]) {
    if (pool->target_node[edge_id] == target_node) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Adds up the weights of the edges leaving source_node in the pool.
 * Returns the weight sum.
 */
static uint32_t adjacency_pool_weight_sum(const struct adjacency_pool *pool,
                                          uint32_t source_node) {
  uint32_t weight_sum = 0u;

  for (uint32_t edge_id = pool->head[source_node]; edge_id != ADJACENCY_NIL;
       edge_id = pool->next_edge[edge_id]) {
    weight_sum += pool->weight[edge_id];
  }

  return weight_sum;
}

/*
 * Computes the in-degree of each of the first node_count nodes and stores them
 * in in_degrees. Returns the largest in-degree.
 */
static uint32_t adjacency_pool_in_degrees(const struct adjacency_pool *pool,
                                          uint32_t node_count,
                                          uint32_t *in_degrees) {
  uint32_t maximum_in_degree = 0u;

  for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
    in_degrees[node_index] = 0u;
  }

  for (uint32_t edge_id = 0u; edge_id < pool->edge_count; ++edge_id) {
    uint32_t target_node = pool->target_node[edge_id];

    if (target_node < node_count) {
      in_degrees[target_node] += 1u;

      if (in_degrees[target_node] > maximum_in_degree) {
        maximum_in_degree = in_degrees[target_node];
      }
    }
  }

  return maximum_in_degree;
}

/*
 * Counts the node pairs that are connected by edges in both directions.
 * Returns the number of such pairs, each counted once.
 */
static uint32_t
adjacency_pool_to_undirected_count(const struct adjacency_pool *pool,
                                   uint32_t node_count) {
  uint32_t pair_count = 0u;

  for (uint32_t source_node = 0u; source_node < node_count; ++source_node) {
    for (uint32_t edge_id = pool->head[source_node]; edge_id != ADJACENCY_NIL;
         edge_id = pool->next_edge[edge_id]) {
      uint32_t target_node = pool->target_node[edge_id];

      if (source_node < target_node &&
          adjacency_pool_has_edge(pool, target_node, source_node) != 0u) {
        ++pair_count;
      }
    }
  }

  return pair_count;
}

/*
 * Computes the shortest weighted distance from source_node to every node with a
 * linear-scan Dijkstra search, writing UINT32_MAX for unreachable nodes.
 * Returns the number of reachable nodes, including the source.
 */
uint32_t adjacency_list_shortest_distances(struct adjacency_node *const *heads,
                                           uint32_t node_count,
                                           uint32_t source_node,
                                           uint32_t *distances) {
  uint8_t is_settled[ADJACENCY_MAX_NODES];
  uint32_t reachable_count = 0u;

  if (node_count > ADJACENCY_MAX_NODES || source_node >= node_count) {
    return 0u;
  }

  for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
    distances[node_index] = ADJACENCY_NIL;
    is_settled[node_index] = 0u;
  }

  distances[source_node] = 0u;

  for (uint32_t round_index = 0u; round_index < node_count; ++round_index) {
    uint32_t closest_node = node_count;

    for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
      if (is_settled[node_index] == 0u &&
          distances[node_index] != ADJACENCY_NIL &&
          (closest_node == node_count ||
           distances[node_index] < distances[closest_node])) {
        closest_node = node_index;
      }
    }

    if (closest_node == node_count) {
      break;
    }

    is_settled[closest_node] = 1u;
    ++reachable_count;

    for (const struct adjacency_node *edge = heads[closest_node]; edge != NULL;
         edge = edge->next_node) {
      uint32_t candidate_distance;

      if (edge->target_node >= node_count ||
          edge->weight > ADJACENCY_NIL - distances[closest_node]) {
        continue;
      }

      candidate_distance = distances[closest_node] + edge->weight;

      if (candidate_distance < distances[edge->target_node]) {
        distances[edge->target_node] = candidate_distance;
      }
    }
  }

  return reachable_count;
}

/*
 * Builds both a linked-node adjacency list and a pool-backed adjacency list,
 * runs every query, and folds the results into an exit code. Returns the
 * checksum masked to 7 bits, plus 1 if the first argument byte is zero.
 */
int main(int argc, char **argv) {
  const uint32_t node_count = 16u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct adjacency_node *heads[ADJACENCY_MAX_NODES];
  struct adjacency_pool pool;
  uint32_t in_degrees[ADJACENCY_MAX_NODES];
  uint32_t checksum = 0u;

  for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
    heads[node_index] = NULL;
    pool.head[node_index] = ADJACENCY_NIL;
  }

  pool.edge_count = 0u;

  for (uint32_t i = 0u; i < 48u; ++i) {
    uint32_t source_node = (i * 5u + seed) % node_count;
    uint32_t target_node = (source_node + 1u + (i % 7u)) % node_count;
    uint32_t edge_weight = (i * 3u + seed) % 19u + 1u;

    checksum += adjacency_node_push_front(&heads[source_node], target_node,
                                          edge_weight);
    checksum +=
        adjacency_pool_add_edge(&pool, source_node, target_node, edge_weight);
  }

  uint32_t start_node = seed % node_count;
  uint32_t end_node = (start_node + 2u) % node_count;

  checksum += adjacency_list_has_edge(heads, start_node, end_node);
  checksum += adjacency_list_out_degree(heads, start_node);
  checksum += adjacency_list_max_weight(heads, start_node);
  checksum += adjacency_list_reverse_bucket(heads, start_node);
  checksum += adjacency_list_remove_edge(heads, start_node, end_node);
  checksum += adjacency_pool_has_edge(&pool, start_node, end_node);
  checksum += adjacency_pool_weight_sum(&pool, start_node);
  checksum += adjacency_pool_in_degrees(&pool, node_count, in_degrees);
  checksum += adjacency_pool_to_undirected_count(&pool, node_count);
  uint32_t shortest_distances[ADJACENCY_MAX_NODES];

  checksum += adjacency_list_shortest_distances(heads, node_count, start_node,
                                                shortest_distances);
  checksum += shortest_distances[end_node];
  checksum += adjacency_list_free(heads, node_count);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
