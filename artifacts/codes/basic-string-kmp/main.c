// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define TEXT_LENGTH 64
#define PATTERN_LENGTH 4
#define ALPHABET_SIZE 8
#define TEXT_VALUE_STRIDE 3u
#define PLANTED_MATCH_INDEX 20
#define EXIT_CODE_MASK 0x7fu

/*
 * Fills longest_prefix_suffix for the pattern, falling back with a while loop.
 * Does nothing if the pattern is empty.
 */
void build_kmp_lps_with_while_loop(const uint8_t *pattern,
                                   size_t pattern_length,
                                   size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return;
  }

  longest_prefix_suffix[0] = 0;
  size_t matched_length = 0;

  for (size_t i = 1; i < pattern_length; ++i) {
    while (matched_length > 0 && pattern[i] != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (pattern[i] == pattern[matched_length]) {
      ++matched_length;
    }

    longest_prefix_suffix[i] = matched_length;
  }
}

/*
 * Fills longest_prefix_suffix for the pattern, also checking the next pattern
 * character. Does nothing if the pattern is empty.
 */
void build_kmp_lps_with_strict_check(const uint8_t *pattern,
                                     size_t pattern_length,
                                     size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return;
  }

  longest_prefix_suffix[0] = 0;
  size_t matched_length = 0;

  for (size_t i = 1; i < pattern_length; ++i) {
    while (matched_length > 0 && pattern[i] != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (pattern[i] == pattern[matched_length]) {
      ++matched_length;
    }

    if (i + 1 < pattern_length && pattern[i + 1] == pattern[matched_length]) {
      longest_prefix_suffix[i] =
          matched_length > 0 ? longest_prefix_suffix[matched_length - 1] : 0;
    } else {
      longest_prefix_suffix[i] = matched_length;
    }
  }
}

/*
 * Fills next_index_table for the pattern, using -1 as the sentinel for the
 * restart position. Does nothing if the pattern is empty.
 */
void build_kmp_next_with_sentinel(const uint8_t *pattern, size_t pattern_length,
                                  int32_t *next_index_table) {
  if (pattern_length == 0) {
    return;
  }

  next_index_table[0] = -1;
  int32_t matched_length = -1;

  for (size_t i = 1; i < pattern_length; ++i) {
    while (matched_length >= 0 &&
           pattern[i - 1] != pattern[(size_t)matched_length]) {
      matched_length = next_index_table[(size_t)matched_length];
    }

    ++matched_length;
    size_t matched_index = (size_t)matched_length;
    next_index_table[i] = (pattern[i] == pattern[matched_index])
                              ? next_index_table[matched_index]
                              : matched_length;
  }
}

/*
 * Returns the index of the first match in the text, or text_length if there is
 * no match. Returns 0 if the pattern is empty.
 */
size_t find_kmp_first_match_index(const uint8_t *text, size_t text_length,
                                  const uint8_t *pattern, size_t pattern_length,
                                  const size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  size_t matched_length = 0;

  for (size_t i = 0; i < text_length; ++i) {
    while (matched_length > 0 && text[i] != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (text[i] == pattern[matched_length]) {
      ++matched_length;

      if (matched_length == pattern_length) {
        return i + 1 - pattern_length;
      }
    }
  }

  return text_length;
}

/*
 * Returns the index of the first match in the text, found by walking a pointer
 * over the text. Returns text_length if there is no match, or 0 if the pattern
 * is empty.
 */
size_t find_kmp_first_match_with_pointer(const uint8_t *text,
                                         size_t text_length,
                                         const uint8_t *pattern,
                                         size_t pattern_length,
                                         const size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  const uint8_t *text_end = text + text_length;
  size_t matched_length = 0;

  for (const uint8_t *text_pointer = text; text_pointer != text_end;
       ++text_pointer) {
    while (matched_length > 0 && *text_pointer != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (*text_pointer == pattern[matched_length]) {
      ++matched_length;

      if (matched_length == pattern_length) {
        return (size_t)(text_pointer - text) + 1 - pattern_length;
      }
    }
  }

  return text_length;
}

/*
 * Returns the index of the first match, following next_index_table on mismatch.
 * Returns text_length if there is no match, or 0 if the pattern is empty.
 */
size_t find_kmp_first_match_with_while_loop(const uint8_t *text,
                                            size_t text_length,
                                            const uint8_t *pattern,
                                            size_t pattern_length,
                                            const int32_t *next_index_table) {
  if (pattern_length == 0) {
    return 0;
  }

  size_t text_index = 0;
  int32_t matched_length = 0;

  while (text_index < text_length) {
    if (matched_length < 0 ||
        text[text_index] == pattern[(size_t)matched_length]) {
      ++text_index;
      ++matched_length;

      if ((size_t)matched_length == pattern_length) {
        return text_index - pattern_length;
      }
    } else {
      matched_length = next_index_table[(size_t)matched_length];
    }
  }

  return text_length;
}

/*
 * Counts every match in the text, including matches that overlap.
 * Returns the match count, or 0 if the pattern is empty.
 */
size_t count_kmp_overlapping_matches(const uint8_t *text, size_t text_length,
                                     const uint8_t *pattern,
                                     size_t pattern_length,
                                     const size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  size_t match_count = 0;
  size_t matched_length = 0;

  for (size_t i = 0; i < text_length; ++i) {
    while (matched_length > 0 && text[i] != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (text[i] == pattern[matched_length]) {
      ++matched_length;

      if (matched_length == pattern_length) {
        ++match_count;
        matched_length = longest_prefix_suffix[matched_length - 1];
      }
    }
  }

  return match_count;
}

/*
 * Counts matches in the text, restarting after each match so no two matches
 * overlap. Returns the match count, or 0 if the pattern is empty.
 */
size_t count_kmp_nonoverlapping_matches(const uint8_t *text, size_t text_length,
                                        const uint8_t *pattern,
                                        size_t pattern_length,
                                        const size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  size_t match_count = 0;
  size_t matched_length = 0;

  for (size_t i = 0; i < text_length; ++i) {
    while (matched_length > 0 && text[i] != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (text[i] == pattern[matched_length]) {
      ++matched_length;

      if (matched_length == pattern_length) {
        ++match_count;
        matched_length = 0;
      }
    }
  }

  return match_count;
}

/*
 * Returns the index of the last match in the text, or text_length if there is
 * no match. Returns 0 if the pattern is empty.
 */
size_t find_kmp_last_match_index(const uint8_t *text, size_t text_length,
                                 const uint8_t *pattern, size_t pattern_length,
                                 const size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  size_t last_match_index = text_length;
  size_t matched_length = 0;

  for (size_t i = 0; i < text_length; ++i) {
    while (matched_length > 0 && text[i] != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (text[i] == pattern[matched_length]) {
      ++matched_length;

      if (matched_length == pattern_length) {
        last_match_index = i + 1 - pattern_length;
        matched_length = longest_prefix_suffix[matched_length - 1];
      }
    }
  }

  return last_match_index;
}

/*
 * Returns the index of the first match when upper-case text letters are treated
 * as lower-case. Returns text_length if there is no match, or 0 if the pattern
 * is empty.
 */
size_t find_kmp_first_match_case_folded(const uint8_t *text, size_t text_length,
                                        const uint8_t *pattern,
                                        size_t pattern_length,
                                        const size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  size_t matched_length = 0;

  for (size_t i = 0; i < text_length; ++i) {
    uint8_t text_char = text[i];

    if (text_char >= 'A' && text_char <= 'Z') {
      text_char = (uint8_t)(text_char + ('a' - 'A'));
    }

    while (matched_length > 0 && text_char != pattern[matched_length]) {
      matched_length = longest_prefix_suffix[matched_length - 1];
    }

    if (text_char == pattern[matched_length]) {
      ++matched_length;

      if (matched_length == pattern_length) {
        return i + 1 - pattern_length;
      }
    }
  }

  return text_length;
}

/*
 * Returns the smallest repeat period of the pattern, or the pattern length if
 * it does not repeat. Returns 0 if the pattern is empty.
 */
size_t find_kmp_shortest_period(const uint8_t *pattern, size_t pattern_length,
                                size_t *longest_prefix_suffix) {
  if (pattern_length == 0) {
    return 0;
  }

  build_kmp_lps_with_while_loop(pattern, pattern_length, longest_prefix_suffix);
  size_t period = pattern_length - longest_prefix_suffix[pattern_length - 1];
  return (pattern_length % period == 0) ? period : pattern_length;
}

/*
 * Counts matches by running the text through a DFA built from the pattern.
 * Returns the match count, or 0 if the pattern is empty or the alphabet is
 * empty.
 */
size_t count_kmp_automaton_matches(const uint8_t *text, size_t text_length,
                                   const uint8_t *pattern,
                                   size_t pattern_length,
                                   uint8_t *automaton_table,
                                   size_t alphabet_size) {
  if (pattern_length == 0 || alphabet_size == 0) {
    return 0;
  }

  for (size_t c = 0; c < alphabet_size; ++c) {
    automaton_table[c] = (c == (size_t)(pattern[0] - 'a')) ? 1u : 0u;
  }

  size_t restart_state = 0;

  for (size_t pattern_index = 1; pattern_index < pattern_length;
       ++pattern_index) {
    for (size_t c = 0; c < alphabet_size; ++c) {
      automaton_table[pattern_index * alphabet_size + c] =
          automaton_table[restart_state * alphabet_size + c];
    }

    size_t pattern_symbol_index =
        (size_t)(pattern[pattern_index] - 'a') % alphabet_size;
    automaton_table[pattern_index * alphabet_size + pattern_symbol_index] =
        (uint8_t)(pattern_index + 1);
    restart_state =
        automaton_table[restart_state * alphabet_size + pattern_symbol_index];
  }

  size_t state = 0;
  size_t match_count = 0;

  for (size_t i = 0; i < text_length; ++i) {
    uint8_t text_char = text[i];

    if (text_char >= 'A' && text_char <= 'Z') {
      text_char = (uint8_t)(text_char + ('a' - 'A'));
    }

    size_t symbol_index = 0u;

    if (text_char >= 'a' && text_char < (uint8_t)('a' + alphabet_size)) {
      symbol_index = (size_t)(text_char - 'a');
    }

    state = automaton_table[state * alphabet_size + symbol_index];

    if (state == pattern_length) {
      ++match_count;
      state = restart_state;
    }
  }

  return match_count;
}

/*
 * Finds the first bit offset where the 32-bit sync word appears in the stream,
 * reading each byte most significant bit first. Returns the bit offset of the
 * match, or stream_bit_count if the word is not found.
 */
size_t find_sync_word_at_bit_offset(const uint8_t *stream,
                                    size_t stream_bit_count,
                                    uint32_t sync_word) {
  uint32_t window = 0u;

  for (size_t bit_index = 0; bit_index < stream_bit_count; ++bit_index) {
    uint8_t current_byte = stream[bit_index / 8u];
    uint32_t current_bit = (current_byte >> (7u - bit_index % 8u)) & 1u;
    window = (window << 1u) | current_bit;

    if (bit_index >= 31 && window == sync_word) {
      return bit_index + 1 - 32;
    }
  }

  return stream_bit_count;
}

/*
 * Runs every KMP variant on the same generated text and pattern, then combines
 * their results. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint8_t text[TEXT_LENGTH];
  uint8_t pattern[PATTERN_LENGTH];
  size_t longest_prefix_suffix[PATTERN_LENGTH];
  size_t strict_longest_prefix_suffix[PATTERN_LENGTH];
  int32_t next_index_table[PATTERN_LENGTH];
  uint8_t automaton_table[PATTERN_LENGTH * ALPHABET_SIZE];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    uint8_t text_char =
        (uint8_t)('a' + ((i * TEXT_VALUE_STRIDE + seed) & 0x7u));

    if ((i & 0x7u) == 0u) {
      text_char = (uint8_t)(text_char - ('a' - 'A'));
    }

    text[i] = text_char;
  }

  for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
    pattern[i] = (uint8_t)('a' + ((i + seed) & 0x3u));
  }

  for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
    text[PLANTED_MATCH_INDEX + i] = pattern[i];
  }

  build_kmp_lps_with_while_loop(pattern, PATTERN_LENGTH, longest_prefix_suffix);
  build_kmp_lps_with_strict_check(pattern, PATTERN_LENGTH,
                                  strict_longest_prefix_suffix);
  build_kmp_next_with_sentinel(pattern, PATTERN_LENGTH, next_index_table);

  size_t total_result = 0;
  total_result += find_kmp_first_match_index(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, longest_prefix_suffix);
  total_result += find_kmp_first_match_with_pointer(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, strict_longest_prefix_suffix);
  total_result += find_kmp_first_match_with_while_loop(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, next_index_table);
  total_result += count_kmp_overlapping_matches(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, longest_prefix_suffix);
  total_result += count_kmp_nonoverlapping_matches(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, longest_prefix_suffix);
  total_result += find_kmp_last_match_index(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, longest_prefix_suffix);
  total_result += find_kmp_first_match_case_folded(
      text, TEXT_LENGTH, pattern, PATTERN_LENGTH, longest_prefix_suffix);
  total_result +=
      find_kmp_shortest_period(pattern, PATTERN_LENGTH, longest_prefix_suffix);
  total_result +=
      count_kmp_automaton_matches(text, TEXT_LENGTH, pattern, PATTERN_LENGTH,
                                  automaton_table, ALPHABET_SIZE);
  total_result += longest_prefix_suffix[PATTERN_LENGTH - 1] +
                  strict_longest_prefix_suffix[PATTERN_LENGTH - 1] +
                  (size_t)(next_index_table[PATTERN_LENGTH - 1] + 1);

  uint32_t sync_word = ((uint32_t)pattern[0] << 24) |
                       ((uint32_t)pattern[1] << 16) |
                       ((uint32_t)pattern[2] << 8) | pattern[3];
  total_result +=
      find_sync_word_at_bit_offset(text, TEXT_LENGTH * 8u, sync_word);

  return (int)(total_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
