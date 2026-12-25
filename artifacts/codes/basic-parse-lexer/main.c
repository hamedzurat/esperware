// @esw loop switch array char enum struct static_local switch_const
#include <stddef.h>
#include <stdint.h>

#define CHARACTER_TABLE_SIZE 256
#define SOURCE_SIZE 64
#define TOKEN_CAPACITY 64
#define KEYWORD_TABLE_SIZE 4u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u

#define KEYWORD_IF 1
#define KEYWORD_FOR 2
#define KEYWORD_LET 3
#define KEYWORD_ELSE 4
#define KEYWORD_WHILE 5

#define OPERATOR_ASSIGN 10
#define OPERATOR_LOGICAL_NOT 11
#define OPERATOR_LESS 12
#define OPERATOR_GREATER 13
#define OPERATOR_EQUAL 20
#define OPERATOR_NOT_EQUAL 21
#define OPERATOR_LESS_EQUAL 22
#define OPERATOR_GREATER_EQUAL 23
#define OPERATOR_LOGICAL_AND 24
#define OPERATOR_LOGICAL_OR 25

enum CharacterClass {
  CHARACTER_CLASS_OTHER = 0,
  CHARACTER_CLASS_WHITESPACE = 1,
  CHARACTER_CLASS_DIGIT = 2,
  CHARACTER_CLASS_ALPHA = 3,
  CHARACTER_CLASS_OPERATOR = 4,
  CHARACTER_CLASS_PUNCTUATION = 5
};

struct LexicalToken {
  uint8_t kind;
  uint16_t start_offset;
  uint16_t size;
  uint32_t value;
};

/*
 * Classifies a byte with a chain of comparisons.
 * Returns the CharacterClass of the byte.
 */
uint8_t classify_with_branches(uint8_t character) {
  if (character == ' ' || character == '\t' || character == '\n' ||
      character == '\r') {
    return CHARACTER_CLASS_WHITESPACE;
  }

  if (character >= '0' && character <= '9') {
    return CHARACTER_CLASS_DIGIT;
  }

  if ((character >= 'a' && character <= 'z') ||
      (character >= 'A' && character <= 'Z') || character == '_') {
    return CHARACTER_CLASS_ALPHA;
  }

  if (character == '+' || character == '-' || character == '*' ||
      character == '/' || character == '=' || character == '!' ||
      character == '<' || character == '>' || character == '&' ||
      character == '|') {
    return CHARACTER_CLASS_OPERATOR;
  }

  if (character == '(' || character == ')' || character == '{' ||
      character == '}' || character == ';' || character == ',') {
    return CHARACTER_CLASS_PUNCTUATION;
  }

  return CHARACTER_CLASS_OTHER;
}

/*
 * Classifies a byte by reading a precomputed lookup table.
 * Returns the CharacterClass stored for the byte.
 */
uint8_t classify_with_lookup_table(uint8_t character,
                                   const uint8_t *lookup_table) {
  return lookup_table[character];
}

/*
 * Classifies a byte with bit tests against 128-bit masks split into two 64-bit
 * halves. Returns the CharacterClass of the byte.
 */
uint8_t classify_with_bitmask(uint8_t character) {
  const uint64_t whitespace_mask_low = 0x0000000100002600ULL;
  const uint64_t digit_mask_low = 0x03ff000000000000ULL;
  const uint64_t operator_mask_low = 0x7000AC4200000000ULL;
  const uint64_t punctuation_mask_low = 0x0800130000000000ULL;

  if (character < 64u) {
    uint64_t character_bit = 1ULL << character;

    if (whitespace_mask_low & character_bit) {
      return CHARACTER_CLASS_WHITESPACE;
    }

    if (digit_mask_low & character_bit) {
      return CHARACTER_CLASS_DIGIT;
    }

    if (operator_mask_low & character_bit) {
      return CHARACTER_CLASS_OPERATOR;
    }

    if (punctuation_mask_low & character_bit) {
      return CHARACTER_CLASS_PUNCTUATION;
    }

    return CHARACTER_CLASS_OTHER;
  }

  if (character < 128u) {
    uint64_t character_bit = 1ULL << (character - 64u);
    const uint64_t alpha_mask_high = 0x07fffffe87fffffeULL;

    if (alpha_mask_high & character_bit) {
      return CHARACTER_CLASS_ALPHA;
    }

    if (character == '|') {
      return CHARACTER_CLASS_OPERATOR;
    }

    if (character == '{' || character == '}') {
      return CHARACTER_CLASS_PUNCTUATION;
    }
  }

  return CHARACTER_CLASS_OTHER;
}

/*
 * Advances past whitespace by indexing the source buffer.
 * Returns the first position at or after position that is not whitespace.
 */
size_t skip_whitespace_with_index(const uint8_t *source, size_t source_size,
                                  size_t position) {
  while (position < source_size) {
    uint8_t character = source[position];

    if (character != ' ' && character != '\t' && character != '\n' &&
        character != '\r') {
      break;
    }

    ++position;
  }

  return position;
}

/*
 * Advances past whitespace by walking a pointer through the source buffer.
 * Returns the first position at or after position that is not whitespace.
 */
size_t skip_whitespace_with_pointer(const uint8_t *source, size_t source_size,
                                    size_t position) {
  const uint8_t *end = source + source_size;
  const uint8_t *cursor = source + position;

  while (cursor < end && (*cursor == ' ' || *cursor == '\t' ||
                          *cursor == '\n' || *cursor == '\r')) {
    ++cursor;
  }

  return (size_t)(cursor - source);
}

/*
 * Scans an identifier by classifying each byte with branches.
 * Returns the position just after the identifier.
 */
size_t scan_identifier_with_index(const uint8_t *source, size_t source_size,
                                  size_t position) {
  while (position < source_size) {
    uint8_t character_class = classify_with_branches(source[position]);

    if (character_class != CHARACTER_CLASS_ALPHA &&
        character_class != CHARACTER_CLASS_DIGIT) {
      break;
    }

    ++position;
  }

  return position;
}

/*
 * Scans an identifier by classifying each byte with a lookup table.
 * Returns the position just after the identifier.
 */
size_t scan_identifier_with_lookup_table(const uint8_t *source,
                                         size_t source_size, size_t position,
                                         const uint8_t *lookup_table) {
  while (position < source_size) {
    uint8_t character_class = lookup_table[source[position]];

    if (character_class != CHARACTER_CLASS_ALPHA &&
        character_class != CHARACTER_CLASS_DIGIT) {
      break;
    }

    ++position;
  }

  return position;
}

/*
 * Parses decimal digits with value = value * 10 + digit.
 * Stores the number in output_value and returns the position just after the
 * digits.
 */
size_t scan_integer_with_multiply_add(const uint8_t *source, size_t source_size,
                                      size_t position, uint32_t *output_value) {
  uint32_t parsed_value = 0;

  while (position < source_size && source[position] >= '0' &&
         source[position] <= '9') {
    parsed_value = parsed_value * 10u + (uint32_t)(source[position] - '0');
    ++position;
  }

  *output_value = parsed_value;
  return position;
}

/*
 * Parses decimal digits with shifts and adds in place of multiplication.
 * Stores the number in output_value and returns the position just after the
 * digits.
 */
size_t scan_integer_with_shift_add(const uint8_t *source, size_t source_size,
                                   size_t position, uint32_t *output_value) {
  uint32_t parsed_value = 0;

  while (position < source_size && source[position] >= '0' &&
         source[position] <= '9') {
    parsed_value = (parsed_value << 3) + (parsed_value << 1) +
                   (uint32_t)(source[position] - '0');
    ++position;
  }

  *output_value = parsed_value;
  return position;
}

/*
 * Scans an operator with a nested switch on the first byte.
 * Stores the OPERATOR code in operator_code and returns the position just after
 * the operator.
 */
size_t scan_operator_with_nested_switch(const uint8_t *source,
                                        size_t source_size, size_t position,
                                        uint8_t *operator_code) {
  uint8_t first_character = source[position];
  uint8_t second_character =
      (position + 1u < source_size) ? source[position + 1u] : 0u;

  switch (first_character) {
  case '=':
    if (second_character == '=') {
      *operator_code = OPERATOR_EQUAL;
      return position + 2u;
    }

    *operator_code = OPERATOR_ASSIGN;
    return position + 1u;

  case '!':
    if (second_character == '=') {
      *operator_code = OPERATOR_NOT_EQUAL;
      return position + 2u;
    }

    *operator_code = OPERATOR_LOGICAL_NOT;
    return position + 1u;

  case '<':
    if (second_character == '=') {
      *operator_code = OPERATOR_LESS_EQUAL;
      return position + 2u;
    }

    *operator_code = OPERATOR_LESS;
    return position + 1u;

  case '>':
    if (second_character == '=') {
      *operator_code = OPERATOR_GREATER_EQUAL;
      return position + 2u;
    }

    *operator_code = OPERATOR_GREATER;
    return position + 1u;

  default:
    *operator_code = (uint8_t)(first_character & 0x1fu);
    return position + 1u;
  }
}

/*
 * Scans an operator by packing two bytes into one 16-bit value and comparing
 * it. Stores the OPERATOR code in operator_code and returns the position just
 * after the operator.
 */
size_t scan_operator_with_packed_compare(const uint8_t *source,
                                         size_t source_size, size_t position,
                                         uint8_t *operator_code) {
  uint8_t first_character = source[position];

  if (position + 1u < source_size) {
    uint16_t character_pair = (uint16_t)(((uint16_t)first_character << 8) |
                                         (uint16_t)source[position + 1u]);

    switch (character_pair) {
    case 0x3d3du:
      *operator_code = OPERATOR_EQUAL;
      return position + 2u;

    case 0x213du:
      *operator_code = OPERATOR_NOT_EQUAL;
      return position + 2u;

    case 0x3c3du:
      *operator_code = OPERATOR_LESS_EQUAL;
      return position + 2u;

    case 0x3e3du:
      *operator_code = OPERATOR_GREATER_EQUAL;
      return position + 2u;

    case 0x2626u:
      *operator_code = OPERATOR_LOGICAL_AND;
      return position + 2u;

    case 0x7c7cu:
      *operator_code = OPERATOR_LOGICAL_OR;
      return position + 2u;

    default:
      break;
    }
  }

  *operator_code = (uint8_t)(first_character & 0x1fu);
  return position + 1u;
}

/*
 * Looks up a keyword by its length, then compares its bytes with a switch.
 * Returns the KEYWORD id, or 0 if the bytes are not a keyword.
 */
uint8_t lookup_keyword_with_length_switch(const uint8_t *source,
                                          size_t source_size) {
  switch (source_size) {
  case 2:
    if (source[0] == 'i' && source[1] == 'f') {
      return KEYWORD_IF;
    }

    break;

  case 3:
    if (source[0] == 'f' && source[1] == 'o' && source[2] == 'r') {
      return KEYWORD_FOR;
    }

    if (source[0] == 'l' && source[1] == 'e' && source[2] == 't') {
      return KEYWORD_LET;
    }

    break;

  case 4:
    if (source[0] == 'e' && source[1] == 'l' && source[2] == 's' &&
        source[3] == 'e') {
      return KEYWORD_ELSE;
    }

    break;

  case 5:
    if (source[0] == 'w' && source[1] == 'h' && source[2] == 'i' &&
        source[3] == 'l' && source[4] == 'e') {
      return KEYWORD_WHILE;
    }

    break;

  default:
    break;
  }

  return 0;
}

/*
 * Looks up a keyword by hashing its bytes and probing a small table.
 * Returns the KEYWORD id, or 0 if the bytes are not a keyword.
 */
uint8_t lookup_keyword_with_hash_probe(const uint8_t *source,
                                       size_t source_size) {
  static const char *const keyword_words[KEYWORD_TABLE_SIZE] = {
      "if", "for", "else", "while"};
  static const uint8_t keyword_sizes[KEYWORD_TABLE_SIZE] = {2, 3, 4, 5};
  static const uint8_t keyword_ids[KEYWORD_TABLE_SIZE] = {
      KEYWORD_IF, KEYWORD_FOR, KEYWORD_ELSE, KEYWORD_WHILE};
  uint32_t hash_value = FNV_OFFSET_BASIS;

  for (size_t i = 0; i < source_size; ++i) {
    hash_value = (hash_value ^ source[i]) * FNV_PRIME;
  }

  uint32_t start_index = hash_value & (KEYWORD_TABLE_SIZE - 1u);

  for (uint32_t step = 0; step < KEYWORD_TABLE_SIZE; ++step) {
    uint32_t word_index = (start_index + step) & (KEYWORD_TABLE_SIZE - 1u);

    if (keyword_sizes[word_index] == source_size) {
      size_t character_index = 0;

      while (character_index < source_size &&
             source[character_index] ==
                 (uint8_t)keyword_words[word_index][character_index]) {
        ++character_index;
      }

      if (character_index == source_size) {
        return keyword_ids[word_index];
      }
    }
  }

  return 0;
}

/*
 * Tokenizes the source, choosing each token's kind with a switch.
 * Returns the number of tokens written to output_tokens.
 */
size_t tokenize_with_switch(const uint8_t *source, size_t source_size,
                            struct LexicalToken *output_tokens,
                            size_t token_capacity) {
  size_t position = 0;
  size_t token_count = 0;

  while (position < source_size && token_count < token_capacity) {
    position = skip_whitespace_with_index(source, source_size, position);

    if (position >= source_size) {
      break;
    }

    uint8_t character_class = classify_with_branches(source[position]);
    struct LexicalToken token = {character_class, (uint16_t)position, 1, 0};

    switch (character_class) {
    case CHARACTER_CLASS_ALPHA: {
      size_t end_position =
          scan_identifier_with_index(source, source_size, position);

      token.size = (uint16_t)(end_position - position);
      token.value =
          lookup_keyword_with_length_switch(source + position, token.size);
      position = end_position;
      break;
    }

    case CHARACTER_CLASS_DIGIT: {
      size_t end_position = scan_integer_with_multiply_add(
          source, source_size, position, &token.value);

      token.size = (uint16_t)(end_position - position);
      position = end_position;
      break;
    }

    case CHARACTER_CLASS_OPERATOR: {
      uint8_t operator_code = 0;
      size_t end_position = scan_operator_with_nested_switch(
          source, source_size, position, &operator_code);

      token.size = (uint16_t)(end_position - position);
      token.value = operator_code;
      position = end_position;
      break;
    }

    default:
      token.value = source[position];
      ++position;
      break;
    }

    output_tokens[token_count++] = token;
  }

  return token_count;
}

/*
 * Tokenizes the source, using lookup tables and packed comparisons for each
 * token kind. Returns the number of tokens written to output_tokens.
 */
size_t tokenize_with_lookup_table(const uint8_t *source, size_t source_size,
                                  const uint8_t *lookup_table,
                                  struct LexicalToken *output_tokens,
                                  size_t token_capacity) {
  size_t position = 0;
  size_t token_count = 0;

  while (position < source_size && token_count < token_capacity) {
    position = skip_whitespace_with_pointer(source, source_size, position);

    if (position >= source_size) {
      break;
    }

    uint8_t character_class = lookup_table[source[position]];
    struct LexicalToken token = {character_class, (uint16_t)position, 1, 0};

    switch (character_class) {
    case CHARACTER_CLASS_ALPHA: {
      size_t end_position = scan_identifier_with_lookup_table(
          source, source_size, position, lookup_table);

      token.size = (uint16_t)(end_position - position);
      token.value =
          lookup_keyword_with_hash_probe(source + position, token.size);
      position = end_position;
      break;
    }

    case CHARACTER_CLASS_DIGIT: {
      size_t end_position = scan_integer_with_shift_add(source, source_size,
                                                        position, &token.value);

      token.size = (uint16_t)(end_position - position);
      position = end_position;
      break;
    }

    case CHARACTER_CLASS_OPERATOR: {
      uint8_t operator_code = 0;
      size_t end_position = scan_operator_with_packed_compare(
          source, source_size, position, &operator_code);

      token.size = (uint16_t)(end_position - position);
      token.value = operator_code;
      position = end_position;
      break;
    }

    default:
      token.value = source[position];
      ++position;
      break;
    }

    output_tokens[token_count++] = token;
  }

  return token_count;
}

/*
 * Decodes pairs of hexadecimal digits into bytes, such as a LoRa payload
 * string. Returns the number of bytes written, or 0 if the length is odd or a
 * character is not a hex digit. On error, output_bytes may be partly written.
 */
size_t decode_hexadecimal_bytes(const uint8_t *source, size_t source_size,
                                uint8_t *output_bytes, size_t output_capacity) {
  size_t byte_count = source_size / 2u;

  if (source_size % 2u != 0u || byte_count > output_capacity) {
    return 0;
  }

  for (size_t byte_index = 0; byte_index < byte_count; ++byte_index) {
    uint8_t decoded_byte = 0;

    for (size_t nibble_index = 0; nibble_index < 2u; ++nibble_index) {
      uint8_t character = source[2u * byte_index + nibble_index];
      uint8_t digit_value = 0;

      if (character >= '0' && character <= '9') {
        digit_value = (uint8_t)(character - '0');
      } else if (character >= 'a' && character <= 'f') {
        digit_value = (uint8_t)(character - 'a' + 10u);
      } else if (character >= 'A' && character <= 'F') {
        digit_value = (uint8_t)(character - 'A' + 10u);
      } else {
        return 0;
      }

      decoded_byte = (uint8_t)((decoded_byte << 4) | digit_value);
    }

    output_bytes[byte_index] = decoded_byte;
  }

  return byte_count;
}

/*
 * Runs both tokenizers on the same generated source and builds an exit code
 * from their output. Returns a value from 0 to 128, with 1 added if argv[0] is
 * an empty string.
 */
int main(int argc, char **argv) {
  uint8_t lookup_table[CHARACTER_TABLE_SIZE];
  uint32_t accumulator = 0;

  for (size_t i = 0; i < CHARACTER_TABLE_SIZE; ++i) {
    uint8_t branch_class = classify_with_branches((uint8_t)i);
    uint8_t bitmask_class = classify_with_bitmask((uint8_t)i);

    lookup_table[i] = branch_class;
    accumulator += (uint32_t)(branch_class ^ bitmask_class);
  }

  const uint8_t seed_text[] =
      "if x1 == 42 let y = x1 + 7; else while (y >= 0) y--;";
  uint8_t source[SOURCE_SIZE];
  size_t source_size = sizeof(source);
  uint8_t digit_offset = (uint8_t)((unsigned)argc & 0x7u);

  for (size_t i = 0; i < source_size; ++i) {
    uint8_t character = seed_text[i % (sizeof(seed_text) - 1u)];

    if (character >= '0' && character <= '9') {
      character =
          (uint8_t)('0' + (((unsigned)(character - '0') + digit_offset) % 10u));
    }

    source[i] = character;
  }

  accumulator += classify_with_lookup_table(source[argc & 0x3f], lookup_table);

  const uint8_t hex_digits[] = "0123456789ABCDEF";
  uint8_t hex_text[16];
  uint8_t payload_bytes[8];

  for (size_t i = 0; i < sizeof(hex_text); ++i) {
    hex_text[i] = hex_digits[(accumulator + i) & 0xfu];
  }

  accumulator += decode_hexadecimal_bytes(hex_text, sizeof(hex_text),
                                          payload_bytes, sizeof(payload_bytes));

  struct LexicalToken switch_tokens[TOKEN_CAPACITY];
  struct LexicalToken table_tokens[TOKEN_CAPACITY];
  size_t switch_token_count =
      tokenize_with_switch(source, source_size, switch_tokens, TOKEN_CAPACITY);
  size_t table_token_count = tokenize_with_lookup_table(
      source, source_size, lookup_table, table_tokens, TOKEN_CAPACITY);

  for (size_t i = 0; i < switch_token_count; ++i) {
    accumulator +=
        switch_tokens[i].value + switch_tokens[i].kind + switch_tokens[i].size;
  }

  for (size_t i = 0; i < table_token_count; ++i) {
    accumulator ^= (table_tokens[i].value << 1) + table_tokens[i].kind;
  }

  return (int)((accumulator +
                (uint32_t)(switch_token_count ^ table_token_count)) &
               0x7fu) +
         (argv[0][0] == 0);
}
