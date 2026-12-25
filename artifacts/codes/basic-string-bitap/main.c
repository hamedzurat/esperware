// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define BYTE_VALUE_COUNT 256
#define MAX_PATTERN_LENGTH 64
#define MAX_ERRORS 8
#define TEXT_LENGTH 64
#define PATTERN_LENGTH 6

/*
 * Builds the Shift-And masks: bit i of mask[byte] is set when pattern[i] equals
 * byte.
 */
void bitap_build_shift_and_mask(const uint8_t *pattern, size_t pattern_length,
                                uint64_t mask[BYTE_VALUE_COUNT]) {
  for (size_t i = 0; i < BYTE_VALUE_COUNT; ++i) {
    mask[i] = 0;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    mask[pattern[i]] |= (1ULL << i);
  }
}

/*
 * Builds the Shift-Or masks: bit i of mask[byte] is cleared when pattern[i]
 * equals byte.
 */
void bitap_build_shift_or_mask(const uint8_t *pattern, size_t pattern_length,
                               uint64_t mask[BYTE_VALUE_COUNT]) {
  for (size_t i = 0; i < BYTE_VALUE_COUNT; ++i) {
    mask[i] = UINT64_MAX;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    mask[pattern[i]] &= ~(1ULL << i);
  }
}

/*
 * Finds the first match of the pattern with Shift-And.
 * Returns the match start, or text_length if there is no match.
 */
size_t bitap_find_shift_and(const uint8_t *text, size_t text_length,
                            const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_and_mask(pattern, pattern_length, mask);

  uint64_t state = 0;
  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    state = ((state << 1) | 1ULL) & mask[text[i]];

    if ((state & match_bit) != 0) {
      return i + 1 - pattern_length;
    }
  }

  return text_length;
}

/*
 * Finds the first match of the pattern with Shift-Or.
 * Returns the match start, or text_length if there is no match.
 */
size_t bitap_find_shift_or(const uint8_t *text, size_t text_length,
                           const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_or_mask(pattern, pattern_length, mask);

  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    state = (state << 1) | mask[text[i]];

    if ((state & match_bit) == 0) {
      return i + 1 - pattern_length;
    }
  }

  return text_length;
}

/*
 * Counts the positions where the pattern ends in the text, using Shift-Or.
 * Returns the count, or 0 if the pattern length is 0 or too long.
 */
size_t bitap_count_shift_or(const uint8_t *text, size_t text_length,
                            const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > MAX_PATTERN_LENGTH) {
    return 0;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_or_mask(pattern, pattern_length, mask);

  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (pattern_length - 1);
  size_t match_count = 0;

  for (size_t i = 0; i < text_length; ++i) {
    state = (state << 1) | mask[text[i]];

    if ((state & match_bit) == 0) {
      ++match_count;
    }
  }

  return match_count;
}

/*
 * Finds the first match of the pattern with Shift-Or, walking the text with a
 * pointer. Returns the match start, or text_length if there is no match.
 */
size_t bitap_find_shift_or_with_pointers(const uint8_t *text,
                                         size_t text_length,
                                         const uint8_t *pattern,
                                         size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_or_mask(pattern, pattern_length, mask);

  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (pattern_length - 1);
  const uint8_t *text_end = text + text_length;

  for (const uint8_t *text_pointer = text; text_pointer != text_end;
       ++text_pointer) {
    state = (state << 1) | mask[*text_pointer];

    if ((state & match_bit) == 0) {
      return (size_t)(text_pointer - text) + 1 - pattern_length;
    }
  }

  return text_length;
}

/*
 * Finds the first match of the pattern, ignoring ASCII letter case.
 * Returns the match start, or text_length if there is no match.
 */
size_t bitap_find_case_folded(const uint8_t *text, size_t text_length,
                              const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  for (size_t i = 0; i < BYTE_VALUE_COUNT; ++i) {
    mask[i] = UINT64_MAX;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    uint8_t character = pattern[i];

    if (character >= 'A' && character <= 'Z') {
      character = (uint8_t)(character + ('a' - 'A'));
    }

    mask[character] &= ~(1ULL << i);

    if (character >= 'a' && character <= 'z') {
      mask[(uint8_t)(character - ('a' - 'A'))] &= ~(1ULL << i);
    }
  }

  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    state = (state << 1) | mask[text[i]];

    if ((state & match_bit) == 0) {
      return i + 1 - pattern_length;
    }
  }

  return text_length;
}

/*
 * Finds the first match of a pattern where '?' matches any byte, using
 * Shift-Or. Returns the match start, or text_length if there is no match.
 */
size_t bitap_find_question_mark_wildcard(const uint8_t *text,
                                         size_t text_length,
                                         const uint8_t *pattern,
                                         size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  for (size_t i = 0; i < BYTE_VALUE_COUNT; ++i) {
    mask[i] = UINT64_MAX;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    uint64_t bit_clear_mask = ~(1ULL << i);

    if (pattern[i] == '?') {
      for (size_t byte_value = 0; byte_value < BYTE_VALUE_COUNT; ++byte_value) {
        mask[byte_value] &= bit_clear_mask;
      }
    } else {
      mask[pattern[i]] &= bit_clear_mask;
    }
  }

  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    state = (state << 1) | mask[text[i]];

    if ((state & match_bit) == 0) {
      return i + 1 - pattern_length;
    }
  }

  return text_length;
}

/*
 * Finds the first match of a pattern where '#' matches any decimal digit, using
 * Shift-Or. Returns the match start, or text_length if there is no match.
 */
size_t bitap_find_digit_class(const uint8_t *text, size_t text_length,
                              const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  for (size_t i = 0; i < BYTE_VALUE_COUNT; ++i) {
    mask[i] = UINT64_MAX;
  }

  for (size_t i = 0; i < pattern_length; ++i) {
    uint64_t bit_clear_mask = ~(1ULL << i);

    if (pattern[i] == '#') {
      for (size_t digit_character = '0'; digit_character <= '9';
           ++digit_character) {
        mask[digit_character] &= bit_clear_mask;
      }
    } else {
      mask[pattern[i]] &= bit_clear_mask;
    }
  }

  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    state = (state << 1) | mask[text[i]];

    if ((state & match_bit) == 0) {
      return i + 1 - pattern_length;
    }
  }

  return text_length;
}

/*
 * Finds the first approximate match with at most max_errors substitutions,
 * using Wu-Manber style states. Returns the match start, or text_length if
 * there is no match.
 */
size_t bitap_find_fuzzy_substitution(const uint8_t *text, size_t text_length,
                                     const uint8_t *pattern,
                                     size_t pattern_length, size_t max_errors) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH || max_errors > MAX_ERRORS) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_or_mask(pattern, pattern_length, mask);

  uint64_t error_states[MAX_ERRORS + 1];

  for (size_t error_count = 0; error_count <= max_errors; ++error_count) {
    error_states[error_count] = UINT64_MAX;
  }

  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    uint64_t previous_state = error_states[0];
    uint64_t char_mask = mask[text[i]];

    error_states[0] = (error_states[0] << 1) | char_mask;

    for (size_t error_count = 1; error_count <= max_errors; ++error_count) {
      uint64_t saved_state = error_states[error_count];

      error_states[error_count] =
          ((error_states[error_count] << 1) | char_mask) &
          (previous_state << 1);
      previous_state = saved_state;
    }

    if ((error_states[max_errors] & match_bit) == 0) {
      return (i + 1 >= pattern_length) ? (i + 1 - pattern_length) : 0;
    }
  }

  return text_length;
}

/*
 * Finds the end of the first approximate match with at most max_errors edits
 * (insert, delete or substitute). Returns the index of the last matched text
 * byte, or text_length if there is no match.
 */
size_t bitap_find_fuzzy_edit(const uint8_t *text, size_t text_length,
                             const uint8_t *pattern, size_t pattern_length,
                             size_t max_errors) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH || max_errors > MAX_ERRORS) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_or_mask(pattern, pattern_length, mask);

  uint64_t error_states[MAX_ERRORS + 1];

  for (size_t error_count = 0; error_count <= max_errors; ++error_count) {
    error_states[error_count] = UINT64_MAX << error_count;
  }

  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    uint64_t previous_old_state = error_states[0];
    uint64_t char_mask = mask[text[i]];

    error_states[0] = (error_states[0] << 1) | char_mask;

    for (size_t error_count = 1; error_count <= max_errors; ++error_count) {
      uint64_t current_old_state = error_states[error_count];
      uint64_t exact_match_state = (current_old_state << 1) | char_mask;
      uint64_t insertion_substitution_state =
          (previous_old_state << 1) & previous_old_state;
      uint64_t deletion_state = error_states[error_count - 1] << 1;

      error_states[error_count] =
          exact_match_state & insertion_substitution_state & deletion_state;
      previous_old_state = current_old_state;
    }

    if ((error_states[max_errors] & match_bit) == 0) {
      return i;
    }
  }

  return text_length;
}

/*
 * Finds the end of the first approximate match with at most one edit.
 * Returns the index of the last matched text byte, or text_length if there is
 * no match.
 */
size_t bitap_find_fuzzy_one_error(const uint8_t *text, size_t text_length,
                                  const uint8_t *pattern,
                                  size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > MAX_PATTERN_LENGTH) {
    return text_length;
  }

  uint64_t mask[BYTE_VALUE_COUNT];

  bitap_build_shift_or_mask(pattern, pattern_length, mask);

  uint64_t exact_state = UINT64_MAX;
  uint64_t one_error_state = UINT64_MAX << 1;
  uint64_t match_bit = 1ULL << (pattern_length - 1);

  for (size_t i = 0; i < text_length; ++i) {
    uint64_t old_exact_state = exact_state;
    uint64_t char_mask = mask[text[i]];

    exact_state = (exact_state << 1) | char_mask;
    one_error_state = ((one_error_state << 1) | char_mask) &
                      (old_exact_state << 1) & old_exact_state &
                      (exact_state << 1);

    if ((one_error_state & match_bit) == 0) {
      return i;
    }
  }

  return text_length;
}

/*
 * Runs every bitap search on generated text and patterns, and returns an exit
 * code derived from the checksum.
 */
int main(int argc, char **argv) {
  uint8_t text[TEXT_LENGTH];
  uint8_t pattern[PATTERN_LENGTH];
  uint8_t question_pattern[PATTERN_LENGTH];
  uint8_t digit_pattern[PATTERN_LENGTH];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    uint8_t character = (uint8_t)('a' + ((i * 5u + seed) & 0xfu));

    if ((i & 0x7u) == 0u) {
      character = (uint8_t)(character - ('a' - 'A'));
    }

    text[i] = character;
  }

  for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
    pattern[i] = (uint8_t)('a' + ((i * 3u + seed) & 0xfu));
    question_pattern[i] = pattern[i];
    digit_pattern[i] = pattern[i];
  }

  question_pattern[2] = '?';
  digit_pattern[3] = '#';
  text[22] = pattern[0];
  text[23] = pattern[1];
  text[24] = pattern[2];
  text[25] = '5';
  text[26] = pattern[4];
  text[27] = pattern[5];

  size_t checksum = 0;

  checksum += bitap_find_shift_and(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  checksum += bitap_find_shift_or(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  checksum += bitap_count_shift_or(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  checksum += bitap_find_shift_or_with_pointers(text, TEXT_LENGTH, pattern,
                                                PATTERN_LENGTH);
  checksum +=
      bitap_find_case_folded(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  checksum += bitap_find_question_mark_wildcard(
      text, TEXT_LENGTH, question_pattern, PATTERN_LENGTH);
  checksum +=
      bitap_find_digit_class(text, TEXT_LENGTH, digit_pattern, PATTERN_LENGTH);
  checksum += bitap_find_fuzzy_substitution(text, TEXT_LENGTH, pattern,
                                            PATTERN_LENGTH, 1);
  checksum +=
      bitap_find_fuzzy_edit(text, TEXT_LENGTH, pattern, PATTERN_LENGTH, 2);
  checksum +=
      bitap_find_fuzzy_one_error(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
