// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_EDGE_COUNT 128u
#define MAX_VERTEX_COUNT 64u
#define GRAPH_VERTEX_COUNT 14u
#define MAX_GENERATED_EDGE_COUNT 90u
#define UINT32_BIT_COUNT 32u
#define RADIX_BIT_WIDTH 8u
#define RADIX_BUCKET_COUNT 256u
#define RADIX_DIGIT_MASK 0xffu
#define COMB_SHRINK_NUMERATOR 10u
#define COMB_SHRINK_DENOMINATOR 13u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t from_vertex;
  uint32_t to_vertex;
  uint32_t weight;
} MinimumSpanningTreeEdge;

/*
 * Sorts the edges by weight with insertion sort, then keeps each edge that
 * joins two components. Returns the total weight of the kept edges, or 0 if the
 * input is too large.
 */
uint32_t kruskal_insertion_rank(const MinimumSpanningTreeEdge *input_edges,
                                uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];
  uint8_t subtree_rank[MAX_VERTEX_COUNT] = {0};

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t i = 1u; i < edge_count; ++i) {
    MinimumSpanningTreeEdge key = edges[i];
    uint32_t j = i;

    while (j > 0u && edges[j - 1u].weight > key.weight) {
      edges[j] = edges[j - 1u];
      --j;
    }

    edges[j] = key;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      parent[root_u] = parent[parent[root_u]];
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      parent[root_v] = parent[parent[root_v]];
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      if (subtree_rank[root_u] < subtree_rank[root_v]) {
        uint32_t saved_root = root_u;
        root_u = root_v;
        root_v = saved_root;
      }

      parent[root_v] = root_u;

      if (subtree_rank[root_u] == subtree_rank[root_v]) {
        ++subtree_rank[root_u];
      }

      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with shell sort using halving gaps, then keeps each
 * edge that joins two components. Returns the total weight of the kept edges,
 * or 0 if the input is too large.
 */
uint32_t kruskal_shell_halving(const MinimumSpanningTreeEdge *input_edges,
                               uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];
  uint32_t component_size[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t gap = edge_count / 2u; gap > 0u; gap /= 2u) {
    for (uint32_t i = gap; i < edge_count; ++i) {
      MinimumSpanningTreeEdge key = edges[i];
      uint32_t j = i;

      while (j >= gap && edges[j - gap].weight > key.weight) {
        edges[j] = edges[j - gap];
        j -= gap;
      }

      edges[j] = key;
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
    component_size[i] = 1u;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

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
        uint32_t saved_root = root_u;
        root_u = root_v;
        root_v = saved_root;
      }

      parent[root_v] = root_u;
      component_size[root_u] += component_size[root_v];
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with comb sort, then keeps each edge that joins two
 * components. Returns the total weight of the kept edges, or 0 if the input is
 * too large.
 */
uint32_t kruskal_comb_splitting(const MinimumSpanningTreeEdge *input_edges,
                                uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  uint32_t gap = edge_count;
  uint32_t has_swapped = 1u;

  while (gap > 1u || has_swapped != 0u) {
    gap = (gap * COMB_SHRINK_NUMERATOR) / COMB_SHRINK_DENOMINATOR;

    if (gap < 1u) {
      gap = 1u;
    }

    has_swapped = 0u;

    for (uint32_t i = 0u; i + gap < edge_count; ++i) {
      if (edges[i].weight > edges[i + gap].weight) {
        MinimumSpanningTreeEdge saved_edge = edges[i];
        edges[i] = edges[i + gap];
        edges[i + gap] = saved_edge;
        has_swapped = 1u;
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      uint32_t next_node = parent[root_u];
      parent[root_u] = parent[next_node];
      root_u = next_node;
    }

    while (parent[root_v] != root_v) {
      uint32_t next_node = parent[root_v];
      parent[root_v] = parent[next_node];
      root_v = next_node;
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with least significant digit radix sort, then keeps
 * each edge that joins two components. Returns the total weight of the kept
 * edges, or 0 if the input is too large.
 */
uint32_t kruskal_radix_lsd_rank(const MinimumSpanningTreeEdge *input_edges,
                                uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge current_edges[MAX_EDGE_COUNT];
  MinimumSpanningTreeEdge next_edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];
  uint8_t subtree_rank[MAX_VERTEX_COUNT] = {0};

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    current_edges[i] = input_edges[i];
  }

  for (uint32_t bit_shift = 0u; bit_shift < UINT32_BIT_COUNT;
       bit_shift += RADIX_BIT_WIDTH) {
    uint32_t bucket_offsets[RADIX_BUCKET_COUNT] = {0};

    for (uint32_t i = 0u; i < edge_count; ++i) {
      ++bucket_offsets[(current_edges[i].weight >> bit_shift) &
                       RADIX_DIGIT_MASK];
    }

    for (uint32_t k = 1u; k < RADIX_BUCKET_COUNT; ++k) {
      bucket_offsets[k] += bucket_offsets[k - 1u];
    }

    for (uint32_t i = edge_count; i > 0u; --i) {
      uint32_t digit =
          (current_edges[i - 1u].weight >> bit_shift) & RADIX_DIGIT_MASK;
      next_edges[--bucket_offsets[digit]] = current_edges[i - 1u];
    }

    for (uint32_t i = 0u; i < edge_count; ++i) {
      current_edges[i] = next_edges[i];
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = current_edges[i].from_vertex;
    uint32_t root_v = current_edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      if (subtree_rank[root_u] < subtree_rank[root_v]) {
        uint32_t saved_root = root_u;
        root_u = root_v;
        root_v = saved_root;
      }

      parent[root_v] = root_u;

      if (subtree_rank[root_u] == subtree_rank[root_v]) {
        ++subtree_rank[root_u];
      }

      total_weight += current_edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with selection sort, then keeps each edge that
 * joins two components. Returns the total weight of the kept edges, or 0 if the
 * input is too large.
 */
uint32_t
kruskal_selection_sort_disjoint_set(const MinimumSpanningTreeEdge *input_edges,
                                    uint32_t edge_count,
                                    uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t smallest_index = i;

    for (uint32_t j = i + 1u; j < edge_count; ++j) {
      if (edges[j].weight < edges[smallest_index].weight) {
        smallest_index = j;
      }
    }

    MinimumSpanningTreeEdge saved_edge = edges[i];
    edges[i] = edges[smallest_index];
    edges[smallest_index] = saved_edge;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with heap sort, then keeps each edge that joins two
 * components. Returns the total weight of the kept edges, or 0 if the input is
 * too large.
 */
uint32_t
kruskal_heapsort_disjoint_set(const MinimumSpanningTreeEdge *input_edges,
                              uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];
  uint32_t component_size[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t start = edge_count / 2u; start > 0u; --start) {
    uint32_t sift_index = start - 1u;

    while (2u * sift_index + 1u < edge_count) {
      uint32_t child_index = 2u * sift_index + 1u;

      if (child_index + 1u < edge_count &&
          edges[child_index + 1u].weight > edges[child_index].weight) {
        ++child_index;
      }

      if (edges[sift_index].weight >= edges[child_index].weight) {
        break;
      }

      MinimumSpanningTreeEdge saved_edge = edges[sift_index];
      edges[sift_index] = edges[child_index];
      edges[child_index] = saved_edge;
      sift_index = child_index;
    }
  }

  for (uint32_t unsorted_count = edge_count; unsorted_count > 1u;
       --unsorted_count) {
    MinimumSpanningTreeEdge saved_edge = edges[0];
    edges[0] = edges[unsorted_count - 1u];
    edges[unsorted_count - 1u] = saved_edge;

    uint32_t sift_index = 0u;
    uint32_t heap_size = unsorted_count - 1u;

    while (2u * sift_index + 1u < heap_size) {
      uint32_t child_index = 2u * sift_index + 1u;

      if (child_index + 1u < heap_size &&
          edges[child_index + 1u].weight > edges[child_index].weight) {
        ++child_index;
      }

      if (edges[sift_index].weight >= edges[child_index].weight) {
        break;
      }

      MinimumSpanningTreeEdge swapped_edge = edges[sift_index];
      edges[sift_index] = edges[child_index];
      edges[child_index] = swapped_edge;
      sift_index = child_index;
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
    component_size[i] = 1u;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      if (component_size[root_u] < component_size[root_v]) {
        uint32_t saved_root = root_u;
        root_u = root_v;
        root_v = saved_root;
      }

      parent[root_v] = root_u;
      component_size[root_u] += component_size[root_v];
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with cocktail shaker sort, then keeps each edge
 * that joins two components. Returns the total weight of the kept edges, or 0
 * if the input is too large.
 */
uint32_t
kruskal_cocktail_sort_disjoint_set(const MinimumSpanningTreeEdge *input_edges,
                                   uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  uint32_t low_bound = 0u;
  uint32_t high_bound = (edge_count > 0u) ? (edge_count - 1u) : 0u;
  uint32_t has_swapped = (edge_count > 1u) ? 1u : 0u;

  while (has_swapped != 0u) {
    has_swapped = 0u;

    for (uint32_t i = low_bound; i < high_bound; ++i) {
      if (edges[i].weight > edges[i + 1u].weight) {
        MinimumSpanningTreeEdge saved_edge = edges[i];
        edges[i] = edges[i + 1u];
        edges[i + 1u] = saved_edge;
        has_swapped = 1u;
      }
    }

    if (has_swapped == 0u || high_bound == 0u) {
      break;
    }

    --high_bound;
    has_swapped = 0u;

    for (uint32_t i = high_bound; i > low_bound; --i) {
      if (edges[i - 1u].weight > edges[i].weight) {
        MinimumSpanningTreeEdge saved_edge = edges[i - 1u];
        edges[i - 1u] = edges[i];
        edges[i] = saved_edge;
        has_swapped = 1u;
      }
    }

    ++low_bound;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight with odd even transposition sort, then keeps each
 * edge that joins two components. Returns the total weight of the kept edges,
 * or 0 if the input is too large.
 */
uint32_t
kruskal_odd_even_sort_disjoint_set(const MinimumSpanningTreeEdge *input_edges,
                                   uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  uint32_t is_sorted = 0u;

  while (is_sorted == 0u) {
    is_sorted = 1u;

    for (uint32_t i = 1u; i + 1u < edge_count; i += 2u) {
      if (edges[i].weight > edges[i + 1u].weight) {
        MinimumSpanningTreeEdge saved_edge = edges[i];
        edges[i] = edges[i + 1u];
        edges[i + 1u] = saved_edge;
        is_sorted = 0u;
      }
    }

    for (uint32_t i = 0u; i + 1u < edge_count; i += 2u) {
      if (edges[i].weight > edges[i + 1u].weight) {
        MinimumSpanningTreeEdge saved_edge = edges[i];
        edges[i] = edges[i + 1u];
        edges[i + 1u] = saved_edge;
        is_sorted = 0u;
      }
    }
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      parent[root_u] = parent[parent[root_u]];
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      parent[root_v] = parent[parent[root_v]];
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by descending weight, then keeps each edge that joins two
 * components. Returns the total weight of the kept edges, which form a maximum
 * spanning forest.
 */
uint32_t
kruskal_maximum_spanning_tree_weight(const MinimumSpanningTreeEdge *input_edges,
                                     uint32_t edge_count,
                                     uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t i = 1u; i < edge_count; ++i) {
    MinimumSpanningTreeEdge key = edges[i];
    uint32_t j = i;

    while (j > 0u && edges[j - 1u].weight < key.weight) {
      edges[j] = edges[j - 1u];
      --j;
    }

    edges[j] = key;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
    }
  }

  return total_weight;
}

/*
 * Sorts the edges by weight, then returns the weight of the last edge that
 * joins two components. Returns the bottleneck weight, or 0 if the input is too
 * large.
 */
uint32_t kruskal_bottleneck_weight(const MinimumSpanningTreeEdge *input_edges,
                                   uint32_t edge_count, uint32_t vertex_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t i = 1u; i < edge_count; ++i) {
    MinimumSpanningTreeEdge key = edges[i];
    uint32_t j = i;

    while (j > 0u && edges[j - 1u].weight > key.weight) {
      edges[j] = edges[j - 1u];
      --j;
    }

    edges[j] = key;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t bottleneck_weight = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      bottleneck_weight = edges[i].weight;
    }
  }

  return bottleneck_weight;
}

/*
 * Adds edges in weight order until only target_component_count components
 * remain. Returns the total weight of the added edges, or 0 if
 * target_component_count is 0 or the input is too large.
 */
uint32_t
kruskal_forest_weight_for_components(const MinimumSpanningTreeEdge *input_edges,
                                     uint32_t edge_count, uint32_t vertex_count,
                                     uint32_t target_component_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT ||
      target_component_count == 0u) {
    return 0u;
  }

  for (uint32_t i = 0u; i < edge_count; ++i) {
    edges[i] = input_edges[i];
  }

  for (uint32_t i = 1u; i < edge_count; ++i) {
    MinimumSpanningTreeEdge key = edges[i];
    uint32_t j = i;

    while (j > 0u && edges[j - 1u].weight > key.weight) {
      edges[j] = edges[j - 1u];
      --j;
    }

    edges[j] = key;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t component_count = vertex_count;
  uint32_t total_weight = 0u;

  for (uint32_t i = 0u;
       i < edge_count && component_count > target_component_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
      --component_count;
    }
  }

  return total_weight;
}

/*
 * Builds the edges from the upper triangle of a weight matrix, then keeps each
 * edge that joins two components. Returns the total weight of the kept edges
 * and writes the number of kept edges to picked_edge_count.
 */
uint32_t kruskal_from_matrix(const uint32_t *weight_matrix,
                             uint32_t vertex_count,
                             uint32_t *picked_edge_count) {
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t edge_count = 0u;

  for (uint32_t from_vertex = 0u; from_vertex < vertex_count; ++from_vertex) {
    for (uint32_t to_vertex = from_vertex + 1u; to_vertex < vertex_count;
         ++to_vertex) {
      uint32_t weight =
          weight_matrix[(size_t)from_vertex * vertex_count + to_vertex];

      if (weight != UINT32_MAX && edge_count < MAX_EDGE_COUNT) {
        edges[edge_count].from_vertex = from_vertex;
        edges[edge_count].to_vertex = to_vertex;
        edges[edge_count].weight = weight;
        ++edge_count;
      }
    }
  }

  for (uint32_t i = 1u; i < edge_count; ++i) {
    MinimumSpanningTreeEdge key = edges[i];
    uint32_t j = i;

    while (j > 0u && edges[j - 1u].weight > key.weight) {
      edges[j] = edges[j - 1u];
      --j;
    }

    edges[j] = key;
  }

  uint32_t parent[MAX_VERTEX_COUNT];

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;
  uint32_t picked_count = 0u;

  for (uint32_t i = 0u; i < edge_count; ++i) {
    uint32_t root_u = edges[i].from_vertex;
    uint32_t root_v = edges[i].to_vertex;

    while (parent[root_u] != root_u) {
      root_u = parent[root_u];
    }

    while (parent[root_v] != root_v) {
      root_v = parent[root_v];
    }

    if (root_u != root_v) {
      parent[root_v] = root_u;
      total_weight += edges[i].weight;
      ++picked_count;
    }
  }

  *picked_edge_count = picked_count;
  return total_weight;
}

/*
 * Builds the spanning forest in Boruvka rounds, where each component takes its
 * cheapest outgoing edge. Returns the total weight of the chosen edges, or 0 if
 * the input is too large.
 */
uint32_t kruskal_boruvka_weight(const MinimumSpanningTreeEdge *input_edges,
                                uint32_t edge_count, uint32_t vertex_count) {
  uint32_t parent[MAX_VERTEX_COUNT];

  if (edge_count > MAX_EDGE_COUNT || vertex_count > MAX_VERTEX_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0u; i < vertex_count; ++i) {
    parent[i] = i;
  }

  uint32_t total_weight = 0u;
  uint32_t has_merged = 1u;

  while (has_merged != 0u) {
    has_merged = 0u;

    uint32_t cheapest_edge_index[MAX_VERTEX_COUNT];

    for (uint32_t i = 0u; i < vertex_count; ++i) {
      cheapest_edge_index[i] = UINT32_MAX;
    }

    for (uint32_t edge_index = 0u; edge_index < edge_count; ++edge_index) {
      uint32_t root_u = input_edges[edge_index].from_vertex;
      uint32_t root_v = input_edges[edge_index].to_vertex;

      while (parent[root_u] != root_u) {
        parent[root_u] = parent[parent[root_u]];
        root_u = parent[root_u];
      }

      while (parent[root_v] != root_v) {
        parent[root_v] = parent[parent[root_v]];
        root_v = parent[root_v];
      }

      if (root_u == root_v) {
        continue;
      }

      uint32_t edge_weight = input_edges[edge_index].weight;

      // Edges are scanned in index order, so a strict comparison keeps the
      // lowest index on ties.
      if (cheapest_edge_index[root_u] == UINT32_MAX ||
          edge_weight < input_edges[cheapest_edge_index[root_u]].weight) {
        cheapest_edge_index[root_u] = edge_index;
      }

      if (cheapest_edge_index[root_v] == UINT32_MAX ||
          edge_weight < input_edges[cheapest_edge_index[root_v]].weight) {
        cheapest_edge_index[root_v] = edge_index;
      }
    }

    for (uint32_t root = 0u; root < vertex_count; ++root) {
      if (cheapest_edge_index[root] == UINT32_MAX) {
        continue;
      }

      uint32_t root_u = input_edges[cheapest_edge_index[root]].from_vertex;
      uint32_t root_v = input_edges[cheapest_edge_index[root]].to_vertex;

      while (parent[root_u] != root_u) {
        root_u = parent[root_u];
      }

      while (parent[root_v] != root_v) {
        root_v = parent[root_v];
      }

      if (root_u != root_v) {
        parent[root_v] = root_u;
        total_weight += input_edges[cheapest_edge_index[root]].weight;
        has_merged = 1u;
      }
    }
  }

  return total_weight;
}

/*
 * Runs every spanning tree variant on the same generated graph and combines
 * their results. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const uint32_t vertex_count = GRAPH_VERTEX_COUNT;
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
  seed ^= (uint32_t)argc * 29u;

  uint32_t weight_matrix[GRAPH_VERTEX_COUNT * GRAPH_VERTEX_COUNT];
  MinimumSpanningTreeEdge edges[MAX_EDGE_COUNT];
  uint32_t edge_count = 0u;

  for (uint32_t i = 0u; i < vertex_count * vertex_count; ++i) {
    weight_matrix[i] = UINT32_MAX;
  }

  for (uint32_t from_vertex = 0u; from_vertex < vertex_count; ++from_vertex) {
    for (uint32_t to_vertex = from_vertex + 1u; to_vertex < vertex_count;
         ++to_vertex) {
      uint32_t mixed_value = from_vertex * 5u + to_vertex * 9u + seed;
      uint32_t is_extra_edge =
          (mixed_value % 4u == 0u && edge_count < MAX_GENERATED_EDGE_COUNT);

      if (to_vertex == from_vertex + 1u || is_extra_edge) {
        uint32_t weight =
            1u + ((from_vertex * 13u + to_vertex * 7u + seed) % 97u);
        weight_matrix[(size_t)from_vertex * vertex_count + to_vertex] = weight;
        weight_matrix[(size_t)to_vertex * vertex_count + from_vertex] = weight;
        edges[edge_count].from_vertex = from_vertex;
        edges[edge_count].to_vertex = to_vertex;
        edges[edge_count].weight = weight;
        ++edge_count;
      }
    }
  }

  uint32_t picked_edge_count = 0u;
  uint32_t weighted_total = 0u;

  weighted_total += kruskal_insertion_rank(edges, edge_count, vertex_count);
  weighted_total += kruskal_shell_halving(edges, edge_count, vertex_count) * 2u;
  weighted_total +=
      kruskal_comb_splitting(edges, edge_count, vertex_count) * 3u;
  weighted_total +=
      kruskal_radix_lsd_rank(edges, edge_count, vertex_count) * 5u;
  weighted_total +=
      kruskal_selection_sort_disjoint_set(edges, edge_count, vertex_count) * 7u;
  weighted_total +=
      kruskal_heapsort_disjoint_set(edges, edge_count, vertex_count) * 11u;
  weighted_total +=
      kruskal_cocktail_sort_disjoint_set(edges, edge_count, vertex_count) * 13u;
  weighted_total +=
      kruskal_odd_even_sort_disjoint_set(edges, edge_count, vertex_count) * 17u;
  weighted_total +=
      kruskal_maximum_spanning_tree_weight(edges, edge_count, vertex_count) *
      19u;
  weighted_total +=
      kruskal_bottleneck_weight(edges, edge_count, vertex_count) * 23u;
  weighted_total += kruskal_forest_weight_for_components(edges, edge_count,
                                                         vertex_count, 3u) *
                    29u;
  weighted_total +=
      kruskal_from_matrix(weight_matrix, vertex_count, &picked_edge_count) *
          31u +
      picked_edge_count;
  uint32_t boruvka_total_weight =
      kruskal_boruvka_weight(edges, edge_count, vertex_count);

  weighted_total += (uint32_t)(argv[0][0] == 0);

  return (int)((weighted_total ^ boruvka_total_weight) & EXIT_CODE_MASK);
}
