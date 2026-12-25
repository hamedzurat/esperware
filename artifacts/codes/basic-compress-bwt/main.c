// @esw loop signed array
#include <stddef.h>
#include <stdint.h>

#define BLOCK_SIZE 32u
#define DOUBLED_BLOCK_SIZE 64u
#define ALPHABET_SIZE 256u
#define TRANSFORM_LINK_CAPACITY 64u
#define EXIT_CODE_MASK 0x7fu

/*
 * Compares two rotations of the block, using modulo to wrap the indices.
 * Returns -1, 0 or 1 when the first rotation is less, equal or greater.
 */
int32_t bwt_compare_rotations_modulo(const uint8_t *source, size_t block_size,
                                     size_t first_start, size_t second_start) {
  for (size_t k = 0; k < block_size; ++k) {
    uint8_t first_byte = source[(first_start + k) % block_size];
    uint8_t second_byte = source[(second_start + k) % block_size];

    if (first_byte != second_byte) {
      return first_byte < second_byte ? -1 : 1;
    }
  }

  return 0;
}

/*
 * Compares two rotations of the block, wrapping the indices with an if
 * statement. Returns -1, 0 or 1 when the first rotation is less, equal or
 * greater.
 */
int32_t bwt_compare_rotations_wrapping(const uint8_t *source, size_t block_size,
                                       size_t first_start,
                                       size_t second_start) {
  size_t first_index = first_start;
  size_t second_index = second_start;

  for (size_t k = 0; k < block_size; ++k) {
    if (source[first_index] != source[second_index]) {
      return source[first_index] < source[second_index] ? -1 : 1;
    }

    ++first_index;
    if (first_index == block_size) {
      first_index = 0u;
    }

    ++second_index;
    if (second_index == block_size) {
      second_index = 0u;
    }
  }

  return 0;
}

/*
 * Compares two rotations read from the doubled block, so no index wraps.
 * Returns -1, 0 or 1 when the first rotation is less, equal or greater.
 */
int32_t bwt_compare_rotations_doubled(const uint8_t *doubled_block,
                                      size_t block_size, size_t first_start,
                                      size_t second_start) {
  for (size_t k = 0; k < block_size; ++k) {
    uint8_t first_byte = doubled_block[first_start + k];
    uint8_t second_byte = doubled_block[second_start + k];

    if (first_byte != second_byte) {
      return first_byte < second_byte ? -1 : 1;
    }
  }

  return 0;
}

/*
 * Fills order with the sorted rotation starts, using insertion sort.
 */
void bwt_sort_rotations_insertion(const uint8_t *source, size_t block_size,
                                  size_t *order) {
  for (size_t i = 0; i < block_size; ++i) {
    order[i] = i;
  }

  for (size_t i = 1u; i < block_size; ++i) {
    size_t rotation_start = order[i];
    size_t insert_position = i;

    while (insert_position > 0u &&
           bwt_compare_rotations_wrapping(source, block_size, rotation_start,
                                          order[insert_position - 1u]) < 0) {
      order[insert_position] = order[insert_position - 1u];
      insert_position--;
    }

    order[insert_position] = rotation_start;
  }
}

/*
 * Fills order with the sorted rotation starts, using Shell sort with gaps
 * halved each round.
 */
void bwt_sort_rotations_shell(const uint8_t *doubled_block, size_t block_size,
                              size_t *order) {
  for (size_t i = 0; i < block_size; ++i) {
    order[i] = i;
  }

  for (size_t shell_gap = block_size >> 1u; shell_gap > 0u; shell_gap >>= 1u) {
    for (size_t i = shell_gap; i < block_size; ++i) {
      size_t rotation_start = order[i];
      size_t insert_position = i;

      while (insert_position >= shell_gap &&
             bwt_compare_rotations_doubled(
                 doubled_block, block_size, rotation_start,
                 order[insert_position - shell_gap]) < 0) {
        order[insert_position] = order[insert_position - shell_gap];
        insert_position -= shell_gap;
      }

      order[insert_position] = rotation_start;
    }
  }
}

/*
 * Writes the last column of the sorted rotations into last_column.
 * Returns the row of the original block in the sorted order.
 */
size_t bwt_forward_emit_last_column(const uint8_t *source, const size_t *order,
                                    size_t block_size, uint8_t *last_column) {
  size_t primary_index = 0;

  for (size_t i = 0; i < block_size; ++i) {
    size_t rotation_start = order[i];

    if (rotation_start == 0u) {
      primary_index = i;
      last_column[i] = source[block_size - 1u];
    } else {
      last_column[i] = source[rotation_start - 1u];
    }
  }

  return primary_index;
}

/*
 * Fills last_to_first with the first-column row of each last-column row, using
 * counting.
 */
void bwt_build_last_to_first_counting(const uint8_t *last_column,
                                      size_t block_size,
                                      size_t *last_to_first) {
  size_t byte_counts[ALPHABET_SIZE];
  size_t bucket_starts[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    byte_counts[i] = 0u;
  }

  for (size_t i = 0; i < block_size; ++i) {
    byte_counts[last_column[i]]++;
  }

  size_t running_total = 0u;
  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    bucket_starts[i] = running_total;
    running_total += byte_counts[i];
  }

  for (size_t i = 0; i < block_size; ++i) {
    uint8_t byte_value = last_column[i];
    last_to_first[i] = bucket_starts[byte_value]++;
  }
}

/*
 * Rebuilds the original block by following the last-to-first links backwards
 * from the primary row.
 */
void bwt_inverse_walk_last_to_first(const uint8_t *last_column,
                                    const size_t *last_to_first,
                                    size_t block_size, size_t primary_index,
                                    uint8_t *output) {
  size_t row_index = primary_index;

  for (size_t i = block_size; i > 0u; --i) {
    output[i - 1u] = last_column[row_index];
    row_index = last_to_first[row_index];
  }
}

/*
 * Rebuilds the original block by following transform links from the primary
 * row.
 */
void bwt_inverse_with_transform_links(const uint8_t *last_column,
                                      size_t block_size, size_t primary_index,
                                      uint8_t *output) {
  size_t byte_counts[ALPHABET_SIZE];
  size_t bucket_starts[ALPHABET_SIZE];
  size_t transform_links[TRANSFORM_LINK_CAPACITY];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    byte_counts[i] = 0u;
  }

  for (size_t i = 0; i < block_size; ++i) {
    byte_counts[last_column[i]]++;
  }

  size_t running_total = 0u;
  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    bucket_starts[i] = running_total;
    running_total += byte_counts[i];
  }

  for (size_t i = 0; i < block_size; ++i) {
    uint8_t byte_value = last_column[i];
    transform_links[bucket_starts[byte_value]++] = i;
  }

  size_t row_index = transform_links[primary_index];
  for (size_t i = 0; i < block_size; ++i) {
    output[i] = last_column[row_index];
    row_index = transform_links[row_index];
  }
}

/*
 * Move-to-front encodes the input, writing each byte's position in the symbol
 * list.
 */
void bwt_move_to_front_encode(const uint8_t *input, size_t block_size,
                              uint8_t *output) {
  uint8_t symbol_list[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    symbol_list[i] = (uint8_t)i;
  }

  for (size_t i = 0; i < block_size; ++i) {
    uint8_t input_byte = input[i];
    size_t symbol_position = 0;

    while (symbol_list[symbol_position] != input_byte) {
      symbol_position++;
    }

    output[i] = (uint8_t)symbol_position;
    for (size_t j = symbol_position; j > 0u; --j) {
      symbol_list[j] = symbol_list[j - 1u];
    }

    symbol_list[0] = input_byte;
  }
}

/*
 * Reverses the move-to-front encoding, writing the decoded bytes into output.
 */
void bwt_move_to_front_decode(const uint8_t *codes, size_t block_size,
                              uint8_t *output) {
  uint8_t symbol_list[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    symbol_list[i] = (uint8_t)i;
  }

  for (size_t i = 0; i < block_size; ++i) {
    size_t symbol_position = codes[i];
    uint8_t decoded_byte = symbol_list[symbol_position];

    output[i] = decoded_byte;
    for (size_t j = symbol_position; j > 0u; --j) {
      symbol_list[j] = symbol_list[j - 1u];
    }

    symbol_list[0] = decoded_byte;
  }
}

/*
 * Runs every Burrows-Wheeler step on a generated block.
 * Returns an exit code derived from the comparison results and the decoded
 * output.
 */
int main(int argc, char **argv) {
  uint8_t source[BLOCK_SIZE];
  uint8_t doubled_block[DOUBLED_BLOCK_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < BLOCK_SIZE; ++i) {
    source[i] = (uint8_t)((seed + (uint32_t)(i % 5u) * 3u) & 7u);
    doubled_block[i] = source[i];
    doubled_block[i + BLOCK_SIZE] = source[i];
  }

  int32_t modulo_comparison =
      bwt_compare_rotations_modulo(source, BLOCK_SIZE, 1u, 5u);
  int32_t wrapping_comparison =
      bwt_compare_rotations_wrapping(source, BLOCK_SIZE, 1u, 5u);
  int32_t doubled_comparison =
      bwt_compare_rotations_doubled(doubled_block, BLOCK_SIZE, 1u, 5u);

  size_t insertion_order[BLOCK_SIZE];
  size_t shell_order[BLOCK_SIZE];
  bwt_sort_rotations_insertion(source, BLOCK_SIZE, insertion_order);
  bwt_sort_rotations_shell(doubled_block, BLOCK_SIZE, shell_order);

  uint8_t insertion_last_column[BLOCK_SIZE];
  uint8_t shell_last_column[BLOCK_SIZE];
  size_t insertion_primary_index = bwt_forward_emit_last_column(
      source, insertion_order, BLOCK_SIZE, insertion_last_column);
  size_t shell_primary_index = bwt_forward_emit_last_column(
      source, shell_order, BLOCK_SIZE, shell_last_column);

  size_t last_to_first[BLOCK_SIZE];
  bwt_build_last_to_first_counting(insertion_last_column, BLOCK_SIZE,
                                   last_to_first);

  uint8_t insertion_inverse[BLOCK_SIZE];
  uint8_t shell_inverse[BLOCK_SIZE];
  bwt_inverse_walk_last_to_first(insertion_last_column, last_to_first,
                                 BLOCK_SIZE, insertion_primary_index,
                                 insertion_inverse);
  bwt_inverse_with_transform_links(shell_last_column, BLOCK_SIZE,
                                   shell_primary_index, shell_inverse);

  uint8_t move_to_front_codes[BLOCK_SIZE];
  uint8_t move_to_front_decoded[BLOCK_SIZE];
  bwt_move_to_front_encode(insertion_last_column, BLOCK_SIZE,
                           move_to_front_codes);
  bwt_move_to_front_decode(move_to_front_codes, BLOCK_SIZE,
                           move_to_front_decoded);

  uint32_t result_digest =
      (uint32_t)(modulo_comparison + wrapping_comparison + doubled_comparison +
                 3) ^
      (uint32_t)(insertion_primary_index ^ shell_primary_index);
  for (size_t i = 0; i < BLOCK_SIZE; ++i) {
    result_digest ^=
        (uint32_t)(insertion_inverse[i] + shell_inverse[i] +
                   move_to_front_decoded[i] + move_to_front_codes[i]);
  }

  result_digest ^= (uint32_t)(argv[0][0] == 0);
  return (int)(result_digest & EXIT_CODE_MASK);
}
