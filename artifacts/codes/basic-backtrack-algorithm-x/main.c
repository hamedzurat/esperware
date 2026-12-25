// @esw loop switch signed array char bits
#include <stddef.h>
#include <stdint.h>

#define ROW_COUNT 10
#define COLUMN_COUNT 7
#define MATRIX_CELL_COUNT (ROW_COUNT * COLUMN_COUNT)
#define FIXED_ROW_COUNT 3u
#define STACK_DEPTH_LIMIT 16u
#define COVER_COUNT_LIMIT 8u
#define BEST_COUNT_INITIAL 33u

/*
 * Selects the first column that is still active.
 * Returns the column index, or column_count if no column is active.
 */
uint32_t select_column_first_uncovered(uint32_t active_columns,
                                       size_t column_count) {
  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if ((active_columns & (1u << column_index)) != 0u) {
      return (uint32_t)column_index;
    }
  }

  return (uint32_t)column_count;
}

/*
 * Selects the active column with the fewest active rows, scanning a row-major
 * matrix. Returns the column index, or column_count if no column is active.
 */
uint32_t select_column_mrv_row_major(const uint8_t *matrix, size_t row_count,
                                     size_t column_count, uint32_t active_rows,
                                     uint32_t active_columns) {
  uint32_t best_column = (uint32_t)column_count;
  uint32_t best_count = (uint32_t)row_count + 1u;

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if ((active_columns & (1u << column_index)) == 0u) {
      continue;
    }

    uint32_t count = 0;

    for (size_t row_index = 0; row_index < row_count; ++row_index) {
      if ((active_rows & (1u << row_index)) != 0u &&
          matrix[row_index * column_count + column_index] != 0u) {
        ++count;
      }
    }

    if (count < best_count) {
      best_count = count;
      best_column = (uint32_t)column_index;
    }
  }

  return best_column;
}

/*
 * Selects the active column with the fewest active rows, scanning a
 * column-major matrix. Returns the column index, or column_count if no column
 * is active.
 */
uint32_t select_column_mrv_column_major(const uint8_t *column_matrix,
                                        size_t row_count, size_t column_count,
                                        uint32_t active_rows,
                                        uint32_t active_columns) {
  uint32_t best_column = (uint32_t)column_count;
  uint32_t best_count = (uint32_t)row_count + 1u;

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if ((active_columns & (1u << column_index)) == 0u) {
      continue;
    }

    const uint8_t *column_pointer = column_matrix + column_index * row_count;
    uint32_t count = 0;

    for (size_t row_index = 0; row_index < row_count; ++row_index) {
      if ((active_rows & (1u << row_index)) != 0u &&
          column_pointer[row_index] != 0u) {
        ++count;
      }
    }

    if (count < best_count) {
      best_count = count;
      best_column = (uint32_t)column_index;
    }
  }

  return best_column;
}

/*
 * Selects the active column with the fewest active rows, using one bitmask per
 * row. Returns the column index, or column_count if no column is active.
 */
uint32_t select_column_mrv_row_masks(const uint32_t *row_masks,
                                     size_t row_count, size_t column_count,
                                     uint32_t active_rows,
                                     uint32_t active_columns) {
  uint32_t best_column = (uint32_t)column_count;
  uint32_t best_count = (uint32_t)row_count + 1u;

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    uint32_t column_bit = 1u << column_index;

    if ((active_columns & column_bit) == 0u) {
      continue;
    }

    uint32_t count = 0;

    for (size_t row_index = 0; row_index < row_count; ++row_index) {
      if ((active_rows & (1u << row_index)) != 0u &&
          (row_masks[row_index] & column_bit) != 0u) {
        ++count;
      }
    }

    if (count < best_count) {
      best_count = count;
      best_column = (uint32_t)column_index;
    }
  }

  return best_column;
}

/*
 * Selects the active column with the fewest active rows, returning early on a
 * count of 0 or 1. Returns the column index, or column_count if no column is
 * active.
 */
uint32_t select_column_mrv_early_stop(const uint32_t *column_masks,
                                      size_t column_count, uint32_t active_rows,
                                      uint32_t active_columns) {
  uint32_t best_column = (uint32_t)column_count;
  uint32_t best_count = BEST_COUNT_INITIAL;

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if ((active_columns & (1u << column_index)) == 0u) {
      continue;
    }

    uint32_t remaining_bits = column_masks[column_index] & active_rows;
    uint32_t count = 0;

    while (remaining_bits != 0u) {
      remaining_bits &= remaining_bits - 1u;
      ++count;
    }

    if (count < best_count) {
      best_count = count;
      best_column = (uint32_t)column_index;

      if (count <= 1u) {
        return best_column;
      }
    }
  }

  return best_column;
}

/*
 * Removes the chosen row and every row that conflicts with it, scanning the
 * matrix. Stores the remaining rows in next_rows and returns the columns still
 * to cover.
 */
uint32_t cover_row_matrix_scan(const uint8_t *matrix, size_t row_count,
                               size_t column_count, uint32_t active_rows,
                               uint32_t active_columns, size_t chosen_row,
                               uint32_t *next_rows) {
  uint32_t covered_columns = 0u;

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if (matrix[chosen_row * column_count + column_index] != 0u) {
      covered_columns |= 1u << column_index;
    }
  }

  uint32_t remaining_rows = active_rows & ~(1u << chosen_row);

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    if ((remaining_rows & (1u << row_index)) == 0u) {
      continue;
    }

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      if ((covered_columns & (1u << column_index)) != 0u &&
          matrix[row_index * column_count + column_index] != 0u) {
        remaining_rows &= ~(1u << row_index);
        break;
      }
    }
  }

  *next_rows = remaining_rows;
  return active_columns & ~covered_columns;
}

/*
 * Removes the chosen row and every row that conflicts with it, using row and
 * column bitmasks. Stores the remaining rows in next_rows and returns the
 * columns still to cover.
 */
uint32_t cover_row_bitmask(const uint32_t *row_masks,
                           const uint32_t *column_masks, size_t column_count,
                           uint32_t active_rows, uint32_t active_columns,
                           size_t chosen_row, uint32_t *next_rows) {
  uint32_t covered_columns = row_masks[chosen_row];
  uint32_t conflict_rows = 1u << chosen_row;

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if ((covered_columns & (1u << column_index)) != 0u) {
      conflict_rows |= column_masks[column_index];
    }
  }

  *next_rows = active_rows & ~conflict_rows;
  return active_columns & ~covered_columns;
}

/*
 * Checks whether any active column has no active rows left.
 * Returns 1 if such a column exists, otherwise 0.
 */
uint32_t has_empty_column_check(const uint32_t *column_masks,
                                size_t column_count, uint32_t active_rows,
                                uint32_t active_columns) {
  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    if ((active_columns & (1u << column_index)) != 0u &&
        (column_masks[column_index] & active_rows) == 0u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Finds an exact cover by recursive search, choosing the first uncovered column
 * each step. Stores the chosen rows in solution_out and returns 1 if a cover
 * exists, otherwise 0.
 */
uint32_t
solve_exact_cover_naive_recursive(const uint32_t *row_masks, size_t row_count,
                                  size_t column_count, uint32_t active_rows,
                                  uint32_t active_columns, uint32_t chosen_rows,
                                  uint32_t *solution_out) {
  if (active_columns == 0u) {
    *solution_out = chosen_rows;
    return 1u;
  }

  uint32_t column = select_column_first_uncovered(active_columns, column_count);
  uint32_t column_bit = 1u << column;

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    uint32_t row_bit = 1u << row_index;

    if ((active_rows & row_bit) == 0u ||
        (row_masks[row_index] & column_bit) == 0u) {
      continue;
    }

    uint32_t covered_columns = row_masks[row_index];
    uint32_t next_rows = active_rows & ~row_bit;

    for (size_t other_row_index = 0; other_row_index < row_count;
         ++other_row_index) {
      if ((next_rows & (1u << other_row_index)) != 0u &&
          (row_masks[other_row_index] & covered_columns) != 0u) {
        next_rows &= ~(1u << other_row_index);
      }
    }

    if (solve_exact_cover_naive_recursive(
            row_masks, row_count, column_count, next_rows,
            active_columns & ~covered_columns, chosen_rows | row_bit,
            solution_out) != 0u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Finds an exact cover by recursive search, choosing the column with the fewest
 * candidate rows. Stores the chosen rows in solution_out and returns 1 if a
 * cover exists, otherwise 0.
 */
uint32_t solve_exact_cover_mrv_recursive(
    const uint32_t *row_masks, const uint32_t *column_masks, size_t row_count,
    size_t column_count, uint32_t active_rows, uint32_t active_columns,
    uint32_t chosen_rows, uint32_t *solution_out) {
  if (active_columns == 0u) {
    *solution_out = chosen_rows;
    return 1u;
  }

  uint32_t column = select_column_mrv_early_stop(column_masks, column_count,
                                                 active_rows, active_columns);

  if (column == (uint32_t)column_count ||
      (column_masks[column] & active_rows) == 0u) {
    return 0u;
  }

  uint32_t candidate_rows = column_masks[column] & active_rows;

  while (candidate_rows != 0u) {
    uint32_t row_bit = candidate_rows & (uint32_t)(0u - candidate_rows);

    candidate_rows ^= row_bit;

    size_t row_index = 0;

    while (row_index < row_count && (1u << row_index) != row_bit) {
      ++row_index;
    }

    uint32_t next_rows = 0u;
    uint32_t next_columns =
        cover_row_bitmask(row_masks, column_masks, column_count, active_rows,
                          active_columns, row_index, &next_rows);

    if (solve_exact_cover_mrv_recursive(
            row_masks, column_masks, row_count, column_count, next_rows,
            next_columns, chosen_rows | row_bit, solution_out) != 0u) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Finds an exact cover with an explicit stack instead of recursion.
 * Stores the chosen rows in solution_out and returns 1 if a cover exists,
 * otherwise 0.
 */
uint32_t solve_exact_cover_iterative_stack(const uint32_t *row_masks,
                                           const uint32_t *column_masks,
                                           size_t row_count,
                                           size_t column_count,
                                           uint32_t *solution_out) {
  uint32_t stack_rows[STACK_DEPTH_LIMIT];
  uint32_t stack_columns[STACK_DEPTH_LIMIT];
  uint32_t stack_candidates[STACK_DEPTH_LIMIT];
  uint32_t stack_picked_rows[STACK_DEPTH_LIMIT];
  size_t stack_top = 0;

  stack_rows[0] = (1u << row_count) - 1u;
  stack_columns[0] = (1u << column_count) - 1u;
  stack_picked_rows[0] = 0u;

  uint32_t first_column = select_column_mrv_early_stop(
      column_masks, column_count, stack_rows[0], stack_columns[0]);

  stack_candidates[0] = first_column < (uint32_t)column_count
                            ? (column_masks[first_column] & stack_rows[0])
                            : 0u;

  for (;;) {
    if (stack_candidates[stack_top] == 0u) {
      if (stack_top == 0u) {
        return 0u;
      }

      --stack_top;
      continue;
    }

    uint32_t row_bit = stack_candidates[stack_top] &
                       (uint32_t)(0u - stack_candidates[stack_top]);

    stack_candidates[stack_top] ^= row_bit;

    size_t row_index = 0;

    while (row_index < row_count && (1u << row_index) != row_bit) {
      ++row_index;
    }

    uint32_t next_rows = 0u;
    uint32_t next_columns = cover_row_bitmask(
        row_masks, column_masks, column_count, stack_rows[stack_top],
        stack_columns[stack_top], row_index, &next_rows);
    uint32_t next_picked_rows = stack_picked_rows[stack_top] | row_bit;

    if (next_columns == 0u) {
      *solution_out = next_picked_rows;
      return 1u;
    }

    if (stack_top + 1u < STACK_DEPTH_LIMIT &&
        has_empty_column_check(column_masks, column_count, next_rows,
                               next_columns) == 0u) {
      uint32_t column = select_column_mrv_early_stop(column_masks, column_count,
                                                     next_rows, next_columns);

      ++stack_top;
      stack_rows[stack_top] = next_rows;
      stack_columns[stack_top] = next_columns;
      stack_picked_rows[stack_top] = next_picked_rows;
      stack_candidates[stack_top] = column_masks[column] & next_rows;
    }
  }
}

/*
 * Counts exact covers recursively, stopping once limit covers have been found.
 * Returns the number of covers found, at most limit.
 */
uint32_t count_exact_covers_bitmask(const uint32_t *row_masks,
                                    const uint32_t *column_masks,
                                    size_t row_count, size_t column_count,
                                    uint32_t active_rows,
                                    uint32_t active_columns, uint32_t limit) {
  if (active_columns == 0u) {
    return limit > 0u ? 1u : 0u;
  }

  uint32_t column = select_column_mrv_early_stop(column_masks, column_count,
                                                 active_rows, active_columns);

  if (column == (uint32_t)column_count ||
      (column_masks[column] & active_rows) == 0u) {
    return 0u;
  }

  uint32_t total_count = 0u;
  uint32_t candidate_rows = column_masks[column] & active_rows;

  while (candidate_rows != 0u && total_count < limit) {
    uint32_t row_bit = candidate_rows & (uint32_t)(0u - candidate_rows);

    candidate_rows ^= row_bit;

    size_t row_index = 0;

    while (row_index < row_count && (1u << row_index) != row_bit) {
      ++row_index;
    }

    uint32_t next_rows = 0u;
    uint32_t next_columns =
        cover_row_bitmask(row_masks, column_masks, column_count, active_rows,
                          active_columns, row_index, &next_rows);

    total_count += count_exact_covers_bitmask(
        row_masks, column_masks, row_count, column_count, next_rows,
        next_columns, limit - total_count);
  }

  return total_count;
}

/*
 * Checks that the chosen rows cover every column exactly once, without
 * searching. Returns 1 if the chosen rows form an exact cover, otherwise 0.
 */
uint32_t verify_exact_cover_solution(const uint32_t *row_masks,
                                     size_t row_count, size_t column_count,
                                     uint32_t chosen_rows) {
  if (row_count > 32u || column_count > 32u) {
    return 0u;
  }

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    uint32_t column_bit = 1u << column_index;
    uint32_t hit_count = 0u;

    for (size_t row_index = 0; row_index < row_count; ++row_index) {
      if ((chosen_rows & (1u << row_index)) != 0u &&
          (row_masks[row_index] & column_bit) != 0u) {
        ++hit_count;
      }
    }

    if (hit_count != 1u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Runs every exact cover variant on the same generated matrix.
 * Returns an exit code derived from the results of all variants.
 */
int main(int argc, char **argv) {
  const size_t row_count = ROW_COUNT;
  const size_t column_count = COLUMN_COUNT;
  uint8_t matrix[MATRIX_CELL_COUNT];
  uint8_t column_major_matrix[MATRIX_CELL_COUNT];
  uint32_t row_masks[ROW_COUNT];
  uint32_t column_masks[COLUMN_COUNT];
  uint32_t seed = (uint32_t)argc * 17u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    column_masks[column_index] = 0u;
  }

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    uint32_t row_mask = 0u;

    if (row_index < FIXED_ROW_COUNT) {
      switch (row_index) {
      case 0u:
        row_mask = 0x05u;
        break;
      case 1u:
        row_mask = 0x1au;
        break;
      default:
        row_mask = 0x60u;
        break;
      }
    } else {
      row_mask = ((seed + (uint32_t)row_index * 5u) & 0x3fu) |
                 (1u << ((row_index + seed) % column_count));
    }

    row_masks[row_index] = row_mask & ((1u << column_count) - 1u);

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      uint8_t matrix_bit =
          (uint8_t)((row_masks[row_index] >> column_index) & 1u);

      matrix[row_index * column_count + column_index] = matrix_bit;
      column_major_matrix[column_index * row_count + row_index] = matrix_bit;

      if (matrix_bit != 0u) {
        column_masks[column_index] |= 1u << row_index;
      }
    }
  }

  uint32_t all_rows = (1u << row_count) - 1u;
  uint32_t all_columns = (1u << column_count) - 1u;
  uint32_t scan_next_rows = 0u;
  uint32_t bitmask_next_rows = 0u;
  uint32_t first_uncovered_column =
      select_column_first_uncovered(all_columns, column_count);
  uint32_t row_major_mrv_column = select_column_mrv_row_major(
      matrix, row_count, column_count, all_rows, all_columns);
  uint32_t column_major_mrv_column = select_column_mrv_column_major(
      column_major_matrix, row_count, column_count, all_rows, all_columns);
  uint32_t row_masks_mrv_column = select_column_mrv_row_masks(
      row_masks, row_count, column_count, all_rows, all_columns);
  uint32_t early_stop_mrv_column = select_column_mrv_early_stop(
      column_masks, column_count, all_rows, all_columns);
  uint32_t scan_next_columns =
      cover_row_matrix_scan(matrix, row_count, column_count, all_rows,
                            all_columns, 0, &scan_next_rows);
  uint32_t bitmask_next_columns =
      cover_row_bitmask(row_masks, column_masks, column_count, all_rows,
                        all_columns, 0, &bitmask_next_rows);
  uint32_t has_empty_column = has_empty_column_check(
      column_masks, column_count, bitmask_next_rows, bitmask_next_columns);
  uint32_t naive_solution = 0u;
  uint32_t mrv_solution = 0u;
  uint32_t iterative_solution = 0u;
  uint32_t naive_found = solve_exact_cover_naive_recursive(
      row_masks, row_count, column_count, all_rows, all_columns, 0u,
      &naive_solution);
  uint32_t mrv_found = solve_exact_cover_mrv_recursive(
      row_masks, column_masks, row_count, column_count, all_rows, all_columns,
      0u, &mrv_solution);
  uint32_t iterative_found = solve_exact_cover_iterative_stack(
      row_masks, column_masks, row_count, column_count, &iterative_solution);
  uint32_t cover_count = count_exact_covers_bitmask(
      row_masks, column_masks, row_count, column_count, all_rows, all_columns,
      COVER_COUNT_LIMIT);

  uint32_t selection_total = first_uncovered_column + row_major_mrv_column +
                             column_major_mrv_column + row_masks_mrv_column +
                             early_stop_mrv_column;
  uint32_t cover_total = scan_next_columns + bitmask_next_columns +
                         scan_next_rows + bitmask_next_rows + has_empty_column;
  uint32_t accumulator = selection_total + cover_total;

  accumulator ^= naive_solution + mrv_solution + iterative_solution +
                 naive_found + mrv_found + iterative_found + cover_count;
  uint32_t naive_solution_is_exact_cover = verify_exact_cover_solution(
      row_masks, row_count, column_count, naive_solution);

  return (int)((accumulator ^ naive_solution_is_exact_cover) & 0x7fu) +
         (argv[0][0] == 0);
}
