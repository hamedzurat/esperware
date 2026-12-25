// @esw loop array char
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ALPHABET_SIZE 256
#define TEXT_SIZE 64
#define PATTERN_SIZE 5

/*
 * Fills shift_table with 8-bit shifts for each byte, capped at UINT8_MAX.
 */
void boyer_moore_horspool_build_uint8_shift_table(
    const uint8_t *pattern, size_t pattern_length,
    uint8_t shift_table[ALPHABET_SIZE]) {
  uint8_t default_shift =
      (uint8_t)(pattern_length > UINT8_MAX ? UINT8_MAX : pattern_length);

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    shift_table[i] = default_shift;
  }

  if (pattern_length <= 1) {
    return;
  }

  for (size_t i = 0; i + 1 < pattern_length; ++i) {
    shift_table[pattern[i]] = (uint8_t)(pattern_length - 1 - i);
  }
}

/*
 * Fills shift_table with size_t shifts for each byte.
 */
void boyer_moore_horspool_build_size_shift_table(
    const uint8_t *pattern, size_t pattern_length,
    size_t shift_table[ALPHABET_SIZE]) {
  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    shift_table[i] = pattern_length;
  }

  if (pattern_length <= 1) {
    return;
  }

  for (size_t i = 0; i + 1 < pattern_length; ++i) {
    shift_table[pattern[i]] = pattern_length - 1 - i;
  }
}

/*
 * Returns the first match index, or text_length if there is no match.
 */
size_t boyer_moore_horspool_find_first_index(const uint8_t *text,
                                             size_t text_length,
                                             const uint8_t *pattern,
                                             size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_size_shift_table(pattern, pattern_length,
                                              shift_table);

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && text[window_start + j - 1] == pattern[j - 1]) {
      --j;
    }

    if (j == 0) {
      return window_start;
    }

    window_start += shift_table[text[window_start + pattern_length - 1]];
  }

  return text_length;
}

/*
 * Returns the first match index using pointer arithmetic, or text_length if
 * there is no match.
 */
size_t boyer_moore_horspool_find_first_pointer(const uint8_t *text,
                                               size_t text_length,
                                               const uint8_t *pattern,
                                               size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_size_shift_table(pattern, pattern_length,
                                              shift_table);

  const uint8_t *window = text;
  const uint8_t *last_window = text + (text_length - pattern_length);

  while (window <= last_window) {
    size_t j = pattern_length - 1;

    while (window[j] == pattern[j]) {
      if (j == 0) {
        return (size_t)(window - text);
      }

      --j;
    }

    window += shift_table[window[pattern_length - 1]];
  }

  return text_length;
}

/*
 * Returns the first match index using the 8-bit shift table, or text_length if
 * there is no match.
 */
size_t boyer_moore_horspool_find_first_uint8_table(const uint8_t *text,
                                                   size_t text_length,
                                                   const uint8_t *pattern,
                                                   size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length || pattern_length > UINT8_MAX) {
    return text_length;
  }

  uint8_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_uint8_shift_table(pattern, pattern_length,
                                               shift_table);

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && text[window_start + j - 1] == pattern[j - 1]) {
      --j;
    }

    if (j == 0) {
      return window_start;
    }

    window_start += shift_table[text[window_start + pattern_length - 1]];
  }

  return text_length;
}

/*
 * Scans from the end of the text toward the start. Returns the last match
 * index, or text_length if there is no match.
 */
size_t boyer_moore_horspool_find_last_index(const uint8_t *text,
                                            size_t text_length,
                                            const uint8_t *pattern,
                                            size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    shift_table[i] = pattern_length;
  }

  for (size_t i = pattern_length - 1; i > 0; --i) {
    shift_table[pattern[i]] = i;
  }

  size_t window_start = text_length - pattern_length;

  while (true) {
    size_t j = 0;

    while (j < pattern_length && text[window_start + j] == pattern[j]) {
      ++j;
    }

    if (j == pattern_length) {
      return window_start;
    }

    size_t step = shift_table[text[window_start]];

    if (step > window_start) {
      break;
    }

    window_start -= step;
  }

  return text_length;
}

/*
 * Counts matches, including overlapping ones. Returns the match count.
 */
size_t boyer_moore_horspool_count_overlapping(const uint8_t *text,
                                              size_t text_length,
                                              const uint8_t *pattern,
                                              size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  size_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_size_shift_table(pattern, pattern_length,
                                              shift_table);

  size_t match_count = 0;
  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && text[window_start + j - 1] == pattern[j - 1]) {
      --j;
    }

    if (j == 0) {
      ++match_count;
    }

    window_start += shift_table[text[window_start + pattern_length - 1]];
  }

  return match_count;
}

/*
 * Counts matches that do not overlap. Returns the match count.
 */
size_t boyer_moore_horspool_count_nonoverlapping(const uint8_t *text,
                                                 size_t text_length,
                                                 const uint8_t *pattern,
                                                 size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  size_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_size_shift_table(pattern, pattern_length,
                                              shift_table);

  size_t match_count = 0;
  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && text[window_start + j - 1] == pattern[j - 1]) {
      --j;
    }

    if (j == 0) {
      ++match_count;
      window_start += pattern_length;
    } else {
      window_start += shift_table[text[window_start + pattern_length - 1]];
    }
  }

  return match_count;
}

/*
 * Searches with Sunday's rule, shifting by the byte just past the window.
 * Returns the first match index, or text_length if there is no match.
 */
size_t boyer_moore_horspool_find_sunday_quick(const uint8_t *text,
                                              size_t text_length,
                                              const uint8_t *pattern,
                                              size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    shift_table[i] = pattern_length + 1;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    shift_table[pattern[i]] = pattern_length - i;
  }

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = 0;

    while (j < pattern_length && text[window_start + j] == pattern[j]) {
      ++j;
    }

    if (j == pattern_length) {
      return window_start;
    }

    if (window_start + pattern_length >= text_length) {
      break;
    }

    window_start += shift_table[text[window_start + pattern_length]];
  }

  return text_length;
}

/*
 * Searches with a zeroed shift for the last pattern byte, so that byte always
 * triggers a full comparison. Returns the first match index, or text_length if
 * there is no match.
 */
size_t boyer_moore_horspool_find_tuned_skip(const uint8_t *text,
                                            size_t text_length,
                                            const uint8_t *pattern,
                                            size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_size_shift_table(pattern, pattern_length,
                                              shift_table);

  uint8_t last_pattern_byte = pattern[pattern_length - 1];
  size_t last_byte_shift = shift_table[last_pattern_byte];
  shift_table[last_pattern_byte] = 0;

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t step = shift_table[text[window_start + pattern_length - 1]];

    if (step != 0) {
      window_start += step;
      continue;
    }

    size_t j = pattern_length - 1;

    while (j > 0 && text[window_start + j - 1] == pattern[j - 1]) {
      --j;
    }

    if (j == 0) {
      return window_start;
    }

    window_start += last_byte_shift;
  }

  return text_length;
}

/*
 * Searches with ASCII letters compared without case. Returns the first match
 * index, or text_length if there is no match.
 */
size_t boyer_moore_horspool_find_case_folded(const uint8_t *text,
                                             size_t text_length,
                                             const uint8_t *pattern,
                                             size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    shift_table[i] = pattern_length;
  }

  for (size_t i = 0; i + 1 < pattern_length; ++i) {
    uint8_t pattern_character = pattern[i];

    if (pattern_character >= 'A' && pattern_character <= 'Z') {
      pattern_character = (uint8_t)(pattern_character + ('a' - 'A'));
    }

    shift_table[pattern_character] = pattern_length - 1 - i;
  }

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0) {
      uint8_t text_character = text[window_start + j - 1];
      uint8_t pattern_character = pattern[j - 1];

      if (text_character >= 'A' && text_character <= 'Z') {
        text_character = (uint8_t)(text_character + ('a' - 'A'));
      }

      if (pattern_character >= 'A' && pattern_character <= 'Z') {
        pattern_character = (uint8_t)(pattern_character + ('a' - 'A'));
      }

      if (text_character != pattern_character) {
        break;
      }

      --j;
    }

    if (j == 0) {
      return window_start;
    }

    uint8_t last_text_character = text[window_start + pattern_length - 1];

    if (last_text_character >= 'A' && last_text_character <= 'Z') {
      last_text_character = (uint8_t)(last_text_character + ('a' - 'A'));
    }

    window_start += shift_table[last_text_character];
  }

  return text_length;
}

/*
 * Compares two bytes per step when possible. Returns the first match index, or
 * text_length if there is no match.
 */
size_t boyer_moore_horspool_find_unrolled_by_two(const uint8_t *text,
                                                 size_t text_length,
                                                 const uint8_t *pattern,
                                                 size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t shift_table[ALPHABET_SIZE];
  boyer_moore_horspool_build_size_shift_table(pattern, pattern_length,
                                              shift_table);

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j >= 2 && text[window_start + j - 1] == pattern[j - 1] &&
           text[window_start + j - 2] == pattern[j - 2]) {
      j -= 2;
    }

    if (j == 1 && text[window_start] == pattern[0]) {
      --j;
    }

    if (j == 0) {
      return window_start;
    }

    window_start += shift_table[text[window_start + pattern_length - 1]];
  }

  return text_length;
}

/*
 * Runs every Boyer-Moore-Horspool search variant on the same generated text.
 * Returns an exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t text[TEXT_SIZE];
  uint8_t pattern[PATTERN_SIZE];
  uint8_t uint8_shift_table[ALPHABET_SIZE];
  size_t size_shift_table[ALPHABET_SIZE];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_SIZE; ++i) {
    text[i] = (uint8_t)('a' + ((i * 5u + seed) & 0xfu));
  }

  for (size_t i = 0; i < PATTERN_SIZE; ++i) {
    pattern[i] = (uint8_t)('a' + ((i * 3u + seed) & 0xfu));
  }

  text[31] = pattern[0];
  text[32] = pattern[1];
  text[33] = pattern[2];
  text[34] = pattern[3];
  text[35] = pattern[4];

  boyer_moore_horspool_build_uint8_shift_table(pattern, PATTERN_SIZE,
                                               uint8_shift_table);
  boyer_moore_horspool_build_size_shift_table(pattern, PATTERN_SIZE,
                                              size_shift_table);

  size_t total = uint8_shift_table[pattern[2]] + size_shift_table[pattern[2]];

  total += boyer_moore_horspool_find_first_index(text, TEXT_SIZE, pattern,
                                                 PATTERN_SIZE);
  total += boyer_moore_horspool_find_first_pointer(text, TEXT_SIZE, pattern,
                                                   PATTERN_SIZE);
  total += boyer_moore_horspool_find_first_uint8_table(text, TEXT_SIZE, pattern,
                                                       PATTERN_SIZE);
  total += boyer_moore_horspool_find_last_index(text, TEXT_SIZE, pattern,
                                                PATTERN_SIZE);
  total += boyer_moore_horspool_count_overlapping(text, TEXT_SIZE, pattern,
                                                  PATTERN_SIZE);
  total += boyer_moore_horspool_count_nonoverlapping(text, TEXT_SIZE, pattern,
                                                     PATTERN_SIZE);
  total += boyer_moore_horspool_find_sunday_quick(text, TEXT_SIZE, pattern,
                                                  PATTERN_SIZE);
  total += boyer_moore_horspool_find_tuned_skip(text, TEXT_SIZE, pattern,
                                                PATTERN_SIZE);
  total += boyer_moore_horspool_find_case_folded(text, TEXT_SIZE, pattern,
                                                 PATTERN_SIZE);
  total += boyer_moore_horspool_find_unrolled_by_two(text, TEXT_SIZE, pattern,
                                                     PATTERN_SIZE);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
