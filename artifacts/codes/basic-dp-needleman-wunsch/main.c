// @esw loop signed array char static_local
#include <stddef.h>
#include <stdint.h>

#define MAX_STRING_LENGTH 48u
#define MAX_ROW_LENGTH (MAX_STRING_LENGTH + 1u)
#define DIRECTION_DIAGONAL 0u
#define DIRECTION_UP 1u
#define DIRECTION_LEFT 2u
#define DIRECTION_HASH_MULTIPLIER 7u
#define ALPHABET_MASK 0x3u
#define SUBSTITUTION_ROW_WIDTH 4u
#define SEED_ARGC_MULTIPLIER 61u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define TEST_STRING_LENGTH 36u
#define TEST_MATCH_SCORE 2
#define TEST_MISMATCH_SCORE (-1)
#define TEST_GAP_SCORE (-2)
#define TEST_BAND_WIDTH 10u
#define TEST_GAP_OPEN_SCORE (-3)
#define TEST_GAP_EXTEND_SCORE (-1)
#define TEST_SUBSTITUTION_GAP_SCORE (-2)
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the larger of two scores.
 */
static int32_t maximum_of_two(int32_t first, int32_t second) {
  return first > second ? first : second;
}

/*
 * Returns the largest of three scores.
 */
static int32_t maximum_of_three(int32_t first, int32_t second, int32_t third) {
  return maximum_of_two(maximum_of_two(first, second), third);
}

/*
 * Returns the larger of two scores using a conditional move instead of a
 * branch.
 */
static int32_t maximum_of_two_conditional_move(int32_t first, int32_t second) {
  int32_t difference = second - first;

  return first + (int32_t)(second > first) * difference;
}

/*
 * Computes the global alignment score with a full two-dimensional table indexed
 * by row and column. Returns the best alignment score of the two strings.
 */
int32_t needleman_wunsch_two_dimensional_table_index(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, int32_t match_score, int32_t mismatch_score,
    int32_t gap_score) {
  int32_t score_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  score_table[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    score_table[j] = score_table[j - 1u] + gap_score;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    score_table[i * row_stride] =
        score_table[(i - 1u) * row_stride] + gap_score;
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = 1u; j <= b_length; ++j) {
      int32_t substitution_score =
          a_char == b_string[j - 1u] ? match_score : mismatch_score;
      score_table[i * row_stride + j] = maximum_of_three(
          score_table[(i - 1u) * row_stride + (j - 1u)] + substitution_score,
          score_table[(i - 1u) * row_stride + j] + gap_score,
          score_table[i * row_stride + (j - 1u)] + gap_score);
    }
  }

  return score_table[a_length * row_stride + b_length];
}

/*
 * Computes the global alignment score with a two-dimensional table, walking
 * each row through pointers. Returns the best alignment score of the two
 * strings.
 */
int32_t needleman_wunsch_two_dimensional_table_pointer(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, int32_t match_score, int32_t mismatch_score,
    int32_t gap_score) {
  int32_t score_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  score_table[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    score_table[j] = score_table[j - 1u] + gap_score;
  }

  for (size_t i = 0; i < a_length; ++i) {
    const int32_t *previous_row = score_table + i * row_stride;
    int32_t *current_row = score_table + (i + 1u) * row_stride;
    current_row[0] = previous_row[0] + gap_score;
    uint8_t a_char = a_string[i];
    const uint8_t *b_pointer = b_string;

    for (size_t j = 0; j < b_length; ++j) {
      int32_t substitution_score =
          a_char == *b_pointer++ ? match_score : mismatch_score;
      current_row[j + 1u] = maximum_of_three(
          previous_row[j] + substitution_score,
          previous_row[j + 1u] + gap_score, current_row[j] + gap_score);
    }
  }

  return score_table[a_length * row_stride + b_length];
}

/*
 * Computes the global alignment score with two rows that swap roles after each
 * character of the first string. Returns the best alignment score of the two
 * strings.
 */
int32_t needleman_wunsch_two_row_rolling(const uint8_t *a_string,
                                         size_t a_length,
                                         const uint8_t *b_string,
                                         size_t b_length, int32_t match_score,
                                         int32_t mismatch_score,
                                         int32_t gap_score) {
  int32_t first_row_buffer[MAX_ROW_LENGTH];
  int32_t second_row_buffer[MAX_ROW_LENGTH];
  int32_t *previous_row = first_row_buffer;
  int32_t *current_row = second_row_buffer;

  previous_row[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    previous_row[j] = previous_row[j - 1u] + gap_score;
  }

  for (size_t i = 0; i < a_length; ++i) {
    current_row[0] = previous_row[0] + gap_score;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      int32_t substitution_score =
          a_char == b_string[j] ? match_score : mismatch_score;
      current_row[j + 1u] = maximum_of_three(
          previous_row[j] + substitution_score,
          previous_row[j + 1u] + gap_score, current_row[j] + gap_score);
    }

    int32_t *swapped_row = previous_row;
    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[b_length];
}

/*
 * Computes the global alignment score with one row, keeping the diagonal value
 * in a separate variable. Returns the best alignment score of the two strings.
 */
int32_t needleman_wunsch_single_row_diagonal(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, int32_t match_score, int32_t mismatch_score,
    int32_t gap_score) {
  int32_t score_row[MAX_ROW_LENGTH];

  score_row[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    score_row[j] = score_row[j - 1u] + gap_score;
  }

  for (size_t i = 0; i < a_length; ++i) {
    int32_t diagonal_score = score_row[0];
    score_row[0] += gap_score;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      int32_t up_score = score_row[j + 1u];
      int32_t substitution_score =
          a_char == b_string[j] ? match_score : mismatch_score;
      int32_t next_score =
          maximum_of_three(diagonal_score + substitution_score,
                           up_score + gap_score, score_row[j] + gap_score);
      diagonal_score = up_score;
      score_row[j + 1u] = next_score;
    }
  }

  return score_row[b_length];
}

/*
 * Computes the global alignment score with one row, selecting the larger score
 * without a branch. Returns the best alignment score of the two strings.
 */
int32_t
needleman_wunsch_branchless_maximum(const uint8_t *a_string, size_t a_length,
                                    const uint8_t *b_string, size_t b_length,
                                    int32_t match_score, int32_t mismatch_score,
                                    int32_t gap_score) {
  int32_t score_row[MAX_ROW_LENGTH];

  score_row[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    score_row[j] = score_row[j - 1u] + gap_score;
  }

  for (size_t i = 0; i < a_length; ++i) {
    int32_t diagonal_score = score_row[0];
    score_row[0] += gap_score;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      int32_t up_score = score_row[j + 1u];
      int32_t is_equal = (int32_t)(a_char == b_string[j]);
      int32_t substitution_score =
          mismatch_score + is_equal * (match_score - mismatch_score);
      int32_t next_score = maximum_of_two_conditional_move(
          maximum_of_two_conditional_move(diagonal_score + substitution_score,
                                          up_score + gap_score),
          score_row[j] + gap_score);
      diagonal_score = up_score;
      score_row[j + 1u] = next_score;
    }
  }

  return score_row[b_length];
}

/*
 * Computes the global alignment score by filling one column of the table per
 * character of the second string. Returns the best alignment score of the two
 * strings.
 */
int32_t
needleman_wunsch_column_major_outer(const uint8_t *a_string, size_t a_length,
                                    const uint8_t *b_string, size_t b_length,
                                    int32_t match_score, int32_t mismatch_score,
                                    int32_t gap_score) {
  int32_t column_scores[MAX_ROW_LENGTH];

  column_scores[0] = 0;

  for (size_t i = 1u; i <= a_length; ++i) {
    column_scores[i] = column_scores[i - 1u] + gap_score;
  }

  for (size_t j = 0; j < b_length; ++j) {
    int32_t diagonal_score = column_scores[0];
    column_scores[0] += gap_score;
    uint8_t b_char = b_string[j];

    for (size_t i = 0; i < a_length; ++i) {
      int32_t left_score = column_scores[i + 1u];
      int32_t substitution_score =
          a_string[i] == b_char ? match_score : mismatch_score;
      int32_t next_score = maximum_of_three(diagonal_score + substitution_score,
                                            left_score + gap_score,
                                            column_scores[i] + gap_score);
      diagonal_score = left_score;
      column_scores[i + 1u] = next_score;
    }
  }

  return column_scores[a_length];
}

/*
 * Computes the global alignment score inside a diagonal band of width
 * band_width around the main diagonal. Returns the best alignment score found
 * inside the band.
 */
int32_t needleman_wunsch_banded_window(const uint8_t *a_string, size_t a_length,
                                       const uint8_t *b_string, size_t b_length,
                                       int32_t match_score,
                                       int32_t mismatch_score,
                                       int32_t gap_score, size_t band_width) {
  const int32_t negative_infinity = -1000000;
  int32_t score_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t k = 0; k < (a_length + 1u) * row_stride; ++k) {
    score_table[k] = negative_infinity;
  }

  score_table[0] = 0;

  for (size_t j = 1u; j <= b_length && j <= band_width; ++j) {
    score_table[j] = score_table[j - 1u] + gap_score;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    if (i <= band_width) {
      score_table[i * row_stride] =
          score_table[(i - 1u) * row_stride] + gap_score;
    }

    size_t band_start = i > band_width ? i - band_width : 1u;
    size_t band_end = i + band_width < b_length ? i + band_width : b_length;
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = band_start; j <= band_end; ++j) {
      int32_t substitution_score =
          a_char == b_string[j - 1u] ? match_score : mismatch_score;
      score_table[i * row_stride + j] = maximum_of_three(
          score_table[(i - 1u) * row_stride + (j - 1u)] + substitution_score,
          score_table[(i - 1u) * row_stride + j] + gap_score,
          score_table[i * row_stride + (j - 1u)] + gap_score);
    }
  }

  return score_table[a_length * row_stride + b_length];
}

/*
 * Computes the global alignment score with affine gap penalties using Gotoh's
 * three-state recurrence. Returns the best score over the match, horizontal gap
 * and vertical gap states at the end.
 */
int32_t needleman_wunsch_gotoh_affine_gap(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, int32_t match_score, int32_t mismatch_score,
    int32_t gap_open_score, int32_t gap_extend_score) {
  const int32_t negative_infinity = -1000000;
  int32_t match_state_row[MAX_ROW_LENGTH];
  int32_t horizontal_gap_row[MAX_ROW_LENGTH];
  int32_t vertical_gap_row[MAX_ROW_LENGTH];

  match_state_row[0] = 0;
  horizontal_gap_row[0] = negative_infinity;
  vertical_gap_row[0] = negative_infinity;

  for (size_t j = 1u; j <= b_length; ++j) {
    match_state_row[j] = negative_infinity;
    horizontal_gap_row[j] = gap_open_score + (int32_t)j * gap_extend_score;
    vertical_gap_row[j] = negative_infinity;
  }

  for (size_t i = 0; i < a_length; ++i) {
    int32_t previous_match_diagonal = match_state_row[0];
    int32_t previous_horizontal_diagonal = horizontal_gap_row[0];
    int32_t previous_vertical_diagonal = vertical_gap_row[0];
    match_state_row[0] = negative_infinity;
    horizontal_gap_row[0] = negative_infinity;
    vertical_gap_row[0] = gap_open_score + (int32_t)(i + 1u) * gap_extend_score;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      int32_t up_match = match_state_row[j + 1u];
      int32_t up_horizontal = horizontal_gap_row[j + 1u];
      int32_t up_vertical = vertical_gap_row[j + 1u];
      int32_t best_diagonal = maximum_of_three(previous_match_diagonal,
                                               previous_horizontal_diagonal,
                                               previous_vertical_diagonal);
      int32_t substitution_score =
          a_char == b_string[j] ? match_score : mismatch_score;
      int32_t current_match = best_diagonal + substitution_score;
      int32_t current_vertical =
          maximum_of_two(up_match + gap_open_score + gap_extend_score,
                         up_vertical + gap_extend_score);
      int32_t current_horizontal =
          maximum_of_two(match_state_row[j] + gap_open_score + gap_extend_score,
                         horizontal_gap_row[j] + gap_extend_score);
      previous_match_diagonal = up_match;
      previous_horizontal_diagonal = up_horizontal;
      previous_vertical_diagonal = up_vertical;
      match_state_row[j + 1u] = current_match;
      horizontal_gap_row[j + 1u] = current_horizontal;
      vertical_gap_row[j + 1u] = current_vertical;
    }
  }

  return maximum_of_three(match_state_row[b_length],
                          horizontal_gap_row[b_length],
                          vertical_gap_row[b_length]);
}

/*
 * Computes the global alignment score where the substitution score comes from a
 * 4x4 matrix. Returns the best alignment score of the two strings.
 */
int32_t needleman_wunsch_substitution_matrix_4x4(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, const int32_t *substitution_matrix, int32_t gap_score) {
  int32_t score_row[MAX_ROW_LENGTH];

  score_row[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    score_row[j] = score_row[j - 1u] + gap_score;
  }

  for (size_t i = 0; i < a_length; ++i) {
    int32_t diagonal_score = score_row[0];
    score_row[0] += gap_score;
    size_t matrix_row_offset =
        (size_t)(a_string[i] & ALPHABET_MASK) * SUBSTITUTION_ROW_WIDTH;

    for (size_t j = 0; j < b_length; ++j) {
      int32_t up_score = score_row[j + 1u];
      int32_t substitution_score =
          substitution_matrix[matrix_row_offset +
                              (size_t)(b_string[j] & ALPHABET_MASK)];
      int32_t next_score =
          maximum_of_three(diagonal_score + substitution_score,
                           up_score + gap_score, score_row[j] + gap_score);
      diagonal_score = up_score;
      score_row[j + 1u] = next_score;
    }
  }

  return score_row[b_length];
}

/*
 * Computes the global alignment score and stores the chosen direction of each
 * cell, then hashes the traceback. Returns the low 31 bits of the traceback
 * hash.
 */
int32_t needleman_wunsch_traceback_direction_packed(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, int32_t match_score, int32_t mismatch_score,
    int32_t gap_score) {
  int32_t score_row[MAX_ROW_LENGTH];
  uint8_t direction_table[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  score_row[0] = 0;
  direction_table[0] = DIRECTION_DIAGONAL;

  for (size_t j = 1u; j <= b_length; ++j) {
    score_row[j] = score_row[j - 1u] + gap_score;
    direction_table[j] = DIRECTION_LEFT;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    int32_t diagonal_score = score_row[0];
    score_row[0] += gap_score;
    direction_table[i * row_stride] = DIRECTION_UP;
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = 1u; j <= b_length; ++j) {
      int32_t up_score = score_row[j];
      int32_t diagonal_candidate =
          diagonal_score +
          (a_char == b_string[j - 1u] ? match_score : mismatch_score);
      int32_t up_candidate = up_score + gap_score;
      int32_t left_candidate = score_row[j - 1u] + gap_score;
      int32_t best_score = diagonal_candidate;
      uint8_t direction = DIRECTION_DIAGONAL;

      if (up_candidate > best_score) {
        best_score = up_candidate;
        direction = DIRECTION_UP;
      }

      if (left_candidate > best_score) {
        best_score = left_candidate;
        direction = DIRECTION_LEFT;
      }

      diagonal_score = up_score;
      score_row[j] = best_score;
      direction_table[i * row_stride + j] = direction;
    }
  }

  uint32_t direction_hash = (uint32_t)score_row[b_length];
  size_t i = a_length;
  size_t j = b_length;

  while (i > 0u || j > 0u) {
    uint8_t direction = direction_table[i * row_stride + j];
    direction_hash = direction_hash * DIRECTION_HASH_MULTIPLIER + direction;

    if (direction == DIRECTION_DIAGONAL) {
      --i;
      --j;
    } else if (direction == DIRECTION_UP) {
      --i;
    } else {
      --j;
    }
  }

  return (int32_t)(direction_hash & 0x7fffffffu);
}

/*
 * Returns the best score for the prefixes of the given lengths, using memo for
 * earlier results. Returns the best alignment score of the two prefixes.
 */
static int32_t
needleman_wunsch_memo_step(const uint8_t *a_string, const uint8_t *b_string,
                           size_t a_prefix_length, size_t b_prefix_length,
                           size_t row_stride, int32_t match_score,
                           int32_t mismatch_score, int32_t gap_score,
                           int32_t *memo, int32_t unset_value) {
  if (a_prefix_length == 0u) {
    return (int32_t)b_prefix_length * gap_score;
  }

  if (b_prefix_length == 0u) {
    return (int32_t)a_prefix_length * gap_score;
  }

  int32_t *memo_cell = &memo[a_prefix_length * row_stride + b_prefix_length];

  if (*memo_cell != unset_value) {
    return *memo_cell;
  }

  int32_t substitution_score =
      a_string[a_prefix_length - 1u] == b_string[b_prefix_length - 1u]
          ? match_score
          : mismatch_score;
  int32_t diagonal_score =
      needleman_wunsch_memo_step(a_string, b_string, a_prefix_length - 1u,
                                 b_prefix_length - 1u, row_stride, match_score,
                                 mismatch_score, gap_score, memo, unset_value) +
      substitution_score;
  int32_t up_score =
      needleman_wunsch_memo_step(a_string, b_string, a_prefix_length - 1u,
                                 b_prefix_length, row_stride, match_score,
                                 mismatch_score, gap_score, memo, unset_value) +
      gap_score;
  int32_t left_score =
      needleman_wunsch_memo_step(a_string, b_string, a_prefix_length,
                                 b_prefix_length - 1u, row_stride, match_score,
                                 mismatch_score, gap_score, memo, unset_value) +
      gap_score;

  *memo_cell = maximum_of_three(diagonal_score, up_score, left_score);

  return *memo_cell;
}

/*
 * Computes the global alignment score by recursion with a memo table.
 * Returns the best alignment score of the two strings.
 */
int32_t needleman_wunsch_memo_recursive(const uint8_t *a_string,
                                        size_t a_length,
                                        const uint8_t *b_string,
                                        size_t b_length, int32_t match_score,
                                        int32_t mismatch_score,
                                        int32_t gap_score) {
  const int32_t unset_value = -2000000;
  int32_t memo[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t k = 0; k < (a_length + 1u) * row_stride; ++k) {
    memo[k] = unset_value;
  }

  return needleman_wunsch_memo_step(a_string, b_string, a_length, b_length,
                                    row_stride, match_score, mismatch_score,
                                    gap_score, memo, unset_value);
}

/*
 * Computes the global alignment score with Hirschberg's split: forward scores
 * to the middle row, reverse scores from the end, then the best combined split
 * point. Returns the best alignment score of the two strings.
 */
int32_t needleman_wunsch_hirschberg_midpoint_split(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length, int32_t match_score, int32_t mismatch_score,
    int32_t gap_score) {
  size_t middle_row = a_length / 2u;
  int32_t forward_scores[MAX_ROW_LENGTH];
  int32_t reverse_scores[MAX_ROW_LENGTH];

  forward_scores[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    forward_scores[j] = forward_scores[j - 1u] + gap_score;
  }

  for (size_t i = 0; i < middle_row; ++i) {
    int32_t diagonal_score = forward_scores[0];
    forward_scores[0] += gap_score;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      int32_t up_score = forward_scores[j + 1u];
      int32_t substitution_score =
          a_char == b_string[j] ? match_score : mismatch_score;
      int32_t next_score =
          maximum_of_three(diagonal_score + substitution_score,
                           up_score + gap_score, forward_scores[j] + gap_score);
      diagonal_score = up_score;
      forward_scores[j + 1u] = next_score;
    }
  }

  reverse_scores[0] = 0;

  for (size_t j = 1u; j <= b_length; ++j) {
    reverse_scores[j] = reverse_scores[j - 1u] + gap_score;
  }

  for (size_t i = a_length; i > middle_row; --i) {
    int32_t diagonal_score = reverse_scores[0];
    reverse_scores[0] += gap_score;
    uint8_t a_char = a_string[i - 1u];

    for (size_t j = 0; j < b_length; ++j) {
      int32_t up_score = reverse_scores[j + 1u];
      int32_t substitution_score =
          a_char == b_string[b_length - 1u - j] ? match_score : mismatch_score;
      int32_t next_score =
          maximum_of_three(diagonal_score + substitution_score,
                           up_score + gap_score, reverse_scores[j] + gap_score);
      diagonal_score = up_score;
      reverse_scores[j + 1u] = next_score;
    }
  }

  int32_t best_score = forward_scores[0] + reverse_scores[b_length];

  for (size_t j = 1u; j <= b_length; ++j) {
    int32_t candidate_score = forward_scores[j] + reverse_scores[b_length - j];

    if (candidate_score > best_score) {
      best_score = candidate_score;
    }
  }

  return best_score;
}

/*
 * Generates two test strings from the program arguments, runs every variant,
 * and sums the results. Returns an exit code derived from the sum of the
 * results.
 */
int main(int argc, char **argv) {
  static const int32_t substitution_matrix[16] = {
      3, -1, -2, -1, -1, 3, -1, -2, -2, -1, 3, -1, -1, -2, -1, 3,
  };
  uint8_t a_string[TEST_STRING_LENGTH];
  uint8_t b_string[TEST_STRING_LENGTH];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEST_STRING_LENGTH; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    a_string[i] = (uint8_t)((seed >> 16u) & ALPHABET_MASK);
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    b_string[i] = (uint8_t)((seed >> 16u) & ALPHABET_MASK);
  }

  uint32_t accumulated_sum = 0u;
  accumulated_sum += (uint32_t)needleman_wunsch_two_dimensional_table_index(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_two_dimensional_table_pointer(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_two_row_rolling(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_single_row_diagonal(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_branchless_maximum(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_column_major_outer(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_banded_window(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE, TEST_BAND_WIDTH);
  accumulated_sum += (uint32_t)needleman_wunsch_gotoh_affine_gap(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_OPEN_SCORE,
      TEST_GAP_EXTEND_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_substitution_matrix_4x4(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      substitution_matrix, TEST_SUBSTITUTION_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_traceback_direction_packed(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_memo_recursive(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);
  accumulated_sum += (uint32_t)needleman_wunsch_hirschberg_midpoint_split(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MATCH_SCORE, TEST_MISMATCH_SCORE, TEST_GAP_SCORE);

  return (int)((accumulated_sum + (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
