// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define GRID_ROW_COUNT 12u
#define GRID_COLUMN_COUNT 12u
#define GRID_CELL_COUNT 144u
#define GRID_VALUE_MASK 0x3fu
#define TABLE_CAPACITY 256
#define PADDED_TABLE_CAPACITY (17 * 17)
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define EXCEED_WINDOW_AREA 6u
#define SQUARE_SIDE 4u
#define EXCEED_THRESHOLD 30u
#define SEED_ARGC_MULTIPLIER 37u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define SEED_SHIFT 16u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns value, or upper_limit when value is larger, without a branch.
 */
static size_t clamp_branchless_to_limit(size_t value, size_t upper_limit) {
  size_t is_over_limit = value > upper_limit ? 1u : 0u;

  return value + (0u - is_over_limit) * (value - upper_limit);
}

/*
 * Returns an FNV-1a hash of the first count entries of the table.
 */
static uint32_t checksum_table(const uint32_t *table, size_t count) {
  uint32_t hash_value = FNV_OFFSET_BASIS;

  for (size_t i = 0; i < count; ++i) {
    hash_value ^= table[i];
    hash_value *= FNV_PRIME;
  }

  return hash_value;
}

/*
 * Builds a summed-area table with the up, left and diagonal recurrence.
 * Returns a checksum of the table.
 */
uint32_t sat_build_naive_row_major(const uint32_t *grid, size_t rows,
                                   size_t cols) {
  uint32_t table[TABLE_CAPACITY];

  for (size_t row = 0; row < rows; ++row) {
    for (size_t column = 0; column < cols; ++column) {
      uint32_t grid_value = grid[row * cols + column];
      uint32_t upper_sum = row > 0u ? table[(row - 1u) * cols + column] : 0u;
      uint32_t left_sum = column > 0u ? table[row * cols + (column - 1u)] : 0u;
      uint32_t diagonal_sum = (row > 0u && column > 0u)
                                  ? table[(row - 1u) * cols + (column - 1u)]
                                  : 0u;

      table[row * cols + column] =
          grid_value + upper_sum + left_sum - diagonal_sum;
    }
  }

  return checksum_table(table, rows * cols);
}

/*
 * Builds a summed-area table by prefix summing each row, then each column.
 * Returns a checksum of the table.
 */
uint32_t sat_build_two_pass_row_col(const uint32_t *grid, size_t rows,
                                    size_t cols) {
  uint32_t table[TABLE_CAPACITY];

  for (size_t row = 0; row < rows; ++row) {
    uint32_t running_sum = 0u;
    size_t row_start_index = row * cols;

    for (size_t column = 0; column < cols; ++column) {
      running_sum += grid[row_start_index + column];
      table[row_start_index + column] = running_sum;
    }
  }

  for (size_t row = 1u; row < rows; ++row) {
    size_t previous_row_start = (row - 1u) * cols;
    size_t current_row_start = row * cols;

    for (size_t column = 0; column < cols; ++column) {
      table[current_row_start + column] += table[previous_row_start + column];
    }
  }

  return checksum_table(table, rows * cols);
}

/*
 * Builds a summed-area table by prefix summing each column, then each row.
 * Returns a checksum of the table.
 */
uint32_t sat_build_two_pass_col_row(const uint32_t *grid, size_t rows,
                                    size_t cols) {
  uint32_t table[TABLE_CAPACITY];

  for (size_t column = 0; column < cols; ++column) {
    uint32_t running_sum = 0u;

    for (size_t row = 0; row < rows; ++row) {
      running_sum += grid[row * cols + column];
      table[row * cols + column] = running_sum;
    }
  }

  for (size_t row = 0; row < rows; ++row) {
    size_t row_start_index = row * cols;

    for (size_t column = 1u; column < cols; ++column) {
      table[row_start_index + column] += table[row_start_index + column - 1u];
    }
  }

  return checksum_table(table, rows * cols);
}

/*
 * Builds a summed-area table with a zero border row and column.
 * Returns the bottom-right entry XORed with a checksum of the whole padded
 * table.
 */
uint32_t sat_build_padded_border(const uint32_t *grid, size_t rows,
                                 size_t cols) {
  uint32_t table[PADDED_TABLE_CAPACITY];
  size_t stride = cols + 1u;

  for (size_t column = 0; column <= cols; ++column) {
    table[column] = 0u;
  }

  for (size_t row = 0; row < rows; ++row) {
    size_t previous_row_start = row * stride;
    size_t current_row_start = (row + 1u) * stride;

    table[current_row_start] = 0u;

    for (size_t column = 0; column < cols; ++column) {
      uint32_t grid_value = grid[row * cols + column];
      uint32_t upper_sum = table[previous_row_start + column + 1u];
      uint32_t left_sum = table[current_row_start + column];
      uint32_t diagonal_sum = table[previous_row_start + column];

      table[current_row_start + column + 1u] =
          grid_value + upper_sum + left_sum - diagonal_sum;
    }
  }

  return table[rows * stride + cols] ^
         checksum_table(table, (rows + 1u) * stride);
}

/*
 * Builds a summed-area table in place, using a pointer walk for the rows and
 * then the columns. Returns a checksum of the table.
 */
uint32_t sat_build_inplace_pointer(const uint32_t *grid, size_t rows,
                                   size_t cols) {
  uint32_t table[TABLE_CAPACITY];
  size_t total_count = rows * cols;

  for (size_t i = 0; i < total_count; ++i) {
    table[i] = grid[i];
  }

  for (size_t row = 0; row < rows; ++row) {
    uint32_t *pointer = table + row * cols + 1u;
    uint32_t *end_pointer = table + (row + 1u) * cols;

    while (pointer < end_pointer) {
      *pointer += *(pointer - 1u);
      ++pointer;
    }
  }

  for (size_t row = 1u; row < rows; ++row) {
    const uint32_t *upper_pointer = table + (row - 1u) * cols;
    uint32_t *current_pointer = table + row * cols;
    uint32_t *end_pointer = current_pointer + cols;

    while (current_pointer < end_pointer) {
      *current_pointer += *upper_pointer;
      ++current_pointer;
      ++upper_pointer;
    }
  }

  return checksum_table(table, total_count);
}

/*
 * Builds a summed-area table with the row prefix sums unrolled four values per
 * iteration. Returns a checksum of the table.
 */
uint32_t sat_build_unroll4_horiz(const uint32_t *grid, size_t rows,
                                 size_t cols) {
  uint32_t table[TABLE_CAPACITY];

  for (size_t row = 0; row < rows; ++row) {
    size_t row_start_index = row * cols;
    uint32_t running_sum = 0u;
    size_t column = 0;

    for (; column + 3u < cols; column += 4u) {
      uint32_t first_sum = running_sum + grid[row_start_index + column];
      uint32_t second_sum = first_sum + grid[row_start_index + column + 1u];
      uint32_t third_sum = second_sum + grid[row_start_index + column + 2u];
      uint32_t fourth_sum = third_sum + grid[row_start_index + column + 3u];

      table[row_start_index + column] = first_sum;
      table[row_start_index + column + 1u] = second_sum;
      table[row_start_index + column + 2u] = third_sum;
      table[row_start_index + column + 3u] = fourth_sum;
      running_sum = fourth_sum;
    }

    for (; column < cols; ++column) {
      running_sum += grid[row_start_index + column];
      table[row_start_index + column] = running_sum;
    }
  }

  for (size_t row = 1u; row < rows; ++row) {
    size_t previous_row_start = (row - 1u) * cols;
    size_t current_row_start = row * cols;

    for (size_t column = 0; column < cols; ++column) {
      table[current_row_start + column] += table[previous_row_start + column];
    }
  }

  return checksum_table(table, rows * cols);
}

/*
 * Sums 3-by-3 windows taken every second row and column, using inclusion and
 * exclusion. Returns the sum of the window sums.
 */
uint32_t sat_query_inclusion_exclusion(const uint32_t *grid, size_t rows,
                                       size_t cols) {
  uint32_t table[PADDED_TABLE_CAPACITY];
  size_t stride = cols + 1u;

  for (size_t column = 0; column <= cols; ++column) {
    table[column] = 0u;
  }

  for (size_t row = 0; row < rows; ++row) {
    table[(row + 1u) * stride] = 0u;

    for (size_t column = 0; column < cols; ++column) {
      uint32_t grid_value = grid[row * cols + column];
      uint32_t upper_sum = table[row * stride + column + 1u];
      uint32_t left_sum = table[(row + 1u) * stride + column];
      uint32_t diagonal_sum = table[row * stride + column];

      table[(row + 1u) * stride + column + 1u] =
          grid_value + upper_sum + left_sum - diagonal_sum;
    }
  }

  uint32_t total_sum = 0u;

  for (size_t row_start = 0; row_start < rows; row_start += 2u) {
    for (size_t column_start = 0; column_start < cols; column_start += 2u) {
      size_t row_end = row_start + 3u <= rows ? row_start + 3u : rows;
      size_t column_end = column_start + 3u <= cols ? column_start + 3u : cols;
      uint32_t bottom_right = table[row_end * stride + column_end];
      uint32_t top_right = table[row_start * stride + column_end];
      uint32_t bottom_left = table[row_end * stride + column_start];
      uint32_t top_left = table[row_start * stride + column_start];
      uint32_t window_sum = bottom_right - top_right - bottom_left + top_left;

      total_sum += window_sum;
    }
  }

  return total_sum;
}

/*
 * Sums windows whose corners are clamped to the table bounds without branches.
 * Returns the XOR of the window sums.
 */
uint32_t sat_query_branchless_bounds(const uint32_t *grid, size_t rows,
                                     size_t cols) {
  uint32_t table[PADDED_TABLE_CAPACITY];
  size_t stride = cols + 1u;

  for (size_t column = 0; column <= cols; ++column) {
    table[column] = 0u;
  }

  for (size_t row = 0; row < rows; ++row) {
    table[(row + 1u) * stride] = 0u;

    for (size_t column = 0; column < cols; ++column) {
      uint32_t grid_value = grid[row * cols + column];
      uint32_t upper_sum = table[row * stride + column + 1u];
      uint32_t left_sum = table[(row + 1u) * stride + column];
      uint32_t diagonal_sum = table[row * stride + column];

      table[(row + 1u) * stride + column + 1u] =
          grid_value + upper_sum + left_sum - diagonal_sum;
    }
  }

  uint32_t xor_accumulator = 0u;

  for (size_t i = 0; i < rows; ++i) {
    size_t row_start = clamp_branchless_to_limit(i, rows);
    size_t column_start = clamp_branchless_to_limit((i * 3u) & 0x7u, cols);
    size_t row_end = clamp_branchless_to_limit(row_start + 4u, rows);
    size_t column_end = clamp_branchless_to_limit(column_start + 5u, cols);
    uint32_t bottom_right = table[row_end * stride + column_end];
    uint32_t top_right = table[row_start * stride + column_end];
    uint32_t bottom_left = table[row_end * stride + column_start];
    uint32_t top_left = table[row_start * stride + column_start];

    xor_accumulator ^= bottom_right - top_right - bottom_left + top_left;
  }

  return xor_accumulator;
}

/*
 * Returns the largest sum of a square window with the given side length.
 * Returns 0 when no window fits.
 */
uint32_t sat_max_square_sum(const uint32_t *grid, size_t rows, size_t cols,
                            size_t side) {
  uint32_t table[PADDED_TABLE_CAPACITY];
  size_t stride = cols + 1u;

  for (size_t column = 0; column <= cols; ++column) {
    table[column] = 0u;
  }

  for (size_t row = 0; row < rows; ++row) {
    table[(row + 1u) * stride] = 0u;

    for (size_t column = 0; column < cols; ++column) {
      uint32_t grid_value = grid[row * cols + column];
      uint32_t upper_sum = table[row * stride + column + 1u];
      uint32_t left_sum = table[(row + 1u) * stride + column];
      uint32_t diagonal_sum = table[row * stride + column];

      table[(row + 1u) * stride + column + 1u] =
          grid_value + upper_sum + left_sum - diagonal_sum;
    }
  }

  uint32_t best_sum = 0u;

  for (size_t row = 0; row + side <= rows; ++row) {
    for (size_t column = 0; column + side <= cols; ++column) {
      size_t row_end = row + side;
      size_t column_end = column + side;
      uint32_t bottom_right = table[row_end * stride + column_end];
      uint32_t top_right = table[row * stride + column_end];
      uint32_t bottom_left = table[row_end * stride + column];
      uint32_t top_left = table[row * stride + column];
      uint32_t square_sum = bottom_right - top_right - bottom_left + top_left;

      if (square_sum > best_sum) {
        best_sum = square_sum;
      }
    }
  }

  return best_sum;
}

/*
 * Counts the 2-by-3 windows whose sum exceeds threshold per cell.
 * Returns the number of such windows.
 */
uint32_t sat_mean_exceed_count(const uint32_t *grid, size_t rows, size_t cols,
                               uint32_t threshold) {
  uint32_t table[PADDED_TABLE_CAPACITY];
  size_t stride = cols + 1u;

  for (size_t column = 0; column <= cols; ++column) {
    table[column] = 0u;
  }

  for (size_t row = 0; row < rows; ++row) {
    table[(row + 1u) * stride] = 0u;

    for (size_t column = 0; column < cols; ++column) {
      uint32_t grid_value = grid[row * cols + column];
      uint32_t upper_sum = table[row * stride + column + 1u];
      uint32_t left_sum = table[(row + 1u) * stride + column];
      uint32_t diagonal_sum = table[row * stride + column];

      table[(row + 1u) * stride + column + 1u] =
          grid_value + upper_sum + left_sum - diagonal_sum;
    }
  }

  uint32_t hit_count = 0u;

  for (size_t row = 0; row + 2u <= rows; ++row) {
    for (size_t column = 0; column + 3u <= cols; ++column) {
      uint32_t bottom_right = table[(row + 2u) * stride + (column + 3u)];
      uint32_t top_right = table[row * stride + (column + 3u)];
      uint32_t bottom_left = table[(row + 2u) * stride + column];
      uint32_t top_left = table[row * stride + column];
      uint32_t window_sum = bottom_right - top_right - bottom_left + top_left;

      if (window_sum > threshold * EXCEED_WINDOW_AREA) {
        ++hit_count;
      }
    }
  }

  return hit_count;
}

/*
 * Builds a suffix summed-area table from the bottom-right corner.
 * Returns the top-left entry XORed with a checksum of the whole padded table.
 */
uint32_t sat_suffix_2d_table(const uint32_t *grid, size_t rows, size_t cols) {
  uint32_t suffix_table[PADDED_TABLE_CAPACITY];
  size_t stride = cols + 1u;

  for (size_t column = 0; column <= cols; ++column) {
    suffix_table[rows * stride + column] = 0u;
  }

  for (size_t row = rows; row > 0u; --row) {
    suffix_table[(row - 1u) * stride + cols] = 0u;

    for (size_t column = cols; column > 0u; --column) {
      uint32_t grid_value = grid[(row - 1u) * cols + (column - 1u)];
      uint32_t below_sum = suffix_table[row * stride + (column - 1u)];
      uint32_t right_sum = suffix_table[(row - 1u) * stride + column];
      uint32_t diagonal_sum = suffix_table[row * stride + column];

      suffix_table[(row - 1u) * stride + (column - 1u)] =
          grid_value + below_sum + right_sum - diagonal_sum;
    }
  }

  return suffix_table[0] ^ checksum_table(suffix_table, (rows + 1u) * stride);
}

/*
 * Runs every summed-area table variant on the same generated grid.
 * Returns an exit code derived from the accumulated checksums and the first
 * argument byte.
 */
int main(int argc, char **argv) {
  uint32_t grid[GRID_CELL_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < GRID_CELL_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    grid[i] = (seed >> SEED_SHIFT) & GRID_VALUE_MASK;
  }

  uint32_t accumulator = 0u;

  accumulator +=
      sat_build_naive_row_major(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_build_two_pass_row_col(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_build_two_pass_col_row(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_build_padded_border(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_build_inplace_pointer(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_build_unroll4_horiz(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_query_inclusion_exclusion(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_query_branchless_bounds(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);
  accumulator +=
      sat_max_square_sum(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT, SQUARE_SIDE);
  accumulator += sat_mean_exceed_count(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT,
                                       EXCEED_THRESHOLD);
  accumulator += sat_suffix_2d_table(grid, GRID_ROW_COUNT, GRID_COLUMN_COUNT);

  return (int)((accumulator + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
