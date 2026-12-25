// @esw loop switch signed array char enum static_local
#include <stddef.h>
#include <stdint.h>

#define TERMINAL_COUNT 8
#define NONTERMINAL_COUNT 5
#define NONTERMINAL_BASE 16
#define PARSE_TABLE_SIZE (NONTERMINAL_COUNT * TERMINAL_COUNT)
#define STACK_CAPACITY 64
#define VALID_TOKEN_COUNT 11
#define INVALID_TOKEN_COUNT 7
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u

enum Ll1Symbol {
  LL1_SYMBOL_NUMBER = 0,
  LL1_SYMBOL_ADD = 1,
  LL1_SYMBOL_SUBTRACT = 2,
  LL1_SYMBOL_MULTIPLY = 3,
  LL1_SYMBOL_DIVIDE = 4,
  LL1_SYMBOL_LEFT_PARENTHESIS = 5,
  LL1_SYMBOL_RIGHT_PARENTHESIS = 6,
  LL1_SYMBOL_END_OF_INPUT = 7,
  LL1_SYMBOL_EXPRESSION = NONTERMINAL_BASE,
  LL1_SYMBOL_EXPRESSION_PRIME = NONTERMINAL_BASE + 1,
  LL1_SYMBOL_TERM = NONTERMINAL_BASE + 2,
  LL1_SYMBOL_TERM_PRIME = NONTERMINAL_BASE + 3,
  LL1_SYMBOL_FACTOR = NONTERMINAL_BASE + 4
};

/*
 * Reports whether a nonterminal can derive the empty string.
 * Returns 1 for the primed nonterminals, otherwise 0.
 */
uint8_t ll1_is_nullable(uint8_t nonterminal) {
  return (nonterminal == 1u || nonterminal == 3u) ? 1u : 0u;
}

/*
 * Returns the bit mask of terminals that can start a nonterminal's derivation.
 * Returns 0 for an out-of-range nonterminal.
 */
uint8_t ll1_first_set_mask(uint8_t nonterminal) {
  static const uint8_t first_sets[NONTERMINAL_COUNT] = {
      (1u << LL1_SYMBOL_NUMBER) | (1u << LL1_SYMBOL_LEFT_PARENTHESIS),
      (1u << LL1_SYMBOL_ADD) | (1u << LL1_SYMBOL_SUBTRACT),
      (1u << LL1_SYMBOL_NUMBER) | (1u << LL1_SYMBOL_LEFT_PARENTHESIS),
      (1u << LL1_SYMBOL_MULTIPLY) | (1u << LL1_SYMBOL_DIVIDE),
      (1u << LL1_SYMBOL_NUMBER) | (1u << LL1_SYMBOL_LEFT_PARENTHESIS)};

  return nonterminal < NONTERMINAL_COUNT ? first_sets[nonterminal] : 0u;
}

/*
 * Returns the bit mask of terminals that can follow a nonterminal in a
 * derivation. Returns 0 for an out-of-range nonterminal.
 */
uint8_t ll1_follow_set_mask(uint8_t nonterminal) {
  static const uint8_t follow_sets[NONTERMINAL_COUNT] = {
      (1u << LL1_SYMBOL_RIGHT_PARENTHESIS) | (1u << LL1_SYMBOL_END_OF_INPUT),
      (1u << LL1_SYMBOL_RIGHT_PARENTHESIS) | (1u << LL1_SYMBOL_END_OF_INPUT),
      (1u << LL1_SYMBOL_ADD) | (1u << LL1_SYMBOL_SUBTRACT) |
          (1u << LL1_SYMBOL_RIGHT_PARENTHESIS) |
          (1u << LL1_SYMBOL_END_OF_INPUT),
      (1u << LL1_SYMBOL_ADD) | (1u << LL1_SYMBOL_SUBTRACT) |
          (1u << LL1_SYMBOL_RIGHT_PARENTHESIS) |
          (1u << LL1_SYMBOL_END_OF_INPUT),
      (1u << LL1_SYMBOL_ADD) | (1u << LL1_SYMBOL_SUBTRACT) |
          (1u << LL1_SYMBOL_MULTIPLY) | (1u << LL1_SYMBOL_DIVIDE) |
          (1u << LL1_SYMBOL_RIGHT_PARENTHESIS) |
          (1u << LL1_SYMBOL_END_OF_INPUT)};

  return nonterminal < NONTERMINAL_COUNT ? follow_sets[nonterminal] : 0u;
}

/*
 * Fills the parse table with the production number for each nonterminal and
 * terminal pair. Entries with no production are set to 0.
 */
void ll1_build_table(uint8_t *table) {
  for (size_t i = 0; i < PARSE_TABLE_SIZE; ++i) {
    table[i] = 0;
  }

  table[0 * TERMINAL_COUNT + LL1_SYMBOL_NUMBER] = 1;
  table[0 * TERMINAL_COUNT + LL1_SYMBOL_LEFT_PARENTHESIS] = 1;
  table[1 * TERMINAL_COUNT + LL1_SYMBOL_ADD] = 2;
  table[1 * TERMINAL_COUNT + LL1_SYMBOL_SUBTRACT] = 3;
  table[1 * TERMINAL_COUNT + LL1_SYMBOL_RIGHT_PARENTHESIS] = 4;
  table[1 * TERMINAL_COUNT + LL1_SYMBOL_END_OF_INPUT] = 4;
  table[2 * TERMINAL_COUNT + LL1_SYMBOL_NUMBER] = 5;
  table[2 * TERMINAL_COUNT + LL1_SYMBOL_LEFT_PARENTHESIS] = 5;
  table[3 * TERMINAL_COUNT + LL1_SYMBOL_MULTIPLY] = 6;
  table[3 * TERMINAL_COUNT + LL1_SYMBOL_DIVIDE] = 7;
  table[3 * TERMINAL_COUNT + LL1_SYMBOL_ADD] = 8;
  table[3 * TERMINAL_COUNT + LL1_SYMBOL_SUBTRACT] = 8;
  table[3 * TERMINAL_COUNT + LL1_SYMBOL_RIGHT_PARENTHESIS] = 8;
  table[3 * TERMINAL_COUNT + LL1_SYMBOL_END_OF_INPUT] = 8;
  table[4 * TERMINAL_COUNT + LL1_SYMBOL_LEFT_PARENTHESIS] = 9;
  table[4 * TERMINAL_COUNT + LL1_SYMBOL_NUMBER] = 10;
}

/*
 * Selects the production for a nonterminal and lookahead terminal with a
 * switch. Returns the production number, or 0 if there is none.
 */
uint8_t ll1_rule_switch(uint8_t nonterminal, uint8_t terminal) {
  switch (nonterminal) {
  case 0:
    return (terminal == LL1_SYMBOL_NUMBER ||
            terminal == LL1_SYMBOL_LEFT_PARENTHESIS)
               ? 1u
               : 0u;

  case 1:
    if (terminal == LL1_SYMBOL_ADD) {
      return 2u;
    }

    if (terminal == LL1_SYMBOL_SUBTRACT) {
      return 3u;
    }

    return (terminal == LL1_SYMBOL_RIGHT_PARENTHESIS ||
            terminal == LL1_SYMBOL_END_OF_INPUT)
               ? 4u
               : 0u;

  case 2:
    return (terminal == LL1_SYMBOL_NUMBER ||
            terminal == LL1_SYMBOL_LEFT_PARENTHESIS)
               ? 5u
               : 0u;

  case 3:
    if (terminal == LL1_SYMBOL_MULTIPLY) {
      return 6u;
    }

    if (terminal == LL1_SYMBOL_DIVIDE) {
      return 7u;
    }

    return (terminal == LL1_SYMBOL_ADD || terminal == LL1_SYMBOL_SUBTRACT ||
            terminal == LL1_SYMBOL_RIGHT_PARENTHESIS ||
            terminal == LL1_SYMBOL_END_OF_INPUT)
               ? 8u
               : 0u;

  case 4:
    if (terminal == LL1_SYMBOL_LEFT_PARENTHESIS) {
      return 9u;
    }

    return terminal == LL1_SYMBOL_NUMBER ? 10u : 0u;

  default:
    return 0u;
  }
}

/*
 * Selects the production for a nonterminal and lookahead terminal from the
 * parse table. Returns the production number, or 0 if there is none.
 */
uint8_t ll1_rule_table(uint8_t nonterminal, uint8_t terminal,
                       const uint8_t *table, size_t terminal_count) {
  if (nonterminal >= NONTERMINAL_COUNT || terminal >= terminal_count) {
    return 0u;
  }

  return table[(size_t)nonterminal * terminal_count + terminal];
}

/*
 * Selects the production for a nonterminal and lookahead terminal from packed
 * 4-bit rows. Returns the production number, or 0 if there is none.
 */
uint8_t ll1_rule_compressed(uint8_t nonterminal, uint8_t terminal) {
  // 4 bits per terminal (0..7) packed into one uint32_t per nonterminal row.
  static const uint32_t packed_rows[NONTERMINAL_COUNT] = {
      0x00100001u, 0x44000320u, 0x00500005u, 0x88076880u, 0x0090000au};

  if (nonterminal >= NONTERMINAL_COUNT || terminal >= TERMINAL_COUNT) {
    return 0u;
  }

  return (uint8_t)((packed_rows[nonterminal] >> ((uint32_t)terminal * 4u)) &
                   0xfu);
}

/*
 * Pushes the right-hand side of a production onto the stack, last symbol first.
 * Returns the new stack count, or the unchanged count if the stack lacks room.
 */
static size_t ll1_push_right_hand_side(uint8_t rule, uint8_t *stack,
                                       size_t stack_count, size_t capacity) {
  if (stack_count + 3u > capacity) {
    return stack_count;
  }

  switch (rule) {
  case 1:
    stack[stack_count++] = LL1_SYMBOL_EXPRESSION_PRIME;
    stack[stack_count++] = LL1_SYMBOL_TERM;
    break;

  case 2:
    stack[stack_count++] = LL1_SYMBOL_EXPRESSION_PRIME;
    stack[stack_count++] = LL1_SYMBOL_TERM;
    stack[stack_count++] = LL1_SYMBOL_ADD;
    break;

  case 3:
    stack[stack_count++] = LL1_SYMBOL_EXPRESSION_PRIME;
    stack[stack_count++] = LL1_SYMBOL_TERM;
    stack[stack_count++] = LL1_SYMBOL_SUBTRACT;
    break;

  case 5:
    stack[stack_count++] = LL1_SYMBOL_TERM_PRIME;
    stack[stack_count++] = LL1_SYMBOL_FACTOR;
    break;

  case 6:
    stack[stack_count++] = LL1_SYMBOL_TERM_PRIME;
    stack[stack_count++] = LL1_SYMBOL_FACTOR;
    stack[stack_count++] = LL1_SYMBOL_MULTIPLY;
    break;

  case 7:
    stack[stack_count++] = LL1_SYMBOL_TERM_PRIME;
    stack[stack_count++] = LL1_SYMBOL_FACTOR;
    stack[stack_count++] = LL1_SYMBOL_DIVIDE;
    break;

  case 9:
    stack[stack_count++] = LL1_SYMBOL_RIGHT_PARENTHESIS;
    stack[stack_count++] = LL1_SYMBOL_EXPRESSION;
    stack[stack_count++] = LL1_SYMBOL_LEFT_PARENTHESIS;
    break;

  case 10:
    stack[stack_count++] = LL1_SYMBOL_NUMBER;
    break;

  default:
    break;
  }

  return stack_count;
}

/*
 * Parses the tokens with the table-driven LL(1) stack machine.
 * Returns 1 if the whole input is accepted, otherwise 0.
 */
uint8_t ll1_parse_table_stack(const uint8_t *tokens, size_t token_count,
                              const uint8_t *table) {
  uint8_t stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t position = 0;

  stack[stack_count++] = LL1_SYMBOL_END_OF_INPUT;
  stack[stack_count++] = LL1_SYMBOL_EXPRESSION;

  while (stack_count > 0) {
    uint8_t top = stack[--stack_count];
    uint8_t current =
        position < token_count ? tokens[position] : LL1_SYMBOL_END_OF_INPUT;

    if (top < NONTERMINAL_BASE) {
      if (top != current) {
        return 0;
      }

      if (position < token_count) {
        ++position;
      }
    } else {
      uint8_t rule = ll1_rule_table((uint8_t)(top - NONTERMINAL_BASE), current,
                                    table, TERMINAL_COUNT);

      if (rule == 0u) {
        return 0;
      }

      stack_count =
          ll1_push_right_hand_side(rule, stack, stack_count, STACK_CAPACITY);
    }
  }

  return position == token_count ? 1u : 0u;
}

/*
 * Parses the tokens with the LL(1) stack machine, selecting rules with a
 * switch. Returns 1 if the whole input is accepted, otherwise 0.
 */
uint8_t ll1_parse_switch_stack(const uint8_t *tokens, size_t token_count) {
  uint8_t stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t position = 0;

  stack[stack_count++] = LL1_SYMBOL_END_OF_INPUT;
  stack[stack_count++] = LL1_SYMBOL_EXPRESSION;

  while (stack_count > 0) {
    uint8_t top = stack[--stack_count];
    uint8_t current =
        position < token_count ? tokens[position] : LL1_SYMBOL_END_OF_INPUT;

    if (top < NONTERMINAL_BASE) {
      if (top != current) {
        return 0;
      }

      if (position < token_count) {
        ++position;
      }
    } else {
      uint8_t rule =
          ll1_rule_switch((uint8_t)(top - NONTERMINAL_BASE), current);

      if (rule == 0u) {
        return 0;
      }

      stack_count =
          ll1_push_right_hand_side(rule, stack, stack_count, STACK_CAPACITY);
    }
  }

  return position == token_count ? 1u : 0u;
}

/*
 * Parses the tokens with the LL(1) stack machine, selecting rules from packed
 * rows. Returns 1 if the whole input is accepted, otherwise 0.
 */
uint8_t ll1_parse_packed_stack(const uint8_t *tokens, size_t token_count) {
  uint8_t stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t position = 0;

  stack[stack_count++] = LL1_SYMBOL_END_OF_INPUT;
  stack[stack_count++] = LL1_SYMBOL_EXPRESSION;

  while (stack_count > 0) {
    uint8_t top = stack[--stack_count];
    uint8_t current =
        position < token_count ? tokens[position] : LL1_SYMBOL_END_OF_INPUT;

    if (top < NONTERMINAL_BASE) {
      if (top != current) {
        return 0;
      }

      if (position < token_count) {
        ++position;
      }
    } else {
      uint8_t rule =
          ll1_rule_compressed((uint8_t)(top - NONTERMINAL_BASE), current);

      if (rule == 0u) {
        return 0;
      }

      stack_count =
          ll1_push_right_hand_side(rule, stack, stack_count, STACK_CAPACITY);
    }
  }

  return position == token_count ? 1u : 0u;
}

/*
 * Parses the tokens with the table-driven stack machine, using pointers for the
 * stack and input. Returns 1 if the whole input is accepted, otherwise 0.
 */
uint8_t ll1_parse_pointer_stack(const uint8_t *tokens, size_t token_count,
                                const uint8_t *table) {
  uint8_t stack[STACK_CAPACITY];
  uint8_t *stack_pointer = stack;
  const uint8_t *token_pointer = tokens;
  const uint8_t *end = tokens + token_count;

  *stack_pointer++ = LL1_SYMBOL_END_OF_INPUT;
  *stack_pointer++ = LL1_SYMBOL_EXPRESSION;

  while (stack_pointer > stack) {
    uint8_t top = *--stack_pointer;
    uint8_t current =
        token_pointer < end ? *token_pointer : LL1_SYMBOL_END_OF_INPUT;

    if (top < NONTERMINAL_BASE) {
      if (top != current) {
        return 0;
      }

      if (token_pointer < end) {
        ++token_pointer;
      }
    } else {
      uint8_t rule = ll1_rule_table((uint8_t)(top - NONTERMINAL_BASE), current,
                                    table, TERMINAL_COUNT);

      if (rule == 0u) {
        return 0;
      }

      stack_pointer = stack + ll1_push_right_hand_side(
                                  rule, stack, (size_t)(stack_pointer - stack),
                                  STACK_CAPACITY);
    }
  }

  return token_pointer == end ? 1u : 0u;
}

/*
 * Parses the tokens, skipping input that does not match and counting each
 * error. Stores the error count in errors and returns the position where
 * parsing stopped.
 */
size_t ll1_parse_sync_recovery(const uint8_t *tokens, size_t token_count,
                               const uint8_t *table, size_t *errors) {
  uint8_t stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t position = 0;
  size_t error_count = 0;

  stack[stack_count++] = LL1_SYMBOL_END_OF_INPUT;
  stack[stack_count++] = LL1_SYMBOL_EXPRESSION;

  while (stack_count > 0) {
    uint8_t top = stack[--stack_count];
    uint8_t current =
        position < token_count ? tokens[position] : LL1_SYMBOL_END_OF_INPUT;

    if (top < NONTERMINAL_BASE) {
      if (top == current) {
        if (position < token_count) {
          ++position;
        }
      } else {
        ++error_count;
      }

      continue;
    }

    uint8_t nonterminal = (uint8_t)(top - NONTERMINAL_BASE);
    uint8_t rule = ll1_rule_table(nonterminal, current, table, TERMINAL_COUNT);

    if (rule != 0u) {
      stack_count =
          ll1_push_right_hand_side(rule, stack, stack_count, STACK_CAPACITY);
    } else {
      ++error_count;

      if (!(ll1_follow_set_mask(nonterminal) & (1u << (current & 0x7u))) &&
          position < token_count) {
        ++position;

        if (stack_count < STACK_CAPACITY) {
          stack[stack_count++] = top;
        }
      }
    }
  }

  *errors = error_count;
  return position;
}

/*
 * Parses the tokens and hashes each production applied, using FNV-1a.
 * Returns the hash if the input is accepted, or a value marked with 0xff or
 * 0xfe on a mismatch.
 */
uint32_t ll1_parse_derivation_hash(const uint8_t *tokens, size_t token_count,
                                   const uint8_t *table) {
  uint8_t stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t position = 0;
  uint32_t hash_value = FNV_OFFSET_BASIS;

  stack[stack_count++] = LL1_SYMBOL_END_OF_INPUT;
  stack[stack_count++] = LL1_SYMBOL_EXPRESSION;

  while (stack_count > 0) {
    uint8_t top = stack[--stack_count];
    uint8_t current =
        position < token_count ? tokens[position] : LL1_SYMBOL_END_OF_INPUT;

    if (top < NONTERMINAL_BASE) {
      if (top != current) {
        return hash_value ^ 0xffu;
      }

      if (position < token_count) {
        ++position;
      }
    } else {
      uint8_t rule = ll1_rule_table((uint8_t)(top - NONTERMINAL_BASE), current,
                                    table, TERMINAL_COUNT);

      if (rule == 0u) {
        return hash_value ^ 0xfeu;
      }

      hash_value = (hash_value ^ rule) * FNV_PRIME;
      stack_count =
          ll1_push_right_hand_side(rule, stack, stack_count, STACK_CAPACITY);
    }
  }

  return hash_value;
}

/*
 * Runs every parser on the same token sets and builds an exit code from their
 * results. Returns a value from 0 to 128, with 1 added if argv[0] is an empty
 * string.
 */
int main(int argc, char **argv) {
  uint8_t parse_table[PARSE_TABLE_SIZE];
  ll1_build_table(parse_table);

  uint8_t valid_tokens[VALID_TOKEN_COUNT] = {LL1_SYMBOL_LEFT_PARENTHESIS,
                                             LL1_SYMBOL_NUMBER,
                                             LL1_SYMBOL_ADD,
                                             LL1_SYMBOL_NUMBER,
                                             LL1_SYMBOL_RIGHT_PARENTHESIS,
                                             LL1_SYMBOL_MULTIPLY,
                                             LL1_SYMBOL_NUMBER,
                                             LL1_SYMBOL_SUBTRACT,
                                             LL1_SYMBOL_NUMBER,
                                             LL1_SYMBOL_DIVIDE,
                                             LL1_SYMBOL_NUMBER};
  uint8_t invalid_tokens[INVALID_TOKEN_COUNT] = {
      LL1_SYMBOL_NUMBER,           LL1_SYMBOL_ADD, LL1_SYMBOL_MULTIPLY,
      LL1_SYMBOL_NUMBER,           LL1_SYMBOL_ADD, LL1_SYMBOL_NUMBER,
      LL1_SYMBOL_RIGHT_PARENTHESIS};

  if ((argc & 1) == 0) {
    valid_tokens[2] = LL1_SYMBOL_SUBTRACT;
  }

  uint32_t accumulator = 0;

  for (uint8_t nonterminal = 0; nonterminal < NONTERMINAL_COUNT;
       ++nonterminal) {
    accumulator += (uint32_t)ll1_is_nullable(nonterminal) +
                   (uint32_t)ll1_first_set_mask(nonterminal) +
                   (uint32_t)ll1_follow_set_mask(nonterminal);
  }

  accumulator +=
      ll1_parse_table_stack(valid_tokens, VALID_TOKEN_COUNT, parse_table);
  accumulator += ll1_parse_switch_stack(valid_tokens, VALID_TOKEN_COUNT);
  accumulator += ll1_parse_packed_stack(valid_tokens, VALID_TOKEN_COUNT);
  accumulator +=
      ll1_parse_pointer_stack(valid_tokens, VALID_TOKEN_COUNT, parse_table);

  size_t error_count = 0;
  accumulator +=
      (uint32_t)ll1_parse_sync_recovery(invalid_tokens, INVALID_TOKEN_COUNT,
                                        parse_table, &error_count) +
      (uint32_t)error_count;
  accumulator +=
      ll1_parse_derivation_hash(valid_tokens, VALID_TOKEN_COUNT, parse_table);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
