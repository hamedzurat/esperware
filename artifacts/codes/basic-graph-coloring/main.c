// @esw loop array char struct bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DEMO_NODE_COUNT 12u
#define MAX_NODE_COUNT 32u
#define MAX_NEIGHBOR_ENTRIES 1024u
#define UNCOLORED_VALUE UINT32_MAX
#define COLOR_LIMIT 32u
#define ACCUMULATOR_MULTIPLIER 31u
#define PAIR_HASH_NODE_FACTOR 13u
#define PAIR_HASH_OTHER_FACTOR 7u
#define EDGE_SKIP_MODULUS 3u
#define BACKTRACK_COLOR_LIMIT 4u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  size_t node_count;
  uint32_t offsets[MAX_NODE_COUNT + 1u];
  uint32_t neighbors[MAX_NEIGHBOR_ENTRIES];
} ColorCsr;

typedef struct {
  size_t node_count;
  uint32_t colors[MAX_NODE_COUNT];
} ColorResult;

/*
 * Returns the lowest color index whose bit is not set in mask, or COLOR_LIMIT
 * if all are set.
 */
static uint32_t color_first_free_mask(uint32_t mask) {
  uint32_t color = 0u;

  while (color < COLOR_LIMIT && ((mask >> color) & 0x1u) != 0u) {
    color++;
  }

  return color;
}

/*
 * Returns the number of colors used, which is one more than the highest color
 * assigned.
 */
static uint32_t color_max_used(const uint32_t *colors, size_t node_count) {
  uint32_t best = 0u;

  for (size_t i = 0u; i < node_count; i++) {
    if (colors[i] != UINT32_MAX && colors[i] + 1u > best) {
      best = colors[i] + 1u;
    }
  }

  return best;
}

/*
 * Colors the nodes greedily in index order.
 * Returns the number of colors used.
 */
static uint32_t color_greedy_natural(const uint8_t *adjacency_matrix,
                                     size_t node_count, uint32_t *out_colors) {
  for (size_t i = 0u; i < node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  for (size_t node = 0u; node < node_count; node++) {
    bool used[COLOR_LIMIT] = {false};

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u &&
          out_colors[neighbor] < COLOR_LIMIT) {
        used[out_colors[neighbor]] = true;
      }
    }

    uint32_t color = 0u;
    while (color < COLOR_LIMIT && used[color]) {
      color++;
    }
    out_colors[node] = color;
  }

  return color_max_used(out_colors, node_count);
}

/*
 * Colors the nodes greedily in index order, tracking forbidden colors as a bit
 * mask. Returns the number of colors used.
 */
static uint32_t color_greedy_bitset(const uint8_t *adjacency_matrix,
                                    size_t node_count, uint32_t *out_colors) {
  for (size_t i = 0u; i < node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  for (size_t node = 0u; node < node_count; node++) {
    uint32_t forbidden_colors = 0u;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u &&
          out_colors[neighbor] < COLOR_LIMIT) {
        forbidden_colors |= (1u << out_colors[neighbor]);
      }
    }
    out_colors[node] = color_first_free_mask(forbidden_colors);
  }

  return color_max_used(out_colors, node_count);
}

/*
 * Colors the nodes greedily in index order, reading neighbors from a CSR graph.
 * Returns the number of colors used.
 */
static uint32_t color_greedy_csr(const ColorCsr *graph, uint32_t *out_colors) {
  for (size_t i = 0u; i < graph->node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  for (size_t node = 0u; node < graph->node_count; node++) {
    uint32_t forbidden_colors = 0u;

    for (uint32_t edge_index = graph->offsets[node];
         edge_index < graph->offsets[node + 1u]; edge_index++) {
      uint32_t neighbor = graph->neighbors[edge_index];

      if (out_colors[neighbor] < COLOR_LIMIT) {
        forbidden_colors |= (1u << out_colors[neighbor]);
      }
    }
    out_colors[node] = color_first_free_mask(forbidden_colors);
  }

  return color_max_used(out_colors, graph->node_count);
}

/*
 * Colors the nodes in descending degree order (Welsh-Powell).
 * Returns the number of colors used.
 */
static uint32_t color_welsh_powell(const uint8_t *adjacency_matrix,
                                   size_t node_count, uint32_t *out_colors) {
  size_t order[MAX_NODE_COUNT];
  uint32_t degrees[MAX_NODE_COUNT] = {0};

  for (size_t node = 0u; node < node_count; node++) {
    order[node] = node;
    out_colors[node] = UINT32_MAX;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      degrees[node] +=
          (uint32_t)(adjacency_matrix[node * node_count + neighbor] != 0u);
    }
  }

  for (size_t i = 1u; i < node_count; i++) {
    size_t key_node = order[i];
    size_t j = i;

    while (j > 0u && degrees[order[j - 1u]] < degrees[key_node]) {
      order[j] = order[j - 1u];
      j--;
    }
    order[j] = key_node;
  }

  for (size_t i = 0u; i < node_count; i++) {
    size_t node = order[i];
    uint32_t forbidden_colors = 0u;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u &&
          out_colors[neighbor] < COLOR_LIMIT) {
        forbidden_colors |= (1u << out_colors[neighbor]);
      }
    }
    out_colors[node] = color_first_free_mask(forbidden_colors);
  }

  return color_max_used(out_colors, node_count);
}

/*
 * Colors the nodes in reverse smallest-last removal order.
 * Returns the number of colors used.
 */
static uint32_t color_smallest_last(const uint8_t *adjacency_matrix,
                                    size_t node_count, uint32_t *out_colors) {
  bool removed[MAX_NODE_COUNT] = {false};
  uint32_t degrees[MAX_NODE_COUNT] = {0};
  size_t order[MAX_NODE_COUNT];

  for (size_t node = 0u; node < node_count; node++) {
    out_colors[node] = UINT32_MAX;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      degrees[node] +=
          (uint32_t)(adjacency_matrix[node * node_count + neighbor] != 0u);
    }
  }

  for (size_t step = 0u; step < node_count; step++) {
    size_t picked_node = node_count;

    for (size_t node = 0u; node < node_count; node++) {
      if (!removed[node] &&
          (picked_node == node_count || degrees[node] < degrees[picked_node])) {
        picked_node = node;
      }
    }
    removed[picked_node] = true;
    order[node_count - 1u - step] = picked_node;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (!removed[neighbor] &&
          adjacency_matrix[picked_node * node_count + neighbor] != 0u) {
        degrees[neighbor]--;
      }
    }
  }

  for (size_t i = 0u; i < node_count; i++) {
    size_t node = order[i];
    uint32_t forbidden_colors = 0u;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u &&
          out_colors[neighbor] < COLOR_LIMIT) {
        forbidden_colors |= (1u << out_colors[neighbor]);
      }
    }
    out_colors[node] = color_first_free_mask(forbidden_colors);
  }

  return color_max_used(out_colors, node_count);
}

/*
 * Colors the nodes by saturation degree, breaking ties by degree (DSatur).
 * Returns the number of colors used.
 */
static uint32_t color_dsatur(const uint8_t *adjacency_matrix, size_t node_count,
                             uint32_t *out_colors) {
  uint32_t saturation_mask[MAX_NODE_COUNT] = {0};
  uint32_t saturation_degree[MAX_NODE_COUNT] = {0};
  uint32_t degrees[MAX_NODE_COUNT] = {0};

  for (size_t node = 0u; node < node_count; node++) {
    out_colors[node] = UINT32_MAX;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      degrees[node] +=
          (uint32_t)(adjacency_matrix[node * node_count + neighbor] != 0u);
    }
  }

  for (size_t step = 0u; step < node_count; step++) {
    size_t best_node = node_count;

    for (size_t node = 0u; node < node_count; node++) {
      if (out_colors[node] != UINT32_MAX) {
        continue;
      }
      if (best_node == node_count ||
          saturation_degree[node] > saturation_degree[best_node] ||
          (saturation_degree[node] == saturation_degree[best_node] &&
           degrees[node] > degrees[best_node])) {
        best_node = node;
      }
    }

    uint32_t color = color_first_free_mask(saturation_mask[best_node]);
    out_colors[best_node] = color;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[best_node * node_count + neighbor] != 0u &&
          out_colors[neighbor] == UINT32_MAX &&
          ((saturation_mask[neighbor] >> color) & 0x1u) == 0u) {
        saturation_mask[neighbor] |= (1u << color);
        saturation_degree[neighbor]++;
      }
    }
  }

  return color_max_used(out_colors, node_count);
}

/*
 * Colors the nodes one independent class at a time (recursive largest first).
 * Returns the number of color classes used.
 */
static uint32_t color_rlf_class(const uint8_t *adjacency_matrix,
                                size_t node_count, uint32_t *out_colors) {
  uint32_t colored_count = 0u;
  uint32_t current_color = 0u;

  for (size_t i = 0u; i < node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  while (colored_count < node_count) {
    bool available[MAX_NODE_COUNT];

    for (size_t i = 0u; i < node_count; i++) {
      available[i] = (out_colors[i] == UINT32_MAX);
    }

    for (;;) {
      size_t picked_node = node_count;
      uint32_t best_degree = 0u;

      for (size_t node = 0u; node < node_count; node++) {
        if (!available[node]) {
          continue;
        }

        uint32_t degree = 0u;
        for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
          degree +=
              (uint32_t)(available[neighbor] &&
                         adjacency_matrix[node * node_count + neighbor] != 0u);
        }
        if (picked_node == node_count || degree > best_degree) {
          picked_node = node;
          best_degree = degree;
        }
      }

      if (picked_node == node_count) {
        break;
      }

      out_colors[picked_node] = current_color;
      colored_count++;
      available[picked_node] = false;

      for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
        if (adjacency_matrix[picked_node * node_count + neighbor] != 0u) {
          available[neighbor] = false;
        }
      }
    }

    current_color++;
  }

  return current_color;
}

/*
 * Checks bipartiteness with a breadth-first search, coloring each component
 * with 0 and 1. Returns 1 if the graph is bipartite, otherwise 0.
 */
static uint32_t color_bipartite_bfs(const uint8_t *adjacency_matrix,
                                    size_t node_count, uint32_t *out_colors) {
  uint32_t queue[MAX_NODE_COUNT];

  for (size_t i = 0u; i < node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  for (size_t start_node = 0u; start_node < node_count; start_node++) {
    if (out_colors[start_node] != UINT32_MAX) {
      continue;
    }

    size_t head = 0u;
    size_t tail = 0u;
    out_colors[start_node] = 0u;
    queue[tail++] = (uint32_t)start_node;

    while (head < tail) {
      size_t node = queue[head++];

      for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
        if (adjacency_matrix[node * node_count + neighbor] == 0u) {
          continue;
        }
        if (out_colors[neighbor] == UINT32_MAX) {
          out_colors[neighbor] = out_colors[node] ^ 1u;
          queue[tail++] = (uint32_t)neighbor;
        } else if (out_colors[neighbor] == out_colors[node]) {
          return 0u;
        }
      }
    }
  }

  return 1u;
}

/*
 * Checks bipartiteness with a depth-first search, coloring each component with
 * 0 and 1. Returns 1 if the graph is bipartite, otherwise 0.
 */
static uint32_t color_bipartite_dfs(const uint8_t *adjacency_matrix,
                                    size_t node_count, uint32_t *out_colors) {
  uint32_t stack[MAX_NODE_COUNT];

  for (size_t i = 0u; i < node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  for (size_t start_node = 0u; start_node < node_count; start_node++) {
    if (out_colors[start_node] != UINT32_MAX) {
      continue;
    }

    size_t stack_size = 0u;
    out_colors[start_node] = 0u;
    stack[stack_size++] = (uint32_t)start_node;

    while (stack_size > 0u) {
      size_t node = stack[--stack_size];

      for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
        if (adjacency_matrix[node * node_count + neighbor] == 0u) {
          continue;
        }
        if (out_colors[neighbor] == UINT32_MAX) {
          out_colors[neighbor] = out_colors[node] ^ 1u;
          stack[stack_size++] = (uint32_t)neighbor;
        } else if (out_colors[neighbor] == out_colors[node]) {
          return 0u;
        }
      }
    }
  }

  return 1u;
}

/*
 * Returns true if node can take color, meaning no adjacent node already has
 * that color.
 */
static bool color_can_assign(const uint8_t *adjacency_matrix, size_t node_count,
                             const uint32_t *colors, size_t node,
                             uint32_t color) {
  for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
    if (adjacency_matrix[node * node_count + neighbor] != 0u &&
        colors[neighbor] == color) {
      return false;
    }
  }

  return true;
}

/*
 * Tries to color the graph with color_limit colors by recursive backtracking.
 * Returns true if a coloring exists.
 */
static bool color_m_backtrack_rec(const uint8_t *adjacency_matrix,
                                  size_t node_count, uint32_t color_limit,
                                  size_t node, uint32_t *colors) {
  if (node == node_count) {
    return true;
  }

  for (uint32_t color = 0u; color < color_limit; color++) {
    if (color_can_assign(adjacency_matrix, node_count, colors, node, color)) {
      colors[node] = color;
      if (color_m_backtrack_rec(adjacency_matrix, node_count, color_limit,
                                node + 1u, colors)) {
        return true;
      }
      colors[node] = UINT32_MAX;
    }
  }

  return false;
}

/*
 * Tries to color the graph with color_limit colors by iterative backtracking.
 * Returns true if a coloring exists.
 */
static bool color_m_backtrack_iter(const uint8_t *adjacency_matrix,
                                   size_t node_count, uint32_t color_limit,
                                   uint32_t *colors) {
  for (size_t i = 0u; i < node_count; i++) {
    colors[i] = UINT32_MAX;
  }

  size_t node = 0u;
  for (;;) {
    uint32_t first_color =
        (colors[node] == UINT32_MAX) ? 0u : (colors[node] + 1u);
    bool placed = false;

    for (uint32_t color = first_color; color < color_limit; color++) {
      if (color_can_assign(adjacency_matrix, node_count, colors, node, color)) {
        colors[node] = color;
        placed = true;
        break;
      }
    }

    if (placed) {
      node++;
      if (node == node_count) {
        return true;
      }
    } else {
      colors[node] = UINT32_MAX;
      if (node == 0u) {
        return false;
      }
      node--;
    }
  }
}

/*
 * Checks that every node is colored and no edge joins two nodes of the same
 * color. Returns the number of colors used, or 0 if the coloring is invalid.
 */
static uint32_t color_validate_count(const uint8_t *adjacency_matrix,
                                     size_t node_count,
                                     const uint32_t *colors) {
  for (size_t node = 0u; node < node_count; node++) {
    if (colors[node] == UINT32_MAX) {
      return 0u;
    }
    for (size_t neighbor = node + 1u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u &&
          colors[node] == colors[neighbor]) {
        return 0u;
      }
    }
  }

  return color_max_used(colors, node_count);
}

/*
 * Colors the nodes in index order, giving each node the free color that the
 * fewest earlier nodes use. Returns the number of colors used.
 */
uint32_t color_least_used_greedy(const uint8_t *adjacency_matrix,
                                 size_t node_count, uint32_t *out_colors) {
  uint32_t usage_counts[COLOR_LIMIT] = {0};

  for (size_t i = 0u; i < node_count; i++) {
    out_colors[i] = UINT32_MAX;
  }

  for (size_t node = 0u; node < node_count; node++) {
    uint32_t forbidden_colors = 0u;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u &&
          out_colors[neighbor] < COLOR_LIMIT) {
        forbidden_colors |= (1u << out_colors[neighbor]);
      }
    }

    uint32_t chosen_color = COLOR_LIMIT;
    for (uint32_t color = 0u; color < COLOR_LIMIT; color++) {
      bool is_forbidden = ((forbidden_colors >> color) & 0x1u) != 0u;

      if (!is_forbidden && (chosen_color == COLOR_LIMIT ||
                            usage_counts[color] < usage_counts[chosen_color])) {
        chosen_color = color;
      }
    }

    out_colors[node] = chosen_color;
    if (chosen_color < COLOR_LIMIT) {
      usage_counts[chosen_color]++;
    }
  }

  return color_max_used(out_colors, node_count);
}

int main(int argc, char **argv) {
  const size_t node_count = DEMO_NODE_COUNT;
  uint32_t seed = (uint32_t)argc;

  if (argc > 0 && argv != NULL && argv[0] != NULL) {
    seed ^= (uint32_t)(unsigned char)argv[0][0];
  }

  uint8_t adjacency_matrix[DEMO_NODE_COUNT * DEMO_NODE_COUNT] = {0};

  for (size_t node = 0u; node < node_count; node++) {
    for (size_t other_node = node + 1u; other_node < node_count; other_node++) {
      uint32_t pair_hash =
          (uint32_t)(node * PAIR_HASH_NODE_FACTOR +
                     other_node * PAIR_HASH_OTHER_FACTOR + seed);

      if ((pair_hash % EDGE_SKIP_MODULUS) == 0u || (other_node == node + 1u)) {
        adjacency_matrix[node * node_count + other_node] = 1u;
        adjacency_matrix[other_node * node_count + node] = 1u;
      }
    }
  }

  ColorCsr csr_graph = {0};
  csr_graph.node_count = node_count;

  uint32_t csr_position = 0u;
  for (size_t node = 0u; node < node_count; node++) {
    csr_graph.offsets[node] = csr_position;

    for (size_t neighbor = 0u; neighbor < node_count; neighbor++) {
      if (adjacency_matrix[node * node_count + neighbor] != 0u) {
        csr_graph.neighbors[csr_position++] = (uint32_t)neighbor;
      }
    }
  }
  csr_graph.offsets[node_count] = csr_position;

  ColorResult result = {0};
  result.node_count = node_count;

  uint32_t accumulator = 0u;
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      color_greedy_natural(adjacency_matrix, node_count, result.colors);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      color_validate_count(adjacency_matrix, node_count, result.colors);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      color_greedy_bitset(adjacency_matrix, node_count, result.colors);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                color_greedy_csr(&csr_graph, result.colors);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                color_welsh_powell(adjacency_matrix, node_count, result.colors);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      color_smallest_last(adjacency_matrix, node_count, result.colors);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                color_dsatur(adjacency_matrix, node_count, result.colors);
  accumulator = accumulator * ACCUMULATOR_MULTIPLIER +
                color_rlf_class(adjacency_matrix, node_count, result.colors);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      color_bipartite_bfs(adjacency_matrix, node_count, result.colors);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      color_bipartite_dfs(adjacency_matrix, node_count, result.colors);

  for (size_t i = 0u; i < node_count; i++) {
    result.colors[i] = UINT32_MAX;
  }

  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      (uint32_t)color_m_backtrack_rec(adjacency_matrix, node_count,
                                      BACKTRACK_COLOR_LIMIT, 0u, result.colors);
  accumulator =
      accumulator * ACCUMULATOR_MULTIPLIER +
      (uint32_t)color_m_backtrack_iter(adjacency_matrix, node_count,
                                       BACKTRACK_COLOR_LIMIT, result.colors);
  accumulator ^=
      (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u
                                                                       : 0u;

  uint32_t least_used_colors[MAX_NODE_COUNT];
  uint32_t least_used_color_count =
      color_least_used_greedy(adjacency_matrix, node_count, least_used_colors);

  return (int)((accumulator ^ least_used_color_count) & EXIT_CODE_MASK);
}
