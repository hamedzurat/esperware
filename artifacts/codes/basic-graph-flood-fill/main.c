// @esw loop signed array static_local char enum struct
#include <stddef.h>
#include <stdint.h>

#define STACK_CAPACITY 128u
#define WIDE_STACK_CAPACITY 256u
#define QUEUE_CAPACITY 128u
#define QUEUE_INDEX_MASK 0x7fu
#define MAX_CELL_COUNT 64u
#define VISITED_WORD_SHIFT 6u
#define VISITED_BIT_MASK 0x3fu
#define PACKED_ROW_SHIFT 16u
#define PACKED_COLUMN_MASK 0xffffu
#define FILL_COLOR 9u
#define RECURSION_DEPTH_LIMIT 64u
#define BOUNDARY_BORDER_VALUE 1u
#define BOUNDARY_FILL_COLOR 7u
#define TOLERANCE_LIMIT 2u
#define TOLERANCE_FILL_COLOR 11u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t row;
  int32_t column;
} GridPoint;

/*
 * Fills the 4-connected region of target cells, recursing up to depth steps
 * away from the start. Returns the number of cells filled.
 */
static uint32_t flood_fill_4_recursive(uint8_t *grid, int32_t row_count,
                                       int32_t column_count, int32_t row,
                                       int32_t column, uint8_t target,
                                       uint8_t color, uint32_t depth) {
  if (depth == 0u || row < 0 || column < 0 || row >= row_count ||
      column >= column_count) {
    return 0u;
  }

  size_t cell_index = (size_t)row * (size_t)column_count + (size_t)column;

  if (grid[cell_index] != target || target == color) {
    return 0u;
  }

  grid[cell_index] = color;

  uint32_t fill_count = 1u;

  fill_count += flood_fill_4_recursive(grid, row_count, column_count, row - 1,
                                       column, target, color, depth - 1u);
  fill_count += flood_fill_4_recursive(grid, row_count, column_count, row + 1,
                                       column, target, color, depth - 1u);
  fill_count += flood_fill_4_recursive(grid, row_count, column_count, row,
                                       column - 1, target, color, depth - 1u);
  fill_count += flood_fill_4_recursive(grid, row_count, column_count, row,
                                       column + 1, target, color, depth - 1u);

  return fill_count;
}

/*
 * Fills the 8-connected region of target cells, recursing up to depth steps
 * away from the start. Returns the number of cells filled.
 */
static uint32_t flood_fill_8_recursive(uint8_t *grid, int32_t row_count,
                                       int32_t column_count, int32_t row,
                                       int32_t column, uint8_t target,
                                       uint8_t color, uint32_t depth) {
  if (depth == 0u || row < 0 || column < 0 || row >= row_count ||
      column >= column_count) {
    return 0u;
  }

  size_t cell_index = (size_t)row * (size_t)column_count + (size_t)column;

  if (grid[cell_index] != target || target == color) {
    return 0u;
  }

  grid[cell_index] = color;

  uint32_t fill_count = 1u;

  for (int32_t row_delta = -1; row_delta <= 1; ++row_delta) {
    for (int32_t column_delta = -1; column_delta <= 1; ++column_delta) {
      if (row_delta == 0 && column_delta == 0) {
        continue;
      }

      fill_count += flood_fill_8_recursive(
          grid, row_count, column_count, row + row_delta, column + column_delta,
          target, color, depth - 1u);
    }
  }

  return fill_count;
}

/*
 * Fills the 4-connected region of target cells from start with an explicit
 * stack of points. Returns the number of cells filled.
 */
static uint32_t flood_fill_4_stack_aos(uint8_t *grid, int32_t row_count,
                                       int32_t column_count, GridPoint start,
                                       uint8_t color) {
  if (start.row < 0 || start.column < 0 || start.row >= row_count ||
      start.column >= column_count) {
    return 0u;
  }

  uint8_t target =
      grid[(size_t)start.row * (size_t)column_count + (size_t)start.column];

  if (target == color) {
    return 0u;
  }

  GridPoint stack[STACK_CAPACITY];
  uint32_t stack_top = 1u;
  uint32_t filled_count = 0u;

  stack[0] = start;

  while (stack_top > 0u) {
    GridPoint point = stack[--stack_top];

    if (point.row < 0 || point.column < 0 || point.row >= row_count ||
        point.column >= column_count) {
      continue;
    }

    size_t cell_index =
        (size_t)point.row * (size_t)column_count + (size_t)point.column;

    if (grid[cell_index] != target) {
      continue;
    }

    grid[cell_index] = color;
    ++filled_count;

    if (stack_top + 4u <= STACK_CAPACITY) {
      stack[stack_top++] = (GridPoint){point.row - 1, point.column};
      stack[stack_top++] = (GridPoint){point.row + 1, point.column};
      stack[stack_top++] = (GridPoint){point.row, point.column - 1};
      stack[stack_top++] = (GridPoint){point.row, point.column + 1};
    }
  }

  return filled_count;
}

/*
 * Fills the 4-connected region of target cells from a start cell, packing each
 * cell into one stack entry. Returns the number of cells filled, or 0 if the
 * start cell already has the fill color.
 */
static uint32_t flood_fill_4_stack_packed(uint8_t *grid, uint32_t row_count,
                                          uint32_t column_count,
                                          uint32_t start_row,
                                          uint32_t start_column,
                                          uint8_t color) {
  if (start_row >= row_count || start_column >= column_count) {
    return 0u;
  }

  uint8_t target = grid[(size_t)start_row * column_count + start_column];

  if (target == color) {
    return 0u;
  }

  uint32_t stack[STACK_CAPACITY];
  uint32_t stack_top = 1u;
  uint32_t filled_count = 0u;

  stack[0] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (stack_top > 0u) {
    uint32_t code = stack[--stack_top];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;
    size_t cell_index = (size_t)row * column_count + column;

    if (grid[cell_index] != target) {
      continue;
    }

    grid[cell_index] = color;
    ++filled_count;

    if (row > 0u && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = ((row - 1u) << PACKED_ROW_SHIFT) | column;
    }

    if (row + 1u < row_count && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = ((row + 1u) << PACKED_ROW_SHIFT) | column;
    }

    if (column > 0u && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = (row << PACKED_ROW_SHIFT) | (column - 1u);
    }

    if (column + 1u < column_count && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = (row << PACKED_ROW_SHIFT) | (column + 1u);
    }
  }

  return filled_count;
}

/*
 * Fills the 8-connected region of target cells from a start cell with a packed
 * explicit stack. Returns the number of cells filled, or 0 if the start cell
 * already has the fill color.
 */
static uint32_t flood_fill_8_stack_packed(uint8_t *grid, uint32_t row_count,
                                          uint32_t column_count,
                                          uint32_t start_row,
                                          uint32_t start_column,
                                          uint8_t color) {
  static const int32_t row_deltas[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
  static const int32_t column_deltas[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
  uint8_t target = grid[(size_t)start_row * column_count + start_column];

  if (target == color) {
    return 0u;
  }

  uint32_t stack[WIDE_STACK_CAPACITY];
  uint32_t stack_top = 1u;
  uint32_t filled_count = 0u;

  stack[0] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (stack_top > 0u) {
    uint32_t code = stack[--stack_top];
    int32_t row = (int32_t)(code >> PACKED_ROW_SHIFT);
    int32_t column = (int32_t)(code & PACKED_COLUMN_MASK);
    size_t cell_index = (size_t)row * column_count + (size_t)column;

    if (grid[cell_index] != target) {
      continue;
    }

    grid[cell_index] = color;
    ++filled_count;

    for (uint32_t k = 0u; k < 8u && stack_top < WIDE_STACK_CAPACITY; ++k) {
      int32_t neighbor_row = row + row_deltas[k];
      int32_t neighbor_column = column + column_deltas[k];

      if (neighbor_row >= 0 && neighbor_column >= 0 &&
          neighbor_row < (int32_t)row_count &&
          neighbor_column < (int32_t)column_count) {
        stack[stack_top++] = ((uint32_t)neighbor_row << PACKED_ROW_SHIFT) |
                             (uint32_t)neighbor_column;
      }
    }
  }

  return filled_count;
}

/*
 * Fills the 4-connected region of target cells from a start cell with a
 * breadth-first queue. Returns the number of cells filled, or 0 if the start
 * cell already has the fill color.
 */
static uint32_t flood_fill_4_queue_bfs(uint8_t *grid, uint32_t row_count,
                                       uint32_t column_count,
                                       uint32_t start_row,
                                       uint32_t start_column, uint8_t color) {
  uint8_t target = grid[(size_t)start_row * column_count + start_column];

  if (target == color) {
    return 0u;
  }

  uint32_t queue[QUEUE_CAPACITY];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;
  uint32_t filled_count = 0u;

  grid[(size_t)start_row * column_count + start_column] = color;
  queue[queue_tail++] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (queue_head < queue_tail) {
    uint32_t code = queue[queue_head++ & QUEUE_INDEX_MASK];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;

    ++filled_count;

    static const int32_t row_deltas[4] = {-1, 1, 0, 0};
    static const int32_t column_deltas[4] = {0, 0, -1, 1};

    for (uint32_t k = 0u; k < 4u; ++k) {
      int32_t neighbor_row = (int32_t)row + row_deltas[k];
      int32_t neighbor_column = (int32_t)column + column_deltas[k];

      if (neighbor_row < 0 || neighbor_column < 0 ||
          neighbor_row >= (int32_t)row_count ||
          neighbor_column >= (int32_t)column_count) {
        continue;
      }

      size_t cell_index =
          (size_t)neighbor_row * column_count + (size_t)neighbor_column;

      if (grid[cell_index] != target) {
        continue;
      }

      grid[cell_index] = color;
      queue[queue_tail++ & QUEUE_INDEX_MASK] =
          ((uint32_t)neighbor_row << PACKED_ROW_SHIFT) |
          (uint32_t)neighbor_column;
    }
  }

  return filled_count;
}

/*
 * Fills the 8-connected region of target cells from a start cell with a
 * breadth-first queue. Returns the number of cells filled, or 0 if the start
 * cell already has the fill color.
 */
static uint32_t flood_fill_8_queue_bfs(uint8_t *grid, uint32_t row_count,
                                       uint32_t column_count,
                                       uint32_t start_row,
                                       uint32_t start_column, uint8_t color) {
  static const int32_t row_deltas[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
  static const int32_t column_deltas[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
  uint8_t target = grid[(size_t)start_row * column_count + start_column];

  if (target == color) {
    return 0u;
  }

  uint32_t queue[QUEUE_CAPACITY];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;
  uint32_t filled_count = 0u;

  grid[(size_t)start_row * column_count + start_column] = color;
  queue[queue_tail++] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (queue_head < queue_tail) {
    uint32_t code = queue[queue_head++ & QUEUE_INDEX_MASK];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;

    ++filled_count;

    for (uint32_t k = 0u; k < 8u; ++k) {
      int32_t neighbor_row = (int32_t)row + row_deltas[k];
      int32_t neighbor_column = (int32_t)column + column_deltas[k];

      if (neighbor_row < 0 || neighbor_column < 0 ||
          neighbor_row >= (int32_t)row_count ||
          neighbor_column >= (int32_t)column_count) {
        continue;
      }

      size_t cell_index =
          (size_t)neighbor_row * column_count + (size_t)neighbor_column;

      if (grid[cell_index] != target) {
        continue;
      }

      grid[cell_index] = color;
      queue[queue_tail++ & QUEUE_INDEX_MASK] =
          ((uint32_t)neighbor_row << PACKED_ROW_SHIFT) |
          (uint32_t)neighbor_column;
    }
  }

  return filled_count;
}

/*
 * Fills the 4-connected region of target cells one horizontal span at a time.
 * Returns the number of cells filled, or 0 if the start cell already has the
 * fill color.
 */
static uint32_t flood_fill_scanline_4(uint8_t *grid, uint32_t row_count,
                                      uint32_t column_count, uint32_t start_row,
                                      uint32_t start_column, uint8_t color) {
  uint8_t target = grid[(size_t)start_row * column_count + start_column];

  if (target == color) {
    return 0u;
  }

  uint32_t stack[STACK_CAPACITY];
  uint32_t stack_top = 1u;
  uint32_t filled_count = 0u;

  stack[0] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (stack_top > 0u) {
    uint32_t code = stack[--stack_top];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;
    uint32_t left_column = column;

    while (left_column > 0u &&
           grid[(size_t)row * column_count + (left_column - 1u)] == target) {
      --left_column;
    }

    // Whether the cell directly above and below the previous span cell is a
    // target cell.
    uint8_t was_above_target = 0u;
    uint8_t was_below_target = 0u;

    for (uint32_t x = left_column;
         x < column_count && grid[(size_t)row * column_count + x] == target;
         ++x) {
      grid[(size_t)row * column_count + x] = color;
      ++filled_count;

      uint8_t is_above_target =
          (row > 0u && grid[(size_t)(row - 1u) * column_count + x] == target)
              ? 1u
              : 0u;
      uint8_t is_below_target =
          (row + 1u < row_count &&
           grid[(size_t)(row + 1u) * column_count + x] == target)
              ? 1u
              : 0u;

      // Push one seed per new run of target cells above or below the span.
      if (is_above_target != 0u && was_above_target == 0u &&
          stack_top < STACK_CAPACITY) {
        stack[stack_top++] = ((row - 1u) << PACKED_ROW_SHIFT) | x;
      }

      if (is_below_target != 0u && was_below_target == 0u &&
          stack_top < STACK_CAPACITY) {
        stack[stack_top++] = ((row + 1u) << PACKED_ROW_SHIFT) | x;
      }

      was_above_target = is_above_target;
      was_below_target = is_below_target;
    }
  }

  return filled_count;
}

/*
 * Counts the cells reachable from a start cell with a breadth-first queue,
 * tracking visits in a bitset. Returns the number of cells visited, including
 * the start cell.
 */
static uint32_t
flood_fill_bitset_visited(const uint8_t *grid, uint32_t row_count,
                          uint32_t column_count, uint32_t start_row,
                          uint32_t start_column, uint64_t *visited) {
  uint8_t target = grid[(size_t)start_row * column_count + start_column];
  uint32_t queue[QUEUE_CAPACITY];
  uint32_t queue_head = 0u;
  uint32_t queue_tail = 0u;
  uint32_t filled_count = 0u;
  size_t start_bit = (size_t)start_row * column_count + start_column;

  visited[start_bit >> VISITED_WORD_SHIFT] |= (uint64_t)1u
                                              << (start_bit & VISITED_BIT_MASK);
  queue[queue_tail++] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (queue_head < queue_tail) {
    uint32_t code = queue[queue_head++ & QUEUE_INDEX_MASK];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;

    ++filled_count;

    if (row > 0u) {
      size_t neighbor_index = (size_t)(row - 1u) * column_count + column;

      if (grid[neighbor_index] == target &&
          ((visited[neighbor_index >> VISITED_WORD_SHIFT] >>
            (neighbor_index & VISITED_BIT_MASK)) &
           1u) == 0u) {
        visited[neighbor_index >> VISITED_WORD_SHIFT] |=
            (uint64_t)1u << (neighbor_index & VISITED_BIT_MASK);
        queue[queue_tail++ & QUEUE_INDEX_MASK] =
            ((row - 1u) << PACKED_ROW_SHIFT) | column;
      }
    }

    if (row + 1u < row_count) {
      size_t neighbor_index = (size_t)(row + 1u) * column_count + column;

      if (grid[neighbor_index] == target &&
          ((visited[neighbor_index >> VISITED_WORD_SHIFT] >>
            (neighbor_index & VISITED_BIT_MASK)) &
           1u) == 0u) {
        visited[neighbor_index >> VISITED_WORD_SHIFT] |=
            (uint64_t)1u << (neighbor_index & VISITED_BIT_MASK);
        queue[queue_tail++ & QUEUE_INDEX_MASK] =
            ((row + 1u) << PACKED_ROW_SHIFT) | column;
      }
    }

    if (column > 0u) {
      size_t neighbor_index = (size_t)row * column_count + (column - 1u);

      if (grid[neighbor_index] == target &&
          ((visited[neighbor_index >> VISITED_WORD_SHIFT] >>
            (neighbor_index & VISITED_BIT_MASK)) &
           1u) == 0u) {
        visited[neighbor_index >> VISITED_WORD_SHIFT] |=
            (uint64_t)1u << (neighbor_index & VISITED_BIT_MASK);
        queue[queue_tail++ & QUEUE_INDEX_MASK] =
            (row << PACKED_ROW_SHIFT) | (column - 1u);
      }
    }

    if (column + 1u < column_count) {
      size_t neighbor_index = (size_t)row * column_count + (column + 1u);

      if (grid[neighbor_index] == target &&
          ((visited[neighbor_index >> VISITED_WORD_SHIFT] >>
            (neighbor_index & VISITED_BIT_MASK)) &
           1u) == 0u) {
        visited[neighbor_index >> VISITED_WORD_SHIFT] |=
            (uint64_t)1u << (neighbor_index & VISITED_BIT_MASK);
        queue[queue_tail++ & QUEUE_INDEX_MASK] =
            (row << PACKED_ROW_SHIFT) | (column + 1u);
      }
    }
  }

  return filled_count;
}

/*
 * Fills the 4-connected region from a start cell until it reaches the border or
 * fill color. Returns the number of cells filled.
 */
static uint32_t flood_fill_boundary_4(uint8_t *grid, uint32_t row_count,
                                      uint32_t column_count, uint32_t start_row,
                                      uint32_t start_column, uint8_t border,
                                      uint8_t color) {
  uint32_t stack[STACK_CAPACITY];
  uint32_t stack_top = 1u;
  uint32_t filled_count = 0u;

  stack[0] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (stack_top > 0u) {
    uint32_t code = stack[--stack_top];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;
    size_t cell_index = (size_t)row * column_count + column;

    if (grid[cell_index] == border || grid[cell_index] == color) {
      continue;
    }

    grid[cell_index] = color;
    ++filled_count;

    if (row > 0u && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = ((row - 1u) << PACKED_ROW_SHIFT) | column;
    }

    if (row + 1u < row_count && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = ((row + 1u) << PACKED_ROW_SHIFT) | column;
    }

    if (column > 0u && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = (row << PACKED_ROW_SHIFT) | (column - 1u);
    }

    if (column + 1u < column_count && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = (row << PACKED_ROW_SHIFT) | (column + 1u);
    }
  }

  return filled_count;
}

/*
 * Fills the 4-connected cells whose value is within tolerance of the start
 * cell's value. Returns the number of cells filled.
 */
static uint32_t flood_fill_tolerance_4(uint8_t *grid, uint32_t row_count,
                                       uint32_t column_count,
                                       uint32_t start_row,
                                       uint32_t start_column, uint8_t tolerance,
                                       uint8_t color) {
  uint8_t seed_value = grid[(size_t)start_row * column_count + start_column];
  uint8_t seen[MAX_CELL_COUNT] = {0};
  uint32_t stack[STACK_CAPACITY];
  uint32_t stack_top = 1u;
  uint32_t filled_count = 0u;

  stack[0] = (start_row << PACKED_ROW_SHIFT) | start_column;

  while (stack_top > 0u) {
    uint32_t code = stack[--stack_top];
    uint32_t row = code >> PACKED_ROW_SHIFT;
    uint32_t column = code & PACKED_COLUMN_MASK;
    size_t cell_index = (size_t)row * column_count + column;

    if (seen[cell_index] != 0u) {
      continue;
    }

    uint8_t cell_value = grid[cell_index];
    uint8_t value_difference = cell_value > seed_value
                                   ? (uint8_t)(cell_value - seed_value)
                                   : (uint8_t)(seed_value - cell_value);

    if (value_difference > tolerance) {
      continue;
    }

    seen[cell_index] = 1u;
    grid[cell_index] = color;
    ++filled_count;

    if (row > 0u && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = ((row - 1u) << PACKED_ROW_SHIFT) | column;
    }

    if (row + 1u < row_count && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = ((row + 1u) << PACKED_ROW_SHIFT) | column;
    }

    if (column > 0u && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = (row << PACKED_ROW_SHIFT) | (column - 1u);
    }

    if (column + 1u < column_count && stack_top < STACK_CAPACITY) {
      stack[stack_top++] = (row << PACKED_ROW_SHIFT) | (column + 1u);
    }
  }

  return filled_count;
}

/*
 * Counts the 4-connected components of cells equal to match_value, filling each
 * on a copy of the grid. Returns the number of components found.
 */
static uint32_t flood_count_components_4(const uint8_t *grid,
                                         uint32_t row_count,
                                         uint32_t column_count,
                                         uint8_t match_value) {
  uint8_t grid_copy[MAX_CELL_COUNT];

  for (uint32_t i = 0u; i < row_count * column_count; ++i) {
    grid_copy[i] = grid[i];
  }

  uint32_t component_count = 0u;

  for (uint32_t row = 0u; row < row_count; ++row) {
    for (uint32_t column = 0u; column < column_count; ++column) {
      if (grid_copy[(size_t)row * column_count + column] == match_value) {
        (void)flood_fill_scanline_4(grid_copy, row_count, column_count, row,
                                    column, (uint8_t)(match_value ^ 0xffu));
        ++component_count;
      }
    }
  }

  return component_count;
}

/*
 * Writes the 4-connected hop distance from a gateway cell into
 * hop_distance_map, growing the region one breadth-first level at a time. Cells
 * equal to blocked_value are never entered, and cells that are not reached get
 * 0xff. Returns the largest hop distance reached, or 0 if the gateway cell is
 * out of range or blocked.
 */
uint8_t write_flood_hop_distances_four_way(
    const uint8_t *grid, uint32_t row_count, uint32_t column_count,
    uint32_t gateway_row, uint32_t gateway_column, uint8_t blocked_value,
    uint8_t *hop_distance_map) {
  uint8_t unreached_hop = 0xffu;
  uint32_t cell_count = row_count * column_count;
  uint32_t first_level[MAX_CELL_COUNT];
  uint32_t second_level[MAX_CELL_COUNT];
  uint32_t *current_level = first_level;
  uint32_t *next_level = second_level;
  uint32_t current_count = 0u;
  uint8_t level_distance = 0u;

  for (uint32_t i = 0u; i < cell_count; ++i) {
    hop_distance_map[i] = unreached_hop;
  }

  if (gateway_row >= row_count || gateway_column >= column_count) {
    return 0u;
  }

  uint32_t gateway_index = gateway_row * column_count + gateway_column;

  if (grid[gateway_index] == blocked_value) {
    return 0u;
  }

  hop_distance_map[gateway_index] = 0u;
  current_level[current_count++] = gateway_index;

  while (current_count > 0u) {
    uint32_t next_count = 0u;

    for (uint32_t f = 0u; f < current_count; ++f) {
      uint32_t cell = current_level[f];
      uint32_t row = cell / column_count;
      uint32_t column = cell % column_count;
      int32_t row_steps[4] = {-1, 1, 0, 0};
      int32_t column_steps[4] = {0, 0, -1, 1};

      for (uint32_t k = 0u; k < 4u; ++k) {
        int32_t neighbor_row = (int32_t)row + row_steps[k];
        int32_t neighbor_column = (int32_t)column + column_steps[k];

        if (neighbor_row < 0 || neighbor_column < 0 ||
            neighbor_row >= (int32_t)row_count ||
            neighbor_column >= (int32_t)column_count) {
          continue;
        }

        uint32_t neighbor_index =
            (uint32_t)neighbor_row * column_count + (uint32_t)neighbor_column;

        if (grid[neighbor_index] == blocked_value ||
            hop_distance_map[neighbor_index] != unreached_hop) {
          continue;
        }

        hop_distance_map[neighbor_index] = (uint8_t)(level_distance + 1u);
        next_level[next_count++] = neighbor_index;
      }
    }

    if (next_count > 0u) {
      ++level_distance;
    }

    uint32_t *swapped_level = current_level;

    current_level = next_level;
    next_level = swapped_level;
    current_count = next_count;
  }

  return level_distance;
}

/*
 * Runs every flood fill variant on a generated grid.
 * Returns an exit code derived from the fill results.
 */
int main(int argc, char **argv) {
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 2u;

  seed ^= (uint32_t)argc * 11u;

  enum { GRID_SIDE = 8u };

  uint8_t base_grid[GRID_SIDE * GRID_SIDE];
  uint8_t working_grid[GRID_SIDE * GRID_SIDE];

  for (uint32_t row = 0u; row < GRID_SIDE; ++row) {
    for (uint32_t column = 0u; column < GRID_SIDE; ++column) {
      base_grid[(size_t)row * GRID_SIDE + column] =
          (uint8_t)(((row * 7u + column * 13u + seed) % 3u) == 0u ? 1u : 0u);
    }
  }

  uint32_t checksum = 0u;
  uint64_t visited_words[1] = {0};

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_4_recursive(working_grid, (int32_t)GRID_SIDE,
                                     (int32_t)GRID_SIDE, 0, 0, base_grid[0],
                                     FILL_COLOR, RECURSION_DEPTH_LIMIT);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_8_recursive(working_grid, (int32_t)GRID_SIDE,
                                     (int32_t)GRID_SIDE, 0, 0, base_grid[0],
                                     FILL_COLOR, RECURSION_DEPTH_LIMIT);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum +=
      flood_fill_4_stack_aos(working_grid, (int32_t)GRID_SIDE,
                             (int32_t)GRID_SIDE, (GridPoint){0, 0}, FILL_COLOR);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_4_stack_packed(working_grid, GRID_SIDE, GRID_SIDE, 0u,
                                        0u, FILL_COLOR);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_8_stack_packed(working_grid, GRID_SIDE, GRID_SIDE, 0u,
                                        0u, FILL_COLOR);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_4_queue_bfs(working_grid, GRID_SIDE, GRID_SIDE, 0u, 0u,
                                     FILL_COLOR);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_8_queue_bfs(working_grid, GRID_SIDE, GRID_SIDE, 0u, 0u,
                                     FILL_COLOR);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_scanline_4(working_grid, GRID_SIDE, GRID_SIDE, 0u, 0u,
                                    FILL_COLOR);
  checksum += flood_fill_bitset_visited(base_grid, GRID_SIDE, GRID_SIDE, 0u, 0u,
                                        visited_words);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = base_grid[i];
  }

  checksum += flood_fill_boundary_4(working_grid, GRID_SIDE, GRID_SIDE, 0u, 0u,
                                    BOUNDARY_BORDER_VALUE, BOUNDARY_FILL_COLOR);

  for (uint32_t i = 0u; i < GRID_SIDE * GRID_SIDE; ++i) {
    working_grid[i] = (uint8_t)(base_grid[i] * 2u + ((i + seed) % 3u));
  }

  checksum += flood_fill_tolerance_4(working_grid, GRID_SIDE, GRID_SIDE, 0u, 0u,
                                     TOLERANCE_LIMIT, TOLERANCE_FILL_COLOR);
  checksum += flood_count_components_4(base_grid, GRID_SIDE, GRID_SIDE, 0u);

  uint32_t argument_bit =
      (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;

  uint8_t hop_distance_map[GRID_SIDE * GRID_SIDE];
  uint8_t coverage_radius_hops = write_flood_hop_distances_four_way(
      base_grid, GRID_SIDE, GRID_SIDE, GRID_SIDE / 2u, GRID_SIDE / 2u, 1u,
      hop_distance_map);

  return (int)((checksum ^ coverage_radius_hops ^ argument_bit) &
               EXIT_CODE_MASK);
}
