// @esw loop signed array static_local char struct
#include <stddef.h>
#include <stdint.h>

#define BEST_FIRST_MAX_NODES 64u
#define BEST_FIRST_MAX_HEAP 128u
#define BEST_FIRST_INFINITY UINT32_MAX
#define BEST_FIRST_BUCKET_COUNT 64u
#define BEST_FIRST_BUCKET_CAPACITY 8u

struct BestFirstCompressedSparseRow {
  const uint32_t *row_ptr;
  const uint32_t *column_indices;
  const uint32_t *edge_weights;
  uint32_t node_count;
};

struct BestFirstHeapItem {
  uint32_t node;
  uint32_t score;
};

struct BestFirstCoordinate {
  int32_t x;
  int32_t y;
};

/*
 * Returns the absolute difference between two values.
 */
static uint32_t best_first_absolute_difference(int32_t first_value,
                                               int32_t second_value) {
  int64_t difference = (int64_t)first_value - (int64_t)second_value;

  return (uint32_t)(difference < 0 ? -difference : difference);
}

/*
 * Returns the Manhattan distance from current_node to destination_node.
 */
static uint32_t
best_first_manhattan_heuristic(const struct BestFirstCoordinate *coordinates,
                               uint32_t current_node,
                               uint32_t destination_node) {
  return best_first_absolute_difference(coordinates[current_node].x,
                                        coordinates[destination_node].x) +
         best_first_absolute_difference(coordinates[current_node].y,
                                        coordinates[destination_node].y);
}

/*
 * Returns the Chebyshev distance from current_node to destination_node.
 */
static uint32_t
best_first_chebyshev_heuristic(const struct BestFirstCoordinate *coordinates,
                               uint32_t current_node,
                               uint32_t destination_node) {
  uint32_t x_distance = best_first_absolute_difference(
      coordinates[current_node].x, coordinates[destination_node].x);
  uint32_t y_distance = best_first_absolute_difference(
      coordinates[current_node].y, coordinates[destination_node].y);

  return x_distance > y_distance ? x_distance : y_distance;
}

/*
 * Returns the squared Euclidean distance from current_node to destination_node.
 */
static uint32_t best_first_squared_euclidean_heuristic(
    const struct BestFirstCoordinate *coordinates, uint32_t current_node,
    uint32_t destination_node) {
  uint32_t x_distance = best_first_absolute_difference(
      coordinates[current_node].x, coordinates[destination_node].x);
  uint32_t y_distance = best_first_absolute_difference(
      coordinates[current_node].y, coordinates[destination_node].y);

  return x_distance * x_distance + y_distance * y_distance;
}

/*
 * Pushes a node and its score onto a binary min-heap ordered by score.
 */
static void best_first_heap_push(struct BestFirstHeapItem *heap,
                                 uint32_t *heap_size, uint32_t node,
                                 uint32_t score) {
  uint32_t index = (*heap_size)++;

  while (index > 0u) {
    uint32_t parent_index = (index - 1u) / 2u;

    if (heap[parent_index].score <= score) {
      break;
    }

    heap[index] = heap[parent_index];
    index = parent_index;
  }

  heap[index].node = node;
  heap[index].score = score;
}

/*
 * Removes the item with the lowest score from the heap and returns it.
 */
static struct BestFirstHeapItem
best_first_heap_pop(struct BestFirstHeapItem *heap, uint32_t *heap_size) {
  struct BestFirstHeapItem top_item = heap[0];
  struct BestFirstHeapItem last_item = heap[--(*heap_size)];
  uint32_t index = 0u;

  while (2u * index + 1u < *heap_size) {
    uint32_t child_index = 2u * index + 1u;

    if (child_index + 1u < *heap_size &&
        heap[child_index + 1u].score < heap[child_index].score) {
      ++child_index;
    }

    if (last_item.score <= heap[child_index].score) {
      break;
    }

    heap[index] = heap[child_index];
    index = child_index;
  }

  if (*heap_size > 0u) {
    heap[index] = last_item;
  }

  return top_item;
}

/*
 * Runs best-first search by scanning every open node for the lowest Manhattan
 * score on each step. Returns the number of nodes visited.
 */
static uint32_t best_first_linear_scan_manhattan(
    const struct BestFirstCompressedSparseRow *graph,
    const struct BestFirstCoordinate *coordinates, uint32_t source_node,
    uint32_t destination_node) {
  uint8_t state[BEST_FIRST_MAX_NODES];
  uint32_t score[BEST_FIRST_MAX_NODES];

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    state[i] = 0u;
    score[i] = BEST_FIRST_INFINITY;
  }

  state[source_node] = 1u;
  score[source_node] = best_first_manhattan_heuristic(coordinates, source_node,
                                                      destination_node);

  uint32_t visit_count = 0u;

  while (visit_count < graph->node_count) {
    uint32_t best_node = BEST_FIRST_INFINITY;

    for (uint32_t i = 0u; i < graph->node_count; ++i) {
      if (state[i] == 1u &&
          (best_node == BEST_FIRST_INFINITY || score[i] < score[best_node])) {
        best_node = i;
      }
    }

    if (best_node == BEST_FIRST_INFINITY) {
      break;
    }

    state[best_node] = 2u;
    ++visit_count;

    if (best_node == destination_node) {
      return visit_count;
    }

    for (uint32_t edge_index = graph->row_ptr[best_node];
         edge_index < graph->row_ptr[best_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (state[target_node] == 0u) {
        state[target_node] = 1u;
        score[target_node] = best_first_manhattan_heuristic(
            coordinates, target_node, destination_node);
      }
    }
  }

  return visit_count;
}

/*
 * Runs best-first search with a binary heap and the Manhattan heuristic.
 * Returns the number of nodes popped from the heap.
 */
static uint32_t
best_first_heap_manhattan(const struct BestFirstCompressedSparseRow *graph,
                          const struct BestFirstCoordinate *coordinates,
                          uint32_t source_node, uint32_t destination_node) {
  uint8_t seen[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem heap[BEST_FIRST_MAX_HEAP];
  uint32_t heap_size = 0u;
  uint32_t visit_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  best_first_heap_push(heap, &heap_size, source_node,
                       best_first_manhattan_heuristic(coordinates, source_node,
                                                      destination_node));

  while (heap_size > 0u) {
    struct BestFirstHeapItem current_item =
        best_first_heap_pop(heap, &heap_size);

    ++visit_count;

    if (current_item.node == destination_node) {
      return visit_count;
    }

    for (uint32_t edge_index = graph->row_ptr[current_item.node];
         edge_index < graph->row_ptr[current_item.node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (seen[target_node] == 0u && heap_size < BEST_FIRST_MAX_HEAP) {
        seen[target_node] = 1u;
        best_first_heap_push(heap, &heap_size, target_node,
                             best_first_manhattan_heuristic(
                                 coordinates, target_node, destination_node));
      }
    }
  }

  return visit_count;
}

/*
 * Runs best-first search with a binary heap and the Chebyshev heuristic.
 * Returns the number of nodes popped from the heap.
 */
static uint32_t
best_first_heap_chebyshev(const struct BestFirstCompressedSparseRow *graph,
                          const struct BestFirstCoordinate *coordinates,
                          uint32_t source_node, uint32_t destination_node) {
  uint8_t seen[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem heap[BEST_FIRST_MAX_HEAP];
  uint32_t heap_size = 0u;
  uint32_t visit_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  best_first_heap_push(heap, &heap_size, source_node,
                       best_first_chebyshev_heuristic(coordinates, source_node,
                                                      destination_node));

  while (heap_size > 0u) {
    struct BestFirstHeapItem current_item =
        best_first_heap_pop(heap, &heap_size);

    ++visit_count;

    if (current_item.node == destination_node) {
      return visit_count;
    }

    for (uint32_t edge_index = graph->row_ptr[current_item.node];
         edge_index < graph->row_ptr[current_item.node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (seen[target_node] == 0u && heap_size < BEST_FIRST_MAX_HEAP) {
        seen[target_node] = 1u;
        best_first_heap_push(heap, &heap_size, target_node,
                             best_first_chebyshev_heuristic(
                                 coordinates, target_node, destination_node));
      }
    }
  }

  return visit_count;
}

/*
 * Runs best-first search with a binary heap and the squared Euclidean
 * heuristic. Returns the number of nodes popped from the heap.
 */
static uint32_t best_first_heap_squared_euclidean(
    const struct BestFirstCompressedSparseRow *graph,
    const struct BestFirstCoordinate *coordinates, uint32_t source_node,
    uint32_t destination_node) {
  uint8_t seen[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem heap[BEST_FIRST_MAX_HEAP];
  uint32_t heap_size = 0u;
  uint32_t visit_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  best_first_heap_push(heap, &heap_size, source_node,
                       best_first_squared_euclidean_heuristic(
                           coordinates, source_node, destination_node));

  while (heap_size > 0u) {
    struct BestFirstHeapItem current_item =
        best_first_heap_pop(heap, &heap_size);

    ++visit_count;

    if (current_item.node == destination_node) {
      return visit_count;
    }

    for (uint32_t edge_index = graph->row_ptr[current_item.node];
         edge_index < graph->row_ptr[current_item.node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (seen[target_node] == 0u && heap_size < BEST_FIRST_MAX_HEAP) {
        seen[target_node] = 1u;
        best_first_heap_push(heap, &heap_size, target_node,
                             best_first_squared_euclidean_heuristic(
                                 coordinates, target_node, destination_node));
      }
    }
  }

  return visit_count;
}

/*
 * Runs best-first search with a sorted array as the open list and the Manhattan
 * heuristic. Returns the number of nodes popped from the array.
 */
static uint32_t
best_first_sorted_array(const struct BestFirstCompressedSparseRow *graph,
                        const struct BestFirstCoordinate *coordinates,
                        uint32_t source_node, uint32_t destination_node) {
  uint8_t seen[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem items[BEST_FIRST_MAX_NODES];
  uint32_t item_count = 0u;
  uint32_t visit_count = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  items[item_count].node = source_node;
  items[item_count++].score = best_first_manhattan_heuristic(
      coordinates, source_node, destination_node);

  while (item_count > 0u) {
    uint32_t current_node = items[--item_count].node;

    ++visit_count;

    if (current_node == destination_node) {
      return visit_count;
    }

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (seen[target_node] == 0u) {
        seen[target_node] = 1u;

        uint32_t candidate_score = best_first_manhattan_heuristic(
            coordinates, target_node, destination_node);
        uint32_t insert_index = item_count++;

        while (insert_index > 0u &&
               items[insert_index - 1u].score < candidate_score) {
          items[insert_index] = items[insert_index - 1u];
          --insert_index;
        }

        items[insert_index].node = target_node;
        items[insert_index].score = candidate_score;
      }
    }
  }

  return visit_count;
}

/*
 * Runs greedy best-first search over an adjacency matrix with the Manhattan
 * heuristic. Returns the number of nodes visited.
 */
static uint32_t best_first_adjacency_matrix_greedy(
    const uint8_t *adjacency, uint32_t node_count,
    const struct BestFirstCoordinate *coordinates, uint32_t source_node,
    uint32_t destination_node) {
  uint8_t state[BEST_FIRST_MAX_NODES];
  uint32_t heuristics[BEST_FIRST_MAX_NODES];

  for (uint32_t i = 0u; i < node_count; ++i) {
    state[i] = 0u;
    heuristics[i] =
        best_first_manhattan_heuristic(coordinates, i, destination_node);
  }

  state[source_node] = 1u;

  uint32_t visit_count = 0u;

  while (visit_count < node_count) {
    uint32_t best_node = BEST_FIRST_INFINITY;

    for (uint32_t i = 0u; i < node_count; ++i) {
      if (state[i] == 1u && (best_node == BEST_FIRST_INFINITY ||
                             heuristics[i] < heuristics[best_node])) {
        best_node = i;
      }
    }

    if (best_node == BEST_FIRST_INFINITY) {
      break;
    }

    state[best_node] = 2u;
    ++visit_count;

    if (best_node == destination_node) {
      return visit_count;
    }

    size_t row_start_index = (size_t)best_node * (size_t)node_count;

    for (uint32_t target_node = 0u; target_node < node_count; ++target_node) {
      if (adjacency[row_start_index + (size_t)target_node] != 0u &&
          state[target_node] == 0u) {
        state[target_node] = 1u;
      }
    }
  }

  return visit_count;
}

/*
 * Runs A* with a binary heap, scaling the Manhattan heuristic by
 * heuristic_weight. Returns the path cost to destination_node, or
 * BEST_FIRST_INFINITY if it is not reached.
 */
static uint32_t
best_first_astar_weighted_heap(const struct BestFirstCompressedSparseRow *graph,
                               const struct BestFirstCoordinate *coordinates,
                               uint32_t source_node, uint32_t destination_node,
                               uint32_t heuristic_weight) {
  uint32_t path_costs[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem heap[BEST_FIRST_MAX_HEAP];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    path_costs[i] = BEST_FIRST_INFINITY;
  }

  path_costs[source_node] = 0u;
  best_first_heap_push(heap, &heap_size, source_node,
                       heuristic_weight *
                           best_first_manhattan_heuristic(
                               coordinates, source_node, destination_node));

  while (heap_size > 0u) {
    struct BestFirstHeapItem current_item =
        best_first_heap_pop(heap, &heap_size);
    uint32_t current_node = current_item.node;

    if (current_node == destination_node) {
      return path_costs[destination_node];
    }

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];
      uint32_t candidate_cost =
          path_costs[current_node] + graph->edge_weights[edge_index];

      if (candidate_cost < path_costs[target_node] &&
          heap_size < BEST_FIRST_MAX_HEAP) {
        path_costs[target_node] = candidate_cost;
        best_first_heap_push(
            heap, &heap_size, target_node,
            candidate_cost + heuristic_weight * best_first_manhattan_heuristic(
                                                    coordinates, target_node,
                                                    destination_node));
      }
    }
  }

  return BEST_FIRST_INFINITY;
}

/*
 * Runs A* with a binary heap and an unscaled Manhattan heuristic.
 * Returns the path cost to destination_node, or BEST_FIRST_INFINITY if it is
 * not reached.
 */
static uint32_t
best_first_astar_heap(const struct BestFirstCompressedSparseRow *graph,
                      const struct BestFirstCoordinate *coordinates,
                      uint32_t source_node, uint32_t destination_node) {
  return best_first_astar_weighted_heap(graph, coordinates, source_node,
                                        destination_node, 1u);
}

/*
 * Runs A* with a binary heap and a Manhattan heuristic scaled by two.
 * Returns the path cost to destination_node, or BEST_FIRST_INFINITY if it is
 * not reached.
 */
static uint32_t
best_first_weighted_astar(const struct BestFirstCompressedSparseRow *graph,
                          const struct BestFirstCoordinate *coordinates,
                          uint32_t source_node, uint32_t destination_node) {
  return best_first_astar_weighted_heap(graph, coordinates, source_node,
                                        destination_node, 2u);
}

/*
 * Runs greedy best-first search with buckets keyed by the low bits of the
 * Manhattan heuristic. Returns the number of nodes visited.
 */
static uint32_t
best_first_bucket_greedy(const struct BestFirstCompressedSparseRow *graph,
                         const struct BestFirstCoordinate *coordinates,
                         uint32_t source_node, uint32_t destination_node) {
  uint8_t seen[BEST_FIRST_MAX_NODES];
  uint32_t buckets[BEST_FIRST_BUCKET_COUNT][BEST_FIRST_BUCKET_CAPACITY];
  uint32_t bucket_sizes[BEST_FIRST_BUCKET_COUNT];

  for (uint32_t i = 0u; i < BEST_FIRST_BUCKET_COUNT; ++i) {
    bucket_sizes[i] = 0u;
  }

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  uint32_t start_bucket = best_first_manhattan_heuristic(
                              coordinates, source_node, destination_node) &
                          (BEST_FIRST_BUCKET_COUNT - 1u);

  seen[source_node] = 1u;
  buckets[start_bucket][bucket_sizes[start_bucket]++] = source_node;

  uint32_t visit_count = 0u;

  for (uint32_t bucket_index = 0u; bucket_index < BEST_FIRST_BUCKET_COUNT;) {
    if (bucket_sizes[bucket_index] == 0u) {
      ++bucket_index;
      continue;
    }

    uint32_t current_node = buckets[bucket_index][--bucket_sizes[bucket_index]];

    ++visit_count;

    if (current_node == destination_node) {
      return visit_count;
    }

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (seen[target_node] == 0u) {
        seen[target_node] = 1u;

        uint32_t target_bucket =
            best_first_manhattan_heuristic(coordinates, target_node,
                                           destination_node) &
            (BEST_FIRST_BUCKET_COUNT - 1u);

        if (bucket_sizes[target_bucket] < BEST_FIRST_BUCKET_CAPACITY) {
          buckets[target_bucket][bucket_sizes[target_bucket]++] = target_node;

          if (target_bucket < bucket_index) {
            bucket_index = target_bucket;
          }
        }
      }
    }
  }

  return visit_count;
}

/*
 * Runs best-first search with parent links, then sums the edge weights along
 * the path found. Returns the total path weight, or 0 if the destination is not
 * reached.
 */
static uint32_t
best_first_heap_parent_cost(const struct BestFirstCompressedSparseRow *graph,
                            const struct BestFirstCoordinate *coordinates,
                            uint32_t source_node, uint32_t destination_node) {
  uint32_t parents[BEST_FIRST_MAX_NODES];
  uint32_t parent_edge_weights[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem heap[BEST_FIRST_MAX_HEAP];
  uint32_t heap_size = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    parents[i] = BEST_FIRST_INFINITY;
    parent_edge_weights[i] = 0u;
  }

  parents[source_node] = source_node;
  best_first_heap_push(heap, &heap_size, source_node,
                       best_first_manhattan_heuristic(coordinates, source_node,
                                                      destination_node));

  while (heap_size > 0u) {
    uint32_t current_node = best_first_heap_pop(heap, &heap_size).node;

    if (current_node == destination_node) {
      break;
    }

    for (uint32_t edge_index = graph->row_ptr[current_node];
         edge_index < graph->row_ptr[current_node + 1u]; ++edge_index) {
      uint32_t target_node = graph->column_indices[edge_index];

      if (parents[target_node] == BEST_FIRST_INFINITY &&
          heap_size < BEST_FIRST_MAX_HEAP) {
        parents[target_node] = current_node;
        parent_edge_weights[target_node] = graph->edge_weights[edge_index];
        best_first_heap_push(heap, &heap_size, target_node,
                             best_first_manhattan_heuristic(
                                 coordinates, target_node, destination_node));
      }
    }
  }

  if (parents[destination_node] == BEST_FIRST_INFINITY) {
    return 0u;
  }

  uint32_t total_cost = 0u;

  for (uint32_t current_node = destination_node; current_node != source_node;
       current_node = parents[current_node]) {
    total_cost += parent_edge_weights[current_node];
  }

  return total_cost;
}

/*
 * Runs best-first search on a grid with four-way moves and the Manhattan
 * heuristic. Returns the number of cells visited.
 */
static uint32_t best_first_grid_manhattan(const uint8_t *walls,
                                          uint32_t row_count,
                                          uint32_t column_count,
                                          uint32_t source_node,
                                          uint32_t destination_node) {
  static const int32_t row_deltas[4] = {-1, 1, 0, 0};
  static const int32_t column_deltas[4] = {0, 0, -1, 1};
  uint8_t seen[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem heap[BEST_FIRST_MAX_HEAP];
  uint32_t cell_count = row_count * column_count;
  uint32_t heap_size = 0u;
  uint32_t visit_count = 0u;

  for (uint32_t i = 0u; i < cell_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  best_first_heap_push(heap, &heap_size, source_node,
                       best_first_absolute_difference(
                           (int32_t)(source_node / column_count),
                           (int32_t)(destination_node / column_count)) +
                           best_first_absolute_difference(
                               (int32_t)(source_node % column_count),
                               (int32_t)(destination_node % column_count)));

  while (heap_size > 0u) {
    uint32_t current_node = best_first_heap_pop(heap, &heap_size).node;

    ++visit_count;

    if (current_node == destination_node) {
      return visit_count;
    }

    int32_t row = (int32_t)(current_node / column_count);
    int32_t column = (int32_t)(current_node % column_count);

    for (uint32_t direction_index = 0u; direction_index < 4u;
         ++direction_index) {
      int32_t next_row = row + row_deltas[direction_index];
      int32_t next_column = column + column_deltas[direction_index];

      if (next_row >= 0 && next_row < (int32_t)row_count && next_column >= 0 &&
          next_column < (int32_t)column_count) {
        uint32_t neighbor_node =
            (uint32_t)next_row * column_count + (uint32_t)next_column;

        if (walls[neighbor_node] == 0u && seen[neighbor_node] == 0u &&
            heap_size < BEST_FIRST_MAX_HEAP) {
          seen[neighbor_node] = 1u;

          uint32_t heuristic_value =
              best_first_absolute_difference(
                  next_row, (int32_t)(destination_node / column_count)) +
              best_first_absolute_difference(
                  next_column, (int32_t)(destination_node % column_count));

          best_first_heap_push(heap, &heap_size, neighbor_node,
                               heuristic_value);
        }
      }
    }
  }

  return visit_count;
}

/*
 * Runs beam search, keeping the beam_width best candidates per depth by
 * Manhattan score. Returns the depth at which destination_node is found, or
 * BEST_FIRST_INFINITY if it is not.
 */
static uint32_t
best_first_beam_search(const struct BestFirstCompressedSparseRow *graph,
                       const struct BestFirstCoordinate *coordinates,
                       uint32_t source_node, uint32_t destination_node,
                       uint32_t beam_width) {
  uint8_t seen[BEST_FIRST_MAX_NODES];
  uint32_t current_beam[BEST_FIRST_MAX_NODES];
  struct BestFirstHeapItem candidates[BEST_FIRST_MAX_NODES];
  uint32_t current_beam_size = 1u;
  uint32_t depth = 0u;

  for (uint32_t i = 0u; i < graph->node_count; ++i) {
    seen[i] = 0u;
  }

  seen[source_node] = 1u;
  current_beam[0] = source_node;

  while (current_beam_size > 0u && depth < graph->node_count) {
    uint32_t next_beam_size = 0u;

    for (uint32_t i = 0u; i < current_beam_size; ++i) {
      if (current_beam[i] == destination_node) {
        return depth;
      }

      for (uint32_t edge_index = graph->row_ptr[current_beam[i]];
           edge_index < graph->row_ptr[current_beam[i] + 1u]; ++edge_index) {
        uint32_t target_node = graph->column_indices[edge_index];

        if (seen[target_node] == 0u && next_beam_size < BEST_FIRST_MAX_NODES) {
          seen[target_node] = 1u;

          uint32_t candidate_score = best_first_manhattan_heuristic(
              coordinates, target_node, destination_node);
          uint32_t insert_index = next_beam_size++;

          while (insert_index > 0u &&
                 candidates[insert_index - 1u].score > candidate_score) {
            candidates[insert_index] = candidates[insert_index - 1u];
            --insert_index;
          }

          candidates[insert_index].node = target_node;
          candidates[insert_index].score = candidate_score;
        }
      }
    }

    current_beam_size =
        next_beam_size < beam_width ? next_beam_size : beam_width;

    for (uint32_t i = 0u; i < current_beam_size; ++i) {
      current_beam[i] = candidates[i].node;
    }

    ++depth;
  }

  return BEST_FIRST_INFINITY;
}

int main(int argc, char **argv) {
  uint32_t seed =
      (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL)
                            ? (uint32_t)(unsigned char)argv[0][0]
                            : 0u);
  const uint32_t node_count = 16u;
  uint8_t adjacency[16u * 16u];
  uint32_t row_ptr[17u], column_indices[64u], edge_weights[64u];
  struct BestFirstCoordinate coordinates[16u];
  uint32_t edge_count = 0u;

  for (uint32_t i = 0u; i < node_count * node_count; ++i) {
    adjacency[i] = 0u;
  }

  for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
    coordinates[node_index].x = (int32_t)(node_index % 4u);
    coordinates[node_index].y = (int32_t)(node_index / 4u);
  }

  for (uint32_t node_index = 0u; node_index < node_count; ++node_index) {
    row_ptr[node_index] = edge_count;

    uint32_t row = node_index / 4u;
    uint32_t column = node_index % 4u;

    if (column + 1u < 4u) {
      uint32_t target_node = node_index + 1u;

      adjacency[(size_t)node_index * node_count + target_node] = 1u;
      column_indices[edge_count] = target_node;
      edge_weights[edge_count] = 1u + ((node_index + seed) & 3u);
      ++edge_count;
    }

    if (row + 1u < 4u) {
      uint32_t target_node = node_index + 4u;

      adjacency[(size_t)node_index * node_count + target_node] = 1u;
      column_indices[edge_count] = target_node;
      edge_weights[edge_count] = 2u + ((node_index ^ seed) & 3u);
      ++edge_count;
    }

    if (column + 1u < 4u && row + 1u < 4u) {
      uint32_t target_node = node_index + 5u;

      adjacency[(size_t)node_index * node_count + target_node] = 1u;
      column_indices[edge_count] = target_node;
      edge_weights[edge_count] = 3u + ((node_index + seed) & 1u);
      ++edge_count;
    }
  }

  row_ptr[node_count] = edge_count;

  uint8_t walls[16u];

  for (uint32_t i = 0u; i < 16u; ++i) {
    walls[i] =
        (uint8_t)(((i == 5u || i == 9u) && ((seed & 1u) == 0u)) ? 1u : 0u);
  }

  walls[0] = 0u;
  walls[15] = 0u;

  struct BestFirstCompressedSparseRow graph = {row_ptr, column_indices,
                                               edge_weights, node_count};
  uint32_t source_node = seed & 1u;
  uint32_t destination_node = 14u | (seed & 1u);

  uint32_t accumulator = 0u;

  accumulator ^= best_first_linear_scan_manhattan(
      &graph, coordinates, source_node, destination_node);
  accumulator ^= best_first_heap_manhattan(&graph, coordinates, source_node,
                                           destination_node)
                 << 1u;
  accumulator ^= best_first_heap_chebyshev(&graph, coordinates, source_node,
                                           destination_node);
  accumulator ^= best_first_heap_squared_euclidean(
                     &graph, coordinates, source_node, destination_node)
                 << 2u;
  accumulator ^= best_first_sorted_array(&graph, coordinates, source_node,
                                         destination_node);
  accumulator ^= best_first_adjacency_matrix_greedy(
      adjacency, node_count, coordinates, source_node, destination_node);
  accumulator ^=
      best_first_astar_heap(&graph, coordinates, source_node, destination_node);
  accumulator ^= best_first_weighted_astar(&graph, coordinates, source_node,
                                           destination_node)
                 << 1u;
  accumulator ^= best_first_bucket_greedy(&graph, coordinates, source_node,
                                          destination_node);
  accumulator ^= best_first_heap_parent_cost(&graph, coordinates, source_node,
                                             destination_node);
  accumulator ^= best_first_grid_manhattan(walls, 4u, 4u, 0u, 15u);
  accumulator ^= best_first_beam_search(&graph, coordinates, source_node,
                                        destination_node, 3u);
  accumulator ^=
      (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u
                                                                       : 0u;

  return (int)(accumulator & 0x7fu);
}
