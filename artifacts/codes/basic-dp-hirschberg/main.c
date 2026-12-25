// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define SEQUENCE_LENGTH 16
#define ROW_CAPACITY 25
#define STACK_CAPACITY 64
#define HASH_MULTIPLIER 31u
#define SPAN_HASH_MULTIPLIER 33u
#define COMBINE_HASH_MULTIPLIER 131u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t match_score;
  int32_t mismatch_score;
  int32_t gap_score;
} AlignmentCost;

typedef struct {
  size_t length;
  int32_t score;
  uint32_t hash_value;
} AlignmentResult;

typedef struct {
  size_t a_offset;
  size_t a_length;
  size_t b_offset;
  size_t b_length;
} AlignmentSpan;

/*
 * Fills output_row with the last row of the alignment scores, scanning the
 * first sequence forward. Writes the scores to output_row and leaves no return
 * value.
 */
void compute_needleman_wunsch_row_forward(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length, AlignmentCost cost,
    int32_t *output_row, int32_t *previous_row) {
  for (size_t j = 0; j <= second_length; ++j) {
    previous_row[j] = (int32_t)j * cost.gap_score;
  }

  for (size_t i = 1; i <= first_length; ++i) {
    output_row[0] = (int32_t)i * cost.gap_score;

    for (size_t j = 1; j <= second_length; ++j) {
      int32_t substitution_score =
          (first_sequence[i - 1] == second_sequence[j - 1])
              ? cost.match_score
              : cost.mismatch_score;
      int32_t best_score = previous_row[j - 1] + substitution_score;
      int32_t up_score = previous_row[j] + cost.gap_score;
      int32_t left_score = output_row[j - 1] + cost.gap_score;

      if (up_score > best_score) {
        best_score = up_score;
      }

      if (left_score > best_score) {
        best_score = left_score;
      }

      output_row[j] = best_score;
    }

    for (size_t j = 0; j <= second_length; ++j) {
      previous_row[j] = output_row[j];
    }
  }

  if (first_length == 0) {
    for (size_t j = 0; j <= second_length; ++j) {
      output_row[j] = previous_row[j];
    }
  }
}

/*
 * Fills output_row with the last row of the alignment scores, scanning the
 * first sequence backward. Writes the scores to output_row and leaves no return
 * value.
 */
void compute_needleman_wunsch_row_reverse(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length, AlignmentCost cost,
    int32_t *output_row, int32_t *previous_row) {
  for (size_t j = 0; j <= second_length; ++j) {
    previous_row[j] = (int32_t)j * cost.gap_score;
  }

  for (size_t i = 1; i <= first_length; ++i) {
    uint8_t first_character = first_sequence[first_length - i];

    output_row[0] = (int32_t)i * cost.gap_score;

    for (size_t j = 1; j <= second_length; ++j) {
      int32_t substitution_score =
          (first_character == second_sequence[second_length - j])
              ? cost.match_score
              : cost.mismatch_score;
      int32_t best_score = previous_row[j - 1] + substitution_score;
      int32_t up_score = previous_row[j] + cost.gap_score;
      int32_t left_score = output_row[j - 1] + cost.gap_score;

      if (up_score > best_score) {
        best_score = up_score;
      }

      if (left_score > best_score) {
        best_score = left_score;
      }

      output_row[j] = best_score;
    }

    for (size_t j = 0; j <= second_length; ++j) {
      previous_row[j] = output_row[j];
    }
  }

  if (first_length == 0) {
    for (size_t j = 0; j <= second_length; ++j) {
      output_row[j] = previous_row[j];
    }
  }
}

/*
 * Computes the alignment score row using one buffer, keeping the diagonal score
 * in a local variable. Returns the last score in the row.
 */
int32_t compute_needleman_wunsch_single_buffer(const uint8_t *first_sequence,
                                               size_t first_length,
                                               const uint8_t *second_sequence,
                                               size_t second_length,
                                               AlignmentCost cost,
                                               int32_t *row) {
  for (size_t j = 0; j <= second_length; ++j) {
    row[j] = (int32_t)j * cost.gap_score;
  }

  for (size_t i = 1; i <= first_length; ++i) {
    int32_t diagonal_score = row[0];

    row[0] = (int32_t)i * cost.gap_score;

    for (size_t j = 1; j <= second_length; ++j) {
      int32_t saved_score = row[j];
      int32_t substitution_score =
          (first_sequence[i - 1] == second_sequence[j - 1])
              ? cost.match_score
              : cost.mismatch_score;
      int32_t best_score = diagonal_score + substitution_score;
      int32_t up_score = saved_score + cost.gap_score;
      int32_t left_score = row[j - 1] + cost.gap_score;

      best_score = up_score > best_score ? up_score : best_score;
      best_score = left_score > best_score ? left_score : best_score;
      row[j] = best_score;
      diagonal_score = saved_score;
    }
  }

  return row[second_length];
}

/*
 * Computes the alignment score row with two pointers that swap after each row.
 * Returns the last score in the final row.
 */
int32_t compute_needleman_wunsch_pointer_walk(
    const uint8_t *first_sequence, size_t first_length,
    const uint8_t *second_sequence, size_t second_length, AlignmentCost cost,
    int32_t *output_row, int32_t *previous_row) {
  for (size_t j = 0; j <= second_length; ++j) {
    previous_row[j] = (int32_t)j * cost.gap_score;
  }

  int32_t *previous_pointer = previous_row;
  int32_t *current_pointer = output_row;

  for (size_t i = 1; i <= first_length; ++i) {
    uint8_t first_character = first_sequence[i - 1];

    *current_pointer = (int32_t)i * cost.gap_score;

    for (size_t j = 1; j <= second_length; ++j) {
      int32_t best_score =
          previous_pointer[j - 1] + (first_character == second_sequence[j - 1]
                                         ? cost.match_score
                                         : cost.mismatch_score);
      int32_t up_score = previous_pointer[j] + cost.gap_score;
      int32_t left_score = current_pointer[j - 1] + cost.gap_score;

      best_score = up_score > best_score ? up_score : best_score;
      best_score = left_score > best_score ? left_score : best_score;
      current_pointer[j] = best_score;
    }

    int32_t *swapped_pointer = previous_pointer;

    previous_pointer = current_pointer;
    current_pointer = swapped_pointer;
  }

  return previous_pointer[second_length];
}

/*
 * Computes the alignment score row with branchless maximum selection in one
 * buffer. Returns the last score in the row.
 */
int32_t compute_needleman_wunsch_branchless(const uint8_t *first_sequence,
                                            size_t first_length,
                                            const uint8_t *second_sequence,
                                            size_t second_length,
                                            AlignmentCost cost, int32_t *row) {
  int32_t match_mismatch_difference = cost.match_score - cost.mismatch_score;

  for (size_t j = 0; j <= second_length; ++j) {
    row[j] = (int32_t)j * cost.gap_score;
  }

  for (size_t i = 1; i <= first_length; ++i) {
    int32_t diagonal_score = row[0];

    row[0] = (int32_t)i * cost.gap_score;

    for (size_t j = 1; j <= second_length; ++j) {
      int32_t saved_score = row[j];
      int32_t equal_flag =
          (int32_t)(first_sequence[i - 1] == second_sequence[j - 1]);
      int32_t diagonal_candidate = diagonal_score + cost.mismatch_score +
                                   equal_flag * match_mismatch_difference;
      int32_t up_candidate = saved_score + cost.gap_score;
      int32_t left_candidate = row[j - 1] + cost.gap_score;
      int32_t max_of_diagonal_up =
          diagonal_candidate > up_candidate ? diagonal_candidate : up_candidate;

      row[j] = max_of_diagonal_up > left_candidate ? max_of_diagonal_up
                                                   : left_candidate;
      diagonal_score = saved_score;
    }
  }

  return row[second_length];
}

/*
 * Finds the column where the forward and reverse score rows add up to the
 * largest total. Returns that column index.
 */
size_t find_split_index_linear(const int32_t *left_scores,
                               const int32_t *right_scores,
                               size_t second_length) {
  size_t best_split_index = 0;
  int32_t best_sum = left_scores[0] + right_scores[second_length];

  for (size_t j = 1; j <= second_length; ++j) {
    int32_t sum = left_scores[j] + right_scores[second_length - j];

    if (sum > best_sum) {
      best_sum = sum;
      best_split_index = j;
    }
  }

  return best_split_index;
}

/*
 * Finds the column where the forward and reverse score rows add up to the
 * largest total, two columns at a time. Returns that column index.
 */
size_t find_split_index_unrolled(const int32_t *left_scores,
                                 const int32_t *right_scores,
                                 size_t second_length) {
  size_t best_split_index = 0;
  int32_t best_sum = left_scores[0] + right_scores[second_length];
  size_t j = 1;

  for (; j + 1 <= second_length; j += 2) {
    int32_t first_candidate_sum =
        left_scores[j] + right_scores[second_length - j];
    int32_t second_candidate_sum =
        left_scores[j + 1] + right_scores[second_length - j - 1];

    if (first_candidate_sum > best_sum) {
      best_sum = first_candidate_sum;
      best_split_index = j;
    }

    if (second_candidate_sum > best_sum) {
      best_sum = second_candidate_sum;
      best_split_index = j + 1;
    }
  }

  if (j <= second_length &&
      left_scores[j] + right_scores[second_length - j] > best_sum) {
    best_split_index = j;
  }

  return best_split_index;
}

/*
 * Aligns one character against the second sequence, adding the score and hash
 * to the accumulators. Returns the number of characters consumed from the
 * second sequence.
 */
size_t align_single_character_to_row(uint8_t character,
                                     const uint8_t *second_sequence,
                                     size_t second_length, AlignmentCost cost,
                                     int32_t *score_accumulator,
                                     uint32_t *hash_accumulator) {
  size_t match_position = second_length;
  int32_t best_substitution_score = cost.mismatch_score;

  for (size_t j = 0; j < second_length; ++j) {
    int32_t substitution_score = (character == second_sequence[j])
                                     ? cost.match_score
                                     : cost.mismatch_score;

    if (match_position == second_length ||
        substitution_score > best_substitution_score) {
      best_substitution_score = substitution_score;
      match_position = j;
    }
  }

  if (second_length == 0) {
    *score_accumulator += cost.gap_score;
    *hash_accumulator = *hash_accumulator * HASH_MULTIPLIER + 1u;
    return 1;
  }

  int32_t align_score =
      best_substitution_score + (int32_t)(second_length - 1) * cost.gap_score;
  int32_t gap_score = (int32_t)(second_length + 1) * cost.gap_score;

  if (align_score >= gap_score) {
    *score_accumulator += align_score;
    *hash_accumulator =
        *hash_accumulator * HASH_MULTIPLIER + (uint32_t)(match_position + 2u);
    return second_length;
  }

  *score_accumulator += gap_score;
  *hash_accumulator = *hash_accumulator * HASH_MULTIPLIER + 3u;
  return second_length + 1;
}

/*
 * Aligns the two sequences by splitting them recursively, adding the score and
 * hash to the accumulators. Returns the total number of characters consumed
 * from the second sequence.
 */
size_t align_recursive_score(const uint8_t *first_sequence, size_t first_length,
                             const uint8_t *second_sequence,
                             size_t second_length, AlignmentCost cost,
                             int32_t *score_accumulator,
                             uint32_t *hash_accumulator) {
  if (first_length == 0) {
    *score_accumulator += (int32_t)second_length * cost.gap_score;
    *hash_accumulator =
        *hash_accumulator * SPAN_HASH_MULTIPLIER + (uint32_t)second_length;
    return second_length;
  }

  if (first_length == 1) {
    return align_single_character_to_row(first_sequence[0], second_sequence,
                                         second_length, cost, score_accumulator,
                                         hash_accumulator);
  }

  size_t middle = first_length / 2;
  int32_t left_scores[ROW_CAPACITY];
  int32_t right_scores[ROW_CAPACITY];
  int32_t temporary_row[ROW_CAPACITY];

  compute_needleman_wunsch_row_forward(first_sequence, middle, second_sequence,
                                       second_length, cost, left_scores,
                                       temporary_row);
  compute_needleman_wunsch_row_reverse(
      first_sequence + middle, first_length - middle, second_sequence,
      second_length, cost, right_scores, temporary_row);

  size_t split_index =
      find_split_index_linear(left_scores, right_scores, second_length);
  size_t left_length = align_recursive_score(
      first_sequence, middle, second_sequence, split_index, cost,
      score_accumulator, hash_accumulator);
  size_t right_length = align_recursive_score(
      first_sequence + middle, first_length - middle,
      second_sequence + split_index, second_length - split_index, cost,
      score_accumulator, hash_accumulator);

  return left_length + right_length;
}

/*
 * Aligns the two pointer ranges by splitting them recursively and combining the
 * results. Returns the length, score and hash of the alignment.
 */
AlignmentResult align_recursive_pointer_range(const uint8_t *first_begin,
                                              const uint8_t *first_end,
                                              const uint8_t *second_begin,
                                              const uint8_t *second_end,
                                              AlignmentCost cost) {
  size_t first_length = (size_t)(first_end - first_begin);
  size_t second_length = (size_t)(second_end - second_begin);
  AlignmentResult result = {0, 0, 7u};

  if (first_length == 0) {
    result.length = second_length;
    result.score = (int32_t)second_length * cost.gap_score;
    result.hash_value = (uint32_t)second_length + 11u;
    return result;
  }

  if (first_length == 1) {
    result.length =
        align_single_character_to_row(*first_begin, second_begin, second_length,
                                      cost, &result.score, &result.hash_value);
    return result;
  }

  size_t middle = first_length / 2;
  int32_t left_scores[ROW_CAPACITY];
  int32_t right_scores[ROW_CAPACITY];
  int32_t temporary_row[ROW_CAPACITY];

  compute_needleman_wunsch_row_forward(first_begin, middle, second_begin,
                                       second_length, cost, left_scores,
                                       temporary_row);
  compute_needleman_wunsch_row_reverse(
      first_begin + middle, first_length - middle, second_begin, second_length,
      cost, right_scores, temporary_row);

  size_t split_index =
      find_split_index_unrolled(left_scores, right_scores, second_length);
  AlignmentResult left_result = align_recursive_pointer_range(
      first_begin, first_begin + middle, second_begin,
      second_begin + split_index, cost);
  AlignmentResult right_result = align_recursive_pointer_range(
      first_begin + middle, first_end, second_begin + split_index, second_end,
      cost);

  result.length = left_result.length + right_result.length;
  result.score = left_result.score + right_result.score;
  result.hash_value = left_result.hash_value * COMBINE_HASH_MULTIPLIER ^
                      right_result.hash_value;
  return result;
}

/*
 * Aligns the two sequences with an explicit stack of spans instead of
 * recursion. Returns the length, score and hash of the alignment.
 */
AlignmentResult align_with_explicit_stack(const uint8_t *first_sequence,
                                          size_t first_length,
                                          const uint8_t *second_sequence,
                                          size_t second_length,
                                          AlignmentCost cost) {
  AlignmentSpan span_stack[STACK_CAPACITY];
  size_t stack_depth = 0;

  span_stack[stack_depth++] =
      (AlignmentSpan){0, first_length, 0, second_length};

  AlignmentResult result = {0, 0, 17u};
  int32_t left_scores[ROW_CAPACITY];
  int32_t right_scores[ROW_CAPACITY];
  int32_t temporary_row[ROW_CAPACITY];

  while (stack_depth > 0) {
    AlignmentSpan current_span = span_stack[--stack_depth];

    if (current_span.a_length == 0) {
      result.length += current_span.b_length;
      result.score += (int32_t)current_span.b_length * cost.gap_score;
      result.hash_value = result.hash_value * SPAN_HASH_MULTIPLIER +
                          (uint32_t)current_span.b_length;
    } else if (current_span.a_length == 1) {
      result.length += align_single_character_to_row(
          first_sequence[current_span.a_offset],
          second_sequence + current_span.b_offset, current_span.b_length, cost,
          &result.score, &result.hash_value);
    } else {
      size_t middle = current_span.a_length / 2;

      compute_needleman_wunsch_row_forward(
          first_sequence + current_span.a_offset, middle,
          second_sequence + current_span.b_offset, current_span.b_length, cost,
          left_scores, temporary_row);
      compute_needleman_wunsch_row_reverse(
          first_sequence + current_span.a_offset + middle,
          current_span.a_length - middle,
          second_sequence + current_span.b_offset, current_span.b_length, cost,
          right_scores, temporary_row);

      size_t split_index = find_split_index_linear(left_scores, right_scores,
                                                   current_span.b_length);

      span_stack[stack_depth++] = (AlignmentSpan){
          current_span.a_offset + middle, current_span.a_length - middle,
          current_span.b_offset + split_index,
          current_span.b_length - split_index};
      span_stack[stack_depth++] = (AlignmentSpan){
          current_span.a_offset, middle, current_span.b_offset, split_index};
    }
  }

  return result;
}

/*
 * Computes the length of the longest common subsequence with one row of scores.
 * Returns the last score in the row.
 */
int32_t compute_longest_common_subsequence_score(const uint8_t *first_sequence,
                                                 size_t first_length,
                                                 const uint8_t *second_sequence,
                                                 size_t second_length,
                                                 int32_t *row) {
  for (size_t j = 0; j <= second_length; ++j) {
    row[j] = 0;
  }

  for (size_t i = 1; i <= first_length; ++i) {
    int32_t diagonal_score = 0;

    for (size_t j = 1; j <= second_length; ++j) {
      int32_t saved_score = row[j];
      int32_t value =
          (first_sequence[i - 1] == second_sequence[j - 1])
              ? (diagonal_score + 1)
              : (saved_score > row[j - 1] ? saved_score : row[j - 1]);

      row[j] = value;
      diagonal_score = saved_score;
    }
  }

  return row[second_length];
}

/*
 * Runs every Hirschberg alignment variant on the same generated sequences.
 * Returns an exit code derived from the scores, hashes and lengths.
 */
int main(int argc, char **argv) {
  uint8_t first_sequence[SEQUENCE_LENGTH];
  uint8_t second_sequence[SEQUENCE_LENGTH];
  int32_t scratch_row_zero[ROW_CAPACITY];
  int32_t scratch_row_one[ROW_CAPACITY];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SEQUENCE_LENGTH; ++i) {
    first_sequence[i] = (uint8_t)((seed + (uint32_t)i * 7u) & 0x3u);
    second_sequence[i] = (uint8_t)((seed * 3u + (uint32_t)i * 3u + 2u) & 0x3u);
  }

  AlignmentCost cost = {2, -1, -2};
  int32_t score_accumulator = 0;
  uint32_t hash_accumulator = 5u;
  size_t recursive_length = align_recursive_score(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH, cost,
      &score_accumulator, &hash_accumulator);
  AlignmentResult pointer_alignment = align_recursive_pointer_range(
      first_sequence, first_sequence + SEQUENCE_LENGTH, second_sequence,
      second_sequence + SEQUENCE_LENGTH, cost);
  AlignmentResult stack_alignment = align_with_explicit_stack(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH, cost);
  int32_t single_buffer_score = compute_needleman_wunsch_single_buffer(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH, cost,
      scratch_row_zero);
  int32_t pointer_walk_score = compute_needleman_wunsch_pointer_walk(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH, cost,
      scratch_row_zero, scratch_row_one);
  int32_t branchless_score = compute_needleman_wunsch_branchless(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH, cost,
      scratch_row_zero);
  int32_t lcs_score = compute_longest_common_subsequence_score(
      first_sequence, SEQUENCE_LENGTH, second_sequence, SEQUENCE_LENGTH,
      scratch_row_zero);
  uint32_t checksum =
      (uint32_t)score_accumulator ^ hash_accumulator ^
      (uint32_t)recursive_length ^ (uint32_t)pointer_alignment.score ^
      pointer_alignment.hash_value ^ (uint32_t)pointer_alignment.length ^
      (uint32_t)stack_alignment.score ^ stack_alignment.hash_value ^
      (uint32_t)stack_alignment.length ^
      (uint32_t)(single_buffer_score + pointer_walk_score + branchless_score +
                 lcs_score);

  return (int)((checksum + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
