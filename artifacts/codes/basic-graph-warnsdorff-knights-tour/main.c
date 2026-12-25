// @esw loop signed array static_local char struct
#include <stddef.h>
#include <stdint.h>

#define BOARD_SIZE 8
#define BOARD_SQUARE_COUNT 64
#define SMALL_BOARD_SIZE 5
#define SMALL_BOARD_SQUARE_COUNT 25
#define SECONDARY_BOARD_SIZE 6
#define KNIGHT_MOVE_COUNT 8u
#define DEGREE_SENTINEL 9u
#define SECONDARY_DEGREE_SENTINEL 99u

typedef struct {
  int32_t row_offset;
  int32_t column_offset;
} KnightStep;

/*
 * Counts the empty squares a knight can move to from (row, column), using a
 * move table. Returns the number of onward moves.
 */
static uint32_t knight_degree_with_move_table(const uint8_t *board,
                                              int32_t board_size, int32_t row,
                                              int32_t column) {
  static const KnightStep knight_moves[KNIGHT_MOVE_COUNT] = {
      {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};
  uint32_t degree = 0u;

  for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
    int32_t next_row = row + knight_moves[k].row_offset;
    int32_t next_column = column + knight_moves[k].column_offset;

    if (next_row >= 0 && next_column >= 0 && next_row < board_size &&
        next_column < board_size &&
        board[(size_t)next_row * (size_t)board_size + (size_t)next_column] ==
            0u) {
      ++degree;
    }
  }

  return degree;
}

/*
 * Counts the empty squares a knight can move to from (row, column), without
 * branches. Returns the number of onward moves.
 */
static uint32_t knight_degree_branchless(const uint8_t *board,
                                         int32_t board_size, int32_t row,
                                         int32_t column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};
  uint32_t degree = 0u;

  for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
    int32_t next_row = row + row_offsets[k];
    int32_t next_column = column + column_offsets[k];
    uint32_t is_inside =
        (uint32_t)((next_row >= 0) & (next_column >= 0) &
                   (next_row < board_size) & (next_column < board_size));
    int32_t safe_row = is_inside ? next_row : 0;
    int32_t safe_column = is_inside ? next_column : 0;
    uint32_t is_empty = (uint32_t)(board[(size_t)safe_row * (size_t)board_size +
                                         (size_t)safe_column] == 0u);

    degree += is_inside & is_empty;
  }

  return degree;
}

/*
 * Counts the unvisited squares a knight can move to from (row, column), using a
 * bitboard. Returns the number of onward moves.
 */
static uint32_t knight_degree_with_bitboard(uint64_t visited, int32_t row,
                                            int32_t column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};
  uint32_t degree = 0u;

  for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
    int32_t next_row = row + row_offsets[k];
    int32_t next_column = column + column_offsets[k];

    if (next_row >= 0 && next_column >= 0 && next_row < BOARD_SIZE &&
        next_column < BOARD_SIZE) {
      uint32_t square_index = (uint32_t)(next_row * BOARD_SIZE + next_column);

      degree += (uint32_t)(((visited >> square_index) & 1u) == 0u);
    }
  }

  return degree;
}

/*
 * Returns the squared distance from (row, column) to the center of the board.
 */
static int32_t knight_center_distance_squared(int32_t board_size, int32_t row,
                                              int32_t column) {
  int32_t middle = board_size - 1;
  int32_t row_difference = 2 * row - middle;
  int32_t column_difference = 2 * column - middle;

  return row_difference * row_difference +
         column_difference * column_difference;
}

/*
 * Returns the Manhattan distance from (row, column) to the nearest corner of
 * the board.
 */
static int32_t knight_corner_manhattan_distance(int32_t board_size, int32_t row,
                                                int32_t column) {
  int32_t row_distance =
      (row < board_size - 1 - row) ? row : (board_size - 1 - row);
  int32_t column_distance =
      (column < board_size - 1 - column) ? column : (board_size - 1 - column);

  return row_distance + column_distance;
}

/*
 * Builds a knight tour from the start square, breaking degree ties by the first
 * candidate found. Returns the number of squares visited.
 */
static uint32_t knight_tour_first_tie_break(uint8_t *board, int32_t board_size,
                                            int32_t start_row,
                                            int32_t start_column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  for (int32_t i = 0; i < board_size * board_size; ++i) {
    board[i] = 0u;
  }

  int32_t row = start_row;
  int32_t column = start_column;
  uint32_t step_number = 1u;

  board[(size_t)row * (size_t)board_size + (size_t)column] =
      (uint8_t)step_number;

  while (step_number < (uint32_t)(board_size * board_size)) {
    uint32_t best_degree = DEGREE_SENTINEL;
    int32_t best_row = -1;
    int32_t best_column = -1;

    for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
      int32_t next_row = row + row_offsets[k];
      int32_t next_column = column + column_offsets[k];

      if (next_row < 0 || next_column < 0 || next_row >= board_size ||
          next_column >= board_size ||
          board[(size_t)next_row * (size_t)board_size + (size_t)next_column] !=
              0u) {
        continue;
      }

      uint32_t candidate_degree = knight_degree_with_move_table(
          board, board_size, next_row, next_column);

      if (candidate_degree < best_degree) {
        best_degree = candidate_degree;
        best_row = next_row;
        best_column = next_column;
      }
    }

    if (best_row < 0) {
      break;
    }

    row = best_row;
    column = best_column;
    board[(size_t)row * (size_t)board_size + (size_t)column] =
        (uint8_t)(++step_number);
  }

  return step_number;
}

/*
 * Builds a knight tour from the start square, breaking degree ties by the last
 * candidate found. Returns the number of squares visited.
 */
static uint32_t knight_tour_last_tie_break(uint8_t *board, int32_t board_size,
                                           int32_t start_row,
                                           int32_t start_column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  for (int32_t i = 0; i < board_size * board_size; ++i) {
    board[i] = 0u;
  }

  int32_t row = start_row;
  int32_t column = start_column;
  uint32_t step_number = 1u;

  board[(size_t)row * (size_t)board_size + (size_t)column] =
      (uint8_t)step_number;

  while (step_number < (uint32_t)(board_size * board_size)) {
    uint32_t best_degree = DEGREE_SENTINEL;
    int32_t best_row = -1;
    int32_t best_column = -1;

    for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
      int32_t next_row = row + row_offsets[k];
      int32_t next_column = column + column_offsets[k];

      if (next_row < 0 || next_column < 0 || next_row >= board_size ||
          next_column >= board_size ||
          board[(size_t)next_row * (size_t)board_size + (size_t)next_column] !=
              0u) {
        continue;
      }

      uint32_t candidate_degree =
          knight_degree_branchless(board, board_size, next_row, next_column);

      if (candidate_degree <= best_degree) {
        best_degree = candidate_degree;
        best_row = next_row;
        best_column = next_column;
      }
    }

    if (best_row < 0) {
      break;
    }

    row = best_row;
    column = best_column;
    board[(size_t)row * (size_t)board_size + (size_t)column] =
        (uint8_t)(++step_number);
  }

  return step_number;
}

/*
 * Builds a knight tour from the start square, breaking degree ties by the
 * farthest squared distance from center. Returns the number of squares visited.
 */
static uint32_t knight_tour_center_tie_break(uint8_t *board, int32_t board_size,
                                             int32_t start_row,
                                             int32_t start_column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  for (int32_t i = 0; i < board_size * board_size; ++i) {
    board[i] = 0u;
  }

  int32_t row = start_row;
  int32_t column = start_column;
  uint32_t step_number = 1u;

  board[(size_t)row * (size_t)board_size + (size_t)column] =
      (uint8_t)step_number;

  while (step_number < (uint32_t)(board_size * board_size)) {
    uint32_t best_degree = DEGREE_SENTINEL;
    int32_t best_distance = -1;
    int32_t best_row = -1;
    int32_t best_column = -1;

    for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
      int32_t next_row = row + row_offsets[k];
      int32_t next_column = column + column_offsets[k];

      if (next_row < 0 || next_column < 0 || next_row >= board_size ||
          next_column >= board_size ||
          board[(size_t)next_row * (size_t)board_size + (size_t)next_column] !=
              0u) {
        continue;
      }

      uint32_t candidate_degree = knight_degree_with_move_table(
          board, board_size, next_row, next_column);
      int32_t candidate_distance =
          knight_center_distance_squared(board_size, next_row, next_column);

      if (candidate_degree < best_degree ||
          (candidate_degree == best_degree &&
           candidate_distance > best_distance)) {
        best_degree = candidate_degree;
        best_distance = candidate_distance;
        best_row = next_row;
        best_column = next_column;
      }
    }

    if (best_row < 0) {
      break;
    }

    row = best_row;
    column = best_column;
    board[(size_t)row * (size_t)board_size + (size_t)column] =
        (uint8_t)(++step_number);
  }

  return step_number;
}

/*
 * Builds a knight tour from the start square, breaking degree ties by the
 * smallest corner Manhattan distance. Returns the number of squares visited.
 */
static uint32_t knight_tour_manhattan_tie_break(uint8_t *board,
                                                int32_t board_size,
                                                int32_t start_row,
                                                int32_t start_column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  for (int32_t i = 0; i < board_size * board_size; ++i) {
    board[i] = 0u;
  }

  int32_t row = start_row;
  int32_t column = start_column;
  uint32_t step_number = 1u;

  board[(size_t)row * (size_t)board_size + (size_t)column] =
      (uint8_t)step_number;

  while (step_number < (uint32_t)(board_size * board_size)) {
    uint32_t best_degree = DEGREE_SENTINEL;
    int32_t best_manhattan = board_size * 2;
    int32_t best_row = -1;
    int32_t best_column = -1;

    for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
      int32_t next_row = row + row_offsets[k];
      int32_t next_column = column + column_offsets[k];

      if (next_row < 0 || next_column < 0 || next_row >= board_size ||
          next_column >= board_size ||
          board[(size_t)next_row * (size_t)board_size + (size_t)next_column] !=
              0u) {
        continue;
      }

      uint32_t candidate_degree = knight_degree_with_move_table(
          board, board_size, next_row, next_column);
      int32_t candidate_manhattan =
          knight_corner_manhattan_distance(board_size, next_row, next_column);

      if (candidate_degree < best_degree ||
          (candidate_degree == best_degree &&
           candidate_manhattan < best_manhattan)) {
        best_degree = candidate_degree;
        best_manhattan = candidate_manhattan;
        best_row = next_row;
        best_column = next_column;
      }
    }

    if (best_row < 0) {
      break;
    }

    row = best_row;
    column = best_column;
    board[(size_t)row * (size_t)board_size + (size_t)column] =
        (uint8_t)(++step_number);
  }

  return step_number;
}

/*
 * Builds a knight tour from the start square, breaking degree ties by the
 * degree sum of onward squares. Returns the number of squares visited.
 */
static uint32_t knight_tour_secondary_degree_tie_break(uint8_t *board,
                                                       int32_t board_size,
                                                       int32_t start_row,
                                                       int32_t start_column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  for (int32_t i = 0; i < board_size * board_size; ++i) {
    board[i] = 0u;
  }

  int32_t row = start_row;
  int32_t column = start_column;
  uint32_t step_number = 1u;

  board[(size_t)row * (size_t)board_size + (size_t)column] =
      (uint8_t)step_number;

  while (step_number < (uint32_t)(board_size * board_size)) {
    uint32_t best_degree = DEGREE_SENTINEL;
    uint32_t best_secondary_degree = SECONDARY_DEGREE_SENTINEL;
    int32_t best_row = -1;
    int32_t best_column = -1;

    for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
      int32_t next_row = row + row_offsets[k];
      int32_t next_column = column + column_offsets[k];

      if (next_row < 0 || next_column < 0 || next_row >= board_size ||
          next_column >= board_size ||
          board[(size_t)next_row * (size_t)board_size + (size_t)next_column] !=
              0u) {
        continue;
      }

      uint32_t candidate_degree = knight_degree_with_move_table(
          board, board_size, next_row, next_column);
      uint32_t secondary_degree = 0u;

      for (uint32_t move_index = 0u; move_index < KNIGHT_MOVE_COUNT;
           ++move_index) {
        int32_t secondary_row = next_row + row_offsets[move_index];
        int32_t secondary_column = next_column + column_offsets[move_index];

        if (secondary_row >= 0 && secondary_column >= 0 &&
            secondary_row < board_size && secondary_column < board_size &&
            board[(size_t)secondary_row * (size_t)board_size +
                  (size_t)secondary_column] == 0u) {
          secondary_degree += knight_degree_with_move_table(
              board, board_size, secondary_row, secondary_column);
        }
      }

      if (candidate_degree < best_degree ||
          (candidate_degree == best_degree &&
           secondary_degree < best_secondary_degree)) {
        best_degree = candidate_degree;
        best_secondary_degree = secondary_degree;
        best_row = next_row;
        best_column = next_column;
      }
    }

    if (best_row < 0) {
      break;
    }

    row = best_row;
    column = best_column;
    board[(size_t)row * (size_t)board_size + (size_t)column] =
        (uint8_t)(++step_number);
  }

  return step_number;
}

/*
 * Builds a knight tour on an 8x8 bitboard from the start square, breaking ties
 * by the first candidate. Returns the number of squares visited.
 */
static uint32_t knight_tour_bitboard_8x8(int32_t start_row,
                                         int32_t start_column) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  int32_t row = start_row;
  int32_t column = start_column;
  uint64_t visited = (uint64_t)1u << (uint32_t)(row * BOARD_SIZE + column);
  uint32_t step_number = 1u;

  while (step_number < BOARD_SQUARE_COUNT) {
    uint32_t best_degree = DEGREE_SENTINEL;
    int32_t best_row = -1;
    int32_t best_column = -1;

    for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
      int32_t next_row = row + row_offsets[k];
      int32_t next_column = column + column_offsets[k];

      if (next_row < 0 || next_column < 0 || next_row >= BOARD_SIZE ||
          next_column >= BOARD_SIZE) {
        continue;
      }

      uint32_t square_index = (uint32_t)(next_row * BOARD_SIZE + next_column);

      if (((visited >> square_index) & 1u) != 0u) {
        continue;
      }

      uint32_t candidate_degree =
          knight_degree_with_bitboard(visited, next_row, next_column);

      if (candidate_degree < best_degree) {
        best_degree = candidate_degree;
        best_row = next_row;
        best_column = next_column;
      }
    }

    if (best_row < 0) {
      break;
    }

    row = best_row;
    column = best_column;
    visited |= (uint64_t)1u << (uint32_t)(row * BOARD_SIZE + column);
    ++step_number;
  }

  return step_number;
}

/*
 * Checks whether the finished tour ends one knight move away from its start
 * square. Returns 1 if the tour is closed, otherwise 0.
 */
static uint32_t knight_tour_is_closed(const uint8_t *board,
                                      int32_t board_size) {
  int32_t start_row = -1;
  int32_t start_column = -1;
  int32_t end_row = -1;
  int32_t end_column = -1;
  uint8_t final_step = (uint8_t)(board_size * board_size);

  for (int32_t row = 0; row < board_size; ++row) {
    for (int32_t column = 0; column < board_size; ++column) {
      uint8_t cell_value =
          board[(size_t)row * (size_t)board_size + (size_t)column];

      if (cell_value == 1u) {
        start_row = row;
        start_column = column;
      }

      if (cell_value == final_step) {
        end_row = row;
        end_column = column;
      }
    }
  }

  if (start_row < 0 || end_row < 0) {
    return 0u;
  }

  int32_t row_difference =
      start_row > end_row ? (start_row - end_row) : (end_row - start_row);
  int32_t column_difference = start_column > end_column
                                  ? (start_column - end_column)
                                  : (end_column - start_column);

  return (uint32_t)((row_difference == 1 && column_difference == 2) ||
                    (row_difference == 2 && column_difference == 1));
}

/*
 * Fills the board by depth-first backtracking within a node budget.
 * Returns 1 if the board is completely filled, otherwise 0.
 */
static uint32_t knight_tour_backtrack_small_board(uint8_t *board,
                                                  int32_t board_size,
                                                  int32_t row, int32_t column,
                                                  uint32_t step_number,
                                                  uint32_t *budget) {
  static const int32_t row_offsets[KNIGHT_MOVE_COUNT] = {-2, -2, -1, -1,
                                                         1,  1,  2,  2};
  static const int32_t column_offsets[KNIGHT_MOVE_COUNT] = {-1, 1, -2, 2,
                                                            -2, 2, -1, 1};

  if (step_number == (uint32_t)(board_size * board_size)) {
    return 1u;
  }

  if (*budget == 0u) {
    return 0u;
  }

  --(*budget);

  for (uint32_t k = 0u; k < KNIGHT_MOVE_COUNT; ++k) {
    int32_t next_row = row + row_offsets[k];
    int32_t next_column = column + column_offsets[k];

    if (next_row < 0 || next_column < 0 || next_row >= board_size ||
        next_column >= board_size) {
      continue;
    }

    size_t square_index =
        (size_t)next_row * (size_t)board_size + (size_t)next_column;

    if (board[square_index] != 0u) {
      continue;
    }

    board[square_index] = (uint8_t)(step_number + 1u);

    if (knight_tour_backtrack_small_board(board, board_size, next_row,
                                          next_column, step_number + 1u,
                                          budget)) {
      return 1u;
    }

    board[square_index] = 0u;
  }

  return 0u;
}

int main(int argc, char **argv) {
  uint32_t seed =
      (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 4u;

  seed ^= (uint32_t)argc * 7u;

  int32_t start_row = (int32_t)(seed % (uint32_t)BOARD_SIZE);
  int32_t start_column = (int32_t)((seed / 3u) % (uint32_t)BOARD_SIZE);
  uint8_t board[BOARD_SQUARE_COUNT] = {0};
  uint8_t small_board[SMALL_BOARD_SQUARE_COUNT] = {0};
  uint32_t combined_result = 0u;

  combined_result +=
      knight_tour_first_tie_break(board, BOARD_SIZE, start_row, start_column);
  combined_result += knight_tour_is_closed(board, BOARD_SIZE) * 19u;
  combined_result +=
      knight_tour_last_tie_break(board, BOARD_SIZE, start_row, start_column);
  combined_result +=
      knight_tour_center_tie_break(board, BOARD_SIZE, start_row, start_column);
  combined_result += knight_tour_manhattan_tie_break(board, BOARD_SIZE,
                                                     start_row, start_column);
  combined_result += knight_tour_secondary_degree_tie_break(
      board, SECONDARY_BOARD_SIZE, start_row % SECONDARY_BOARD_SIZE,
      start_column % SECONDARY_BOARD_SIZE);
  combined_result += knight_tour_bitboard_8x8(start_row, start_column);
  small_board[0] = 1u;

  uint32_t budget = 2000u;

  combined_result += knight_tour_backtrack_small_board(
                         small_board, SMALL_BOARD_SIZE, 0, 0, 1u, &budget) *
                     7u;

  uint32_t is_argv0_zero =
      (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;

  return (int)((combined_result ^ is_argv0_zero) & 0x7fu);
}
