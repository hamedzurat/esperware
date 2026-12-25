// @esw loop switch signed array static_local switch_const
#include <stddef.h>
#include <stdint.h>

#define SOUNDEX_CODE_LENGTH 4
#define LETTER_COUNT 26u
#define NAME_LENGTH 12
#define GROUP_NAME_COUNT 6
#define GROUP_NAME_STRIDE 8
#define EXTENDED_OUTPUT_CAPACITY 12
#define REFINED_OUTPUT_CAPACITY 16

/*
 * Maps one letter to its Soundex digit using a switch statement.
 * Returns the digit character, or '0' for vowels and all other characters.
 */
uint8_t soundex_map_switch(uint8_t character) {
  if (character >= 'a' && character <= 'z') {
    character = (uint8_t)(character - ('a' - 'A'));
  }

  switch (character) {
  case 'B':
  case 'F':
  case 'P':
  case 'V':
    return '1';
  case 'C':
  case 'G':
  case 'J':
  case 'K':
  case 'Q':
  case 'S':
  case 'X':
  case 'Z':
    return '2';
  case 'D':
  case 'T':
    return '3';
  case 'L':
    return '4';
  case 'M':
  case 'N':
    return '5';
  case 'R':
    return '6';
  default:
    return '0';
  }
}

/*
 * Maps one letter to its Soundex digit using a lookup table.
 * Returns the digit character, or '0' for vowels and all other characters.
 */
uint8_t soundex_map_lookup_table(uint8_t character) {
  static const uint8_t lookup_table[LETTER_COUNT] = {
      '0', '1', '2', '3', '0', '1', '2', '0', '0', '2', '2', '4', '5',
      '5', '0', '1', '2', '6', '2', '3', '0', '1', '0', '2', '0', '2'};

  if (character >= 'a' && character <= 'z') {
    character = (uint8_t)(character - ('a' - 'A'));
  }

  if (character < 'A' || character > 'Z') {
    return '0';
  }

  return lookup_table[character - 'A'];
}

/*
 * Maps one letter to its refined digit using a lookup table.
 * Returns the refined digit character, or '0' for vowels and all other
 * characters.
 */
uint8_t soundex_map_refined(uint8_t character) {
  static const uint8_t lookup_table[LETTER_COUNT] = {
      '0', '1', '3', '6', '0', '2', '4', '0', '0', '4', '3', '7', '8',
      '8', '0', '1', '5', '9', '3', '6', '0', '2', '0', '5', '0', '5'};

  if (character >= 'a' && character <= 'z') {
    character = (uint8_t)(character - ('a' - 'A'));
  }

  if (character < 'A' || character > 'Z') {
    return '0';
  }

  return lookup_table[character - 'A'];
}

/*
 * Encodes a name, skipping H and W and collapsing repeated digits.
 * Writes SOUNDEX_CODE_LENGTH characters into output_code.
 */
void soundex_encode_skipping_h_and_w(const uint8_t *name, size_t name_length,
                                     uint8_t output_code[SOUNDEX_CODE_LENGTH]) {
  output_code[0] = '0';
  output_code[1] = '0';
  output_code[2] = '0';
  output_code[3] = '0';
  if (name_length == 0) {
    return;
  }

  uint8_t first_character = name[0];
  if (first_character >= 'a' && first_character <= 'z') {
    first_character = (uint8_t)(first_character - ('a' - 'A'));
  }

  output_code[0] = first_character;
  uint8_t previous_code = soundex_map_lookup_table(first_character);
  size_t output_index = 1;
  for (size_t i = 1; i < name_length && output_index < SOUNDEX_CODE_LENGTH;
       ++i) {
    uint8_t character = name[i];
    if (character >= 'a' && character <= 'z') {
      character = (uint8_t)(character - ('a' - 'A'));
    }

    if (character == 'H' || character == 'W') {
      continue;
    }

    uint8_t code = soundex_map_lookup_table(character);
    if (code != '0' && code != previous_code) {
      output_code[output_index++] = code;
    }

    previous_code = code;
  }
}

/*
 * Encodes a name using the switch-based digit map, collapsing repeated digits.
 * Writes SOUNDEX_CODE_LENGTH characters into output_code.
 */
void soundex_encode_separating_vowels(
    const uint8_t *name, size_t name_length,
    uint8_t output_code[SOUNDEX_CODE_LENGTH]) {
  output_code[0] = '0';
  output_code[1] = '0';
  output_code[2] = '0';
  output_code[3] = '0';
  if (name_length == 0) {
    return;
  }

  uint8_t first_character = name[0];
  if (first_character >= 'a' && first_character <= 'z') {
    first_character = (uint8_t)(first_character - ('a' - 'A'));
  }

  output_code[0] = first_character;
  uint8_t previous_code = soundex_map_switch(first_character);
  size_t output_index = 1;
  for (size_t i = 1; i < name_length && output_index < SOUNDEX_CODE_LENGTH;
       ++i) {
    uint8_t code = soundex_map_switch(name[i]);
    if (code != '0' && code != previous_code) {
      output_code[output_index++] = code;
    }

    previous_code = code;
  }
}

/*
 * Encodes a name and packs its four code characters into one 32-bit value.
 * Returns the packed code, with the first character in the highest byte.
 */
uint32_t soundex_encode_packed_u32(const uint8_t *name, size_t name_length) {
  uint8_t encoded_code[SOUNDEX_CODE_LENGTH];
  soundex_encode_skipping_h_and_w(name, name_length, encoded_code);
  return ((uint32_t)encoded_code[0] << 24) | ((uint32_t)encoded_code[1] << 16) |
         ((uint32_t)encoded_code[2] << 8) | (uint32_t)encoded_code[3];
}

/*
 * Encodes a name into a caller buffer of any capacity, skipping H and W.
 * Returns the number of characters written.
 */
size_t soundex_encode_extended(const uint8_t *name, size_t name_length,
                               uint8_t *output, size_t output_capacity) {
  if (name_length == 0 || output_capacity == 0) {
    return 0;
  }

  uint8_t first_character = name[0];
  if (first_character >= 'a' && first_character <= 'z') {
    first_character = (uint8_t)(first_character - ('a' - 'A'));
  }

  output[0] = first_character;
  uint8_t previous_code = soundex_map_lookup_table(first_character);
  size_t output_index = 1;
  for (size_t i = 1; i < name_length && output_index < output_capacity; ++i) {
    uint8_t character = name[i];
    if (character >= 'a' && character <= 'z') {
      character = (uint8_t)(character - ('a' - 'A'));
    }

    if (character == 'H' || character == 'W') {
      continue;
    }

    uint8_t code = soundex_map_lookup_table(character);
    if (code != '0' && code != previous_code) {
      output[output_index++] = code;
    }

    previous_code = code;
  }

  return output_index;
}

/*
 * Encodes a name with the refined map, writing a digit whenever it differs from
 * the previous one. Returns the number of characters written.
 */
size_t soundex_encode_refined(const uint8_t *name, size_t name_length,
                              uint8_t *output, size_t output_capacity) {
  if (name_length == 0 || output_capacity == 0) {
    return 0;
  }

  uint8_t first_character = name[0];
  if (first_character >= 'a' && first_character <= 'z') {
    first_character = (uint8_t)(first_character - ('a' - 'A'));
  }

  output[0] = first_character;
  uint8_t previous_code = 0;
  size_t output_index = 1;
  for (size_t i = 0; i < name_length && output_index < output_capacity; ++i) {
    uint8_t code = soundex_map_refined(name[i]);
    if (i == 0 || code != previous_code) {
      output[output_index++] = code;
    }

    previous_code = code;
  }

  return output_index;
}

/*
 * Encodes a name after skipping any leading non-letters and ignoring
 * non-letters after that. Writes SOUNDEX_CODE_LENGTH characters into
 * output_code.
 */
void soundex_encode_filtering_non_alpha(
    const uint8_t *name, size_t name_length,
    uint8_t output_code[SOUNDEX_CODE_LENGTH]) {
  output_code[0] = '0';
  output_code[1] = '0';
  output_code[2] = '0';
  output_code[3] = '0';
  size_t position = 0;
  while (position < name_length) {
    uint8_t character = name[position];
    if ((character >= 'A' && character <= 'Z') ||
        (character >= 'a' && character <= 'z')) {
      break;
    }

    ++position;
  }

  if (position == name_length) {
    return;
  }

  uint8_t first_character = name[position];
  ++position;
  if (first_character >= 'a' && first_character <= 'z') {
    first_character = (uint8_t)(first_character - ('a' - 'A'));
  }

  output_code[0] = first_character;
  uint8_t previous_code = soundex_map_lookup_table(first_character);
  size_t output_index = 1;
  for (; position < name_length && output_index < SOUNDEX_CODE_LENGTH;
       ++position) {
    uint8_t character = name[position];
    if (!((character >= 'A' && character <= 'Z') ||
          (character >= 'a' && character <= 'z'))) {
      continue;
    }

    if (character >= 'a' && character <= 'z') {
      character = (uint8_t)(character - ('a' - 'A'));
    }

    if (character == 'H' || character == 'W') {
      continue;
    }

    uint8_t code = soundex_map_lookup_table(character);
    if (code != '0' && code != previous_code) {
      output_code[output_index++] = code;
    }

    previous_code = code;
  }
}

/*
 * Compares two encoded names exactly.
 * Returns 1 if all four characters match, otherwise 0.
 */
int soundex_match_exact(const uint8_t first_code[SOUNDEX_CODE_LENGTH],
                        const uint8_t second_code[SOUNDEX_CODE_LENGTH]) {
  uint8_t difference_bits = (uint8_t)((first_code[0] ^ second_code[0]) |
                                      (first_code[1] ^ second_code[1]) |
                                      (first_code[2] ^ second_code[2]) |
                                      (first_code[3] ^ second_code[3]));
  return difference_bits == 0;
}

/*
 * Counts how many of the four code positions match between two encoded names.
 * Returns a value from 0 to SOUNDEX_CODE_LENGTH.
 */
size_t soundex_match_score(const uint8_t first_code[SOUNDEX_CODE_LENGTH],
                           const uint8_t second_code[SOUNDEX_CODE_LENGTH]) {
  size_t score = 0;
  for (size_t i = 0; i < SOUNDEX_CODE_LENGTH; ++i) {
    score += (size_t)(first_code[i] == second_code[i]);
  }

  return score;
}

/*
 * Counts the names in a fixed-stride group whose packed Soundex code equals
 * target_code. Returns the number of matching names.
 */
size_t soundex_count_group_hits(uint32_t target_code,
                                const uint8_t *group_names, size_t name_count,
                                size_t name_stride) {
  size_t hit_count = 0;
  for (size_t i = 0; i < name_count; ++i) {
    if (soundex_encode_packed_u32(group_names + i * name_stride, name_stride) ==
        target_code) {
      ++hit_count;
    }
  }

  return hit_count;
}

/*
 * Runs every Soundex variant on generated names.
 * Returns an exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t first_name[NAME_LENGTH];
  uint8_t second_name[NAME_LENGTH];
  uint8_t group_names[GROUP_NAME_COUNT * GROUP_NAME_STRIDE];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < NAME_LENGTH; ++i) {
    first_name[i] = (uint8_t)('a' + ((i * 5u + seed) % LETTER_COUNT));
    second_name[i] = (i == 0)
                         ? first_name[0]
                         : (uint8_t)('A' + ((i * 7u + seed) % LETTER_COUNT));
  }

  first_name[0] = '1';
  for (size_t group_index = 0; group_index < GROUP_NAME_COUNT; ++group_index) {
    for (size_t i = 0; i < GROUP_NAME_STRIDE; ++i) {
      size_t letter_offset = group_index * 3u + i * 5u + seed;
      group_names[group_index * GROUP_NAME_STRIDE + i] =
          (uint8_t)('a' + (letter_offset % LETTER_COUNT));
    }
  }

  uint8_t first_code[SOUNDEX_CODE_LENGTH];
  uint8_t second_code[SOUNDEX_CODE_LENGTH];
  uint8_t third_code[SOUNDEX_CODE_LENGTH];
  uint8_t fourth_code[SOUNDEX_CODE_LENGTH];
  soundex_encode_skipping_h_and_w(first_name, NAME_LENGTH, first_code);
  soundex_encode_separating_vowels(second_name, NAME_LENGTH, second_code);
  soundex_encode_filtering_non_alpha(first_name, NAME_LENGTH, third_code);
  soundex_encode_skipping_h_and_w(second_name, NAME_LENGTH, fourth_code);
  uint32_t first_packed = soundex_encode_packed_u32(first_name, NAME_LENGTH);
  uint32_t second_packed = soundex_encode_packed_u32(second_name, NAME_LENGTH);

  size_t accumulator = (size_t)(first_packed ^ second_packed);
  accumulator += soundex_map_switch(first_name[3]);
  accumulator += soundex_map_lookup_table(second_name[3]);
  accumulator += soundex_map_refined(second_name[4]);

  uint8_t extended_output[EXTENDED_OUTPUT_CAPACITY] = {0};
  accumulator +=
      soundex_encode_extended(second_name, NAME_LENGTH, extended_output,
                              EXTENDED_OUTPUT_CAPACITY) +
      extended_output[1];

  uint8_t refined_output[REFINED_OUTPUT_CAPACITY] = {0};
  accumulator +=
      soundex_encode_refined(second_name, NAME_LENGTH, refined_output,
                             REFINED_OUTPUT_CAPACITY) +
      refined_output[2];
  accumulator += (size_t)soundex_match_exact(first_code, second_code);
  accumulator += soundex_match_score(third_code, fourth_code);
  accumulator += soundex_count_group_hits(second_packed, group_names,
                                          GROUP_NAME_COUNT, GROUP_NAME_STRIDE);
  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
