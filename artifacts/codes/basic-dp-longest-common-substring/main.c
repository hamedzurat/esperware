// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define MAX_STRING_LENGTH 48u
#define MAX_ROW_LENGTH (MAX_STRING_LENGTH + 1u)
#define END_HASH_MULTIPLIER 31u
#define HASH_BASE 131u
#define ALPHABET_MASK 0x3u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define SEED_ARGC_MULTIPLIER 43u
#define TEST_STRING_LENGTH 40u
#define TEST_MAX_MISMATCHES 1u
#define EXIT_CODE_MASK 0x7fu

/*
 * Finds the longest common substring with a full two-dimensional table indexed
 * by row and column. Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_two_dimensional_table_index(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length) {
  uint32_t common_lengths[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;
  uint32_t best_length = 0u;

  for (size_t j = 0; j <= b_length; ++j) {
    common_lengths[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    common_lengths[(i + 1u) * row_stride] = 0u;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      if (a_char == b_string[j]) {
        uint32_t match_length = common_lengths[i * row_stride + j] + 1u;
        common_lengths[(i + 1u) * row_stride + j + 1u] = match_length;

        if (match_length > best_length) {
          best_length = match_length;
        }
      } else {
        common_lengths[(i + 1u) * row_stride + j + 1u] = 0u;
      }
    }
  }

  return best_length;
}

/*
 * Finds the longest common substring with a two-dimensional table, walking each
 * row through pointers. Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_two_dimensional_table_pointer(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length) {
  uint32_t common_lengths[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;
  uint32_t best_length = 0u;

  for (size_t j = 0; j <= b_length; ++j) {
    common_lengths[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    const uint32_t *previous_pointer = common_lengths + i * row_stride;
    uint32_t *current_pointer = common_lengths + (i + 1u) * row_stride;
    *current_pointer++ = 0u;
    uint8_t a_char = a_string[i];
    const uint8_t *b_pointer = b_string;

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t match_length =
          (a_char == *b_pointer++) ? (*previous_pointer + 1u) : 0u;
      *current_pointer++ = match_length;
      ++previous_pointer;

      if (match_length > best_length) {
        best_length = match_length;
      }
    }
  }

  return best_length;
}

/*
 * Finds the longest common substring with two rows that swap roles after each
 * character of the first string. Returns the length of the longest common
 * substring.
 */
uint32_t longest_common_substring_two_row_rolling(const uint8_t *a_string,
                                                  size_t a_length,
                                                  const uint8_t *b_string,
                                                  size_t b_length) {
  uint32_t first_row_buffer[MAX_ROW_LENGTH];
  uint32_t second_row_buffer[MAX_ROW_LENGTH];
  uint32_t *previous_row = first_row_buffer;
  uint32_t *current_row = second_row_buffer;
  uint32_t best_length = 0u;

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    current_row[0] = 0u;
    uint8_t a_char = a_string[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t match_length =
          (a_char == b_string[j]) ? (previous_row[j] + 1u) : 0u;
      current_row[j + 1u] = match_length;

      if (match_length > best_length) {
        best_length = match_length;
      }
    }

    uint32_t *swapped_row = previous_row;
    previous_row = current_row;
    current_row = swapped_row;
  }

  return best_length;
}

/*
 * Finds the longest common substring with one row, filled from right to left so
 * each cell keeps its old value. Returns the length of the longest common
 * substring.
 */
uint32_t longest_common_substring_single_row_reverse(const uint8_t *a_string,
                                                     size_t a_length,
                                                     const uint8_t *b_string,
                                                     size_t b_length) {
  uint32_t common_lengths[MAX_ROW_LENGTH];
  uint32_t best_length = 0u;

  for (size_t j = 0; j <= b_length; ++j) {
    common_lengths[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint8_t a_char = a_string[i];

    for (size_t j = b_length; j > 0u; --j) {
      if (a_char == b_string[j - 1u]) {
        uint32_t match_length = common_lengths[j - 1u] + 1u;
        common_lengths[j] = match_length;

        if (match_length > best_length) {
          best_length = match_length;
        }
      } else {
        common_lengths[j] = 0u;
      }
    }
  }

  return best_length;
}

/*
 * Finds the longest common substring with one row, updating the best length
 * without a branch. Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_branchless_update(const uint8_t *a_string,
                                                    size_t a_length,
                                                    const uint8_t *b_string,
                                                    size_t b_length) {
  uint32_t common_lengths[MAX_ROW_LENGTH];
  uint32_t best_length = 0u;

  for (size_t j = 0; j <= b_length; ++j) {
    common_lengths[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint8_t a_char = a_string[i];

    for (size_t j = b_length; j > 0u; --j) {
      uint32_t is_equal = (uint32_t)(a_char == b_string[j - 1u]);
      uint32_t match_length = is_equal * (common_lengths[j - 1u] + 1u);
      common_lengths[j] = match_length;
      uint32_t is_greater = (uint32_t)(match_length > best_length);
      best_length += is_greater * (match_length - best_length);
    }
  }

  return best_length;
}

/*
 * Finds the longest common substring by scanning every diagonal of aligned
 * positions. Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_diagonal_scan(const uint8_t *a_string,
                                                size_t a_length,
                                                const uint8_t *b_string,
                                                size_t b_length) {
  uint32_t best_length = 0u;

  for (size_t start_index_a = 0; start_index_a < a_length; ++start_index_a) {
    uint32_t run_length = 0u;
    size_t j = 0u;

    for (size_t i = start_index_a; i < a_length && j < b_length; ++i, ++j) {
      run_length = (a_string[i] == b_string[j]) ? (run_length + 1u) : 0u;

      if (run_length > best_length) {
        best_length = run_length;
      }
    }
  }

  for (size_t start_index_b = 1u; start_index_b < b_length; ++start_index_b) {
    uint32_t run_length = 0u;
    size_t j = start_index_b;

    for (size_t i = 0; i < a_length && j < b_length; ++i, ++j) {
      run_length = (a_string[i] == b_string[j]) ? (run_length + 1u) : 0u;

      if (run_length > best_length) {
        best_length = run_length;
      }
    }
  }

  return best_length;
}

/*
 * Finds the longest common substring with one column per character of the
 * second string. Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_column_major_outer(const uint8_t *a_string,
                                                     size_t a_length,
                                                     const uint8_t *b_string,
                                                     size_t b_length) {
  uint32_t column_lengths[MAX_ROW_LENGTH];
  uint32_t best_length = 0u;

  for (size_t i = 0; i <= a_length; ++i) {
    column_lengths[i] = 0u;
  }

  for (size_t j = 0; j < b_length; ++j) {
    uint8_t b_char = b_string[j];

    for (size_t i = a_length; i > 0u; --i) {
      uint32_t match_length =
          (a_string[i - 1u] == b_char) ? (column_lengths[i - 1u] + 1u) : 0u;
      column_lengths[i] = match_length;

      if (match_length > best_length) {
        best_length = match_length;
      }
    }
  }

  return best_length;
}

/*
 * Finds the longest common substring and hashes the characters of its first
 * occurrence in a_string. Returns the hash of the longest common substring.
 */
uint32_t longest_common_substring_reconstruct_end_hash(const uint8_t *a_string,
                                                       size_t a_length,
                                                       const uint8_t *b_string,
                                                       size_t b_length) {
  uint32_t common_lengths[MAX_ROW_LENGTH];
  uint32_t best_length = 0u;
  size_t best_end_index = 0u;

  for (size_t j = 0; j <= b_length; ++j) {
    common_lengths[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint8_t a_char = a_string[i];

    for (size_t j = b_length; j > 0u; --j) {
      uint32_t match_length =
          (a_char == b_string[j - 1u]) ? (common_lengths[j - 1u] + 1u) : 0u;
      common_lengths[j] = match_length;

      if (match_length > best_length) {
        best_length = match_length;
        best_end_index = i + 1u;
      }
    }
  }

  uint32_t hash = best_length;

  for (size_t k = best_end_index - best_length; k < best_end_index; ++k) {
    hash = hash * END_HASH_MULTIPLIER + a_string[k];
  }

  return hash;
}

/*
 * Finds the longest common substring that has at most max_mismatches mismatched
 * characters. Returns the length of the longest such substring.
 */
uint32_t longest_common_substring_k_mismatch_window(const uint8_t *a_string,
                                                    size_t a_length,
                                                    const uint8_t *b_string,
                                                    size_t b_length,
                                                    uint32_t max_mismatches) {
  uint32_t best_length = 0u;

  for (size_t start_index_a = 0; start_index_a < a_length; ++start_index_a) {
    size_t left_index = 0u;
    uint32_t mismatch_count = 0u;

    for (size_t right_index = 0;
         start_index_a + right_index < a_length && right_index < b_length;
         ++right_index) {
      if (a_string[start_index_a + right_index] != b_string[right_index]) {
        ++mismatch_count;
      }

      while (mismatch_count > max_mismatches) {
        if (a_string[start_index_a + left_index] != b_string[left_index]) {
          --mismatch_count;
        }

        ++left_index;
      }

      uint32_t window_length = (uint32_t)(right_index - left_index + 1u);

      if (window_length > best_length) {
        best_length = window_length;
      }
    }
  }

  for (size_t start_index_b = 1u; start_index_b < b_length; ++start_index_b) {
    size_t left_index = 0u;
    uint32_t mismatch_count = 0u;

    for (size_t right_index = 0;
         right_index < a_length && start_index_b + right_index < b_length;
         ++right_index) {
      if (a_string[right_index] != b_string[start_index_b + right_index]) {
        ++mismatch_count;
      }

      while (mismatch_count > max_mismatches) {
        if (a_string[left_index] != b_string[start_index_b + left_index]) {
          --mismatch_count;
        }

        ++left_index;
      }

      uint32_t window_length = (uint32_t)(right_index - left_index + 1u);

      if (window_length > best_length) {
        best_length = window_length;
      }
    }
  }

  return best_length;
}

/*
 * Checks with rolling hashes whether any substring of the given length appears
 * in both strings. Returns 1 if a common substring of that length exists,
 * otherwise 0.
 */
static int has_common_substring_of_length(const uint8_t *a_string,
                                          size_t a_length,
                                          const uint8_t *b_string,
                                          size_t b_length,
                                          size_t substring_length) {
  if (substring_length == 0u) {
    return 1;
  }

  if (substring_length > a_length || substring_length > b_length) {
    return 0;
  }

  const uint32_t hash_base = HASH_BASE;
  uint32_t a_hashes[MAX_ROW_LENGTH];
  uint32_t base_power = 1u;

  for (size_t i = 1u; i < substring_length; ++i) {
    base_power *= hash_base;
  }

  uint32_t hash = 0u;

  for (size_t i = 0; i < substring_length; ++i) {
    hash = hash * hash_base + a_string[i];
  }

  size_t a_count = a_length - substring_length + 1u;
  a_hashes[0] = hash;

  for (size_t i = 1u; i < a_count; ++i) {
    hash = (hash - a_string[i - 1u] * base_power) * hash_base +
           a_string[i + substring_length - 1u];
    a_hashes[i] = hash;
  }

  uint32_t hash_b = 0u;

  for (size_t i = 0; i < substring_length; ++i) {
    hash_b = hash_b * hash_base + b_string[i];
  }

  size_t b_count = b_length - substring_length + 1u;

  for (size_t j = 0; j < b_count; ++j) {
    if (j > 0u) {
      hash_b = (hash_b - b_string[j - 1u] * base_power) * hash_base +
               b_string[j + substring_length - 1u];
    }

    for (size_t i = 0; i < a_count; ++i) {
      if (a_hashes[i] == hash_b) {
        size_t k = 0;

        while (k < substring_length && a_string[i + k] == b_string[j + k]) {
          ++k;
        }

        if (k == substring_length) {
          return 1;
        }
      }
    }
  }

  return 0;
}

/*
 * Finds the longest common substring by binary searching on its length with
 * rolling hashes. Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_rolling_hash_binary_search(
    const uint8_t *a_string, size_t a_length, const uint8_t *b_string,
    size_t b_length) {
  size_t search_low = 0u;
  size_t search_high = a_length < b_length ? a_length : b_length;

  while (search_low < search_high) {
    size_t search_middle = search_low + (search_high - search_low + 1u) / 2u;

    if (has_common_substring_of_length(a_string, a_length, b_string, b_length,
                                       search_middle)) {
      search_low = search_middle;
    } else {
      search_high = search_middle - 1u;
    }
  }

  return (uint32_t)search_low;
}

/*
 * Returns the length of the common suffix ending at the given prefix lengths,
 * using memo for earlier results. Returns the common suffix length for the two
 * prefixes.
 */
static uint32_t longest_common_substring_memo_step(
    const uint8_t *a_string, const uint8_t *b_string, size_t a_prefix_length,
    size_t b_prefix_length, size_t row_stride, uint32_t *memo) {
  if (a_prefix_length == 0u || b_prefix_length == 0u) {
    return 0u;
  }

  uint32_t *memo_cell = &memo[a_prefix_length * row_stride + b_prefix_length];

  if (*memo_cell != UINT32_MAX) {
    return *memo_cell;
  }

  if (a_string[a_prefix_length - 1u] == b_string[b_prefix_length - 1u]) {
    *memo_cell = longest_common_substring_memo_step(
                     a_string, b_string, a_prefix_length - 1u,
                     b_prefix_length - 1u, row_stride, memo) +
                 1u;
  } else {
    *memo_cell = 0u;
  }

  return *memo_cell;
}

/*
 * Finds the longest common substring with recursion and a memo table.
 * Returns the length of the longest common substring.
 */
uint32_t longest_common_substring_memo_recursive(const uint8_t *a_string,
                                                 size_t a_length,
                                                 const uint8_t *b_string,
                                                 size_t b_length) {
  uint32_t memo[MAX_ROW_LENGTH * MAX_ROW_LENGTH];
  size_t row_stride = b_length + 1u;

  for (size_t k = 0; k < (a_length + 1u) * row_stride; ++k) {
    memo[k] = UINT32_MAX;
  }

  uint32_t best_length = 0u;

  for (size_t i = 1u; i <= a_length; ++i) {
    for (size_t j = 1u; j <= b_length; ++j) {
      uint32_t memo_value = longest_common_substring_memo_step(
          a_string, b_string, i, j, row_stride, memo);

      if (memo_value > best_length) {
        best_length = memo_value;
      }
    }
  }

  return best_length;
}

/*
 * Finds the first occurrence of a short sync word in a received buffer using
 * the Knuth-Morris-Pratt method. Returns the offset of the first match, or
 * haystack_length if there is no match or the word is too long.
 */
size_t find_sync_word_offset_kmp(const uint8_t *haystack,
                                 size_t haystack_length, const uint8_t *needle,
                                 size_t needle_length) {
  if (needle_length == 0u) {
    return 0u;
  }

  if (needle_length > MAX_STRING_LENGTH) {
    return haystack_length;
  }

  size_t failure_table[MAX_ROW_LENGTH];
  failure_table[0] = 0u;
  size_t matched_length = 0u;

  for (size_t index = 1u; index < needle_length; ++index) {
    while (matched_length > 0u && needle[index] != needle[matched_length]) {
      matched_length = failure_table[matched_length - 1u];
    }

    if (needle[index] == needle[matched_length]) {
      ++matched_length;
    }

    failure_table[index] = matched_length;
  }

  matched_length = 0u;

  for (size_t index = 0u; index < haystack_length; ++index) {
    while (matched_length > 0u && haystack[index] != needle[matched_length]) {
      matched_length = failure_table[matched_length - 1u];
    }

    if (haystack[index] == needle[matched_length]) {
      ++matched_length;
    }

    if (matched_length == needle_length) {
      return index + 1u - needle_length;
    }
  }

  return haystack_length;
}

/*
 * Generates two test strings from the program arguments, runs every variant,
 * and sums the results. Returns an exit code derived from the sum of the
 * results.
 */
int main(int argc, char **argv) {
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
  accumulated_sum += longest_common_substring_two_dimensional_table_index(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_two_dimensional_table_pointer(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_two_row_rolling(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_single_row_reverse(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_branchless_update(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_diagonal_scan(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_column_major_outer(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_reconstruct_end_hash(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_k_mismatch_window(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH,
      TEST_MAX_MISMATCHES);
  accumulated_sum += longest_common_substring_rolling_hash_binary_search(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  accumulated_sum += longest_common_substring_memo_recursive(
      a_string, TEST_STRING_LENGTH, b_string, TEST_STRING_LENGTH);
  size_t sync_word_offset =
      find_sync_word_offset_kmp(a_string, TEST_STRING_LENGTH, b_string, 4u);

  return (int)(((accumulated_sum ^ (uint32_t)sync_word_offset) +
                (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
