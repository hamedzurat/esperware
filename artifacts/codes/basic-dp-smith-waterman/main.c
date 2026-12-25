// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define SEQUENCE_LENGTH 20
#define TABLE_STRIDE 21
#define ALPHABET_SIZE 4
#define BAND_WIDTH 4
#define MATCH_SCORE 3
#define MISMATCH_SCORE (-3)
#define GAP_PENALTY 2
#define AFFINE_GAP_OPEN_PENALTY 4
#define AFFINE_GAP_EXTEND_PENALTY 1
#define SUBSTITUTION_MATCH_SCORE 4
#define SUBSTITUTION_MISMATCH_SCORE (-2)
#define SEQUENCE_A_STRIDE 3u
#define SEQUENCE_B_MULTIPLIER 3u
#define SEQUENCE_B_STRIDE 5u
#define SEQUENCE_B_OFFSET 1u
#define SYMBOL_MASK 0x3u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t score;
  size_t end_a_index;
  size_t end_b_index;
} SmithWatermanHit;

typedef struct {
  int32_t match;
  int32_t mismatch;
  int32_t gap_open;
  int32_t gap_extend;
} SmithWatermanParams;

/*
 * Computes the best local alignment score using a full score table.
 * Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_full_table(const uint8_t *sequence_a,
                                                     size_t a_length,
                                                     const uint8_t *sequence_b,
                                                     size_t b_length,
                                                     int32_t *score_table) {
  size_t row_stride = b_length + 1;
  int32_t best_score = 0;

  for (size_t i = 0; i <= a_length; ++i) {
    score_table[i * row_stride] = 0;
  }

  for (size_t j = 0; j <= b_length; ++j) {
    score_table[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    for (size_t j = 1; j <= b_length; ++j) {
      int32_t substitution_score = (sequence_a[i - 1] == sequence_b[j - 1])
                                       ? MATCH_SCORE
                                       : MISMATCH_SCORE;
      int32_t cell_score =
          score_table[(i - 1) * row_stride + (j - 1)] + substitution_score;
      int32_t upper_score = score_table[(i - 1) * row_stride + j] - GAP_PENALTY;
      int32_t left_score = score_table[i * row_stride + (j - 1)] - GAP_PENALTY;

      if (upper_score > cell_score) {
        cell_score = upper_score;
      }

      if (left_score > cell_score) {
        cell_score = left_score;
      }

      if (cell_score < 0) {
        cell_score = 0;
      }

      score_table[i * row_stride + j] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }
  }

  return best_score;
}

/*
 * Computes the best local alignment score, choosing maximums without branches.
 * Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_branchless_maximum(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, int32_t *score_table) {
  size_t row_stride = b_length + 1;
  int32_t best_score = 0;

  for (size_t j = 0; j <= b_length; ++j) {
    score_table[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    score_table[i * row_stride] = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t equal_flag = (int32_t)(sequence_a[i - 1] == sequence_b[j - 1]);
      int32_t substitution_score = equal_flag * (2 * MATCH_SCORE) - MATCH_SCORE;
      int32_t diagonal_candidate =
          score_table[(i - 1) * row_stride + (j - 1)] + substitution_score;
      int32_t upper_candidate =
          score_table[(i - 1) * row_stride + j] - GAP_PENALTY;
      int32_t left_candidate =
          score_table[i * row_stride + (j - 1)] - GAP_PENALTY;
      int32_t first_maximum = diagonal_candidate > upper_candidate
                                  ? diagonal_candidate
                                  : upper_candidate;
      int32_t second_maximum = left_candidate > 0 ? left_candidate : 0;
      int32_t cell_score =
          first_maximum > second_maximum ? first_maximum : second_maximum;

      score_table[i * row_stride + j] = cell_score;
      best_score = cell_score > best_score ? cell_score : best_score;
    }
  }

  return best_score;
}

/*
 * Computes the best local alignment score, keeping only two rows of the table.
 * Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_two_rows(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, int32_t *previous_row, int32_t *current_row) {
  int32_t best_score = 0;

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    current_row[0] = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t substitution_score = (sequence_a[i - 1] == sequence_b[j - 1])
                                       ? MATCH_SCORE
                                       : MISMATCH_SCORE;
      int32_t cell_score = previous_row[j - 1] + substitution_score;
      int32_t upper_score = previous_row[j] - GAP_PENALTY;
      int32_t left_score = current_row[j - 1] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      current_row[j] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  return best_score;
}

/*
 * Computes the best local alignment score, keeping a single row and a saved
 * diagonal. Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_single_row(const uint8_t *sequence_a,
                                                     size_t a_length,
                                                     const uint8_t *sequence_b,
                                                     size_t b_length,
                                                     int32_t *score_row) {
  int32_t best_score = 0;

  for (size_t j = 0; j <= b_length; ++j) {
    score_row[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    int32_t diagonal_score = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t saved_upper_score = score_row[j];
      int32_t substitution_score = (sequence_a[i - 1] == sequence_b[j - 1])
                                       ? MATCH_SCORE
                                       : MISMATCH_SCORE;
      int32_t cell_score = diagonal_score + substitution_score;
      int32_t upper_score = saved_upper_score - GAP_PENALTY;
      int32_t left_score = score_row[j - 1] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      score_row[j] = cell_score;
      diagonal_score = saved_upper_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }
  }

  return best_score;
}

/*
 * Computes the best local alignment score, filling the table one column at a
 * time. Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_column_major_outer_loop(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, int32_t *score_table) {
  size_t row_stride = b_length + 1;
  int32_t best_score = 0;

  for (size_t i = 0; i <= a_length; ++i) {
    score_table[i * row_stride] = 0;
  }

  for (size_t j = 0; j <= b_length; ++j) {
    score_table[j] = 0;
  }

  for (size_t j = 1; j <= b_length; ++j) {
    for (size_t i = 1; i <= a_length; ++i) {
      int32_t substitution_score = (sequence_a[i - 1] == sequence_b[j - 1])
                                       ? MATCH_SCORE
                                       : MISMATCH_SCORE;
      int32_t cell_score =
          score_table[(i - 1) * row_stride + (j - 1)] + substitution_score;
      int32_t upper_score = score_table[(i - 1) * row_stride + j] - GAP_PENALTY;
      int32_t left_score = score_table[i * row_stride + (j - 1)] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      score_table[i * row_stride + j] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }
  }

  return best_score;
}

/*
 * Computes the best local alignment score, reading each row through a moving
 * pointer. Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_pointer_walk(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, int32_t *score_table) {
  size_t row_stride = b_length + 1;
  int32_t best_score = 0;

  for (size_t j = 0; j <= b_length; ++j) {
    score_table[j] = 0;
  }

  int32_t *previous_row = score_table;
  int32_t *current_row = score_table + row_stride;

  for (size_t i = 1; i <= a_length; ++i) {
    uint8_t a_symbol = sequence_a[i - 1];

    current_row[0] = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t cell_score =
          previous_row[j - 1] +
          (a_symbol == sequence_b[j - 1] ? MATCH_SCORE : MISMATCH_SCORE);
      int32_t upper_score = previous_row[j] - GAP_PENALTY;
      int32_t left_score = current_row[j - 1] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      current_row[j] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }

    previous_row = current_row;
    current_row += row_stride;
  }

  return best_score;
}

/*
 * Computes the best local alignment score using a substitution matrix and a
 * linear gap penalty. Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_substitution_matrix(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, const int32_t *substitution_matrix, size_t alphabet_size,
    int32_t gap_penalty, int32_t *score_table) {
  size_t row_stride = b_length + 1;
  int32_t best_score = 0;

  for (size_t j = 0; j <= b_length; ++j) {
    score_table[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    const int32_t *substitution_row =
        substitution_matrix + (size_t)sequence_a[i - 1] * alphabet_size;

    score_table[i * row_stride] = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t cell_score = score_table[(i - 1) * row_stride + (j - 1)] +
                           substitution_row[sequence_b[j - 1]];
      int32_t upper_score = score_table[(i - 1) * row_stride + j] - gap_penalty;
      int32_t left_score = score_table[i * row_stride + (j - 1)] - gap_penalty;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      score_table[i * row_stride + j] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }
  }

  return best_score;
}

/*
 * Computes the best local alignment score with affine gap penalties (Gotoh's
 * method). Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_affine_gotoh(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, SmithWatermanParams params, int32_t *best_row,
    int32_t *horizontal_gap_row, int32_t *vertical_gap_row) {
  int32_t best_score = 0;

  for (size_t j = 0; j <= b_length; ++j) {
    best_row[j] = 0;
    horizontal_gap_row[j] = 0;
    vertical_gap_row[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    int32_t diagonal_score = 0;

    horizontal_gap_row[0] = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t upper_best_score = best_row[j];
      int32_t vertical_open_score = upper_best_score - params.gap_open;
      int32_t vertical_extend_score = vertical_gap_row[j] - params.gap_extend;

      vertical_gap_row[j] = vertical_open_score > vertical_extend_score
                                ? vertical_open_score
                                : vertical_extend_score;

      int32_t horizontal_open_score = best_row[j - 1] - params.gap_open;
      int32_t horizontal_extend_score =
          horizontal_gap_row[j - 1] - params.gap_extend;

      horizontal_gap_row[j] = horizontal_open_score > horizontal_extend_score
                                  ? horizontal_open_score
                                  : horizontal_extend_score;

      int32_t substitution_score = sequence_a[i - 1] == sequence_b[j - 1]
                                       ? params.match
                                       : params.mismatch;
      int32_t cell_score = diagonal_score + substitution_score;

      cell_score =
          vertical_gap_row[j] > cell_score ? vertical_gap_row[j] : cell_score;
      cell_score = horizontal_gap_row[j] > cell_score ? horizontal_gap_row[j]
                                                      : cell_score;
      best_row[j] = cell_score > 0 ? cell_score : 0;
      diagonal_score = upper_best_score;

      if (best_row[j] > best_score) {
        best_score = best_row[j];
      }
    }
  }

  return best_score;
}

/*
 * Computes the best local alignment score, only filling cells within a band
 * around the diagonal. Returns the highest cell score inside the band.
 */
int32_t compute_smith_waterman_score_with_banded_window(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, size_t band_width, int32_t *score_table) {
  size_t row_stride = b_length + 1;
  int32_t best_score = 0;

  for (size_t k = 0; k < (a_length + 1) * row_stride; ++k) {
    score_table[k] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    size_t low_column = i > band_width ? i - band_width : 1;
    size_t high_column = i + band_width < b_length ? i + band_width : b_length;

    for (size_t j = low_column; j <= high_column; ++j) {
      int32_t substitution_score = (sequence_a[i - 1] == sequence_b[j - 1])
                                       ? MATCH_SCORE
                                       : MISMATCH_SCORE;
      int32_t cell_score =
          score_table[(i - 1) * row_stride + (j - 1)] + substitution_score;
      int32_t upper_score = score_table[(i - 1) * row_stride + j] - GAP_PENALTY;
      int32_t left_score = score_table[i * row_stride + (j - 1)] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      score_table[i * row_stride + j] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }
  }

  return best_score;
}

/*
 * Finds the cell with the highest local alignment score and its position.
 * Returns the best hit, with score 0 if no cell scores above 0.
 */
SmithWatermanHit locate_smith_waterman_best_hit(const uint8_t *sequence_a,
                                                size_t a_length,
                                                const uint8_t *sequence_b,
                                                size_t b_length,
                                                int32_t *score_table) {
  size_t row_stride = b_length + 1;
  SmithWatermanHit best_hit = {0, 0, 0};

  for (size_t j = 0; j <= b_length; ++j) {
    score_table[j] = 0;
  }

  for (size_t i = 1; i <= a_length; ++i) {
    score_table[i * row_stride] = 0;

    for (size_t j = 1; j <= b_length; ++j) {
      int32_t cell_score =
          score_table[(i - 1) * row_stride + (j - 1)] +
          (sequence_a[i - 1] == sequence_b[j - 1] ? MATCH_SCORE
                                                  : MISMATCH_SCORE);
      int32_t upper_score = score_table[(i - 1) * row_stride + j] - GAP_PENALTY;
      int32_t left_score = score_table[i * row_stride + (j - 1)] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      score_table[i * row_stride + j] = cell_score;

      if (cell_score > best_hit.score) {
        best_hit.score = cell_score;
        best_hit.end_a_index = i;
        best_hit.end_b_index = j;
      }
    }
  }

  return best_hit;
}

/*
 * Walks back from a cell through the score table and counts the steps.
 * Returns the number of steps taken until a zero score or the table edge.
 */
size_t measure_smith_waterman_traceback_length(const int32_t *score_table,
                                               const uint8_t *sequence_a,
                                               const uint8_t *sequence_b,
                                               size_t row_stride,
                                               size_t end_a_index,
                                               size_t end_b_index) {
  size_t a_index = end_a_index;
  size_t b_index = end_b_index;
  size_t step_count = 0;

  while (a_index > 0 && b_index > 0 &&
         score_table[a_index * row_stride + b_index] > 0) {
    int32_t current_score = score_table[a_index * row_stride + b_index];
    int32_t substitution_score =
        (sequence_a[a_index - 1] == sequence_b[b_index - 1]) ? MATCH_SCORE
                                                             : MISMATCH_SCORE;

    if (current_score ==
        score_table[(a_index - 1) * row_stride + (b_index - 1)] +
            substitution_score) {
      --a_index;
      --b_index;
    } else if (current_score ==
               score_table[(a_index - 1) * row_stride + b_index] -
                   GAP_PENALTY) {
      --a_index;
    } else {
      --b_index;
    }

    ++step_count;
  }

  return step_count;
}

/*
 * Computes the best local alignment score by sweeping anti-diagonals, using
 * three rotating buffers. Returns the highest cell score.
 */
int32_t compute_smith_waterman_score_with_antidiagonals(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, int32_t *older_antidiagonal,
    int32_t *previous_antidiagonal, int32_t *current_antidiagonal) {
  int32_t best_score = 0;

  for (size_t k = 0; k <= a_length; ++k) {
    older_antidiagonal[k] = 0;
    previous_antidiagonal[k] = 0;
    current_antidiagonal[k] = 0;
  }

  for (size_t antidiagonal_index = 2; antidiagonal_index <= a_length + b_length;
       ++antidiagonal_index) {
    size_t low_a_index =
        antidiagonal_index > b_length ? antidiagonal_index - b_length : 1;
    size_t high_a_index =
        antidiagonal_index - 1 < a_length ? antidiagonal_index - 1 : a_length;

    for (size_t i = low_a_index; i <= high_a_index; ++i) {
      size_t j = antidiagonal_index - i;
      int32_t substitution_score = (sequence_a[i - 1] == sequence_b[j - 1])
                                       ? MATCH_SCORE
                                       : MISMATCH_SCORE;
      int32_t cell_score = older_antidiagonal[i - 1] + substitution_score;
      int32_t upper_score = previous_antidiagonal[i - 1] - GAP_PENALTY;
      int32_t left_score = previous_antidiagonal[i] - GAP_PENALTY;

      cell_score = upper_score > cell_score ? upper_score : cell_score;
      cell_score = left_score > cell_score ? left_score : cell_score;
      cell_score = cell_score > 0 ? cell_score : 0;
      current_antidiagonal[i] = cell_score;

      if (cell_score > best_score) {
        best_score = cell_score;
      }
    }

    int32_t *swapped_antidiagonal = older_antidiagonal;

    older_antidiagonal = previous_antidiagonal;
    previous_antidiagonal = current_antidiagonal;
    current_antidiagonal = swapped_antidiagonal;
  }

  return best_score;
}

int main(int argc, char **argv) {
  uint8_t sequence_a[SEQUENCE_LENGTH];
  uint8_t sequence_b[SEQUENCE_LENGTH];
  int32_t substitution_matrix[ALPHABET_SIZE * ALPHABET_SIZE];
  int32_t score_table[TABLE_STRIDE * TABLE_STRIDE];
  int32_t first_row[TABLE_STRIDE];
  int32_t second_row[TABLE_STRIDE];
  int32_t third_row[TABLE_STRIDE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SEQUENCE_LENGTH; ++i) {
    sequence_a[i] =
        (uint8_t)((seed + (uint32_t)i * SEQUENCE_A_STRIDE) & SYMBOL_MASK);
    sequence_b[i] =
        (uint8_t)((seed * SEQUENCE_B_MULTIPLIER +
                   (uint32_t)i * SEQUENCE_B_STRIDE + SEQUENCE_B_OFFSET) &
                  SYMBOL_MASK);
  }

  for (size_t row_index = 0; row_index < ALPHABET_SIZE; ++row_index) {
    for (size_t column_index = 0; column_index < ALPHABET_SIZE;
         ++column_index) {
      substitution_matrix[row_index * ALPHABET_SIZE + column_index] =
          (row_index == column_index) ? SUBSTITUTION_MATCH_SCORE
                                      : SUBSTITUTION_MISMATCH_SCORE;
    }
  }

  SmithWatermanParams params = {MATCH_SCORE, MISMATCH_SCORE,
                                AFFINE_GAP_OPEN_PENALTY,
                                AFFINE_GAP_EXTEND_PENALTY};
  int32_t total_score = compute_smith_waterman_score_with_full_table(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, score_table);

  total_score += compute_smith_waterman_score_with_branchless_maximum(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, score_table);
  total_score += compute_smith_waterman_score_with_two_rows(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, first_row,
      second_row);
  total_score += compute_smith_waterman_score_with_single_row(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, first_row);
  total_score += compute_smith_waterman_score_with_column_major_outer_loop(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, score_table);
  total_score += compute_smith_waterman_score_with_pointer_walk(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, score_table);
  total_score += compute_smith_waterman_score_with_substitution_matrix(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH,
      substitution_matrix, ALPHABET_SIZE, GAP_PENALTY, score_table);
  total_score += compute_smith_waterman_score_with_affine_gotoh(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, params,
      first_row, second_row, third_row);
  total_score += compute_smith_waterman_score_with_banded_window(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, BAND_WIDTH,
      score_table);

  SmithWatermanHit best_hit = locate_smith_waterman_best_hit(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, score_table);
  size_t traceback_length = measure_smith_waterman_traceback_length(
      score_table, sequence_a, sequence_b, TABLE_STRIDE, best_hit.end_a_index,
      best_hit.end_b_index);

  total_score +=
      best_hit.score +
      (int32_t)(best_hit.end_a_index ^ best_hit.end_b_index ^ traceback_length);
  total_score += compute_smith_waterman_score_with_antidiagonals(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, first_row,
      second_row, third_row);

  return (int)(((uint32_t)total_score + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
