// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define SEQUENCE_LENGTH 48u
#define SLOT_COUNT 65u
#define ALPHABET_SIZE 256u
#define LETTER_COUNT 7u
#define BAND_WIDTH 12u
#define WORD_BIT_COUNT 64u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the larger of the two values, selecting it with a bit mask instead of
 * a branch.
 */
static uint32_t select_maximum_u32_branchless(uint32_t first, uint32_t second) {
  uint32_t selection_mask = 0u - (uint32_t)(second > first);

  return first ^ ((first ^ second) & selection_mask);
}

/*
 * Counts the bits that are set in the value.
 * Returns the number of set bits.
 */
static uint32_t count_set_bits_64(uint64_t value) {
  uint32_t set_bit_count = 0u;

  while (value != 0u) {
    value &= value - 1u;
    ++set_bit_count;
  }

  return set_bit_count;
}

/*
 * Fills a two dimensional table of common subsequence lengths, indexing each
 * cell by position. Returns the length of the longest common subsequence.
 */
uint32_t compute_lcs_length_with_2d_index_table(const uint8_t *first_sequence,
                                                size_t first_length,
                                                const uint8_t *second_sequence,
                                                size_t second_length) {
  uint32_t length_table[SLOT_COUNT * SLOT_COUNT];
  size_t row_width = second_length + 1u;

  for (size_t j = 0; j <= second_length; ++j) {
    length_table[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    length_table[(i + 1u) * row_width] = 0u;

    uint8_t first_character = first_sequence[i];

    for (size_t j = 0; j < second_length; ++j) {
      if (first_character == second_sequence[j]) {
        length_table[(i + 1u) * row_width + j + 1u] =
            length_table[i * row_width + j] + 1u;
      } else {
        uint32_t up_length = length_table[i * row_width + j + 1u];
        uint32_t left_length = length_table[(i + 1u) * row_width + j];

        length_table[(i + 1u) * row_width + j + 1u] =
            up_length > left_length ? up_length : left_length;
      }
    }
  }

  return length_table[first_length * row_width + second_length];
}

/*
 * Fills a two dimensional table of common subsequence lengths through row
 * pointers. Returns the length of the longest common subsequence.
 */
uint32_t compute_lcs_length_with_2d_pointer_table(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint32_t length_table[SLOT_COUNT * SLOT_COUNT];
  size_t row_width = second_length + 1u;

  for (size_t j = 0; j <= second_length; ++j) {
    length_table[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    const uint32_t *previous_row = length_table + i * row_width;
    uint32_t *current_row = length_table + (i + 1u) * row_width;

    *current_row = 0u;

    uint8_t first_character = first_sequence[i];

    for (size_t j = 0; j < second_length; ++j) {
      if (first_character == second_sequence[j]) {
        current_row[j + 1u] = previous_row[j] + 1u;
      } else {
        current_row[j + 1u] = previous_row[j + 1u] > current_row[j]
                                  ? previous_row[j + 1u]
                                  : current_row[j];
      }
    }
  }

  return length_table[first_length * row_width + second_length];
}

/*
 * Fills two rows of common subsequence lengths, swapping them after each row of
 * the first sequence. Returns the length of the longest common subsequence.
 */
uint32_t compute_lcs_length_with_two_rolling_rows(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint32_t first_row[SLOT_COUNT];
  uint32_t second_row[SLOT_COUNT];
  uint32_t *previous_row = first_row;
  uint32_t *current_row = second_row;

  for (size_t j = 0; j <= second_length; ++j) {
    previous_row[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    current_row[0] = 0u;

    uint8_t first_character = first_sequence[i];

    for (size_t j = 0; j < second_length; ++j) {
      if (first_character == second_sequence[j]) {
        current_row[j + 1u] = previous_row[j] + 1u;
      } else {
        current_row[j + 1u] = previous_row[j + 1u] > current_row[j]
                                  ? previous_row[j + 1u]
                                  : current_row[j];
      }
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[second_length];
}

/*
 * Fills one row of common subsequence lengths, keeping the diagonal value in a
 * local variable. Returns the length of the longest common subsequence.
 */
uint32_t compute_lcs_length_with_single_row_diagonal(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint32_t length_row[SLOT_COUNT];

  for (size_t j = 0; j <= second_length; ++j) {
    length_row[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    uint32_t previous_diagonal = 0u;
    uint8_t first_character = first_sequence[i];

    for (size_t j = 0; j < second_length; ++j) {
      uint32_t saved_length = length_row[j + 1u];

      if (first_character == second_sequence[j]) {
        length_row[j + 1u] = previous_diagonal + 1u;
      } else if (length_row[j] > saved_length) {
        length_row[j + 1u] = length_row[j];
      }

      previous_diagonal = saved_length;
    }
  }

  return length_row[second_length];
}

/*
 * Fills one row of common subsequence lengths, choosing each update with a bit
 * mask instead of a branch. Returns the length of the longest common
 * subsequence.
 */
uint32_t compute_lcs_length_with_branchless_update(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint32_t length_row[SLOT_COUNT];

  for (size_t j = 0; j <= second_length; ++j) {
    length_row[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    uint32_t previous_diagonal = 0u;
    uint8_t first_character = first_sequence[i];

    for (size_t j = 0; j < second_length; ++j) {
      uint32_t up_length = length_row[j + 1u];
      uint32_t equal_flag = (uint32_t)(first_character == second_sequence[j]);
      uint32_t diagonal_candidate = previous_diagonal + 1u;
      uint32_t miss_candidate =
          select_maximum_u32_branchless(up_length, length_row[j]);
      uint32_t equal_mask = 0u - equal_flag;

      length_row[j + 1u] =
          miss_candidate ^ ((miss_candidate ^ diagonal_candidate) & equal_mask);
      previous_diagonal = up_length;
    }
  }

  return length_row[second_length];
}

/*
 * Fills one column of common subsequence lengths at a time, looping over the
 * second sequence outside. Returns the length of the longest common
 * subsequence.
 */
uint32_t compute_lcs_length_with_column_major_outer_loop(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint32_t column_lengths[SLOT_COUNT];

  for (size_t i = 0; i <= first_length; ++i) {
    column_lengths[i] = 0u;
  }

  for (size_t j = 0; j < second_length; ++j) {
    uint32_t previous_diagonal = 0u;
    uint8_t second_character = second_sequence[j];

    for (size_t i = 0; i < first_length; ++i) {
      uint32_t saved_length = column_lengths[i + 1u];

      if (first_sequence[i] == second_character) {
        column_lengths[i + 1u] = previous_diagonal + 1u;
      } else if (column_lengths[i] > saved_length) {
        column_lengths[i + 1u] = column_lengths[i];
      }

      previous_diagonal = saved_length;
    }
  }

  return column_lengths[first_length];
}

/*
 * Computes the length with the Crochemore-Iliopoulos-Pinzon bit-parallel
 * method, where bit j of the vector is 1 when the table entry at column j + 1
 * equals the entry at column j. Returns the length of the longest common
 * subsequence.
 */
uint32_t compute_lcs_length_with_bit_parallel_words(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint64_t match_masks[ALPHABET_SIZE];

  for (size_t character_value = 0; character_value < ALPHABET_SIZE;
       ++character_value) {
    match_masks[character_value] = 0u;
  }

  for (size_t j = 0; j < second_length; ++j) {
    match_masks[second_sequence[j]] |= (uint64_t)1u << j;
  }

  uint64_t width_mask = second_length == WORD_BIT_COUNT
                            ? ~UINT64_C(0)
                            : (((uint64_t)1u << second_length) - 1u);
  uint64_t bit_vector = width_mask;

  for (size_t i = 0; i < first_length; ++i) {
    uint64_t match_bits = bit_vector & match_masks[first_sequence[i]];

    bit_vector =
        ((bit_vector + match_bits) | (bit_vector - match_bits)) & width_mask;
  }

  return count_set_bits_64((~bit_vector) & width_mask);
}

/*
 * Fills the table, then walks it back to hash the matched characters.
 * Returns the table length XORed with the hash of the matches.
 */
uint32_t compute_lcs_reconstruction_hash(const uint8_t *first_sequence,
                                         size_t first_length,
                                         const uint8_t *second_sequence,
                                         size_t second_length) {
  uint32_t length_table[SLOT_COUNT * SLOT_COUNT];
  size_t row_width = second_length + 1u;

  for (size_t j = 0; j <= second_length; ++j) {
    length_table[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    length_table[(i + 1u) * row_width] = 0u;

    for (size_t j = 0; j < second_length; ++j) {
      if (first_sequence[i] == second_sequence[j]) {
        length_table[(i + 1u) * row_width + j + 1u] =
            length_table[i * row_width + j] + 1u;
      } else {
        length_table[(i + 1u) * row_width + j + 1u] =
            select_maximum_u32_branchless(
                length_table[i * row_width + j + 1u],
                length_table[(i + 1u) * row_width + j]);
      }
    }
  }

  uint32_t hash = FNV_OFFSET_BASIS;
  size_t i = first_length;
  size_t j = second_length;

  while (i > 0u && j > 0u) {
    if (first_sequence[i - 1u] == second_sequence[j - 1u]) {
      hash = (hash ^ first_sequence[i - 1u]) * FNV_PRIME;
      --i;
      --j;
    } else if (length_table[(i - 1u) * row_width + j] >=
               length_table[i * row_width + (j - 1u)]) {
      --i;
    } else {
      --j;
    }
  }

  return length_table[first_length * row_width + second_length] ^ hash;
}

/*
 * Returns the length of the common subsequence of the first i and j characters,
 * memoized in the table. Returns the cached or newly computed length.
 */
static uint32_t compute_lcs_memo_step(const uint8_t *first_sequence,
                                      size_t first_index,
                                      const uint8_t *second_sequence,
                                      size_t second_index, size_t row_width,
                                      uint32_t *memo_table) {
  if (first_index == 0u || second_index == 0u) {
    return 0u;
  }

  uint32_t *memo_cell = &memo_table[first_index * row_width + second_index];

  if (*memo_cell != UINT32_MAX) {
    return *memo_cell;
  }

  uint32_t result;

  if (first_sequence[first_index - 1u] == second_sequence[second_index - 1u]) {
    result =
        compute_lcs_memo_step(first_sequence, first_index - 1u, second_sequence,
                              second_index - 1u, row_width, memo_table) +
        1u;
  } else {
    uint32_t up_length =
        compute_lcs_memo_step(first_sequence, first_index - 1u, second_sequence,
                              second_index, row_width, memo_table);
    uint32_t left_length =
        compute_lcs_memo_step(first_sequence, first_index, second_sequence,
                              second_index - 1u, row_width, memo_table);

    result = up_length > left_length ? up_length : left_length;
  }

  *memo_cell = result;
  return result;
}

/*
 * Solves the longest common subsequence by recursion with a memo table.
 * Returns the length of the longest common subsequence.
 */
uint32_t compute_lcs_length_with_memo_recursion(const uint8_t *first_sequence,
                                                size_t first_length,
                                                const uint8_t *second_sequence,
                                                size_t second_length) {
  uint32_t memo_table[SLOT_COUNT * SLOT_COUNT];
  size_t row_width = second_length + 1u;

  for (size_t i = 0; i < (first_length + 1u) * row_width; ++i) {
    memo_table[i] = UINT32_MAX;
  }

  return compute_lcs_memo_step(first_sequence, first_length, second_sequence,
                               second_length, row_width, memo_table);
}

/*
 * Fills the common subsequence lengths only within a band of the given width
 * around the diagonal. Returns the length of the longest common subsequence
 * found inside the band.
 */
uint32_t compute_lcs_length_with_banded_window(const uint8_t *first_sequence,
                                               size_t first_length,
                                               const uint8_t *second_sequence,
                                               size_t second_length,
                                               size_t band_width) {
  uint32_t previous_row[SLOT_COUNT];
  uint32_t current_row[SLOT_COUNT];

  for (size_t j = 0; j <= second_length; ++j) {
    previous_row[j] = 0u;
    current_row[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    size_t low_index = i > band_width ? i - band_width : 0u;
    size_t high_index =
        i + band_width < second_length ? i + band_width + 1u : second_length;

    for (size_t j = low_index; j < high_index; ++j) {
      if (first_sequence[i] == second_sequence[j]) {
        current_row[j + 1u] = previous_row[j] + 1u;
      } else {
        current_row[j + 1u] = previous_row[j + 1u] > current_row[j]
                                  ? previous_row[j + 1u]
                                  : current_row[j];
      }
    }

    for (size_t j = low_index; j <= high_index; ++j) {
      previous_row[j] = current_row[j];
    }
  }

  return previous_row[second_length];
}

/*
 * Fills one row of common subsequence lengths for the first sequence,
 * optionally read in reverse. Writes the lengths to output_row and leaves no
 * return value.
 */
static void compute_lcs_row_scores(const uint8_t *first_sequence,
                                   size_t first_length,
                                   const uint8_t *second_sequence,
                                   size_t second_length, int is_reversed,
                                   uint32_t *output_row) {
  for (size_t j = 0; j <= second_length; ++j) {
    output_row[j] = 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    uint8_t first_character =
        is_reversed ? first_sequence[first_length - 1u - i] : first_sequence[i];
    uint32_t previous_diagonal = 0u;

    for (size_t j = 0; j < second_length; ++j) {
      uint8_t second_character = is_reversed
                                     ? second_sequence[second_length - 1u - j]
                                     : second_sequence[j];
      uint32_t saved_length = output_row[j + 1u];

      if (first_character == second_character) {
        output_row[j + 1u] = previous_diagonal + 1u;
      } else if (output_row[j] > saved_length) {
        output_row[j + 1u] = output_row[j];
      }

      previous_diagonal = saved_length;
    }
  }
}

/*
 * Splits the first sequence in the middle and finds the best total length
 * across the split. Returns the best length of a common subsequence that
 * crosses the split.
 */
uint32_t compute_lcs_length_with_hirschberg_midpoint_split(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length) {
  uint32_t left_scores[SLOT_COUNT];
  uint32_t right_scores[SLOT_COUNT];
  size_t middle = first_length / 2u;

  compute_lcs_row_scores(first_sequence, middle, second_sequence, second_length,
                         0, left_scores);
  compute_lcs_row_scores(first_sequence + middle, first_length - middle,
                         second_sequence, second_length, 1, right_scores);

  uint32_t best_score = 0u;

  for (size_t j = 0; j <= second_length; ++j) {
    uint32_t total_score = left_scores[j] + right_scores[second_length - j];

    if (total_score > best_score) {
      best_score = total_score;
    }
  }

  return best_score;
}

/*
 * Runs every longest common subsequence variant on the same generated
 * sequences. Returns an exit code derived from the summed lengths.
 */
int main(int argc, char **argv) {
  uint8_t first_sequence[SEQUENCE_LENGTH];
  uint8_t second_sequence[SEQUENCE_LENGTH];
  uint32_t seed = (uint32_t)argc * 29u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SEQUENCE_LENGTH; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    first_sequence[i] = (uint8_t)('a' + ((seed >> 16u) % LETTER_COUNT));

    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    second_sequence[i] = (uint8_t)('a' + ((seed >> 16u) % LETTER_COUNT));
  }

  uint32_t checksum = 0u;

  checksum += compute_lcs_length_with_2d_index_table(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_2d_pointer_table(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_two_rolling_rows(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_single_row_diagonal(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_branchless_update(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_column_major_outer_loop(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_bit_parallel_words(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_reconstruction_hash(first_sequence, SEQUENCE_LENGTH,
                                              second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_memo_recursion(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);
  checksum += compute_lcs_length_with_banded_window(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH,
      BAND_WIDTH);
  checksum += compute_lcs_length_with_hirschberg_midpoint_split(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH);

  return (int)((checksum + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
