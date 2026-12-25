// @esw loop signed array static_local char struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GRID_CELL_CAPACITY 64
#define HEAP_CAPACITY 256u
#define FOUR_WAY_COUNT 4
#define EIGHT_WAY_COUNT 8
#define STRAIGHT_STEP_COST 10u
#define DIAGONAL_STEP_COST 14u
#define OCTILE_DIAGONAL_WEIGHT 4u
#define SQRT_SCALE 100u
#define SOURCE_INDEX 0u
#define TARGET_INDEX 63u
#define BUCKET_COUNT 128
#define QUEUE_ENTRY_CAPACITY (GRID_CELL_CAPACITY * FOUR_WAY_COUNT + 1)

typedef struct Grid {
  size_t width;
  size_t height;
  const uint8_t *blocked;
} Grid;

typedef struct NodeItem {
  uint32_t index;
  uint32_t f_score;
} NodeItem;

/*
 * Returns the shortest four-way path cost found with the Manhattan heuristic,
 * or UINT32_MAX if none exists.
 */
static uint32_t astar_manhattan_four_way(const Grid *grid,
                                         uint32_t source_index,
                                         uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + 1u >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + 1u;

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      size_t insert_index = heap_size++;

      open_heap[insert_index] = (NodeItem){
          next_index, cost_so_far[next_index] + distance_x + distance_y};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the shortest four-way path cost found with a zero heuristic, which is
 * plain Dijkstra. Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_zero_dijkstra_four_way(const Grid *grid,
                                             uint32_t source_index,
                                             uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + 1u >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + 1u;

      size_t insert_index = heap_size++;

      open_heap[insert_index] = (NodeItem){next_index, cost_so_far[next_index]};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the four-way path cost found with the Manhattan heuristic scaled by
 * weight. Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_weighted_four_way(const Grid *grid, uint32_t source_index,
                                        uint32_t target_index,
                                        uint32_t weight) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + 1u >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + 1u;

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      size_t insert_index = heap_size++;

      uint32_t weighted_heuristic = weight * (distance_x + distance_y);

      open_heap[insert_index] =
          (NodeItem){next_index, cost_so_far[next_index] + weighted_heuristic};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the four-way path cost with a Manhattan heuristic that breaks f-score
 * ties by heuristic value. Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_tiebreak_heuristic_four_way(const Grid *grid,
                                                  uint32_t source_index,
                                                  uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + 1u >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + 1u;

      uint32_t heuristic =
          (((uint32_t)next_x > target_x) ? ((uint32_t)next_x - target_x)
                                         : (target_x - (uint32_t)next_x)) +
          (((uint32_t)next_y > target_y) ? ((uint32_t)next_y - target_y)
                                         : (target_y - (uint32_t)next_y));
      size_t insert_index = heap_size++;

      open_heap[insert_index] =
          (NodeItem){next_index,
                     ((cost_so_far[next_index] + heuristic) << 8u) + heuristic};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the eight-way path cost found with the Chebyshev heuristic.
 * Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_chebyshev_eight_way(const Grid *grid,
                                          uint32_t source_index,
                                          uint32_t target_index) {
  static const int32_t direction_x[EIGHT_WAY_COUNT] = {1, -1, 0,  0,
                                                       1, 1,  -1, -1};
  static const int32_t direction_y[EIGHT_WAY_COUNT] = {0, 0,  1, -1,
                                                       1, -1, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < EIGHT_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + 1u >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + 1u;

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      size_t insert_index = heap_size++;

      uint32_t max_distance =
          (distance_x > distance_y) ? distance_x : distance_y;

      open_heap[insert_index] =
          (NodeItem){next_index, cost_so_far[next_index] + max_distance};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the eight-way path cost with fixed 10 and 14 step costs and an octile
 * heuristic. Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_octile_fixed_eight_way(const Grid *grid,
                                             uint32_t source_index,
                                             uint32_t target_index) {
  static const int32_t direction_x[EIGHT_WAY_COUNT] = {1, -1, 0,  0,
                                                       1, 1,  -1, -1};
  static const int32_t direction_y[EIGHT_WAY_COUNT] = {0, 0,  1, -1,
                                                       1, -1, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < EIGHT_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;
      uint32_t step_cost = (direction < FOUR_WAY_COUNT) ? STRAIGHT_STEP_COST
                                                        : DIAGONAL_STEP_COST;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + step_cost >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + step_cost;

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      uint32_t heuristic =
          STRAIGHT_STEP_COST *
              ((distance_x > distance_y) ? distance_x : distance_y) +
          OCTILE_DIAGONAL_WEIGHT *
              ((distance_x < distance_y) ? distance_x : distance_y);
      size_t insert_index = heap_size++;

      open_heap[insert_index] =
          (NodeItem){next_index, cost_so_far[next_index] + heuristic};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the four-way path cost with a squared Euclidean heuristic.
 * Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_squared_euclidean_heuristic(const Grid *grid,
                                                  uint32_t source_index,
                                                  uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + 1u >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + 1u;

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      size_t insert_index = heap_size++;

      uint32_t squared_heuristic =
          distance_x * distance_x + distance_y * distance_y;

      open_heap[insert_index] =
          (NodeItem){next_index, cost_so_far[next_index] + squared_heuristic};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the eight-way path cost with a heuristic that is the integer square
 * root of the scaled squared distance. Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_integer_sqrt_euclidean_eight_way(const Grid *grid,
                                                       uint32_t source_index,
                                                       uint32_t target_index) {
  static const int32_t direction_x[EIGHT_WAY_COUNT] = {1, -1, 0,  0,
                                                       1, 1,  -1, -1};
  static const int32_t direction_y[EIGHT_WAY_COUNT] = {0, 0,  1, -1,
                                                       1, -1, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  NodeItem open_heap[HEAP_CAPACITY];
  size_t heap_size = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  open_heap[heap_size++] = (NodeItem){source_index, 0u};

  while (heap_size > 0) {
    NodeItem top_node = open_heap[0];
    open_heap[0] = open_heap[--heap_size];

    size_t sift_index = 0;

    while (true) {
      size_t left_child = 2 * sift_index + 1;
      size_t right_child = 2 * sift_index + 2;
      size_t smallest_index = sift_index;

      if (left_child < heap_size &&
          open_heap[left_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = left_child;
      }

      if (right_child < heap_size &&
          open_heap[right_child].f_score < open_heap[smallest_index].f_score) {
        smallest_index = right_child;
      }

      if (smallest_index == sift_index) {
        break;
      }

      NodeItem swap_node = open_heap[sift_index];

      open_heap[sift_index] = open_heap[smallest_index];
      open_heap[smallest_index] = swap_node;
      sift_index = smallest_index;
    }

    if (top_node.index == target_index) {
      return cost_so_far[target_index];
    }

    int32_t current_x = (int32_t)(top_node.index % (uint32_t)grid->width);
    int32_t current_y = (int32_t)(top_node.index / (uint32_t)grid->width);

    for (size_t direction = 0; direction < EIGHT_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;
      uint32_t step_cost = (direction < FOUR_WAY_COUNT) ? STRAIGHT_STEP_COST
                                                        : DIAGONAL_STEP_COST;

      if (grid->blocked[next_index] ||
          cost_so_far[top_node.index] + step_cost >= cost_so_far[next_index] ||
          heap_size >= HEAP_CAPACITY) {
        continue;
      }

      cost_so_far[next_index] = cost_so_far[top_node.index] + step_cost;

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      uint32_t scaled_squared_distance =
          SQRT_SCALE * (distance_x * distance_x + distance_y * distance_y);
      uint32_t root = 0u;

      while ((root + 1u) * (root + 1u) <= scaled_squared_distance) {
        ++root;
      }

      size_t insert_index = heap_size++;

      open_heap[insert_index] =
          (NodeItem){next_index, cost_so_far[next_index] + root};

      while (insert_index > 0 &&
             open_heap[insert_index].f_score <
                 open_heap[(insert_index - 1) / 2].f_score) {
        NodeItem swap_node = open_heap[insert_index];

        open_heap[insert_index] = open_heap[(insert_index - 1) / 2];
        open_heap[(insert_index - 1) / 2] = swap_node;
        insert_index = (insert_index - 1) / 2;
      }
    }
  }

  return UINT32_MAX;
}

/*
 * Returns the four-way path cost found by scanning every cell for the lowest
 * open priority. Returns the cost to the target, or UINT32_MAX if it is
 * unreachable.
 */
static uint32_t astar_linear_scan_open(const Grid *grid, uint32_t source_index,
                                       uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  uint32_t total_estimated_cost[GRID_CELL_CAPACITY];
  uint8_t open[GRID_CELL_CAPACITY] = {0};
  uint8_t closed[GRID_CELL_CAPACITY] = {0};
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
    total_estimated_cost[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  total_estimated_cost[source_index] = 0u;
  open[source_index] = 1u;

  for (size_t iteration = 0; iteration < cell_count; ++iteration) {
    size_t current_index = cell_count;
    uint32_t best_priority = UINT32_MAX;

    for (size_t index = 0; index < cell_count; ++index) {
      if (open[index] && !closed[index] &&
          total_estimated_cost[index] < best_priority) {
        best_priority = total_estimated_cost[index];
        current_index = index;
      }
    }

    if (current_index == cell_count ||
        (uint32_t)current_index == target_index) {
      return cost_so_far[target_index];
    }

    open[current_index] = 0u;
    closed[current_index] = 1u;

    int32_t current_x = (int32_t)(current_index % grid->width);
    int32_t current_y = (int32_t)(current_index / grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] || closed[next_index] ||
          cost_so_far[current_index] + 1u >= cost_so_far[next_index]) {
        continue;
      }

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      uint32_t heuristic = distance_x + distance_y;

      cost_so_far[next_index] = cost_so_far[current_index] + 1u;
      total_estimated_cost[next_index] = cost_so_far[next_index] + heuristic;
      open[next_index] = 1u;
    }
  }

  return cost_so_far[target_index];
}

/*
 * Returns the number of hops on the parent chain from the target back to the
 * source, found by a linear scan. Returns 0 if the target is the source.
 */
static uint32_t astar_reconstruct_path_length(const Grid *grid,
                                              uint32_t source_index,
                                              uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  uint32_t total_estimated_cost[GRID_CELL_CAPACITY];
  uint32_t parent[GRID_CELL_CAPACITY];
  uint8_t closed[GRID_CELL_CAPACITY] = {0};
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
    total_estimated_cost[index] = UINT32_MAX;
    parent[index] = (uint32_t)cell_count;
  }

  cost_so_far[source_index] = 0u;
  total_estimated_cost[source_index] = 0u;

  for (size_t iteration = 0; iteration < cell_count; ++iteration) {
    size_t current_index = cell_count;
    uint32_t best_priority = UINT32_MAX;

    for (size_t index = 0; index < cell_count; ++index) {
      if (!closed[index] && total_estimated_cost[index] < best_priority) {
        best_priority = total_estimated_cost[index];
        current_index = index;
      }
    }

    if (current_index == cell_count ||
        (uint32_t)current_index == target_index) {
      break;
    }

    closed[current_index] = 1u;

    int32_t current_x = (int32_t)(current_index % grid->width);
    int32_t current_y = (int32_t)(current_index / grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;

      if (grid->blocked[next_index] || closed[next_index] ||
          cost_so_far[current_index] + 1u >= cost_so_far[next_index]) {
        continue;
      }

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      uint32_t heuristic = distance_x + distance_y;

      cost_so_far[next_index] = cost_so_far[current_index] + 1u;
      total_estimated_cost[next_index] = cost_so_far[next_index] + heuristic;
      parent[next_index] = (uint32_t)current_index;
    }
  }

  uint32_t hop_count = 0u;

  for (uint32_t current = target_index;
       current != source_index && parent[current] < cell_count &&
       hop_count < cell_count;
       current = parent[current]) {
    ++hop_count;
  }

  return hop_count;
}

/*
 * Returns the four-way path cost where each entered cell adds its terrain cost
 * to the step. Returns UINT32_MAX if no path exists.
 */
static uint32_t astar_terrain_cost_four_way(const Grid *grid,
                                            const uint8_t *terrain_cost,
                                            uint32_t source_index,
                                            uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  uint32_t total_estimated_cost[GRID_CELL_CAPACITY];
  uint8_t closed[GRID_CELL_CAPACITY] = {0};
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
    total_estimated_cost[index] = UINT32_MAX;
  }

  cost_so_far[source_index] = 0u;
  total_estimated_cost[source_index] = 0u;

  for (size_t iteration = 0; iteration < cell_count; ++iteration) {
    size_t current_index = cell_count;
    uint32_t best_priority = UINT32_MAX;

    for (size_t index = 0; index < cell_count; ++index) {
      if (!closed[index] && total_estimated_cost[index] < best_priority) {
        best_priority = total_estimated_cost[index];
        current_index = index;
      }
    }

    if (current_index == cell_count ||
        (uint32_t)current_index == target_index) {
      return cost_so_far[target_index];
    }

    closed[current_index] = 1u;

    int32_t current_x = (int32_t)(current_index % grid->width);
    int32_t current_y = (int32_t)(current_index / grid->width);

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t next_x = current_x + direction_x[direction];
      int32_t next_y = current_y + direction_y[direction];

      if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
          (size_t)next_y >= grid->height) {
        continue;
      }

      uint32_t next_index =
          (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;
      uint32_t step_cost = 1u + (uint32_t)terrain_cost[next_index];

      if (grid->blocked[next_index] || closed[next_index] ||
          cost_so_far[current_index] + step_cost >= cost_so_far[next_index]) {
        continue;
      }

      uint32_t distance_x = ((uint32_t)next_x > target_x)
                                ? ((uint32_t)next_x - target_x)
                                : (target_x - (uint32_t)next_x);
      uint32_t distance_y = ((uint32_t)next_y > target_y)
                                ? ((uint32_t)next_y - target_y)
                                : (target_y - (uint32_t)next_y);
      uint32_t heuristic = distance_x + distance_y;

      cost_so_far[next_index] = cost_so_far[current_index] + step_cost;
      total_estimated_cost[next_index] = cost_so_far[next_index] + heuristic;
    }
  }

  return cost_so_far[target_index];
}

/*
 * Runs a bidirectional search that expands both frontiers by Manhattan
 * priority. Returns the best meeting cost found, or UINT32_MAX if the frontiers
 * never meet.
 */
static uint32_t astar_bidirectional_greedy(const Grid *grid,
                                           uint32_t source_index,
                                           uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t forward_cost[GRID_CELL_CAPACITY];
  uint32_t backward_cost[GRID_CELL_CAPACITY];
  uint8_t forward_closed[GRID_CELL_CAPACITY] = {0};
  uint8_t backward_closed[GRID_CELL_CAPACITY] = {0};
  size_t cell_count = grid->width * grid->height;
  uint32_t source_x = source_index % (uint32_t)grid->width;
  uint32_t source_y = source_index / (uint32_t)grid->width;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;
  uint32_t best_meeting_cost = UINT32_MAX;

  for (size_t index = 0; index < cell_count; ++index) {
    forward_cost[index] = UINT32_MAX;
    backward_cost[index] = UINT32_MAX;
  }

  forward_cost[source_index] = 0u;
  backward_cost[target_index] = 0u;

  for (size_t iteration = 0; iteration < cell_count; ++iteration) {
    size_t forward_index = cell_count;
    size_t backward_index = cell_count;
    uint32_t best_forward_priority = UINT32_MAX;
    uint32_t best_backward_priority = UINT32_MAX;

    for (size_t index = 0; index < cell_count; ++index) {
      uint32_t cell_x = (uint32_t)(index % grid->width);
      uint32_t cell_y = (uint32_t)(index / grid->width);
      uint32_t forward_heuristic =
          ((cell_x > target_x) ? cell_x - target_x : target_x - cell_x) +
          ((cell_y > target_y) ? cell_y - target_y : target_y - cell_y);
      uint32_t backward_heuristic =
          ((cell_x > source_x) ? cell_x - source_x : source_x - cell_x) +
          ((cell_y > source_y) ? cell_y - source_y : source_y - cell_y);

      if (!forward_closed[index] && forward_cost[index] != UINT32_MAX &&
          forward_cost[index] + forward_heuristic < best_forward_priority) {
        best_forward_priority = forward_cost[index] + forward_heuristic;
        forward_index = index;
      }

      if (!backward_closed[index] && backward_cost[index] != UINT32_MAX &&
          backward_cost[index] + backward_heuristic < best_backward_priority) {
        best_backward_priority = backward_cost[index] + backward_heuristic;
        backward_index = index;
      }
    }

    if (forward_index == cell_count || backward_index == cell_count) {
      break;
    }

    forward_closed[forward_index] = 1u;
    backward_closed[backward_index] = 1u;

    uint32_t forward_meeting_cost =
        forward_cost[forward_index] + backward_cost[forward_index];
    uint32_t backward_meeting_cost =
        forward_cost[backward_index] + backward_cost[backward_index];

    if (backward_closed[forward_index] &&
        forward_meeting_cost < best_meeting_cost) {
      best_meeting_cost = forward_meeting_cost;
    }

    if (forward_closed[backward_index] &&
        backward_meeting_cost < best_meeting_cost) {
      best_meeting_cost = backward_meeting_cost;
    }

    for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
      int32_t forward_next_x =
          (int32_t)(forward_index % grid->width) + direction_x[direction];
      int32_t forward_next_y =
          (int32_t)(forward_index / grid->width) + direction_y[direction];

      if (forward_next_x >= 0 && forward_next_y >= 0 &&
          (size_t)forward_next_x < grid->width &&
          (size_t)forward_next_y < grid->height) {
        uint32_t next_index = (uint32_t)forward_next_y * (uint32_t)grid->width +
                              (uint32_t)forward_next_x;

        if (!grid->blocked[next_index] &&
            forward_cost[forward_index] + 1u < forward_cost[next_index]) {
          forward_cost[next_index] = forward_cost[forward_index] + 1u;
        }
      }

      int32_t backward_next_x =
          (int32_t)(backward_index % grid->width) + direction_x[direction];
      int32_t backward_next_y =
          (int32_t)(backward_index / grid->width) + direction_y[direction];

      if (backward_next_x >= 0 && backward_next_y >= 0 &&
          (size_t)backward_next_x < grid->width &&
          (size_t)backward_next_y < grid->height) {
        uint32_t next_index =
            (uint32_t)backward_next_y * (uint32_t)grid->width +
            (uint32_t)backward_next_x;

        if (!grid->blocked[next_index] &&
            backward_cost[backward_index] + 1u < backward_cost[next_index]) {
          backward_cost[next_index] = backward_cost[backward_index] + 1u;
        }
      }
    }
  }

  return best_meeting_cost;
}

/*
 * Returns the shortest four-way path cost found with the Manhattan heuristic,
 * using a bucket queue indexed by f-score instead of a heap. Returns UINT32_MAX
 * if no path exists.
 */
uint32_t astar_bucket_queue_four_way(const Grid *grid, uint32_t source_index,
                                     uint32_t target_index) {
  static const int32_t direction_x[FOUR_WAY_COUNT] = {1, -1, 0, 0};
  static const int32_t direction_y[FOUR_WAY_COUNT] = {0, 0, 1, -1};
  uint32_t cost_so_far[GRID_CELL_CAPACITY];
  size_t bucket_head[BUCKET_COUNT];
  size_t entry_cell[QUEUE_ENTRY_CAPACITY];
  size_t entry_next[QUEUE_ENTRY_CAPACITY];
  size_t entry_count = 0;
  size_t cell_count = grid->width * grid->height;
  uint32_t target_x = target_index % (uint32_t)grid->width;
  uint32_t target_y = target_index / (uint32_t)grid->width;
  uint32_t source_x = source_index % (uint32_t)grid->width;
  uint32_t source_y = source_index / (uint32_t)grid->width;

  for (size_t index = 0; index < cell_count; ++index) {
    cost_so_far[index] = UINT32_MAX;
  }

  for (size_t bucket = 0; bucket < BUCKET_COUNT; ++bucket) {
    bucket_head[bucket] = SIZE_MAX;
  }

  uint32_t source_priority =
      (source_x > target_x ? source_x - target_x : target_x - source_x) +
      (source_y > target_y ? source_y - target_y : target_y - source_y);

  cost_so_far[source_index] = 0u;
  entry_cell[0] = source_index;
  entry_next[0] = SIZE_MAX;
  bucket_head[source_priority] = 0;
  entry_count = 1;

  for (uint32_t priority = 0; priority < BUCKET_COUNT; ++priority) {
    while (bucket_head[priority] != SIZE_MAX) {
      size_t entry = bucket_head[priority];

      bucket_head[priority] = entry_next[entry];

      size_t current_index = entry_cell[entry];
      uint32_t current_cost = cost_so_far[current_index];
      uint32_t current_x = (uint32_t)(current_index % grid->width);
      uint32_t current_y = (uint32_t)(current_index / grid->width);
      uint32_t current_distance =
          (current_x > target_x ? current_x - target_x : target_x - current_x) +
          (current_y > target_y ? current_y - target_y : target_y - current_y);

      if (current_cost + current_distance != priority) {
        continue;
      }

      if (current_index == target_index) {
        return current_cost;
      }

      for (size_t direction = 0; direction < FOUR_WAY_COUNT; ++direction) {
        int32_t next_x = (int32_t)current_x + direction_x[direction];
        int32_t next_y = (int32_t)current_y + direction_y[direction];

        if (next_x < 0 || next_y < 0 || (size_t)next_x >= grid->width ||
            (size_t)next_y >= grid->height) {
          continue;
        }

        uint32_t next_index =
            (uint32_t)next_y * (uint32_t)grid->width + (uint32_t)next_x;
        uint32_t next_cost = current_cost + 1u;

        if (grid->blocked[next_index] || next_cost >= cost_so_far[next_index]) {
          continue;
        }

        if (entry_count >= QUEUE_ENTRY_CAPACITY) {
          return UINT32_MAX;
        }

        uint32_t next_distance =
            ((uint32_t)next_x > target_x ? (uint32_t)next_x - target_x
                                         : target_x - (uint32_t)next_x) +
            ((uint32_t)next_y > target_y ? (uint32_t)next_y - target_y
                                         : target_y - (uint32_t)next_y);
        uint32_t next_priority = next_cost + next_distance;

        if (next_priority >= BUCKET_COUNT) {
          return UINT32_MAX;
        }

        cost_so_far[next_index] = next_cost;
        entry_cell[entry_count] = next_index;
        entry_next[entry_count] = bucket_head[next_priority];
        bucket_head[next_priority] = entry_count;
        entry_count += 1;
      }
    }
  }

  return UINT32_MAX;
}

int main(int argc, char **argv) {
  const size_t width = 8;
  const size_t height = 8;
  uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL)
                                        ? (uint32_t)(unsigned char)argv[0][0]
                                        : 0u);
  uint8_t blocked[GRID_CELL_CAPACITY] = {0};
  uint8_t terrain_cost[GRID_CELL_CAPACITY] = {0};

  for (size_t index = 0; index < width * height; ++index) {
    terrain_cost[index] = (uint8_t)((seed + (uint32_t)index * 3u) % 4u);

    if (index != SOURCE_INDEX && index != TARGET_INDEX && (index % 9 == 4) &&
        ((seed + (uint32_t)index) % 2u == 0u)) {
      blocked[index] = 1u;
    }
  }

  blocked[10] = 1u;
  blocked[18] = 1u;
  blocked[26] = 1u;

  Grid grid = {width, height, blocked};
  uint32_t checksum = 0u;

  checksum ^= astar_manhattan_four_way(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_zero_dijkstra_four_way(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_weighted_four_way(&grid, SOURCE_INDEX, TARGET_INDEX, 2u);
  checksum ^=
      astar_tiebreak_heuristic_four_way(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_chebyshev_eight_way(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_octile_fixed_eight_way(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^=
      astar_squared_euclidean_heuristic(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^=
      astar_integer_sqrt_euclidean_eight_way(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_linear_scan_open(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_reconstruct_path_length(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^= astar_terrain_cost_four_way(&grid, terrain_cost, SOURCE_INDEX,
                                          TARGET_INDEX);
  checksum ^= astar_bidirectional_greedy(&grid, SOURCE_INDEX, TARGET_INDEX);
  checksum ^=
      (uint32_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);

  uint32_t bucket_queue_cost =
      astar_bucket_queue_four_way(&grid, SOURCE_INDEX, TARGET_INDEX);

  return (int)((checksum ^ bucket_queue_cost) & 0x7fu);
}
