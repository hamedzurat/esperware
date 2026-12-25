// @esw loop array char struct bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DEMO_NODE_COUNT 12u
#define MAX_NODE_COUNT 32u
#define MAX_NEIGHBOR_ENTRIES 1024u
#define STACK_CAPACITY 256u
#define ACCUMULATOR_MULTIPLIER 31u
#define WEIGHT_STRIDE 3u
#define WEIGHT_MODULUS 11u
#define PAIR_HASH_NODE_FACTOR 17u
#define PAIR_HASH_OTHER_FACTOR 5u
#define EDGE_SKIP_MODULUS 3u
#define CLIQUE_SIZE_QUERY 4u
#define VERIFY_NODE_MASK 0x3u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  size_t node_count;
  uint32_t offsets[MAX_NODE_COUNT + 1u];
  uint32_t neighbors[MAX_NEIGHBOR_ENTRIES];
} BronKerboschCsr;

typedef struct {
  uint32_t r;
  uint32_t p;
  uint32_t x;
} BronKerboschFrame;

/*
 * Returns the index of the lowest set bit in a 32-bit mask, or 32 if the mask
 * is zero.
 */
static uint32_t lowest_set_bit_index_32(uint32_t mask) {
  uint32_t bit_index = 0u;

  while (bit_index < 32u && ((mask >> bit_index) & 0x1u) == 0u) {
    bit_index++;
  }

  return bit_index;
}

/*
 * Returns the number of set bits in a 32-bit mask.
 */
static uint32_t count_set_bits_32(uint32_t mask) {
  uint32_t count = 0u;

  while (mask != 0u) {
    mask &= (mask - 1u);
    count++;
  }

  return count;
}

/*
 * Returns the index of the lowest set bit in a 64-bit mask, or 64 if the mask
 * is zero.
 */
static uint32_t lowest_set_bit_index_64(uint64_t mask) {
  uint32_t bit_index = 0u;

  while (bit_index < 64u && ((mask >> bit_index) & UINT64_C(1)) == 0u) {
    bit_index++;
  }

  return bit_index;
}

/*
 * Returns the number of set bits in a 64-bit mask.
 */
static uint32_t count_set_bits_64(uint64_t mask) {
  uint32_t count = 0u;

  while (mask != 0u) {
    mask &= (mask - UINT64_C(1));
    count++;
  }

  return count;
}

/*
 * Enumerates maximal cliques recursively, picking candidates in index order
 * without a pivot. Returns the number of maximal cliques found.
 */
static uint32_t bron_kerbosch_basic_recursive(const uint32_t *adjacency_masks,
                                              uint32_t r, uint32_t p,
                                              uint32_t x) {
  if (p == 0u && x == 0u) {
    return (r != 0u) ? 1u : 0u;
  }

  uint32_t total = 0u;
  uint32_t candidates = p;

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_32(candidates);
    uint32_t bit = 1u << chosen_node;

    total += bron_kerbosch_basic_recursive(adjacency_masks, r | bit,
                                           p & adjacency_masks[chosen_node],
                                           x & adjacency_masks[chosen_node]);
    p &= ~bit;
    x |= bit;
    candidates &= ~bit;
  }

  return total;
}

/*
 * Enumerates maximal cliques recursively, choosing the pivot with the largest
 * degree into p. Returns the number of maximal cliques found.
 */
static uint32_t
bron_kerbosch_pivot_max_degree_recursive(const uint32_t *adjacency_masks,
                                         uint32_t r, uint32_t p, uint32_t x) {
  if (p == 0u && x == 0u) {
    return (r != 0u) ? 1u : 0u;
  }

  uint32_t pivot = 0u;
  uint32_t best_degree = 0u;
  uint32_t scan = p | x;

  while (scan != 0u) {
    uint32_t candidate_node = lowest_set_bit_index_32(scan);
    uint32_t degree = count_set_bits_32(p & adjacency_masks[candidate_node]);

    if (degree >= best_degree) {
      best_degree = degree;
      pivot = candidate_node;
    }
    scan &= ~(1u << candidate_node);
  }

  uint32_t total = 0u;
  uint32_t candidates = p & ~adjacency_masks[pivot];

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_32(candidates);
    uint32_t bit = 1u << chosen_node;

    total += bron_kerbosch_pivot_max_degree_recursive(
        adjacency_masks, r | bit, p & adjacency_masks[chosen_node],
        x & adjacency_masks[chosen_node]);
    p &= ~bit;
    x |= bit;
    candidates &= ~bit;
  }

  return total;
}

/*
 * Enumerates maximal cliques recursively, using the lowest-index node of p or x
 * as the pivot. Returns the number of maximal cliques found.
 */
static uint32_t
bron_kerbosch_pivot_first_recursive(const uint32_t *adjacency_masks, uint32_t r,
                                    uint32_t p, uint32_t x) {
  if (p == 0u && x == 0u) {
    return (r != 0u) ? 1u : 0u;
  }

  uint32_t pivot = lowest_set_bit_index_32(p | x);
  uint32_t total = 0u;
  uint32_t candidates = p & ~adjacency_masks[pivot];

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_32(candidates);
    uint32_t bit = 1u << chosen_node;

    total += bron_kerbosch_pivot_first_recursive(
        adjacency_masks, r | bit, p & adjacency_masks[chosen_node],
        x & adjacency_masks[chosen_node]);
    p &= ~bit;
    x |= bit;
    candidates &= ~bit;
  }

  return total;
}

/*
 * Fills order with a degeneracy ordering by repeatedly removing the
 * lowest-degree node. Returns the degeneracy of the graph.
 */
static uint32_t bron_kerbosch_degeneracy_order(const uint32_t *adjacency_masks,
                                               size_t node_count,
                                               uint32_t *order) {
  uint32_t alive = (node_count >= 32u) ? UINT32_MAX : ((1u << node_count) - 1u);
  uint32_t degeneracy = 0u;

  for (size_t step = 0u; step < node_count; step++) {
    uint32_t scan = alive;
    uint32_t picked_node = 0u;
    uint32_t best_degree = UINT32_MAX;

    while (scan != 0u) {
      uint32_t candidate_node = lowest_set_bit_index_32(scan);
      uint32_t degree =
          count_set_bits_32(adjacency_masks[candidate_node] & alive);

      if (degree < best_degree) {
        best_degree = degree;
        picked_node = candidate_node;
      }
      scan &= ~(1u << candidate_node);
    }

    if (best_degree > degeneracy) {
      degeneracy = best_degree;
    }
    order[step] = picked_node;
    alive &= ~(1u << picked_node);
  }

  return degeneracy;
}

/*
 * Returns the size of the largest maximal clique found under r, p and x, using
 * a 32-bit mask.
 */
static uint32_t bron_kerbosch_max_size_32(const uint32_t *adjacency_masks,
                                          uint32_t r, uint32_t p, uint32_t x) {
  if (p == 0u && x == 0u) {
    return count_set_bits_32(r);
  }

  uint32_t pivot = lowest_set_bit_index_32(p | x);
  uint32_t best = 0u;
  uint32_t candidates = p & ~adjacency_masks[pivot];

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_32(candidates);
    uint32_t bit = 1u << chosen_node;
    uint32_t size = bron_kerbosch_max_size_32(adjacency_masks, r | bit,
                                              p & adjacency_masks[chosen_node],
                                              x & adjacency_masks[chosen_node]);

    if (size > best) {
      best = size;
    }
    p &= ~bit;
    x |= bit;
    candidates &= ~bit;
  }

  return best;
}

/*
 * Returns the largest maximal clique size, visiting nodes in degeneracy order.
 */
static uint32_t
bron_kerbosch_degeneracy_max_clique(const uint32_t *adjacency_masks,
                                    size_t node_count) {
  uint32_t order[MAX_NODE_COUNT];

  (void)bron_kerbosch_degeneracy_order(adjacency_masks, node_count, order);

  uint32_t seen = 0u;
  uint32_t all_nodes =
      (node_count >= 32u) ? UINT32_MAX : ((1u << node_count) - 1u);
  uint32_t best = 0u;

  for (size_t index = 0u; index < node_count; index++) {
    uint32_t node = order[index];
    uint32_t p = adjacency_masks[node] & (all_nodes & ~seen & ~(1u << node));
    uint32_t x = adjacency_masks[node] & seen;
    uint32_t size =
        bron_kerbosch_max_size_32(adjacency_masks, 1u << node, p, x);

    if (size > best) {
      best = size;
    }
    seen |= (1u << node);
  }

  return best;
}

/*
 * Enumerates maximal cliques with an explicit stack instead of recursion.
 * Returns the number of maximal cliques found.
 */
static uint32_t
bron_kerbosch_iterative_stack_32(const uint32_t *adjacency_masks,
                                 size_t node_count) {
  BronKerboschFrame stack[STACK_CAPACITY];
  size_t stack_size = 0u;
  uint32_t all_nodes =
      (node_count >= 32u) ? UINT32_MAX : ((1u << node_count) - 1u);

  stack[stack_size++] = (BronKerboschFrame){0u, all_nodes, 0u};

  uint32_t total = 0u;
  while (stack_size > 0u) {
    BronKerboschFrame frame = stack[--stack_size];

    if (frame.p == 0u && frame.x == 0u) {
      total += (frame.r != 0u) ? 1u : 0u;
      continue;
    }

    uint32_t pivot = lowest_set_bit_index_32(frame.p | frame.x);
    uint32_t candidates = frame.p & ~adjacency_masks[pivot];

    while (candidates != 0u) {
      uint32_t chosen_node = lowest_set_bit_index_32(candidates);
      uint32_t bit = 1u << chosen_node;

      if (stack_size < STACK_CAPACITY) {
        stack[stack_size++] = (BronKerboschFrame){
            frame.r | bit, frame.p & adjacency_masks[chosen_node],
            frame.x & adjacency_masks[chosen_node]};
      }
      frame.p &= ~bit;
      frame.x |= bit;
      candidates &= ~bit;
    }
  }

  return total;
}

/*
 * Returns the size of the largest maximal clique found under r, p and x, using
 * a 64-bit mask.
 */
static uint32_t bron_kerbosch_max_size_64(const uint64_t *adjacency_masks,
                                          uint64_t r, uint64_t p, uint64_t x) {
  if (p == 0u && x == 0u) {
    return count_set_bits_64(r);
  }

  uint32_t pivot = lowest_set_bit_index_64(p | x);
  uint32_t best = 0u;
  uint64_t candidates = p & ~adjacency_masks[pivot];

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_64(candidates);
    uint64_t bit = UINT64_C(1) << chosen_node;
    uint32_t size = bron_kerbosch_max_size_64(adjacency_masks, r | bit,
                                              p & adjacency_masks[chosen_node],
                                              x & adjacency_masks[chosen_node]);

    if (size > best) {
      best = size;
    }
    p &= ~bit;
    x |= bit;
    candidates &= ~bit;
  }

  return best;
}

/*
 * Returns true if a clique of target_size exists among the nodes in p,
 * extending the clique of size clique_size.
 */
static bool bron_kerbosch_k_clique_exists(const uint32_t *adjacency_masks,
                                          uint32_t clique_size, uint32_t p,
                                          uint32_t target_size) {
  if (clique_size == target_size) {
    return true;
  }
  if (clique_size + count_set_bits_32(p) < target_size) {
    return false;
  }

  uint32_t candidates = p;

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_32(candidates);
    uint32_t bit = 1u << chosen_node;

    if (bron_kerbosch_k_clique_exists(adjacency_masks, clique_size + 1u,
                                      p & adjacency_masks[chosen_node],
                                      target_size)) {
      return true;
    }
    p &= ~bit;
    candidates &= ~bit;
  }

  return false;
}

/*
 * Converts the CSR graph to bit masks and returns the maximal clique count
 * found with pivoting.
 */
static uint32_t bron_kerbosch_csr_pivot_count(const BronKerboschCsr *graph) {
  uint32_t adjacency_masks[MAX_NODE_COUNT] = {0};

  for (size_t node = 0u; node < graph->node_count; node++) {
    for (uint32_t edge_index = graph->offsets[node];
         edge_index < graph->offsets[node + 1u]; edge_index++) {
      adjacency_masks[node] |= (1u << graph->neighbors[edge_index]);
    }
  }

  uint32_t all_nodes = (graph->node_count >= 32u)
                           ? UINT32_MAX
                           : ((1u << graph->node_count) - 1u);

  return bron_kerbosch_pivot_max_degree_recursive(adjacency_masks, 0u,
                                                  all_nodes, 0u);
}

/*
 * Returns the largest total node weight of a maximal clique found under r, p
 * and x.
 */
static uint32_t bron_kerbosch_weighted_max_clique(
    const uint32_t *adjacency_masks, const uint32_t *weights,
    uint32_t clique_weight, uint32_t p, uint32_t x) {
  if (p == 0u && x == 0u) {
    return clique_weight;
  }

  uint32_t pivot = lowest_set_bit_index_32(p | x);
  uint32_t best = 0u;
  uint32_t candidates = p & ~adjacency_masks[pivot];

  while (candidates != 0u) {
    uint32_t chosen_node = lowest_set_bit_index_32(candidates);
    uint32_t bit = 1u << chosen_node;
    uint32_t value = bron_kerbosch_weighted_max_clique(
        adjacency_masks, weights, clique_weight + weights[chosen_node],
        p & adjacency_masks[chosen_node], x & adjacency_masks[chosen_node]);

    if (value > best) {
      best = value;
    }
    p &= ~bit;
    x |= bit;
    candidates &= ~bit;
  }

  return best;
}

/*
 * Returns the node count of node_mask if every pair in it is adjacent,
 * otherwise 0.
 */
static uint32_t
bron_kerbosch_verify_clique_mask(const uint32_t *adjacency_masks,
                                 uint32_t node_mask) {
  uint32_t scan = node_mask;

  while (scan != 0u) {
    uint32_t candidate_node = lowest_set_bit_index_32(scan);
    uint32_t other_nodes = node_mask & ~(1u << candidate_node);

    if ((adjacency_masks[candidate_node] & other_nodes) != other_nodes) {
      return 0u;
    }
    scan &= ~(1u << candidate_node);
  }

  return count_set_bits_32(node_mask);
}

/*
 * Grows a clique from seed_node, adding at each step the candidate with the
 * most neighbors among the remaining candidates. Returns the number of nodes in
 * the clique.
 */
uint32_t grow_greedy_clique_size(const uint32_t *adjacency_masks,
                                 uint32_t seed_node) {
  uint32_t clique_mask = 1u << seed_node;
  uint32_t candidate_mask = adjacency_masks[seed_node];

  while (candidate_mask != 0u) {
    uint32_t best_node = lowest_set_bit_index_32(candidate_mask);
    uint32_t best_degree = 0u;
    uint32_t scan = candidate_mask;

    while (scan != 0u) {
      uint32_t candidate_node = lowest_set_bit_index_32(scan);
      uint32_t degree =
          count_set_bits_32(adjacency_masks[candidate_node] & candidate_mask);

      if (degree > best_degree) {
        best_degree = degree;
        best_node = candidate_node;
      }
      scan &= ~(1u << candidate_node);
    }

    clique_mask |= 1u << best_node;
    candidate_mask &= adjacency_masks[best_node];
  }

  return count_set_bits_32(clique_mask);
}

int main(int argc, char **argv) {
  const size_t node_count = DEMO_NODE_COUNT;
  uint32_t seed = (uint32_t)argc;

  if (argc > 0 && argv != NULL && argv[0] != NULL) {
    seed ^= (uint32_t)(unsigned char)argv[0][0];
  }

  uint32_t adjacency_masks_32[MAX_NODE_COUNT] = {0};
  uint64_t adjacency_masks_64[MAX_NODE_COUNT] = {0};
  uint32_t weights[MAX_NODE_COUNT] = {0};

  for (size_t node = 0u; node < node_count; node++) {
    weights[node] =
        (uint32_t)((node * WEIGHT_STRIDE + seed) % WEIGHT_MODULUS) + 1u;

    for (size_t other_node = node + 1u; other_node < node_count; other_node++) {
      uint32_t pair_hash =
          (uint32_t)(node * PAIR_HASH_NODE_FACTOR +
                     other_node * PAIR_HASH_OTHER_FACTOR + seed);

      if ((pair_hash % EDGE_SKIP_MODULUS) != 0u) {
        adjacency_masks_32[node] |= (1u << other_node);
        adjacency_masks_32[other_node] |= (1u << node);
        adjacency_masks_64[node] |= (UINT64_C(1) << other_node);
        adjacency_masks_64[other_node] |= (UINT64_C(1) << node);
      }
    }
  }

  BronKerboschCsr csr_graph = {0};
  csr_graph.node_count = node_count;

  uint32_t csr_position = 0u;
  for (size_t node = 0u; node < node_count; node++) {
    csr_graph.offsets[node] = csr_position;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (((adjacency_masks_32[node] >> neighbor) & 0x1u) != 0u) {
        csr_graph.neighbors[csr_position++] = (uint32_t)neighbor;
      }
    }
  }
  csr_graph.offsets[node_count] = csr_position;

  uint32_t all_nodes_32 = (1u << node_count) - 1u;
  uint64_t all_nodes_64 = (UINT64_C(1) << node_count) - UINT64_C(1);
  uint32_t order[MAX_NODE_COUNT];
  uint32_t accumulator = 0u;

  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_basic_recursive(adjacency_masks_32, 0u, all_nodes_32, 0u);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                bron_kerbosch_pivot_max_degree_recursive(adjacency_masks_32, 0u,
                                                         all_nodes_32, 0u);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                bron_kerbosch_pivot_first_recursive(adjacency_masks_32, 0u,
                                                    all_nodes_32, 0u);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_degeneracy_order(adjacency_masks_32, node_count, order);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_degeneracy_max_clique(adjacency_masks_32, node_count);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_iterative_stack_32(adjacency_masks_32, node_count);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_max_size_32(adjacency_masks_32, 0u, all_nodes_32, 0u);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_max_size_64(adjacency_masks_64, 0u, all_nodes_64, 0u);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                (uint32_t)bron_kerbosch_k_clique_exists(
                    adjacency_masks_32, 0u, all_nodes_32, CLIQUE_SIZE_QUERY);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                bron_kerbosch_csr_pivot_count(&csr_graph);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                bron_kerbosch_weighted_max_clique(adjacency_masks_32, weights,
                                                  0u, all_nodes_32, 0u);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      bron_kerbosch_verify_clique_mask(adjacency_masks_32, VERIFY_NODE_MASK);
  accumulator ^=
      (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u
                                                                       : 0u;

  uint32_t greedy_clique_size = grow_greedy_clique_size(
      adjacency_masks_32, (uint32_t)(seed % node_count));

  return (int)((accumulator ^ greedy_clique_size) & EXIT_CODE_MASK);
}
