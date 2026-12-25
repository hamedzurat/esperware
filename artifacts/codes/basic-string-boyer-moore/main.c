// @esw loop signed array char
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ALPHABET_SIZE 256
#define TEXT_SIZE 64
#define PATTERN_SIZE 6

/*
 * Fills last_occurrence with the last index of each byte in the pattern, or -1
 * if absent.
 */
void boyer_moore_build_bad_char_last(const uint8_t *pattern,
                                     size_t pattern_length,
                                     int32_t last_occurrence[ALPHABET_SIZE]) {
  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    last_occurrence[i] = -1;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    last_occurrence[pattern[i]] = (int32_t)i;
  }
}

/*
 * Fills distance with the shift for each byte: its distance from the end of the
 * pattern, or the pattern length.
 */
void boyer_moore_build_bad_char_distance(const uint8_t *pattern,
                                         size_t pattern_length,
                                         size_t distance[ALPHABET_SIZE]) {
  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    distance[i] = pattern_length;
  }

  for (size_t i = 0; i + 1 < pattern_length; ++i) {
    distance[pattern[i]] = pattern_length - 1 - i;
  }
}

/*
 * Fills good_suffix_shift by comparing every candidate border directly, without
 * the border table.
 */
void boyer_moore_build_good_suffix_direct(const uint8_t *pattern,
                                          size_t pattern_length,
                                          size_t *good_suffix_shift) {
  if (pattern_length == 0) {
    return;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    good_suffix_shift[i] = pattern_length;
  }

  for (size_t i = pattern_length - 1; i > 0; --i) {
    size_t suffix_length = pattern_length - i;

    for (size_t k = 1; k <= i; ++k) {
      size_t candidate_start = i - k;
      bool is_suffix_match = true;

      for (size_t j = 0; j < suffix_length; ++j) {
        if (pattern[candidate_start + j] != pattern[i + j]) {
          is_suffix_match = false;
          break;
        }
      }

      if (is_suffix_match && (candidate_start == 0 ||
                              pattern[candidate_start - 1] != pattern[i - 1])) {
        good_suffix_shift[i - 1] = k;
        break;
      }
    }
  }

  good_suffix_shift[pattern_length - 1] = 1;
}

/*
 * Fills border_position and good_suffix_shift using the classic
 * failure-function border construction.
 */
void boyer_moore_build_good_suffix_border(const uint8_t *pattern,
                                          size_t pattern_length,
                                          size_t *border_position,
                                          size_t *good_suffix_shift) {
  for (size_t i = 0; i <= pattern_length; ++i) {
    good_suffix_shift[i] = 0;
    border_position[i] = 0;
  }

  size_t i = pattern_length;
  size_t j = pattern_length + 1;
  border_position[i] = j;

  while (i > 0) {
    while (j <= pattern_length && pattern[i - 1] != pattern[j - 1]) {
      if (good_suffix_shift[j] == 0) {
        good_suffix_shift[j] = j - i;
      }

      j = border_position[j];
    }

    --i;
    --j;
    border_position[i] = j;
  }

  j = border_position[0];

  for (i = 0; i <= pattern_length; ++i) {
    if (good_suffix_shift[i] == 0) {
      good_suffix_shift[i] = j;
    }

    if (i == j) {
      j = border_position[j];
    }
  }
}

/*
 * Searches with the bad character rule only. Returns the first match index, or
 * text_length if none.
 */
size_t boyer_moore_find_bad_char_only(const uint8_t *text, size_t text_length,
                                      const uint8_t *pattern,
                                      size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  int32_t last_occurrence[ALPHABET_SIZE];
  boyer_moore_build_bad_char_last(pattern, pattern_length, last_occurrence);

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    int32_t j = (int32_t)pattern_length - 1;

    while (j >= 0 && pattern[(size_t)j] == text[window_start + (size_t)j]) {
      --j;
    }

    if (j < 0) {
      return window_start;
    }

    int32_t step = j - last_occurrence[text[window_start + (size_t)j]];
    window_start += (size_t)(step > 1 ? step : 1);
  }

  return text_length;
}

/*
 * Searches with the good suffix rule only. Returns the first match index, or
 * text_length if none.
 */
size_t boyer_moore_find_good_suffix_only(
    const uint8_t *text, size_t text_length, const uint8_t *pattern,
    size_t pattern_length, size_t *border_position, size_t *good_suffix_shift) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  boyer_moore_build_good_suffix_border(pattern, pattern_length, border_position,
                                       good_suffix_shift);

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && pattern[j - 1] == text[window_start + j - 1]) {
      --j;
    }

    if (j == 0) {
      return window_start;
    }

    window_start += good_suffix_shift[j];
  }

  return text_length;
}

/*
 * Searches with both rules and takes the larger shift. Returns the first match
 * index, or text_length if none.
 */
size_t boyer_moore_find_combined_first(const uint8_t *text, size_t text_length,
                                       const uint8_t *pattern,
                                       size_t pattern_length,
                                       size_t *border_position,
                                       size_t *good_suffix_shift) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  int32_t last_occurrence[ALPHABET_SIZE];
  boyer_moore_build_bad_char_last(pattern, pattern_length, last_occurrence);
  boyer_moore_build_good_suffix_border(pattern, pattern_length, border_position,
                                       good_suffix_shift);

  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && pattern[j - 1] == text[window_start + j - 1]) {
      --j;
    }

    if (j == 0) {
      return window_start;
    }

    int32_t bad_char_shift =
        (int32_t)(j - 1) - last_occurrence[text[window_start + j - 1]];
    size_t bad_char_step = (size_t)(bad_char_shift > 1 ? bad_char_shift : 1);
    size_t good_suffix_step = good_suffix_shift[j];
    window_start +=
        (bad_char_step > good_suffix_step) ? bad_char_step : good_suffix_step;
  }

  return text_length;
}

/*
 * Counts matches, including overlapping ones, using both rules. Returns the
 * match count.
 */
size_t boyer_moore_count_combined_overlap(
    const uint8_t *text, size_t text_length, const uint8_t *pattern,
    size_t pattern_length, size_t *border_position, size_t *good_suffix_shift) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  int32_t last_occurrence[ALPHABET_SIZE];
  boyer_moore_build_bad_char_last(pattern, pattern_length, last_occurrence);
  boyer_moore_build_good_suffix_border(pattern, pattern_length, border_position,
                                       good_suffix_shift);

  size_t match_count = 0;
  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && pattern[j - 1] == text[window_start + j - 1]) {
      --j;
    }

    if (j == 0) {
      ++match_count;
      window_start += good_suffix_shift[0];
    } else {
      int32_t bad_char_shift =
          (int32_t)(j - 1) - last_occurrence[text[window_start + j - 1]];
      size_t bad_char_step = (size_t)(bad_char_shift > 1 ? bad_char_shift : 1);
      size_t good_suffix_step = good_suffix_shift[j];
      window_start +=
          (bad_char_step > good_suffix_step) ? bad_char_step : good_suffix_step;
    }
  }

  return match_count;
}

/*
 * Counts matches that do not overlap, using both rules. Returns the match
 * count.
 */
size_t boyer_moore_count_combined_nonoverlap(
    const uint8_t *text, size_t text_length, const uint8_t *pattern,
    size_t pattern_length, size_t *border_position, size_t *good_suffix_shift) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  int32_t last_occurrence[ALPHABET_SIZE];
  boyer_moore_build_bad_char_last(pattern, pattern_length, last_occurrence);
  boyer_moore_build_good_suffix_border(pattern, pattern_length, border_position,
                                       good_suffix_shift);

  size_t match_count = 0;
  size_t window_start = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > 0 && pattern[j - 1] == text[window_start + j - 1]) {
      --j;
    }

    if (j == 0) {
      ++match_count;
      window_start += pattern_length;
    } else {
      int32_t bad_char_shift =
          (int32_t)(j - 1) - last_occurrence[text[window_start + j - 1]];
      size_t bad_char_step = (size_t)(bad_char_shift > 1 ? bad_char_shift : 1);
      size_t good_suffix_step = good_suffix_shift[j];
      window_start +=
          (bad_char_step > good_suffix_step) ? bad_char_step : good_suffix_step;
    }
  }

  return match_count;
}

/*
 * Searches with Galil's bound, which skips re-comparing the already matched
 * prefix. Returns the first match index, or text_length if none.
 */
size_t boyer_moore_find_galil_first(const uint8_t *text, size_t text_length,
                                    const uint8_t *pattern,
                                    size_t pattern_length,
                                    size_t *border_position,
                                    size_t *good_suffix_shift) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  int32_t last_occurrence[ALPHABET_SIZE];
  boyer_moore_build_bad_char_last(pattern, pattern_length, last_occurrence);
  boyer_moore_build_good_suffix_border(pattern, pattern_length, border_position,
                                       good_suffix_shift);

  size_t window_start = 0;
  size_t bound = 0;

  while (window_start <= text_length - pattern_length) {
    size_t j = pattern_length;

    while (j > bound && pattern[j - 1] == text[window_start + j - 1]) {
      --j;
    }

    if (j == bound) {
      return window_start;
    }

    int32_t bad_char_shift =
        (int32_t)(j - 1) - last_occurrence[text[window_start + j - 1]];
    size_t bad_char_step = (size_t)(bad_char_shift > 1 ? bad_char_shift : 1);
    size_t good_suffix_step = good_suffix_shift[j];
    size_t step =
        (bad_char_step > good_suffix_step) ? bad_char_step : good_suffix_step;

    bound = (step >= pattern_length) ? 0 : pattern_length - step;

    if (step == bad_char_step && bad_char_step > good_suffix_step) {
      bound = 0;
    }

    window_start += step;
  }

  return text_length;
}

/*
 * Scans from the end of the text toward the start, using the first-occurrence
 * table. Returns the last match index, or text_length if none.
 */
size_t boyer_moore_find_last_reverse(const uint8_t *text, size_t text_length,
                                     const uint8_t *pattern,
                                     size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  size_t first_occurrence[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    first_occurrence[i] = pattern_length;
  }

  for (size_t i = pattern_length; i > 0; --i) {
    first_occurrence[pattern[i - 1]] = i - 1;
  }

  size_t window_start = text_length - pattern_length;

  while (true) {
    size_t j = 0;

    while (j < pattern_length && pattern[j] == text[window_start + j]) {
      ++j;
    }

    if (j == pattern_length) {
      return window_start;
    }

    size_t pattern_first_index = first_occurrence[text[window_start + j]];
    size_t step = (pattern_first_index > j) ? (pattern_first_index - j) : 1u;

    if (step > window_start) {
      break;
    }

    window_start -= step;
  }

  return text_length;
}

/*
 * Searches with the bad character rule on ASCII letters compared without case.
 * Returns the first match index, or text_length if none.
 */
size_t boyer_moore_find_case_folded(const uint8_t *text, size_t text_length,
                                    const uint8_t *pattern,
                                    size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  int32_t last_occurrence[ALPHABET_SIZE];

  for (size_t i = 0; i < ALPHABET_SIZE; ++i) {
    last_occurrence[i] = -1;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    uint8_t pattern_character = pattern[i];

    if (pattern_character >= 'A' && pattern_character <= 'Z') {
      pattern_character = (uint8_t)(pattern_character + ('a' - 'A'));
    }

    last_occurrence[pattern_character] = (int32_t)i;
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

    uint8_t bad_character = text[window_start + j - 1];

    if (bad_character >= 'A' && bad_character <= 'Z') {
      bad_character = (uint8_t)(bad_character + ('a' - 'A'));
    }

    int32_t step = (int32_t)(j - 1) - last_occurrence[bad_character];
    window_start += (size_t)(step > 1 ? step : 1);
  }

  return text_length;
}

/*
 * Runs every Boyer-Moore search variant on the same generated text. Returns an
 * exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t text[TEXT_SIZE];
  uint8_t pattern[PATTERN_SIZE];
  int32_t last_occurrence[ALPHABET_SIZE];
  size_t distance[ALPHABET_SIZE];
  size_t direct_good_suffix_shift[PATTERN_SIZE];
  size_t border_position[PATTERN_SIZE + 1];
  size_t good_suffix_shift[PATTERN_SIZE + 1];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_SIZE; ++i) {
    text[i] = (uint8_t)('a' + ((i * 7u + seed) & 0x7u));
  }

  for (size_t i = 0; i < PATTERN_SIZE; ++i) {
    pattern[i] = (uint8_t)('a' + ((i * 3u + seed) & 0x7u));
  }

  text[28] = pattern[0];
  text[29] = pattern[1];
  text[30] = pattern[2];
  text[31] = pattern[3];
  text[32] = pattern[4];
  text[33] = pattern[5];

  boyer_moore_build_bad_char_last(pattern, PATTERN_SIZE, last_occurrence);
  boyer_moore_build_bad_char_distance(pattern, PATTERN_SIZE, distance);
  boyer_moore_build_good_suffix_direct(pattern, PATTERN_SIZE,
                                       direct_good_suffix_shift);

  size_t total = (size_t)(last_occurrence[pattern[0]] + 1) +
                 distance[pattern[0]] + direct_good_suffix_shift[4];

  total +=
      boyer_moore_find_bad_char_only(text, TEXT_SIZE, pattern, PATTERN_SIZE);
  total +=
      boyer_moore_find_good_suffix_only(text, TEXT_SIZE, pattern, PATTERN_SIZE,
                                        border_position, good_suffix_shift);
  total +=
      boyer_moore_find_combined_first(text, TEXT_SIZE, pattern, PATTERN_SIZE,
                                      border_position, good_suffix_shift);
  total +=
      boyer_moore_count_combined_overlap(text, TEXT_SIZE, pattern, PATTERN_SIZE,
                                         border_position, good_suffix_shift);
  total += boyer_moore_count_combined_nonoverlap(text, TEXT_SIZE, pattern,
                                                 PATTERN_SIZE, border_position,
                                                 good_suffix_shift);
  total += boyer_moore_find_galil_first(text, TEXT_SIZE, pattern, PATTERN_SIZE,
                                        border_position, good_suffix_shift);
  total +=
      boyer_moore_find_last_reverse(text, TEXT_SIZE, pattern, PATTERN_SIZE);
  total += boyer_moore_find_case_folded(text, TEXT_SIZE, pattern, PATTERN_SIZE);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
