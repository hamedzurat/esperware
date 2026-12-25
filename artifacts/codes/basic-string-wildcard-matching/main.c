// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define TEXT_LENGTH 24
#define PATTERN_LENGTH 10
#define ESCAPED_PATTERN_LENGTH 12
#define MAX_PATTERN_LENGTH 64
#define EXPLICIT_STACK_CAPACITY 128

/*
 * Matches a pattern against text by recursive backtracking over the star
 * wildcard. Returns 1 if the whole text matches, otherwise 0.
 */
int wildcard_match_recursive(const uint8_t *text, size_t text_length,
                             const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length == 0) {
    return text_length == 0;
  }

  if (pattern[0] == '*') {
    if (wildcard_match_recursive(text, text_length, pattern + 1,
                                 pattern_length - 1)) {
      return 1;
    }

    if (text_length > 0 && wildcard_match_recursive(text + 1, text_length - 1,
                                                    pattern, pattern_length)) {
      return 1;
    }

    return 0;
  }

  if (text_length > 0 && (pattern[0] == '?' || pattern[0] == text[0])) {
    return wildcard_match_recursive(text + 1, text_length - 1, pattern + 1,
                                    pattern_length - 1);
  }

  return 0;
}

/*
 * Matches a pattern against text by remembering the last star with two indexes.
 * Returns 1 if the whole text matches, otherwise 0.
 */
int wildcard_match_two_pointer(const uint8_t *text, size_t text_length,
                               const uint8_t *pattern, size_t pattern_length) {
  size_t text_index = 0;
  size_t pattern_index = 0;
  size_t star_pattern_index = pattern_length;
  size_t star_text_index = 0;
  while (text_index < text_length) {
    if (pattern_index < pattern_length &&
        (pattern[pattern_index] == '?' ||
         pattern[pattern_index] == text[text_index])) {
      ++text_index;
      ++pattern_index;
    } else if (pattern_index < pattern_length &&
               pattern[pattern_index] == '*') {
      star_pattern_index = pattern_index++;
      star_text_index = text_index;
    } else if (star_pattern_index < pattern_length) {
      pattern_index = star_pattern_index + 1;
      text_index = ++star_text_index;
    } else {
      return 0;
    }
  }

  while (pattern_index < pattern_length && pattern[pattern_index] == '*') {
    ++pattern_index;
  }

  return pattern_index == pattern_length;
}

/*
 * Copies the pattern to output while dropping repeated star characters.
 * Returns the length of the collapsed pattern.
 */
size_t wildcard_collapse_stars(const uint8_t *pattern, size_t pattern_length,
                               uint8_t *output) {
  size_t output_length = 0;
  for (size_t i = 0; i < pattern_length; ++i) {
    if (pattern[i] == '*' && output_length > 0 &&
        output[output_length - 1] == '*') {
      continue;
    }

    output[output_length++] = pattern[i];
  }

  return output_length;
}

/*
 * Collapses repeated stars in the pattern, then matches it with the two-pointer
 * method. Returns 1 on a match, 0 on no match or if the pattern is too long.
 */
int wildcard_match_collapsed(const uint8_t *text, size_t text_length,
                             const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length > MAX_PATTERN_LENGTH) {
    return 0;
  }

  uint8_t collapsed_pattern[MAX_PATTERN_LENGTH];
  size_t collapsed_pattern_length =
      wildcard_collapse_stars(pattern, pattern_length, collapsed_pattern);
  return wildcard_match_two_pointer(text, text_length, collapsed_pattern,
                                    collapsed_pattern_length);
}

/*
 * Matches a pattern with a full dynamic programming table supplied by the
 * caller. Returns 1 if the whole text matches, otherwise 0.
 */
int wildcard_match_dp_table(const uint8_t *text, size_t text_length,
                            const uint8_t *pattern, size_t pattern_length,
                            uint8_t *dp_table) {
  size_t column_count = pattern_length + 1;
  for (size_t i = 0; i <= text_length; ++i) {
    for (size_t j = 0; j <= pattern_length; ++j) {
      dp_table[i * column_count + j] = 0;
    }
  }

  dp_table[0] = 1;
  for (size_t j = 1; j <= pattern_length; ++j) {
    if (pattern[j - 1] == '*') {
      dp_table[j] = dp_table[j - 1];
    }
  }

  for (size_t i = 1; i <= text_length; ++i) {
    for (size_t j = 1; j <= pattern_length; ++j) {
      if (pattern[j - 1] == '*') {
        dp_table[i * column_count + j] =
            (uint8_t)(dp_table[(i - 1) * column_count + j] |
                      dp_table[i * column_count + j - 1]);
      } else if (pattern[j - 1] == '?' || pattern[j - 1] == text[i - 1]) {
        dp_table[i * column_count + j] =
            dp_table[(i - 1) * column_count + j - 1];
      }
    }
  }

  return dp_table[text_length * column_count + pattern_length];
}

/*
 * Matches a pattern with a single rolling dynamic programming row.
 * Returns 1 if the whole text matches, 0 otherwise or if the pattern is too
 * long.
 */
int wildcard_match_dp_rolling(const uint8_t *text, size_t text_length,
                              const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length > MAX_PATTERN_LENGTH) {
    return 0;
  }

  uint8_t row[MAX_PATTERN_LENGTH + 1];
  row[0] = 1;
  for (size_t j = 1; j <= pattern_length; ++j) {
    row[j] = (pattern[j - 1] == '*') ? row[j - 1] : 0u;
  }

  for (size_t i = 1; i <= text_length; ++i) {
    uint8_t diagonal_value = row[0];
    row[0] = 0;
    for (size_t j = 1; j <= pattern_length; ++j) {
      uint8_t previous_row_value = row[j];
      if (pattern[j - 1] == '*') {
        row[j] = (uint8_t)(row[j] | row[j - 1]);
      } else if (pattern[j - 1] == '?' || pattern[j - 1] == text[i - 1]) {
        row[j] = diagonal_value;
      } else {
        row[j] = 0;
      }

      diagonal_value = previous_row_value;
    }
  }

  return row[pattern_length];
}

/*
 * Matches a pattern by tracking every reachable pattern state in a 64-bit mask.
 * Returns 1 if the whole text matches, 0 otherwise or if the pattern is too
 * long.
 */
int wildcard_match_dp_bitset(const uint8_t *text, size_t text_length,
                             const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length >= 64) {
    return 0;
  }

  uint64_t states = 1ULL;
  for (size_t j = 0; j < pattern_length && pattern[j] == '*'; ++j) {
    states |= (1ULL << (j + 1));
  }

  for (size_t i = 0; i < text_length; ++i) {
    uint64_t next_states = 0;
    uint8_t character = text[i];
    for (size_t j = 0; j < pattern_length; ++j) {
      if ((states & (1ULL << j)) != 0) {
        if (pattern[j] == '*') {
          next_states |= (1ULL << j) | (1ULL << (j + 1));
        } else if (pattern[j] == '?' || pattern[j] == character) {
          next_states |= (1ULL << (j + 1));
        }
      }
    }

    if ((states & (1ULL << pattern_length)) != 0 && pattern_length > 0 &&
        pattern[pattern_length - 1] == '*') {
      next_states |= (1ULL << pattern_length);
    }

    for (size_t j = 0; j < pattern_length; ++j) {
      if ((next_states & (1ULL << j)) != 0 && pattern[j] == '*') {
        next_states |= (1ULL << (j + 1));
      }
    }

    states = next_states;
  }

  return (states & (1ULL << pattern_length)) != 0;
}

/*
 * Matches the literal prefix and suffix of the pattern first, then the middle
 * with the two-pointer method. Returns 1 if the whole text matches, otherwise
 * 0.
 */
int wildcard_match_prefix_suffix(const uint8_t *text, size_t text_length,
                                 const uint8_t *pattern,
                                 size_t pattern_length) {
  size_t prefix_length = 0;
  while (prefix_length < text_length && prefix_length < pattern_length &&
         pattern[prefix_length] != '*') {
    if (pattern[prefix_length] != '?' &&
        pattern[prefix_length] != text[prefix_length]) {
      return 0;
    }

    ++prefix_length;
  }

  size_t remaining_text_length = text_length - prefix_length;
  size_t remaining_pattern_length = pattern_length - prefix_length;
  while (remaining_text_length > 0 && remaining_pattern_length > 0 &&
         pattern[prefix_length + remaining_pattern_length - 1] != '*') {
    uint8_t pattern_character =
        pattern[prefix_length + remaining_pattern_length - 1];
    uint8_t text_character = text[prefix_length + remaining_text_length - 1];
    if (pattern_character != '?' && pattern_character != text_character) {
      return 0;
    }

    --remaining_text_length;
    --remaining_pattern_length;
  }

  return wildcard_match_two_pointer(text + prefix_length, remaining_text_length,
                                    pattern + prefix_length,
                                    remaining_pattern_length);
}

/*
 * Matches a pattern against text, ignoring ASCII letter case.
 * Returns 1 if the whole text matches, otherwise 0.
 */
int wildcard_match_case_folded(const uint8_t *text, size_t text_length,
                               const uint8_t *pattern, size_t pattern_length) {
  size_t text_index = 0;
  size_t pattern_index = 0;
  size_t star_pattern_index = pattern_length;
  size_t star_text_index = 0;
  while (text_index < text_length) {
    uint8_t text_character = text[text_index];
    if (text_character >= 'A' && text_character <= 'Z') {
      text_character = (uint8_t)(text_character + ('a' - 'A'));
    }

    uint8_t pattern_character =
        (pattern_index < pattern_length) ? pattern[pattern_index] : 0u;
    if (pattern_character >= 'A' && pattern_character <= 'Z') {
      pattern_character = (uint8_t)(pattern_character + ('a' - 'A'));
    }

    if (pattern_index < pattern_length &&
        (pattern_character == '?' || pattern_character == text_character)) {
      ++text_index;
      ++pattern_index;
    } else if (pattern_index < pattern_length && pattern_character == '*') {
      star_pattern_index = pattern_index++;
      star_text_index = text_index;
    } else if (star_pattern_index < pattern_length) {
      pattern_index = star_pattern_index + 1;
      text_index = ++star_text_index;
    } else {
      return 0;
    }
  }

  while (pattern_index < pattern_length && pattern[pattern_index] == '*') {
    ++pattern_index;
  }

  return pattern_index == pattern_length;
}

/*
 * Matches a pattern with an explicit stack of (text index, pattern index)
 * states. Returns 1 if the whole text matches, otherwise 0.
 */
int wildcard_match_explicit_stack(const uint8_t *text, size_t text_length,
                                  const uint8_t *pattern,
                                  size_t pattern_length) {
  uint8_t stack_text_index[EXPLICIT_STACK_CAPACITY];
  uint8_t stack_pattern_index[EXPLICIT_STACK_CAPACITY];
  size_t stack_size = 0;
  stack_text_index[stack_size] = 0;
  stack_pattern_index[stack_size] = 0;
  ++stack_size;
  while (stack_size > 0) {
    --stack_size;
    size_t text_index = stack_text_index[stack_size];
    size_t pattern_index = stack_pattern_index[stack_size];
    if (pattern_index == pattern_length) {
      if (text_index == text_length) {
        return 1;
      }

      continue;
    }

    if (pattern[pattern_index] == '*') {
      if (text_index < text_length && stack_size < EXPLICIT_STACK_CAPACITY) {
        stack_text_index[stack_size] = (uint8_t)(text_index + 1);
        stack_pattern_index[stack_size] = (uint8_t)pattern_index;
        ++stack_size;
      }

      if (stack_size < EXPLICIT_STACK_CAPACITY) {
        stack_text_index[stack_size] = (uint8_t)text_index;
        stack_pattern_index[stack_size] = (uint8_t)(pattern_index + 1);
        ++stack_size;
      }
    } else if (text_index < text_length &&
               (pattern[pattern_index] == '?' ||
                pattern[pattern_index] == text[text_index])) {
      if (stack_size < EXPLICIT_STACK_CAPACITY) {
        stack_text_index[stack_size] = (uint8_t)(text_index + 1);
        stack_pattern_index[stack_size] = (uint8_t)(pattern_index + 1);
        ++stack_size;
      }
    }
  }

  return 0;
}

/*
 * Finds the start of the first text window that matches the pattern, by brute
 * force. Returns the start index, or text_length + 1 if no window matches.
 */
size_t wildcard_find_first_window(const uint8_t *text, size_t text_length,
                                  const uint8_t *pattern,
                                  size_t pattern_length) {
  for (size_t i = 0; i <= text_length; ++i) {
    for (size_t j = i; j <= text_length; ++j) {
      if (wildcard_match_two_pointer(text + i, j - i, pattern,
                                     pattern_length)) {
        return i;
      }
    }
  }

  return text_length + 1;
}

/*
 * Matches a pattern where a backslash escapes the character after it, using the
 * two-pointer method. Returns 1 if the whole text matches, otherwise 0.
 */
int wildcard_match_escaped(const uint8_t *text, size_t text_length,
                           const uint8_t *pattern, size_t pattern_length) {
  size_t text_index = 0;
  size_t pattern_index = 0;
  size_t star_pattern_index = pattern_length;
  size_t star_text_index = 0;
  while (text_index < text_length) {
    if (pattern_index < pattern_length && pattern[pattern_index] == '\\' &&
        pattern_index + 1 < pattern_length) {
      if (text[text_index] == pattern[pattern_index + 1]) {
        ++text_index;
        pattern_index += 2;
        continue;
      }
    } else if (pattern_index < pattern_length &&
               pattern[pattern_index] == '*') {
      star_pattern_index = pattern_index++;
      star_text_index = text_index;
      continue;
    } else if (pattern_index < pattern_length &&
               (pattern[pattern_index] == '?' ||
                pattern[pattern_index] == text[text_index])) {
      ++text_index;
      ++pattern_index;
      continue;
    }

    if (star_pattern_index < pattern_length) {
      pattern_index = star_pattern_index + 1;
      text_index = ++star_text_index;
    } else {
      return 0;
    }
  }

  while (pattern_index < pattern_length && pattern[pattern_index] == '*') {
    ++pattern_index;
  }

  return pattern_index == pattern_length;
}

/*
 * Matches a slash-separated topic against a filter, where "+" matches one level
 * and a final "#" matches all remaining levels, including none.
 * Returns 1 if the topic matches the filter, otherwise 0.
 */
int match_topic_levels_with_plus_and_hash(const uint8_t *topic,
                                          size_t topic_length,
                                          const uint8_t *filter,
                                          size_t filter_length) {
  size_t topic_level_start = 0;
  size_t filter_level_start = 0;
  int has_topic_level = 1;
  while (1) {
    size_t filter_level_end = filter_level_start;
    while (filter_level_end < filter_length &&
           filter[filter_level_end] != '/') {
      ++filter_level_end;
    }

    size_t filter_level_length = filter_level_end - filter_level_start;
    if (filter_level_length == 1 && filter[filter_level_start] == '#') {
      return filter_level_end == filter_length;
    }

    if (!has_topic_level) {
      return 0;
    }

    size_t topic_level_end = topic_level_start;
    while (topic_level_end < topic_length && topic[topic_level_end] != '/') {
      ++topic_level_end;
    }

    size_t topic_level_length = topic_level_end - topic_level_start;
    int is_single_level_wildcard =
        filter_level_length == 1 && filter[filter_level_start] == '+';
    if (!is_single_level_wildcard) {
      if (filter_level_length != topic_level_length) {
        return 0;
      }

      for (size_t offset = 0; offset < filter_level_length; ++offset) {
        if (filter[filter_level_start + offset] !=
            topic[topic_level_start + offset]) {
          return 0;
        }
      }
    }

    if (filter_level_end == filter_length) {
      return topic_level_end == topic_length;
    }

    filter_level_start = filter_level_end + 1;
    if (topic_level_end == topic_length) {
      has_topic_level = 0;
    } else {
      topic_level_start = topic_level_end + 1;
    }
  }
}

/*
 * Runs every wildcard matching variant on generated text and pattern.
 * Returns an exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t text[TEXT_LENGTH];
  uint8_t pattern[PATTERN_LENGTH];
  uint8_t escaped_pattern[ESCAPED_PATTERN_LENGTH];
  uint8_t dp_table[(TEXT_LENGTH + 1) * (PATTERN_LENGTH + 1)];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    text[i] = (uint8_t)('a' + ((i * 3u + seed) & 0x7u));
  }

  for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
    pattern[i] = text[i];
  }

  pattern[2] = '?';
  pattern[4] = '*';
  pattern[5] = '*';
  pattern[6] = text[15];
  pattern[7] = '*';
  pattern[8] = text[22];
  pattern[9] = text[23];
  for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
    escaped_pattern[i] = pattern[i];
  }

  escaped_pattern[10] = '\\';
  escaped_pattern[11] = '*';
  text[23] = '*';

  int accumulator = 0;
  accumulator += wildcard_match_recursive(text, 16, pattern, 6);
  accumulator +=
      wildcard_match_two_pointer(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator +=
      wildcard_match_collapsed(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator += wildcard_match_dp_table(text, TEXT_LENGTH, pattern,
                                         PATTERN_LENGTH, dp_table);
  accumulator +=
      wildcard_match_dp_rolling(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator +=
      wildcard_match_dp_bitset(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator +=
      wildcard_match_prefix_suffix(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator +=
      wildcard_match_case_folded(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator +=
      wildcard_match_explicit_stack(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  accumulator += (int)wildcard_find_first_window(text, TEXT_LENGTH, pattern,
                                                 PATTERN_LENGTH);
  accumulator += wildcard_match_escaped(text, TEXT_LENGTH, escaped_pattern,
                                        ESCAPED_PATTERN_LENGTH);

  uint8_t topic_levels[TEXT_LENGTH];
  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    topic_levels[i] = text[i];
  }

  topic_levels[8] = '/';
  topic_levels[16] = '/';
  uint8_t topic_filter[12];
  for (size_t i = 0; i < 8; ++i) {
    topic_filter[i] = text[i];
  }

  topic_filter[8] = '/';
  topic_filter[9] = '+';
  topic_filter[10] = '/';
  topic_filter[11] = '#';
  accumulator += match_topic_levels_with_plus_and_hash(
      topic_levels, TEXT_LENGTH, topic_filter, 12);
  return (int)((unsigned)accumulator & 0x7fu) + (argv[0][0] == 0);
}
