// @esw loop array bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_BOARD_SIZE 12u
#define MAX_BOARD_2D_SIZE 10u
#define STACK_CAPACITY (MAX_BOARD_SIZE + 1u)
#define SAMPLE_PLACEMENT_SIZE 8u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define SEQUENCE_HASH_MULTIPLIER 31u
#define MAIN_BOARD_SIZE_BASE 6u
#define MAIN_BOARD_SIZE_SPAN 3u
#define EXIT_CODE_MASK 0x7fu

/*
 * Counts the placements for the remaining rows, checking each queen against the
 * earlier columns. Returns the number of complete placements.
 */
static uint32_t count_placements_array_scan(uint32_t row, uint32_t board_size,
                                            uint32_t *columns) {
  if (row == board_size) {
    return 1u;
  }

  uint32_t solution_count = 0;

  for (uint32_t column_index = 0; column_index < board_size; ++column_index) {
    uint32_t is_position_safe = 1u;

    for (uint32_t previous_row = 0; previous_row < row; ++previous_row) {
      uint32_t placed_column = columns[previous_row];
      uint32_t column_distance = placed_column > column_index
                                     ? placed_column - column_index
                                     : column_index - placed_column;

      if (placed_column == column_index ||
          column_distance == row - previous_row) {
        is_position_safe = 0u;
        break;
      }
    }

    if (is_position_safe != 0u) {
      columns[row] = column_index;
      solution_count +=
          count_placements_array_scan(row + 1u, board_size, columns);
    }
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions by scanning the earlier columns for each new
 * queen. Returns the number of solutions, or 0 if board_size is too large.
 */
uint32_t count_n_queens_recursive_array_scan(uint32_t board_size) {
  uint32_t columns[MAX_BOARD_SIZE] = {0};

  if (board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  return count_placements_array_scan(0u, board_size, columns);
}

/*
 * Counts placements for the remaining rows using boolean tables for columns and
 * diagonals. Returns the number of complete placements.
 */
static uint32_t count_placements_bool_tables(uint32_t row, uint32_t board_size,
                                             uint8_t *is_column_used,
                                             uint8_t *is_diagonal_used,
                                             uint8_t *is_anti_diagonal_used) {
  if (row == board_size) {
    return 1u;
  }

  uint32_t solution_count = 0;

  for (uint32_t column_index = 0; column_index < board_size; ++column_index) {
    uint32_t diagonal_index = row + column_index;
    uint32_t anti_diagonal_index = row + board_size - 1u - column_index;

    if (!is_column_used[column_index] && !is_diagonal_used[diagonal_index] &&
        !is_anti_diagonal_used[anti_diagonal_index]) {
      is_column_used[column_index] = 1u;
      is_diagonal_used[diagonal_index] = 1u;
      is_anti_diagonal_used[anti_diagonal_index] = 1u;
      solution_count +=
          count_placements_bool_tables(row + 1u, board_size, is_column_used,
                                       is_diagonal_used, is_anti_diagonal_used);
      is_column_used[column_index] = 0u;
      is_diagonal_used[diagonal_index] = 0u;
      is_anti_diagonal_used[anti_diagonal_index] = 0u;
    }
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions using boolean tables for columns and diagonals.
 * Returns the number of solutions, or 0 if board_size is too large.
 */
uint32_t count_n_queens_recursive_bool_tables(uint32_t board_size) {
  if (board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  uint8_t is_column_used[MAX_BOARD_SIZE] = {0};
  uint8_t is_diagonal_used[2u * MAX_BOARD_SIZE] = {0};
  uint8_t is_anti_diagonal_used[2u * MAX_BOARD_SIZE] = {0};

  return count_placements_bool_tables(0u, board_size, is_column_used,
                                      is_diagonal_used, is_anti_diagonal_used);
}

/*
 * Counts placements for the remaining rows using bitmasks for columns and
 * diagonals. Returns the number of complete placements.
 */
static uint32_t count_placements_bitmask(uint32_t full_mask,
                                         uint32_t column_mask,
                                         uint32_t left_diagonal_mask,
                                         uint32_t right_diagonal_mask) {
  if (column_mask == full_mask) {
    return 1u;
  }

  uint32_t solution_count = 0;
  uint32_t available_mask =
      full_mask & ~(column_mask | left_diagonal_mask | right_diagonal_mask);

  while (available_mask != 0u) {
    uint32_t placement_bit = available_mask & (0u - available_mask);

    available_mask ^= placement_bit;
    solution_count +=
        count_placements_bitmask(full_mask, column_mask | placement_bit,
                                 (left_diagonal_mask | placement_bit) << 1u,
                                 (right_diagonal_mask | placement_bit) >> 1u);
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions using bitmasks for columns and diagonals.
 * Returns the number of solutions, or 0 if board_size is invalid.
 */
uint32_t count_n_queens_recursive_bitmask(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  return count_placements_bitmask((1u << board_size) - 1u, 0u, 0u, 0u);
}

/*
 * Counts placements for the remaining rows by testing each column bit in turn.
 * Returns the number of complete placements.
 */
static uint32_t count_placements_bitmask_shift(uint32_t row,
                                               uint32_t board_size,
                                               uint32_t column_mask,
                                               uint32_t left_diagonal_mask,
                                               uint32_t right_diagonal_mask) {
  if (row == board_size) {
    return 1u;
  }

  uint32_t solution_count = 0;
  uint32_t blocked_mask =
      column_mask | left_diagonal_mask | right_diagonal_mask;

  for (uint32_t column_index = 0; column_index < board_size; ++column_index) {
    uint32_t placement_bit = 1u << column_index;

    if ((blocked_mask & placement_bit) == 0u) {
      solution_count += count_placements_bitmask_shift(
          row + 1u, board_size, column_mask | placement_bit,
          (left_diagonal_mask | placement_bit) << 1u,
          (right_diagonal_mask | placement_bit) >> 1u);
    }
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions by testing each column bit against the blocked
 * mask. Returns the number of solutions, or 0 if board_size is invalid.
 */
uint32_t count_n_queens_recursive_bitmask_shift(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  return count_placements_bitmask_shift(0u, board_size, 0u, 0u, 0u);
}

/*
 * Counts the N-Queens solutions by counting only the left half of the first row
 * and mirroring it. Returns the number of solutions, or 0 if board_size is
 * invalid.
 */
uint32_t count_n_queens_recursive_bitmask_symmetry(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  if (board_size == 1u) {
    return 1u;
  }

  uint32_t full_mask = (1u << board_size) - 1u;
  uint32_t half_size = board_size >> 1u;
  uint32_t solution_count = 0;

  for (uint32_t column_index = 0; column_index < half_size; ++column_index) {
    uint32_t placement_bit = 1u << column_index;

    solution_count += count_placements_bitmask(
        full_mask, placement_bit, placement_bit << 1u, placement_bit >> 1u);
  }

  solution_count <<= 1u;

  if ((board_size & 1u) != 0u) {
    uint32_t middle_column_bit = 1u << half_size;

    solution_count += count_placements_bitmask(full_mask, middle_column_bit,
                                               middle_column_bit << 1u,
                                               middle_column_bit >> 1u);
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions with an explicit column stack instead of
 * recursion. Returns the number of solutions, or 0 if board_size is invalid.
 */
uint32_t count_n_queens_iterative_array_stack(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  uint32_t columns[MAX_BOARD_SIZE] = {0};
  uint32_t row = 0;
  uint32_t column = 0;
  uint32_t solution_count = 0;

  while (true) {
    while (column < board_size) {
      uint32_t is_position_safe = 1u;

      for (uint32_t previous_row = 0; previous_row < row; ++previous_row) {
        uint32_t placed_column = columns[previous_row];
        uint32_t column_distance = placed_column > column
                                       ? placed_column - column
                                       : column - placed_column;

        if (placed_column == column || column_distance == row - previous_row) {
          is_position_safe = 0u;
          break;
        }
      }

      if (is_position_safe != 0u) {
        break;
      }

      ++column;
    }

    if (column < board_size) {
      columns[row] = column;

      if (row + 1u == board_size) {
        ++solution_count;
        ++column;
      } else {
        ++row;
        column = 0u;
      }
    } else {
      if (row == 0u) {
        break;
      }

      --row;
      column = columns[row] + 1u;
    }
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions with explicit bitmask stacks instead of
 * recursion. Returns the number of solutions, or 0 if board_size is invalid.
 */
uint32_t count_n_queens_iterative_bitmask_stack(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  uint32_t full_mask = (1u << board_size) - 1u;
  uint32_t stack_available_masks[STACK_CAPACITY];
  uint32_t stack_column_masks[STACK_CAPACITY];
  uint32_t stack_left_diagonal_masks[STACK_CAPACITY];
  uint32_t stack_right_diagonal_masks[STACK_CAPACITY];
  uint32_t stack_top_index = 0;
  uint32_t solution_count = 0;

  stack_available_masks[0] = full_mask;
  stack_column_masks[0] = 0u;
  stack_left_diagonal_masks[0] = 0u;
  stack_right_diagonal_masks[0] = 0u;

  while (true) {
    uint32_t available_mask = stack_available_masks[stack_top_index];

    if (available_mask == 0u) {
      if (stack_top_index == 0u) {
        break;
      }

      --stack_top_index;
      continue;
    }

    uint32_t placement_bit = available_mask & (0u - available_mask);

    stack_available_masks[stack_top_index] = available_mask ^ placement_bit;

    uint32_t next_column_mask =
        stack_column_masks[stack_top_index] | placement_bit;

    if (next_column_mask == full_mask) {
      ++solution_count;
      continue;
    }

    uint32_t next_left_diagonal_mask =
        (stack_left_diagonal_masks[stack_top_index] | placement_bit) << 1u;
    uint32_t next_right_diagonal_mask =
        (stack_right_diagonal_masks[stack_top_index] | placement_bit) >> 1u;

    ++stack_top_index;
    stack_column_masks[stack_top_index] = next_column_mask;
    stack_left_diagonal_masks[stack_top_index] = next_left_diagonal_mask;
    stack_right_diagonal_masks[stack_top_index] = next_right_diagonal_mask;
    stack_available_masks[stack_top_index] =
        full_mask & ~(next_column_mask | next_left_diagonal_mask |
                      next_right_diagonal_mask);
  }

  return solution_count;
}

/*
 * Finds the first N-Queens placement by backtracking, storing its columns in
 * placement_columns. Returns 1 if a placement was found, otherwise 0.
 */
static uint32_t find_first_placement_recursive(
    uint32_t row, uint32_t board_size, uint32_t full_mask, uint32_t column_mask,
    uint32_t left_diagonal_mask, uint32_t right_diagonal_mask,
    uint32_t *placement_columns) {
  if (row == board_size) {
    return 1u;
  }

  uint32_t available_mask =
      full_mask & ~(column_mask | left_diagonal_mask | right_diagonal_mask);

  while (available_mask != 0u) {
    uint32_t placement_bit = available_mask & (0u - available_mask);
    uint32_t column_index = 0;
    uint32_t remaining_bit = placement_bit;

    available_mask ^= placement_bit;

    while ((remaining_bit & 1u) == 0u) {
      remaining_bit >>= 1u;
      ++column_index;
    }

    placement_columns[row] = column_index;

    if (find_first_placement_recursive(
            row + 1u, board_size, full_mask, column_mask | placement_bit,
            (left_diagonal_mask | placement_bit) << 1u,
            (right_diagonal_mask | placement_bit) >> 1u, placement_columns)) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Hashes the first N-Queens placement found by recursive backtracking, using
 * FNV-1a. Returns 0 if board_size is invalid or no placement exists.
 */
uint32_t hash_first_n_queens_solution_recursive(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  uint32_t placement_columns[MAX_BOARD_SIZE] = {0};

  if (!find_first_placement_recursive(0u, board_size, (1u << board_size) - 1u,
                                      0u, 0u, 0u, placement_columns)) {
    return 0u;
  }

  uint32_t hash = FNV_OFFSET_BASIS;

  for (uint32_t column_index = 0; column_index < board_size; ++column_index) {
    hash = (hash ^ placement_columns[column_index]) * FNV_PRIME;
  }

  return hash;
}

/*
 * Counts the N-Queens solutions when the first row queen is fixed to
 * first_row_column. Returns the number of solutions, or 0 if the arguments are
 * invalid.
 */
uint32_t count_n_queens_with_first_row_column(uint32_t board_size,
                                              uint32_t first_row_column) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE ||
      first_row_column >= board_size) {
    return 0u;
  }

  uint32_t full_mask = (1u << board_size) - 1u;
  uint32_t placement_bit = 1u << first_row_column;

  return count_placements_bitmask(full_mask, placement_bit, placement_bit << 1u,
                                  placement_bit >> 1u);
}

/*
 * Checks that a column-per-row placement has no two queens sharing a column or
 * diagonal. Returns 1 if the placement is valid, otherwise 0.
 */
uint32_t is_valid_n_queens_placement(const uint32_t *placement,
                                     uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  uint32_t column_mask = 0u;
  uint32_t left_diagonal_mask = 0u;
  uint32_t right_diagonal_mask = 0u;

  for (uint32_t row = 0; row < board_size; ++row) {
    uint32_t column = placement[row];

    if (column >= board_size) {
      return 0u;
    }

    uint32_t column_bit = 1u << column;
    uint32_t left_diagonal_bit = 1u << (row + column);
    uint32_t right_diagonal_bit = 1u << (row + board_size - 1u - column);

    if ((column_mask & column_bit) ||
        (left_diagonal_mask & left_diagonal_bit) ||
        (right_diagonal_mask & right_diagonal_bit)) {
      return 0u;
    }

    column_mask |= column_bit;
    left_diagonal_mask |= left_diagonal_bit;
    right_diagonal_mask |= right_diagonal_bit;
  }

  return 1u;
}

/*
 * Checks whether a queen can be placed at (row, column) given the queens in the
 * earlier rows. Returns 1 if the square is safe, otherwise 0.
 */
static uint32_t is_board_position_safe(const uint8_t *board,
                                       uint32_t board_size, uint32_t row,
                                       uint32_t column) {
  for (uint32_t previous_row = 0; previous_row < row; ++previous_row) {
    if (board[previous_row * board_size + column]) {
      return 0u;
    }

    uint32_t row_distance = row - previous_row;

    if (column >= row_distance &&
        board[previous_row * board_size + (column - row_distance)]) {
      return 0u;
    }

    if (column + row_distance < board_size &&
        board[previous_row * board_size + (column + row_distance)]) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Counts placements for the remaining rows on a two-dimensional board.
 * Returns the number of complete placements.
 */
static uint32_t count_placements_board_2d(uint8_t *board, uint32_t board_size,
                                          uint32_t row) {
  if (row == board_size) {
    return 1u;
  }

  uint32_t solution_count = 0;

  for (uint32_t column_index = 0; column_index < board_size; ++column_index) {
    if (is_board_position_safe(board, board_size, row, column_index)) {
      board[row * board_size + column_index] = 1u;
      solution_count += count_placements_board_2d(board, board_size, row + 1u);
      board[row * board_size + column_index] = 0u;
    }
  }

  return solution_count;
}

/*
 * Counts the N-Queens solutions on a two-dimensional board.
 * Returns the number of solutions, or 0 if board_size is too large.
 */
uint32_t count_n_queens_recursive_board_2d(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_2D_SIZE) {
    return 0u;
  }

  uint8_t board[MAX_BOARD_2D_SIZE * MAX_BOARD_2D_SIZE] = {0};

  return count_placements_board_2d(board, board_size, 0u);
}

/*
 * Hashes the first N-Queens placement found by an explicit bitmask stack.
 * Returns 0 if board_size is invalid or no placement exists.
 */
uint32_t hash_first_n_queens_solution_iterative_bitmask(uint32_t board_size) {
  if (board_size == 0u || board_size > MAX_BOARD_SIZE) {
    return 0u;
  }

  uint32_t full_mask = (1u << board_size) - 1u;
  uint32_t stack_available_masks[STACK_CAPACITY];
  uint32_t stack_column_masks[STACK_CAPACITY];
  uint32_t stack_left_diagonal_masks[STACK_CAPACITY];
  uint32_t stack_right_diagonal_masks[STACK_CAPACITY];
  uint32_t chosen_bits[STACK_CAPACITY] = {0};
  uint32_t stack_top_index = 0;

  stack_available_masks[0] = full_mask;
  stack_column_masks[0] = 0u;
  stack_left_diagonal_masks[0] = 0u;
  stack_right_diagonal_masks[0] = 0u;

  while (true) {
    uint32_t available_mask = stack_available_masks[stack_top_index];

    if (available_mask == 0u) {
      if (stack_top_index == 0u) {
        return 0u;
      }

      --stack_top_index;
      continue;
    }

    uint32_t placement_bit = available_mask & (0u - available_mask);

    stack_available_masks[stack_top_index] = available_mask ^ placement_bit;
    chosen_bits[stack_top_index] = placement_bit;

    uint32_t next_column_mask =
        stack_column_masks[stack_top_index] | placement_bit;

    if (next_column_mask == full_mask) {
      uint32_t hash = 0;

      for (uint32_t i = 0; i <= stack_top_index; ++i) {
        hash = hash * SEQUENCE_HASH_MULTIPLIER + chosen_bits[i];
      }

      return hash;
    }

    uint32_t next_left_diagonal_mask =
        (stack_left_diagonal_masks[stack_top_index] | placement_bit) << 1u;
    uint32_t next_right_diagonal_mask =
        (stack_right_diagonal_masks[stack_top_index] | placement_bit) >> 1u;

    ++stack_top_index;
    stack_column_masks[stack_top_index] = next_column_mask;
    stack_left_diagonal_masks[stack_top_index] = next_left_diagonal_mask;
    stack_right_diagonal_masks[stack_top_index] = next_right_diagonal_mask;
    stack_available_masks[stack_top_index] =
        full_mask & ~(next_column_mask | next_left_diagonal_mask |
                      next_right_diagonal_mask);
  }
}

int main(int argc, char **argv) {
  uint32_t board_size =
      MAIN_BOARD_SIZE_BASE + ((uint32_t)(unsigned)argc % MAIN_BOARD_SIZE_SPAN);
  uint32_t first_row_column = (uint32_t)(unsigned)argc % board_size;
  uint32_t sample_placement[SAMPLE_PLACEMENT_SIZE] = {0, 4, 7, 5, 2, 6, 1, 3};

  if (((unsigned)argc & 1u) != 0u) {
    sample_placement[0] = 1u;
  }

  uint32_t result_checksum = 0;

  result_checksum += count_n_queens_recursive_array_scan(board_size);
  result_checksum ^= count_n_queens_recursive_bool_tables(board_size) * 3u;
  result_checksum += count_n_queens_recursive_bitmask(board_size) * 5u;
  result_checksum ^= count_n_queens_recursive_bitmask_shift(board_size) * 7u;
  result_checksum +=
      count_n_queens_recursive_bitmask_symmetry(board_size) * 11u;
  result_checksum ^= count_n_queens_iterative_array_stack(board_size) * 13u;
  result_checksum += count_n_queens_iterative_bitmask_stack(board_size) * 17u;
  result_checksum ^= hash_first_n_queens_solution_recursive(board_size);
  result_checksum +=
      count_n_queens_with_first_row_column(board_size, first_row_column) * 19u;
  result_checksum ^=
      is_valid_n_queens_placement(sample_placement, SAMPLE_PLACEMENT_SIZE) *
      23u;
  result_checksum += count_n_queens_recursive_board_2d(board_size) * 29u;
  result_checksum ^= hash_first_n_queens_solution_iterative_bitmask(board_size);

  return (int)((result_checksum + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
