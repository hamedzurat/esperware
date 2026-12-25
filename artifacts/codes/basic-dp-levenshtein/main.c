// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define MAX_STRING_LENGTH 48u
#define MAX_ROW_LENGTH (MAX_STRING_LENGTH + 1u)
#define BYTE_VALUE_COUNT 256u
#define UNREACHABLE_DISTANCE 1000000u
#define OPERATION_HASH_MULTIPLIER 13u
#define OPERATION_HASH_DELETE 1u
#define OPERATION_HASH_INSERT 2u
#define OPERATION_HASH_SUBSTITUTE 3u
#define SEED_ARGC_MULTIPLIER 59u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define TEST_STRING_LENGTH 40u
#define TEST_BAND_WIDTH 18u
#define TEST_INSERT_WEIGHT 2u
#define TEST_DELETE_WEIGHT 3u
#define TEST_SUBSTITUTE_WEIGHT 4u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the smaller of two values.
 */
static uint32_t minimum_of_two(uint32_t first, uint32_t second) {
  return first < second ? first : second;
}

/*
 * Returns the smallest of three values.
 */
static uint32_t minimum_of_three(uint32_t first, uint32_t second,
                                 uint32_t third) {
  return minimum_of_two(minimum_of_two(first, second), third);
}

/*
 * Returns the smaller of two values without a branch.
 */
static uint32_t minimum_of_two_branchless(uint32_t first, uint32_t second) {
  uint32_t mask = 0u - (uint32_t)(second < first);

  return first ^ ((first ^ second) & mask);
}

/*
 * Computes the edit distance with a full two-dimensional table indexed by row
 * and column. Returns the Levenshtein distance between the two strings.
 */
uint32_t levenshtein_two_dimensional_table_index(const uint8_t *a_string,
                                                 size_t a_length,
                                                 const uint8_t *b_string,
                                                 size_t b_length) {
  uint32_t distance_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    distance_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    distance_table[i * row_stride] = (uint32_t)i;
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = 1u; j <= b_length; ++j) {
      uint32_t cost = a_char == b_string[j - 1u] ? 0u : 1u;
      uint32_t delete_distance = distance_table[(i - 1u) * row_stride + j] + 1u;
      uint32_t insert_distance = distance_table[i * row_stride + (j - 1u)] + 1u;
      uint32_t substitute_distance =
          distance_table[(i - 1u) * row_stride + (j - 1u)] + cost;

      distance_table[i * row_stride + j] = minimum_of_three(
          delete_distance, insert_distance, substitute_distance);
    }
  }

  return distance_table[a_length * row_stride + b_length];
}

/*
 * Computes the edit distance with a two-dimensional table, walking each row
 * through pointers. Returns the Levenshtein distance between the two strings.
 */
uint32_t levenshtein_two_dimensional_table_pointer(const uint8_t *a_string,
                                                   size_t a_length,
                                                   const uint8_t *b_string,
                                                   size_t b_length) {
  uint32_t distance_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    distance_table[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    const uint32_t *previous_row = distance_table + i * row_stride;
    uint32_t *current_row = distance_table + (i + 1u) * row_stride;
    *current_row = (uint32_t)(i + 1u);
    uint8_t a_char = a_string[i];
    const uint8_t *b_pointer = b_string;

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t cost = (uint32_t)(a_char != *b_pointer++);
      current_row[j + 1u] =
          minimum_of_three(previous_row[j + 1u] + 1u, current_row[j] + 1u,
                           previous_row[j] + cost);
    }
  }

  return distance_table[a_length * row_stride + b_length];
}

/*
 * Computes the edit distance with two rows that swap roles after each character
 * of the first string. Returns the Levenshtein distance between the two
 * strings.
 */
uint32_t levenshtein_two_row_rolling(const uint8_t *a_string, size_t a_length,
                                     const uint8_t *b_string, size_t b_length) {
  uint32_t first_row_buffer[MAX_ROW_LENGTH];
  uint32_t second_row_buffer[MAX_ROW_LENGTH];
  uint32_t *previous_row = first_row_buffer;
  uint32_t *current_row = second_row_buffer;

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    current_row[0] = (uint32_t)(i + 1u);
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t cost = (uint32_t)(a_char != b_string[j]);
      current_row[j + 1u] =
          minimum_of_three(previous_row[j + 1u] + 1u, current_row[j] + 1u,
                           previous_row[j] + cost);
    }

    uint32_t *swapped_row = previous_row;
    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[b_length];
}

/*
 * Computes the edit distance with one row, keeping the diagonal value in a
 * separate variable. Returns the Levenshtein distance between the two strings.
 */
uint32_t levenshtein_single_row_diagonal(const uint8_t *a_string,
                                         size_t a_length,
                                         const uint8_t *b_string,
                                         size_t b_length) {
  uint32_t distance_row[MAX_ROW_LENGTH];

  for (size_t j = 0; j <= b_length; ++j) {
    distance_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t diagonal_distance = distance_row[0];
    distance_row[0] = (uint32_t)(i + 1u);
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t up_distance = distance_row[j + 1u];
      uint32_t cost = (uint32_t)(a_char != b_string[j]);
      uint32_t next_distance = minimum_of_three(
          up_distance + 1u, distance_row[j] + 1u, diagonal_distance + cost);
      diagonal_distance = up_distance;
      distance_row[j + 1u] = next_distance;
    }
  }

  return distance_row[b_length];
}

/*
 * Computes the edit distance with one row, using branchless minimum selection.
 * Returns the Levenshtein distance between the two strings.
 */
uint32_t levenshtein_branchless_minimum(const uint8_t *a_string,
                                        size_t a_length,
                                        const uint8_t *b_string,
                                        size_t b_length) {
  uint32_t distance_row[MAX_ROW_LENGTH];

  for (size_t j = 0; j <= b_length; ++j) {
    distance_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t diagonal_distance = distance_row[0];
    distance_row[0] = (uint32_t)(i + 1u);
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t up_distance = distance_row[j + 1u];
      uint32_t cost = (uint32_t)(a_char != b_string[j]);
      uint32_t next_distance = minimum_of_two_branchless(
          minimum_of_two_branchless(up_distance + 1u, distance_row[j] + 1u),
          diagonal_distance + cost);
      diagonal_distance = up_distance;
      distance_row[j + 1u] = next_distance;
    }
  }

  return distance_row[b_length];
}

/*
 * Computes the edit distance by filling one column of the table per character
 * of the second string. Returns the Levenshtein distance between the two
 * strings.
 */
uint32_t levenshtein_column_major_outer(const uint8_t *a_string,
                                        size_t a_length,
                                        const uint8_t *b_string,
                                        size_t b_length) {
  uint32_t column_distances[MAX_ROW_LENGTH];

  for (size_t i = 0; i <= a_length; ++i) {
    column_distances[i] = (uint32_t)i;
  }

  for (size_t j = 0; j < b_length; ++j) {
    uint32_t diagonal_distance = column_distances[0];
    column_distances[0] = (uint32_t)(j + 1u);
    uint8_t b_char = b_string[j];

    for (size_t i = 0; i < a_length; ++i) {
      uint32_t left_distance = column_distances[i + 1u];
      uint32_t cost = (uint32_t)(a_string[i] != b_char);
      uint32_t next_distance =
          minimum_of_three(left_distance + 1u, column_distances[i] + 1u,
                           diagonal_distance + cost);
      diagonal_distance = left_distance;
      column_distances[i + 1u] = next_distance;
    }
  }

  return column_distances[a_length];
}

/*
 * Computes the edit distance inside a diagonal band of the table, stopping
 * early once a row exceeds the band. Returns the distance if it is within
 * band_width, otherwise band_width + 1.
 */
uint32_t levenshtein_banded_ukkonen(const uint8_t *a_string, size_t a_length,
                                    const uint8_t *b_string, size_t b_length,
                                    size_t band_width) {
  uint32_t distance_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t k = 0; k < (a_length + 1u) * row_stride; ++k) {
    distance_table[k] = UNREACHABLE_DISTANCE;
  }

  distance_table[0] = 0u;

  for (size_t j = 1u; j <= b_length && j <= band_width; ++j) {
    distance_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    if (i <= band_width) {
      distance_table[i * row_stride] = (uint32_t)i;
    }

    size_t band_start = i > band_width ? i - band_width : 1u;
    size_t band_end = i + band_width < b_length ? i + band_width : b_length;
    uint32_t row_minimum = UNREACHABLE_DISTANCE;
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = band_start; j <= band_end; ++j) {
      uint32_t cost = (uint32_t)(a_char != b_string[j - 1u]);
      uint32_t cell_distance = minimum_of_three(
          distance_table[(i - 1u) * row_stride + j] + 1u,
          distance_table[i * row_stride + (j - 1u)] + 1u,
          distance_table[(i - 1u) * row_stride + (j - 1u)] + cost);
      distance_table[i * row_stride + j] = cell_distance;

      if (cell_distance < row_minimum) {
        row_minimum = cell_distance;
      }
    }

    if (row_minimum > band_width) {
      return (uint32_t)band_width + 1u;
    }
  }

  uint32_t final_distance = distance_table[a_length * row_stride + b_length];

  return final_distance <= band_width ? final_distance
                                      : (uint32_t)band_width + 1u;
}

/*
 * Computes the edit distance where insertions, deletions and substitutions have
 * separate weights. Returns the weighted edit cost between the two strings.
 */
uint32_t levenshtein_weighted_costs(const uint8_t *a_string, size_t a_length,
                                    const uint8_t *b_string, size_t b_length,
                                    uint32_t insert_weight,
                                    uint32_t delete_weight,
                                    uint32_t substitute_weight) {
  uint32_t distance_row[MAX_ROW_LENGTH];
  distance_row[0] = 0u;

  for (size_t j = 1u; j <= b_length; ++j) {
    distance_row[j] = distance_row[j - 1u] + insert_weight;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t diagonal_distance = distance_row[0];
    distance_row[0] += delete_weight;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t up_distance = distance_row[j + 1u];
      uint32_t cost = a_char == b_string[j] ? 0u : substitute_weight;
      uint32_t next_distance = minimum_of_three(up_distance + delete_weight,
                                                distance_row[j] + insert_weight,
                                                diagonal_distance + cost);
      diagonal_distance = up_distance;
      distance_row[j + 1u] = next_distance;
    }
  }

  return distance_row[b_length];
}

/*
 * Computes the optimal string alignment distance, which also counts adjacent
 * transpositions as one edit. Returns the Damerau-Levenshtein (optimal string
 * alignment) distance between the two strings.
 */
uint32_t levenshtein_damerau_osa(const uint8_t *a_string, size_t a_length,
                                 const uint8_t *b_string, size_t b_length) {
  uint32_t distance_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    distance_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    distance_table[i * row_stride] = (uint32_t)i;

    for (size_t j = 1u; j <= b_length; ++j) {
      uint32_t cost = (uint32_t)(a_string[i - 1u] != b_string[j - 1u]);
      uint32_t best_distance = minimum_of_three(
          distance_table[(i - 1u) * row_stride + j] + 1u,
          distance_table[i * row_stride + (j - 1u)] + 1u,
          distance_table[(i - 1u) * row_stride + (j - 1u)] + cost);

      if (i > 1u && j > 1u && a_string[i - 1u] == b_string[j - 2u] &&
          a_string[i - 2u] == b_string[j - 1u]) {
        uint32_t transposition_distance =
            distance_table[(i - 2u) * row_stride + (j - 2u)] + 1u;

        if (transposition_distance < best_distance) {
          best_distance = transposition_distance;
        }
      }

      distance_table[i * row_stride + j] = best_distance;
    }
  }

  return distance_table[a_length * row_stride + b_length];
}

/*
 * Returns the edit distance between two prefixes, reusing values already stored
 * in memo. Returns the distance between the first a_prefix_length and
 * b_prefix_length characters.
 */
static uint32_t levenshtein_memo_step(const uint8_t *a_string,
                                      const uint8_t *b_string,
                                      size_t a_prefix_length,
                                      size_t b_prefix_length, size_t row_stride,
                                      uint32_t *memo) {
  if (a_prefix_length == 0u) {
    return (uint32_t)b_prefix_length;
  }

  if (b_prefix_length == 0u) {
    return (uint32_t)a_prefix_length;
  }

  uint32_t *memo_cell = &memo[a_prefix_length * row_stride + b_prefix_length];

  if (*memo_cell != UINT32_MAX) {
    return *memo_cell;
  }

  uint32_t cost = (uint32_t)(a_string[a_prefix_length - 1u] !=
                             b_string[b_prefix_length - 1u]);
  uint32_t delete_distance =
      levenshtein_memo_step(a_string, b_string, a_prefix_length - 1u,
                            b_prefix_length, row_stride, memo) +
      1u;
  uint32_t insert_distance =
      levenshtein_memo_step(a_string, b_string, a_prefix_length,
                            b_prefix_length - 1u, row_stride, memo) +
      1u;
  uint32_t substitute_distance =
      levenshtein_memo_step(a_string, b_string, a_prefix_length - 1u,
                            b_prefix_length - 1u, row_stride, memo) +
      cost;

  *memo_cell =
      minimum_of_three(delete_distance, insert_distance, substitute_distance);

  return *memo_cell;
}

/*
 * Computes the edit distance with recursion and a memo table.
 * Returns the Levenshtein distance between the two strings.
 */
uint32_t levenshtein_memo_recursive(const uint8_t *a_string, size_t a_length,
                                    const uint8_t *b_string, size_t b_length) {
  uint32_t memo[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t k = 0; k < (a_length + 1u) * row_stride; ++k) {
    memo[k] = UINT32_MAX;
  }

  return levenshtein_memo_step(a_string, b_string, a_length, b_length,
                               row_stride, memo);
}

/*
 * Computes the edit distance with Myers' bit-parallel method, where a_length
 * must be between 1 and 64. Returns the Levenshtein distance between the two
 * strings.
 */
uint32_t levenshtein_myers_bit_parallel(const uint8_t *a_string,
                                        size_t a_length,
                                        const uint8_t *b_string,
                                        size_t b_length) {
  if (a_length == 0u) {
    return (uint32_t)b_length;
  }

  uint64_t pattern_match_masks[BYTE_VALUE_COUNT];

  for (size_t byte_value = 0; byte_value < BYTE_VALUE_COUNT; ++byte_value) {
    pattern_match_masks[byte_value] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    pattern_match_masks[a_string[i]] |= UINT64_C(1) << i;
  }

  uint64_t positive_vertical_deltas = UINT64_MAX;
  uint64_t negative_vertical_deltas = 0u;
  uint64_t high_bit = UINT64_C(1) << (a_length - 1u);
  uint32_t score = (uint32_t)a_length;

  for (size_t j = 0; j < b_length; ++j) {
    uint64_t match_mask = pattern_match_masks[b_string[j]];
    uint64_t vertical_extended_mask = match_mask | negative_vertical_deltas;
    uint64_t horizontal_extended_mask =
        (((match_mask & positive_vertical_deltas) + positive_vertical_deltas) ^
         positive_vertical_deltas) |
        match_mask;
    uint64_t positive_horizontal_deltas =
        negative_vertical_deltas |
        ~(horizontal_extended_mask | positive_vertical_deltas);
    uint64_t negative_horizontal_deltas =
        positive_vertical_deltas & horizontal_extended_mask;

    if ((positive_horizontal_deltas & high_bit) != 0u) {
      ++score;
    } else if ((negative_horizontal_deltas & high_bit) != 0u) {
      --score;
    }

    positive_horizontal_deltas = (positive_horizontal_deltas << 1u) | 1u;
    negative_horizontal_deltas = negative_horizontal_deltas << 1u;
    positive_vertical_deltas =
        negative_horizontal_deltas |
        ~(vertical_extended_mask | positive_horizontal_deltas);
    negative_vertical_deltas =
        positive_horizontal_deltas & vertical_extended_mask;
  }

  return score;
}

/*
 * Computes the edit distance, then walks back through the table and hashes the
 * sequence of edit operations. Returns the hash of the edit operations.
 */
uint32_t levenshtein_reconstruct_operations_hash(const uint8_t *a_string,
                                                 size_t a_length,
                                                 const uint8_t *b_string,
                                                 size_t b_length) {
  uint32_t distance_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    distance_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    distance_table[i * row_stride] = (uint32_t)i;

    for (size_t j = 1u; j <= b_length; ++j) {
      uint32_t cost = (uint32_t)(a_string[i - 1u] != b_string[j - 1u]);
      distance_table[i * row_stride + j] = minimum_of_three(
          distance_table[(i - 1u) * row_stride + j] + 1u,
          distance_table[i * row_stride + (j - 1u)] + 1u,
          distance_table[(i - 1u) * row_stride + (j - 1u)] + cost);
    }
  }

  size_t i = a_length;
  size_t j = b_length;
  uint32_t operation_hash = distance_table[a_length * row_stride + b_length];

  while (i > 0u || j > 0u) {
    uint32_t current_distance = distance_table[i * row_stride + j];

    if (i > 0u && j > 0u) {
      uint32_t cost = (uint32_t)(a_string[i - 1u] != b_string[j - 1u]);

      if (current_distance ==
          distance_table[(i - 1u) * row_stride + (j - 1u)] + cost) {
        operation_hash = operation_hash * OPERATION_HASH_MULTIPLIER +
                         (cost ? OPERATION_HASH_SUBSTITUTE : 0u);
        --i;
        --j;
        continue;
      }
    }

    if (i > 0u &&
        current_distance == distance_table[(i - 1u) * row_stride + j] + 1u) {
      operation_hash =
          operation_hash * OPERATION_HASH_MULTIPLIER + OPERATION_HASH_DELETE;
      --i;
    } else {
      operation_hash =
          operation_hash * OPERATION_HASH_MULTIPLIER + OPERATION_HASH_INSERT;
      --j;
    }
  }

  return operation_hash;
}

/*
 * Computes the edit distance with two rows, walking each row through pointers.
 * Returns the Levenshtein distance between the two strings.
 */
uint32_t levenshtein_two_row_pointer_walk(const uint8_t *a_string,
                                          size_t a_length,
                                          const uint8_t *b_string,
                                          size_t b_length) {
  uint32_t first_row_buffer[MAX_ROW_LENGTH];
  uint32_t second_row_buffer[MAX_ROW_LENGTH];
  uint32_t *previous_row = first_row_buffer;
  uint32_t *current_row = second_row_buffer;

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t *previous_pointer = previous_row;
    uint32_t *current_pointer = current_row;
    const uint8_t *b_pointer = b_string;
    const uint8_t *b_end_pointer = b_string + b_length;
    uint8_t a_char = a_string[i];
    *current_pointer = (uint32_t)(i + 1u);

    while (b_pointer != b_end_pointer) {
      uint32_t substitute_distance =
          previous_pointer[0] + (uint32_t)(a_char != *b_pointer);
      uint32_t delete_distance = previous_pointer[1] + 1u;
      uint32_t insert_distance = current_pointer[0] + 1u;
      current_pointer[1] = minimum_of_three(substitute_distance,
                                            delete_distance, insert_distance);
      ++previous_pointer;
      ++current_pointer;
      ++b_pointer;
    }

    uint32_t *swapped_row = previous_row;
    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[b_length];
}

/*
 * Removes the common prefix and suffix, then computes the distance of the
 * remaining middle parts. Returns the Levenshtein distance between the two
 * strings.
 */
uint32_t levenshtein_strip_affixes(const uint8_t *a_string, size_t a_length,
                                   const uint8_t *b_string, size_t b_length) {
  size_t common_prefix_length = 0u;

  while (common_prefix_length < a_length && common_prefix_length < b_length &&
         a_string[common_prefix_length] == b_string[common_prefix_length]) {
    ++common_prefix_length;
  }

  while (a_length > common_prefix_length && b_length > common_prefix_length &&
         a_string[a_length - 1u] == b_string[b_length - 1u]) {
    --a_length;
    --b_length;
  }

  size_t remaining_a_length = a_length - common_prefix_length;
  size_t remaining_b_length = b_length - common_prefix_length;

  if (remaining_a_length == 0u) {
    return (uint32_t)remaining_b_length;
  }

  if (remaining_b_length == 0u) {
    return (uint32_t)remaining_a_length;
  }

  return levenshtein_single_row_diagonal(
      a_string + common_prefix_length, remaining_a_length,
      b_string + common_prefix_length, remaining_b_length);
}

/*
 * Computes the optimal string alignment distance with three rows that rotate
 * after each character. Returns the Damerau-Levenshtein (optimal string
 * alignment) distance between the two strings.
 */
uint32_t levenshtein_damerau_osa_rolling(const uint8_t *a_string,
                                         size_t a_length,
                                         const uint8_t *b_string,
                                         size_t b_length) {
  uint32_t two_rows_back_buffer[MAX_ROW_LENGTH];
  uint32_t previous_row_buffer[MAX_ROW_LENGTH];
  uint32_t current_row_buffer[MAX_ROW_LENGTH];
  uint32_t *two_rows_back = two_rows_back_buffer;
  uint32_t *previous_row = previous_row_buffer;
  uint32_t *current_row = current_row_buffer;

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    current_row[0] = (uint32_t)(i + 1u);
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t substitute_distance =
          previous_row[j] + (uint32_t)(a_char != b_string[j]);
      uint32_t best_distance = minimum_of_three(
          substitute_distance, previous_row[j + 1u] + 1u, current_row[j] + 1u);

      if (i > 0u && j > 0u && a_char == b_string[j - 1u] &&
          a_string[i - 1u] == b_string[j]) {
        uint32_t transposition_distance = two_rows_back[j - 1u] + 1u;

        if (transposition_distance < best_distance) {
          best_distance = transposition_distance;
        }
      }

      current_row[j + 1u] = best_distance;
    }

    uint32_t *swapped_row = two_rows_back;
    two_rows_back = previous_row;
    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[b_length];
}

/*
 * Computes the edit distance inside a band of width max_distance using two
 * rows. Returns the distance if it is at most max_distance, otherwise
 * max_distance + 1.
 */
uint32_t levenshtein_banded_rolling(const uint8_t *a_string, size_t a_length,
                                    const uint8_t *b_string, size_t b_length,
                                    uint32_t max_distance) {
  const uint32_t unreachable_distance = max_distance + 1u;

  if (a_length > b_length + max_distance ||
      b_length > a_length + max_distance) {
    return unreachable_distance;
  }

  uint32_t previous_row[MAX_ROW_LENGTH];
  uint32_t current_row[MAX_ROW_LENGTH];

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = j <= max_distance ? (uint32_t)j : unreachable_distance;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    size_t band_start = i > max_distance ? i - max_distance : 1u;
    size_t band_end = i + max_distance < b_length ? i + max_distance : b_length;

    for (size_t j = 0; j <= b_length; ++j) {
      current_row[j] = unreachable_distance;
    }

    current_row[0] = i <= max_distance ? (uint32_t)i : unreachable_distance;
    uint32_t row_minimum = current_row[0];
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = band_start; j <= band_end; ++j) {
      uint32_t substitute_distance =
          previous_row[j - 1u] + (uint32_t)(a_char != b_string[j - 1u]);
      uint32_t cell_distance = minimum_of_three(
          substitute_distance, previous_row[j] + 1u, current_row[j - 1u] + 1u);

      if (cell_distance > unreachable_distance) {
        cell_distance = unreachable_distance;
      }

      current_row[j] = cell_distance;

      if (cell_distance < row_minimum) {
        row_minimum = cell_distance;
      }
    }

    if (row_minimum > max_distance) {
      return unreachable_distance;
    }

    for (size_t j = 0; j <= b_length; ++j) {
      previous_row[j] = current_row[j];
    }
  }

  return previous_row[b_length] > max_distance ? unreachable_distance
                                               : previous_row[b_length];
}

/*
 * Runs every edit distance variant on the same generated strings.
 * Returns an exit code derived from the sum of the distances.
 */
int main(int argc, char **argv) {
  uint8_t a_string[TEST_STRING_LENGTH];
  uint8_t b_string[TEST_STRING_LENGTH];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEST_STRING_LENGTH; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    a_string[i] = (uint8_t)((seed >> 16u) & 0x7u);
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    b_string[i] = (uint8_t)((seed >> 16u) & 0x7u);
  }

  uint32_t distance_sum = 0u;
  distance_sum += levenshtein_two_dimensional_table_index(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_two_dimensional_table_pointer(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_two_row_rolling(a_string, TEST_STRING_LENGTH,
                                              b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_single_row_diagonal(a_string, TEST_STRING_LENGTH,
                                                  b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_branchless_minimum(a_string, TEST_STRING_LENGTH,
                                                 b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_column_major_outer(a_string, TEST_STRING_LENGTH,
                                                 b_string, TEST_STRING_LENGTH);
  distance_sum +=
      levenshtein_banded_ukkonen(a_string, TEST_STRING_LENGTH, b_string,
                                 TEST_STRING_LENGTH, TEST_BAND_WIDTH);
  distance_sum += levenshtein_weighted_costs(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_INSERT_WEIGHT, TEST_DELETE_WEIGHT, TEST_SUBSTITUTE_WEIGHT);
  distance_sum += levenshtein_damerau_osa(a_string, TEST_STRING_LENGTH,
                                          b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_memo_recursive(a_string, TEST_STRING_LENGTH,
                                             b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_myers_bit_parallel(a_string, TEST_STRING_LENGTH,
                                                 b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_reconstruct_operations_hash(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_two_row_pointer_walk(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_strip_affixes(a_string, TEST_STRING_LENGTH,
                                            b_string, TEST_STRING_LENGTH);
  distance_sum += levenshtein_damerau_osa_rolling(a_string, TEST_STRING_LENGTH,
                                                  b_string, TEST_STRING_LENGTH);
  distance_sum +=
      levenshtein_banded_rolling(a_string, TEST_STRING_LENGTH, b_string,
                                 TEST_STRING_LENGTH, TEST_BAND_WIDTH);

  return (int)((distance_sum + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
