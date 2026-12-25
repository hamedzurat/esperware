// @esw loop switch signed array char struct
#include <stddef.h>
#include <stdint.h>

#define NODE_CAPACITY 128
#define COLUMN_CAPACITY 16
#define ROW_CAPACITY 16
#define STACK_CAPACITY 16
#define SOLUTION_CAPACITY 16
#define ROW_COUNT 9
#define COLUMN_COUNT 7
#define MATRIX_CELL_COUNT (ROW_COUNT * COLUMN_COUNT)
#define FIXED_ROW_COUNT 3u

struct DancingLinksNode {
  uint16_t left;
  uint16_t right;
  uint16_t up;
  uint16_t down;
  uint16_t column;
  uint16_t row;
};

struct DancingLinksArrayOfStructs {
  struct DancingLinksNode nodes[NODE_CAPACITY];
  uint16_t column_sizes[COLUMN_CAPACITY];
  uint16_t column_count;
  uint16_t node_count;
};

struct DancingLinksStructOfArrays {
  uint16_t left[NODE_CAPACITY];
  uint16_t right[NODE_CAPACITY];
  uint16_t up[NODE_CAPACITY];
  uint16_t down[NODE_CAPACITY];
  uint16_t column[NODE_CAPACITY];
  uint16_t row[NODE_CAPACITY];
  uint16_t column_sizes[COLUMN_CAPACITY];
  uint16_t column_count;
  uint16_t node_count;
};

/*
 * Builds the header row and the cell nodes for a matrix read row by row.
 * Fills the links in place and returns nothing.
 */
void dancing_links_build_array_of_structs_row_major(
    struct DancingLinksArrayOfStructs *links, const uint8_t *matrix,
    size_t row_count, size_t column_count) {
  links->column_count = (uint16_t)column_count;
  links->node_count = (uint16_t)(column_count + 1u);

  for (uint16_t node_index = 0; node_index <= links->column_count;
       ++node_index) {
    links->nodes[node_index].left =
        node_index == 0u ? links->column_count : (uint16_t)(node_index - 1u);
    links->nodes[node_index].right =
        node_index == links->column_count ? 0u : (uint16_t)(node_index + 1u);
    links->nodes[node_index].up = node_index;
    links->nodes[node_index].down = node_index;
    links->nodes[node_index].column = node_index;
    links->nodes[node_index].row = 0u;
    links->column_sizes[node_index] = 0u;
  }

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    uint16_t first_node = 0u;

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      if (matrix[row_index * column_count + column_index] == 0u ||
          links->node_count >= NODE_CAPACITY) {
        continue;
      }

      uint16_t node_id = links->node_count++;
      uint16_t column_header = (uint16_t)(column_index + 1u);
      uint16_t previous_up = links->nodes[column_header].up;

      links->nodes[node_id].column = column_header;
      links->nodes[node_id].row = (uint16_t)row_index;
      links->nodes[node_id].up = previous_up;
      links->nodes[node_id].down = column_header;
      links->nodes[previous_up].down = node_id;
      links->nodes[column_header].up = node_id;
      links->column_sizes[column_header]++;

      if (first_node == 0u) {
        first_node = node_id;
        links->nodes[node_id].left = node_id;
        links->nodes[node_id].right = node_id;
      } else {
        uint16_t tail_node = links->nodes[first_node].left;

        links->nodes[node_id].left = tail_node;
        links->nodes[node_id].right = first_node;
        links->nodes[tail_node].right = node_id;
        links->nodes[first_node].left = node_id;
      }
    }
  }
}

/*
 * Builds the header row and the cell nodes for a matrix read column by column.
 * Fills the links in place and returns nothing.
 */
void dancing_links_build_struct_of_arrays_column_major(
    struct DancingLinksStructOfArrays *links, const uint8_t *matrix,
    size_t row_count, size_t column_count) {
  uint16_t row_heads[ROW_CAPACITY];

  for (size_t row_index = 0; row_index < ROW_CAPACITY; ++row_index) {
    row_heads[row_index] = 0u;
  }

  links->column_count = (uint16_t)column_count;
  links->node_count = (uint16_t)(column_count + 1u);

  for (uint16_t node_index = 0; node_index <= links->column_count;
       ++node_index) {
    links->left[node_index] =
        node_index == 0u ? links->column_count : (uint16_t)(node_index - 1u);
    links->right[node_index] =
        node_index == links->column_count ? 0u : (uint16_t)(node_index + 1u);
    links->up[node_index] = node_index;
    links->down[node_index] = node_index;
    links->column[node_index] = node_index;
    links->row[node_index] = 0u;
    links->column_sizes[node_index] = 0u;
  }

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    uint16_t column_header = (uint16_t)(column_index + 1u);

    for (size_t row_index = 0; row_index < row_count; ++row_index) {
      if (matrix[row_index * column_count + column_index] == 0u ||
          links->node_count >= NODE_CAPACITY) {
        continue;
      }

      uint16_t node_id = links->node_count++;
      uint16_t previous_up = links->up[column_header];

      links->column[node_id] = column_header;
      links->row[node_id] = (uint16_t)row_index;
      links->up[node_id] = previous_up;
      links->down[node_id] = column_header;
      links->down[previous_up] = node_id;
      links->up[column_header] = node_id;
      links->column_sizes[column_header]++;

      if (row_heads[row_index] == 0u) {
        row_heads[row_index] = node_id;
        links->left[node_id] = node_id;
        links->right[node_id] = node_id;
      } else {
        uint16_t first_node = row_heads[row_index];
        uint16_t tail_node = links->left[first_node];

        links->left[node_id] = tail_node;
        links->right[node_id] = first_node;
        links->right[tail_node] = node_id;
        links->left[first_node] = node_id;
      }
    }
  }
}

/*
 * Removes a column header and every row that uses it from the links.
 * Updates the column sizes in place and returns nothing.
 */
void dancing_links_cover_column_array_of_structs(
    struct DancingLinksArrayOfStructs *links, uint16_t column) {
  links->nodes[links->nodes[column].right].left = links->nodes[column].left;
  links->nodes[links->nodes[column].left].right = links->nodes[column].right;

  for (uint16_t row_node = links->nodes[column].down; row_node != column;
       row_node = links->nodes[row_node].down) {
    for (uint16_t cell_node = links->nodes[row_node].right;
         cell_node != row_node; cell_node = links->nodes[cell_node].right) {
      links->nodes[links->nodes[cell_node].down].up =
          links->nodes[cell_node].up;
      links->nodes[links->nodes[cell_node].up].down =
          links->nodes[cell_node].down;
      links->column_sizes[links->nodes[cell_node].column]--;
    }
  }
}

/*
 * Restores a column header and its rows, undoing the matching cover call.
 * Updates the column sizes in place and returns nothing.
 */
void dancing_links_uncover_column_array_of_structs(
    struct DancingLinksArrayOfStructs *links, uint16_t column) {
  for (uint16_t row_node = links->nodes[column].up; row_node != column;
       row_node = links->nodes[row_node].up) {
    for (uint16_t cell_node = links->nodes[row_node].left;
         cell_node != row_node; cell_node = links->nodes[cell_node].left) {
      links->column_sizes[links->nodes[cell_node].column]++;
      links->nodes[links->nodes[cell_node].down].up = cell_node;
      links->nodes[links->nodes[cell_node].up].down = cell_node;
    }
  }

  links->nodes[links->nodes[column].right].left = column;
  links->nodes[links->nodes[column].left].right = column;
}

/*
 * Removes a column header and every row that uses it from the links.
 * Updates the column sizes in place and returns nothing.
 */
void dancing_links_cover_column_struct_of_arrays(
    struct DancingLinksStructOfArrays *links, uint16_t column) {
  links->left[links->right[column]] = links->left[column];
  links->right[links->left[column]] = links->right[column];

  for (uint16_t row_node = links->down[column]; row_node != column;
       row_node = links->down[row_node]) {
    for (uint16_t cell_node = links->right[row_node]; cell_node != row_node;
         cell_node = links->right[cell_node]) {
      links->up[links->down[cell_node]] = links->up[cell_node];
      links->down[links->up[cell_node]] = links->down[cell_node];
      links->column_sizes[links->column[cell_node]]--;
    }
  }
}

/*
 * Restores a column header and its rows, undoing the matching cover call.
 * Updates the column sizes in place and returns nothing.
 */
void dancing_links_uncover_column_struct_of_arrays(
    struct DancingLinksStructOfArrays *links, uint16_t column) {
  for (uint16_t row_node = links->up[column]; row_node != column;
       row_node = links->up[row_node]) {
    for (uint16_t cell_node = links->left[row_node]; cell_node != row_node;
         cell_node = links->left[cell_node]) {
      links->column_sizes[links->column[cell_node]]++;
      links->up[links->down[cell_node]] = cell_node;
      links->down[links->up[cell_node]] = cell_node;
    }
  }

  links->left[links->right[column]] = column;
  links->right[links->left[column]] = column;
}

/*
 * Chooses the first column still in the header row.
 * Returns the column header index.
 */
uint16_t dancing_links_choose_column_first(
    const struct DancingLinksArrayOfStructs *links) {
  return links->nodes[0].right;
}

/*
 * Chooses the column with the fewest rows, stopping early on a size of 0 or 1.
 * Returns the column header index.
 */
uint16_t dancing_links_choose_column_mrv_array_of_structs(
    const struct DancingLinksArrayOfStructs *links) {
  uint16_t best_column = links->nodes[0].right;
  uint16_t best_size = links->column_sizes[best_column];

  for (uint16_t column = links->nodes[best_column].right; column != 0u;
       column = links->nodes[column].right) {
    if (links->column_sizes[column] < best_size) {
      best_column = column;
      best_size = links->column_sizes[column];

      if (best_size <= 1u) {
        return best_column;
      }
    }
  }

  return best_column;
}

/*
 * Chooses the column with the fewest rows, stopping early on a size of 0 or 1.
 * Returns the column header index.
 */
uint16_t dancing_links_choose_column_mrv_struct_of_arrays(
    const struct DancingLinksStructOfArrays *links) {
  uint16_t best_column = links->right[0];
  uint16_t best_size = links->column_sizes[best_column];

  for (uint16_t column = links->right[best_column]; column != 0u;
       column = links->right[column]) {
    if (links->column_sizes[column] < best_size) {
      best_column = column;
      best_size = links->column_sizes[column];

      if (best_size <= 1u) {
        return best_column;
      }
    }
  }

  return best_column;
}

/*
 * Searches for an exact cover recursively, storing the chosen rows in
 * solution_rows. Returns 1 if a cover is found, otherwise 0.
 */
uint32_t dancing_links_search_recursive_array_of_structs(
    struct DancingLinksArrayOfStructs *links, uint16_t depth,
    uint16_t *solution_rows, uint16_t *solution_length) {
  if (links->nodes[0].right == 0u) {
    *solution_length = depth;
    return 1u;
  }

  uint16_t column = dancing_links_choose_column_mrv_array_of_structs(links);

  if (links->column_sizes[column] == 0u) {
    return 0u;
  }

  dancing_links_cover_column_array_of_structs(links, column);

  for (uint16_t row_node = links->nodes[column].down; row_node != column;
       row_node = links->nodes[row_node].down) {
    solution_rows[depth] = links->nodes[row_node].row;

    for (uint16_t cell_node = links->nodes[row_node].right;
         cell_node != row_node; cell_node = links->nodes[cell_node].right) {
      dancing_links_cover_column_array_of_structs(
          links, links->nodes[cell_node].column);
    }

    if (dancing_links_search_recursive_array_of_structs(
            links, (uint16_t)(depth + 1u), solution_rows, solution_length) !=
        0u) {
      return 1u;
    }

    for (uint16_t cell_node = links->nodes[row_node].left;
         cell_node != row_node; cell_node = links->nodes[cell_node].left) {
      dancing_links_uncover_column_array_of_structs(
          links, links->nodes[cell_node].column);
    }
  }

  dancing_links_uncover_column_array_of_structs(links, column);
  return 0u;
}

/*
 * Searches for an exact cover recursively, storing the chosen rows in
 * solution_rows. Returns 1 if a cover is found, otherwise 0.
 */
uint32_t dancing_links_search_recursive_struct_of_arrays(
    struct DancingLinksStructOfArrays *links, uint16_t depth,
    uint16_t *solution_rows, uint16_t *solution_length) {
  if (links->right[0] == 0u) {
    *solution_length = depth;
    return 1u;
  }

  uint16_t column = dancing_links_choose_column_mrv_struct_of_arrays(links);

  if (links->column_sizes[column] == 0u) {
    return 0u;
  }

  dancing_links_cover_column_struct_of_arrays(links, column);

  for (uint16_t row_node = links->down[column]; row_node != column;
       row_node = links->down[row_node]) {
    solution_rows[depth] = links->row[row_node];

    for (uint16_t cell_node = links->right[row_node]; cell_node != row_node;
         cell_node = links->right[cell_node]) {
      dancing_links_cover_column_struct_of_arrays(links,
                                                  links->column[cell_node]);
    }

    if (dancing_links_search_recursive_struct_of_arrays(
            links, (uint16_t)(depth + 1u), solution_rows, solution_length) !=
        0u) {
      return 1u;
    }

    for (uint16_t cell_node = links->left[row_node]; cell_node != row_node;
         cell_node = links->left[cell_node]) {
      dancing_links_uncover_column_struct_of_arrays(links,
                                                    links->column[cell_node]);
    }
  }

  dancing_links_uncover_column_struct_of_arrays(links, column);
  return 0u;
}

/*
 * Searches for an exact cover with an explicit stack, storing the chosen rows
 * in solution_rows. Returns 1 if a cover is found, otherwise 0.
 */
uint32_t dancing_links_search_iterative_array_of_structs(
    struct DancingLinksArrayOfStructs *links, uint16_t *solution_rows,
    uint16_t *solution_length) {
  uint16_t stack_columns[STACK_CAPACITY];
  uint16_t stack_rows[STACK_CAPACITY];
  uint16_t stack_phases[STACK_CAPACITY];
  size_t stack_top = 0;

  stack_phases[0] = 0u;

  for (;;) {
    switch (stack_phases[stack_top]) {
    case 0u: {
      if (links->nodes[0].right == 0u) {
        *solution_length = (uint16_t)stack_top;
        return 1u;
      }

      uint16_t chosen_column =
          dancing_links_choose_column_mrv_array_of_structs(links);

      if (links->column_sizes[chosen_column] == 0u) {
        if (stack_top == 0u) {
          return 0u;
        }

        --stack_top;
        continue;
      }

      dancing_links_cover_column_array_of_structs(links, chosen_column);
      stack_columns[stack_top] = chosen_column;
      stack_rows[stack_top] = chosen_column;
      stack_phases[stack_top] = 1u;
      break;
    }
    case 2u: {
      uint16_t current_row = stack_rows[stack_top];

      for (uint16_t cell_node = links->nodes[current_row].left;
           cell_node != current_row; cell_node = links->nodes[cell_node].left) {
        dancing_links_uncover_column_array_of_structs(
            links, links->nodes[cell_node].column);
      }

      stack_phases[stack_top] = 1u;
      break;
    }
    default:
      break;
    }

    uint16_t column = stack_columns[stack_top];
    uint16_t next_row = links->nodes[stack_rows[stack_top]].down;

    if (next_row == column) {
      dancing_links_uncover_column_array_of_structs(links, column);

      if (stack_top == 0u) {
        return 0u;
      }

      --stack_top;
      continue;
    }

    stack_rows[stack_top] = next_row;
    solution_rows[stack_top] = links->nodes[next_row].row;

    for (uint16_t cell_node = links->nodes[next_row].right;
         cell_node != next_row; cell_node = links->nodes[cell_node].right) {
      dancing_links_cover_column_array_of_structs(
          links, links->nodes[cell_node].column);
    }

    stack_phases[stack_top] = 2u;
    ++stack_top;
    stack_phases[stack_top] = 0u;
  }
}

/*
 * Checks that every column and row link is symmetric and that each column size
 * matches its rows. Returns 1 if the links are valid, otherwise 0.
 */
uint32_t
dancing_links_verify_links(const struct DancingLinksArrayOfStructs *links) {
  uint32_t is_valid = 1u;

  for (uint16_t column = links->nodes[0].right; column != 0u;
       column = links->nodes[column].right) {
    if (links->nodes[links->nodes[column].right].left != column ||
        links->nodes[links->nodes[column].left].right != column) {
      is_valid = 0u;
    }

    uint16_t counted_size = 0u;

    for (uint16_t row_node = links->nodes[column].down; row_node != column;
         row_node = links->nodes[row_node].down) {
      if (links->nodes[links->nodes[row_node].down].up != row_node ||
          links->nodes[links->nodes[row_node].right].left != row_node) {
        is_valid = 0u;
      }

      ++counted_size;
    }

    if (counted_size != links->column_sizes[column]) {
      is_valid = 0u;
    }
  }

  return is_valid;
}

/*
 * Runs every dancing links variant on the same generated matrix.
 * Returns an exit code derived from the link checks, the chosen columns and the
 * solutions found.
 */
int main(int argc, char **argv) {
  const size_t row_count = ROW_COUNT;
  const size_t column_count = COLUMN_COUNT;
  uint8_t matrix[MATRIX_CELL_COUNT];
  uint32_t seed = (uint32_t)argc * 13u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    uint32_t row_mask = 0u;

    if (row_index < FIXED_ROW_COUNT) {
      switch (row_index) {
      case 0u:
        row_mask = 0x09u;
        break;
      case 1u:
        row_mask = 0x16u;
        break;
      default:
        row_mask = 0x60u;
        break;
      }
    } else {
      row_mask = ((seed + (uint32_t)row_index * 7u) & 0x3fu) |
                 (1u << ((row_index + seed) % column_count));
    }

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      matrix[row_index * column_count + column_index] =
          (uint8_t)((row_mask >> column_index) & 1u);
    }
  }

  struct DancingLinksArrayOfStructs recursive_aos_links;
  struct DancingLinksArrayOfStructs iterative_aos_links;
  struct DancingLinksStructOfArrays soa_links;

  dancing_links_build_array_of_structs_row_major(&recursive_aos_links, matrix,
                                                 row_count, column_count);
  dancing_links_build_array_of_structs_row_major(&iterative_aos_links, matrix,
                                                 row_count, column_count);
  dancing_links_build_struct_of_arrays_column_major(&soa_links, matrix,
                                                    row_count, column_count);

  uint32_t initial_links_valid =
      dancing_links_verify_links(&recursive_aos_links);
  uint16_t first_column =
      dancing_links_choose_column_first(&recursive_aos_links);
  uint16_t aos_mrv_column =
      dancing_links_choose_column_mrv_array_of_structs(&recursive_aos_links);
  uint16_t soa_mrv_column =
      dancing_links_choose_column_mrv_struct_of_arrays(&soa_links);

  dancing_links_cover_column_array_of_structs(&recursive_aos_links,
                                              aos_mrv_column);
  dancing_links_uncover_column_array_of_structs(&recursive_aos_links,
                                                aos_mrv_column);
  dancing_links_cover_column_struct_of_arrays(&soa_links, soa_mrv_column);
  dancing_links_uncover_column_struct_of_arrays(&soa_links, soa_mrv_column);

  uint32_t restored_links_valid =
      dancing_links_verify_links(&recursive_aos_links);
  uint16_t recursive_aos_solution[SOLUTION_CAPACITY];
  uint16_t recursive_soa_solution[SOLUTION_CAPACITY];
  uint16_t iterative_aos_solution[SOLUTION_CAPACITY];
  uint16_t recursive_aos_length = 0u;
  uint16_t recursive_soa_length = 0u;
  uint16_t iterative_aos_length = 0u;
  uint32_t recursive_aos_found =
      dancing_links_search_recursive_array_of_structs(&recursive_aos_links, 0u,
                                                      recursive_aos_solution,
                                                      &recursive_aos_length);
  uint32_t recursive_soa_found =
      dancing_links_search_recursive_struct_of_arrays(
          &soa_links, 0u, recursive_soa_solution, &recursive_soa_length);
  uint32_t iterative_aos_found =
      dancing_links_search_iterative_array_of_structs(
          &iterative_aos_links, iterative_aos_solution, &iterative_aos_length);

  uint32_t accumulator = initial_links_valid + restored_links_valid +
                         first_column + aos_mrv_column + soa_mrv_column +
                         recursive_aos_found + recursive_soa_found +
                         iterative_aos_found + recursive_aos_length +
                         recursive_soa_length + iterative_aos_length;

  for (uint16_t solution_index = 0; solution_index < recursive_aos_length;
       ++solution_index) {
    accumulator += recursive_aos_solution[solution_index];
  }

  for (uint16_t solution_index = 0; solution_index < recursive_soa_length;
       ++solution_index) {
    accumulator += recursive_soa_solution[solution_index];
  }

  for (uint16_t solution_index = 0; solution_index < iterative_aos_length;
       ++solution_index) {
    accumulator += iterative_aos_solution[solution_index];
  }

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
