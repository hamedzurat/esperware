// @esw loop switch array enum struct static_local switch_const
#include <stddef.h>
#include <stdint.h>

#define TOKEN_KIND_COUNT 9
#define STACK_CAPACITY 64
#define RPN_CAPACITY 32
#define PRECEDENCE_MASK 0x7u
#define RIGHT_ASSOCIATIVE_FLAG 0x8u
#define POWER_EXPONENT_MASK 0x7u

#define ADDITIVE_PRECEDENCE 1
#define MULTIPLICATIVE_PRECEDENCE 2
#define POWER_PRECEDENCE 3
#define UNARY_MINUS_PRECEDENCE 4

enum TokenKind {
  TOKEN_KIND_NUMBER = 0,
  TOKEN_KIND_ADD = 1,
  TOKEN_KIND_SUBTRACT = 2,
  TOKEN_KIND_MULTIPLY = 3,
  TOKEN_KIND_DIVIDE = 4,
  TOKEN_KIND_POWER = 5,
  TOKEN_KIND_LEFT_PARENTHESIS = 6,
  TOKEN_KIND_RIGHT_PARENTHESIS = 7,
  TOKEN_KIND_UNARY_MINUS = 8
};

struct Token {
  uint8_t kind;
  uint32_t value;
};

/*
 * Returns the precedence of an operator kind, using a switch.
 * Returns 0 for any kind that is not an operator.
 */
uint8_t precedence_with_switch(uint8_t kind) {
  switch (kind) {
  case TOKEN_KIND_ADD:
  case TOKEN_KIND_SUBTRACT:
    return ADDITIVE_PRECEDENCE;

  case TOKEN_KIND_MULTIPLY:
  case TOKEN_KIND_DIVIDE:
    return MULTIPLICATIVE_PRECEDENCE;

  case TOKEN_KIND_POWER:
    return POWER_PRECEDENCE;

  case TOKEN_KIND_UNARY_MINUS:
    return UNARY_MINUS_PRECEDENCE;

  default:
    return 0;
  }
}

/*
 * Returns the precedence of an operator kind, read from a lookup table.
 * Returns 0 for any kind outside the table.
 */
uint8_t precedence_with_table(uint8_t kind) {
  static const uint8_t precedences[TOKEN_KIND_COUNT] = {
      0,
      ADDITIVE_PRECEDENCE,
      ADDITIVE_PRECEDENCE,
      MULTIPLICATIVE_PRECEDENCE,
      MULTIPLICATIVE_PRECEDENCE,
      POWER_PRECEDENCE,
      0,
      0,
      UNARY_MINUS_PRECEDENCE};

  return kind < TOKEN_KIND_COUNT ? precedences[kind] : 0u;
}

/*
 * Returns the precedence in the low 3 bits and a right-associative flag in
 * bit 3. Returns 0 for any kind outside the table.
 */
uint8_t operator_metadata_packed(uint8_t kind) {
  static const uint8_t metadata[TOKEN_KIND_COUNT] = {
      0,
      ADDITIVE_PRECEDENCE,
      ADDITIVE_PRECEDENCE,
      MULTIPLICATIVE_PRECEDENCE,
      MULTIPLICATIVE_PRECEDENCE,
      POWER_PRECEDENCE | RIGHT_ASSOCIATIVE_FLAG,
      0,
      0,
      UNARY_MINUS_PRECEDENCE | RIGHT_ASSOCIATIVE_FLAG};

  return kind < TOKEN_KIND_COUNT ? metadata[kind] : 0u;
}

/*
 * Reports whether an operator kind is right-associative, by comparing the kind.
 * Returns 1 for power and unary minus, otherwise 0.
 */
uint8_t is_right_associative_with_branch(uint8_t kind) {
  return (kind == TOKEN_KIND_POWER || kind == TOKEN_KIND_UNARY_MINUS) ? 1u : 0u;
}

/*
 * Reports whether an operator kind is right-associative, by testing a bit mask.
 * Returns 1 for power and unary minus, otherwise 0.
 */
uint8_t is_right_associative_with_mask(uint8_t kind) {
  // Bits 5 (power) and 8 (unary minus) are set.
  const uint32_t right_associative_mask = 0x120u;

  return kind < 16u ? (uint8_t)((right_associative_mask >> kind) & 1u) : 0u;
}

/*
 * Converts infix tokens to reverse Polish notation using precedence with a
 * switch. Returns the number of tokens written to output_tokens.
 */
size_t convert_to_reverse_polish_basic(const struct Token *input_tokens,
                                       size_t token_count,
                                       struct Token *output_tokens,
                                       size_t output_capacity) {
  struct Token operator_stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t output_count = 0;

  for (size_t i = 0; i < token_count; ++i) {
    struct Token token = input_tokens[i];

    if (token.kind == TOKEN_KIND_NUMBER) {
      if (output_count < output_capacity) {
        output_tokens[output_count++] = token;
      }
    } else if (token.kind >= TOKEN_KIND_ADD &&
               token.kind <= TOKEN_KIND_DIVIDE) {
      uint8_t token_precedence = precedence_with_switch(token.kind);

      while (stack_count > 0 &&
             precedence_with_switch(operator_stack[stack_count - 1u].kind) >=
                 token_precedence) {
        if (output_count < output_capacity) {
          output_tokens[output_count++] = operator_stack[--stack_count];
        } else {
          --stack_count;
        }
      }

      if (stack_count < STACK_CAPACITY) {
        operator_stack[stack_count++] = token;
      }
    }
  }

  while (stack_count > 0 && output_count < output_capacity) {
    output_tokens[output_count++] = operator_stack[--stack_count];
  }

  return output_count;
}

/*
 * Converts infix tokens to reverse Polish notation, breaking ties with
 * associativity from packed metadata. Returns the number of tokens written to
 * output_tokens.
 */
size_t convert_to_reverse_polish_with_associativity(
    const struct Token *input_tokens, size_t token_count,
    struct Token *output_tokens, size_t output_capacity) {
  struct Token operator_stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t output_count = 0;

  for (size_t i = 0; i < token_count; ++i) {
    struct Token token = input_tokens[i];

    if (token.kind == TOKEN_KIND_NUMBER) {
      if (output_count < output_capacity) {
        output_tokens[output_count++] = token;
      }
    } else if (token.kind >= TOKEN_KIND_ADD && token.kind <= TOKEN_KIND_POWER) {
      uint8_t metadata = operator_metadata_packed(token.kind);
      uint8_t precedence = (uint8_t)(metadata & PRECEDENCE_MASK);
      uint8_t is_right_associative =
          (uint8_t)((metadata & RIGHT_ASSOCIATIVE_FLAG) != 0u);

      while (stack_count > 0) {
        uint8_t top_precedence =
            (uint8_t)(operator_metadata_packed(
                          operator_stack[stack_count - 1u].kind) &
                      PRECEDENCE_MASK);

        if (top_precedence > precedence ||
            (top_precedence == precedence && !is_right_associative)) {
          if (output_count < output_capacity) {
            output_tokens[output_count++] = operator_stack[--stack_count];
          } else {
            --stack_count;
          }
        } else {
          break;
        }
      }

      if (stack_count < STACK_CAPACITY) {
        operator_stack[stack_count++] = token;
      }
    }
  }

  while (stack_count > 0 && output_count < output_capacity) {
    output_tokens[output_count++] = operator_stack[--stack_count];
  }

  return output_count;
}

/*
 * Converts infix tokens to reverse Polish notation, handling parentheses with a
 * switch. Returns the number of tokens written to output_tokens.
 */
size_t convert_to_reverse_polish_with_parentheses(
    const struct Token *input_tokens, size_t token_count,
    struct Token *output_tokens, size_t output_capacity) {
  struct Token operator_stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t output_count = 0;

  for (size_t i = 0; i < token_count; ++i) {
    struct Token token = input_tokens[i];

    switch (token.kind) {
    case TOKEN_KIND_NUMBER:
      if (output_count < output_capacity) {
        output_tokens[output_count++] = token;
      }

      break;

    case TOKEN_KIND_LEFT_PARENTHESIS:
      if (stack_count < STACK_CAPACITY) {
        operator_stack[stack_count++] = token;
      }

      break;

    case TOKEN_KIND_RIGHT_PARENTHESIS:
      while (stack_count > 0 &&
             operator_stack[stack_count - 1u].kind !=
                 TOKEN_KIND_LEFT_PARENTHESIS &&
             output_count < output_capacity) {
        output_tokens[output_count++] = operator_stack[--stack_count];
      }

      if (stack_count > 0 && operator_stack[stack_count - 1u].kind ==
                                 TOKEN_KIND_LEFT_PARENTHESIS) {
        --stack_count;
      }

      break;

    case TOKEN_KIND_ADD:
    case TOKEN_KIND_SUBTRACT:
    case TOKEN_KIND_MULTIPLY:
    case TOKEN_KIND_DIVIDE:
    case TOKEN_KIND_POWER: {
      uint8_t precedence = precedence_with_table(token.kind);
      uint8_t is_right_associative = is_right_associative_with_mask(token.kind);

      while (stack_count > 0 && operator_stack[stack_count - 1u].kind !=
                                    TOKEN_KIND_LEFT_PARENTHESIS) {
        uint8_t top_precedence =
            precedence_with_table(operator_stack[stack_count - 1u].kind);

        if (!(top_precedence > precedence ||
              (top_precedence == precedence && !is_right_associative))) {
          break;
        }

        if (output_count < output_capacity) {
          output_tokens[output_count++] = operator_stack[--stack_count];
        } else {
          --stack_count;
        }
      }

      if (stack_count < STACK_CAPACITY) {
        operator_stack[stack_count++] = token;
      }

      break;
    }

    default:
      break;
    }
  }

  while (stack_count > 0 && output_count < output_capacity) {
    --stack_count;

    if (operator_stack[stack_count].kind != TOKEN_KIND_LEFT_PARENTHESIS) {
      output_tokens[output_count++] = operator_stack[stack_count];
    }
  }

  return output_count;
}

/*
 * Converts infix tokens to reverse Polish notation with operator and output
 * stacks as pointers. Returns the number of tokens written to output_tokens.
 */
size_t convert_to_reverse_polish_with_pointers(const struct Token *input_tokens,
                                               size_t token_count,
                                               struct Token *output_tokens,
                                               size_t output_capacity) {
  struct Token operator_stack[STACK_CAPACITY];
  struct Token *stack_pointer = operator_stack;
  struct Token *stack_end = operator_stack + STACK_CAPACITY;
  struct Token *output_pointer = output_tokens;
  struct Token *output_end = output_tokens + output_capacity;

  for (const struct Token *input_pointer = input_tokens;
       input_pointer < input_tokens + token_count; ++input_pointer) {
    switch (input_pointer->kind) {
    case TOKEN_KIND_NUMBER:
      if (output_pointer < output_end) {
        *output_pointer++ = *input_pointer;
      }

      break;

    case TOKEN_KIND_LEFT_PARENTHESIS:
      if (stack_pointer < stack_end) {
        *stack_pointer++ = *input_pointer;
      }

      break;

    case TOKEN_KIND_RIGHT_PARENTHESIS:
      while (stack_pointer > operator_stack &&
             (stack_pointer - 1)->kind != TOKEN_KIND_LEFT_PARENTHESIS &&
             output_pointer < output_end) {
        *output_pointer++ = *--stack_pointer;
      }

      if (stack_pointer > operator_stack) {
        --stack_pointer;
      }

      break;

    default: {
      uint8_t precedence = precedence_with_table(input_pointer->kind);
      uint8_t is_right_associative =
          is_right_associative_with_branch(input_pointer->kind);

      while (stack_pointer > operator_stack &&
             (stack_pointer - 1)->kind != TOKEN_KIND_LEFT_PARENTHESIS &&
             output_pointer < output_end) {
        uint8_t top_precedence =
            precedence_with_table((stack_pointer - 1)->kind);

        if (!(top_precedence > precedence ||
              (top_precedence == precedence && !is_right_associative))) {
          break;
        }

        *output_pointer++ = *--stack_pointer;
      }

      if (stack_pointer < stack_end) {
        *stack_pointer++ = *input_pointer;
      }

      break;
    }
    }
  }

  while (stack_pointer > operator_stack && output_pointer < output_end) {
    struct Token token = *--stack_pointer;

    if (token.kind != TOKEN_KIND_LEFT_PARENTHESIS) {
      *output_pointer++ = token;
    }
  }

  return (size_t)(output_pointer - output_tokens);
}

/*
 * Converts infix tokens to reverse Polish notation, turning a subtraction in
 * operand position into unary minus. Returns the number of tokens written to
 * output_tokens.
 */
size_t convert_to_reverse_polish_with_unary_minus(
    const struct Token *input_tokens, size_t token_count,
    struct Token *output_tokens, size_t output_capacity) {
  struct Token operator_stack[STACK_CAPACITY];
  size_t stack_count = 0;
  size_t output_count = 0;
  uint8_t is_expecting_operand = 1;

  for (size_t i = 0; i < token_count; ++i) {
    struct Token token = input_tokens[i];

    switch (token.kind) {
    case TOKEN_KIND_NUMBER:
      if (output_count < output_capacity) {
        output_tokens[output_count++] = token;
      }

      is_expecting_operand = 0;
      break;

    case TOKEN_KIND_LEFT_PARENTHESIS:
      if (stack_count < STACK_CAPACITY) {
        operator_stack[stack_count++] = token;
      }

      is_expecting_operand = 1;
      break;

    case TOKEN_KIND_RIGHT_PARENTHESIS:
      while (stack_count > 0 &&
             operator_stack[stack_count - 1u].kind !=
                 TOKEN_KIND_LEFT_PARENTHESIS &&
             output_count < output_capacity) {
        output_tokens[output_count++] = operator_stack[--stack_count];
      }

      if (stack_count > 0) {
        --stack_count;
      }

      is_expecting_operand = 0;
      break;

    default: {
      if (token.kind == TOKEN_KIND_SUBTRACT && is_expecting_operand) {
        token.kind = TOKEN_KIND_UNARY_MINUS;
      }

      uint8_t precedence = precedence_with_switch(token.kind);
      uint8_t is_right_associative = is_right_associative_with_mask(token.kind);

      while (stack_count > 0 &&
             operator_stack[stack_count - 1u].kind !=
                 TOKEN_KIND_LEFT_PARENTHESIS &&
             output_count < output_capacity) {
        uint8_t top_precedence =
            precedence_with_switch(operator_stack[stack_count - 1u].kind);

        if (!(top_precedence > precedence ||
              (top_precedence == precedence && !is_right_associative))) {
          break;
        }

        output_tokens[output_count++] = operator_stack[--stack_count];
      }

      if (stack_count < STACK_CAPACITY) {
        operator_stack[stack_count++] = token;
      }

      is_expecting_operand = 1;
      break;
    }
    }
  }

  while (stack_count > 0 && output_count < output_capacity) {
    --stack_count;

    if (operator_stack[stack_count].kind != TOKEN_KIND_LEFT_PARENTHESIS) {
      output_tokens[output_count++] = operator_stack[stack_count];
    }
  }

  return output_count;
}

/*
 * Evaluates reverse Polish notation with a switch on each operator.
 * Returns the value on top of the stack, or 0 if the stack is empty.
 */
uint32_t evaluate_reverse_polish_with_switch(const struct Token *rpn_tokens,
                                             size_t token_count) {
  uint32_t value_stack[STACK_CAPACITY];
  size_t stack_count = 0;

  for (size_t i = 0; i < token_count; ++i) {
    uint8_t kind = rpn_tokens[i].kind;

    if (kind == TOKEN_KIND_NUMBER) {
      if (stack_count < STACK_CAPACITY) {
        value_stack[stack_count++] = rpn_tokens[i].value;
      }
    } else if (kind == TOKEN_KIND_UNARY_MINUS) {
      if (stack_count > 0) {
        value_stack[stack_count - 1u] = 0u - value_stack[stack_count - 1u];
      }
    } else if (stack_count >= 2u) {
      uint32_t right_value = value_stack[--stack_count];
      uint32_t left_value = value_stack[--stack_count];
      uint32_t result = 0;

      switch (kind) {
      case TOKEN_KIND_ADD:
        result = left_value + right_value;
        break;

      case TOKEN_KIND_SUBTRACT:
        result = left_value - right_value;
        break;

      case TOKEN_KIND_MULTIPLY:
        result = left_value * right_value;
        break;

      case TOKEN_KIND_DIVIDE:
        result = right_value == 0u ? 0u : left_value / right_value;
        break;

      case TOKEN_KIND_POWER: {
        uint32_t exponent = right_value & POWER_EXPONENT_MASK;

        result = 1u;

        for (uint32_t j = 0; j < exponent; ++j) {
          result *= left_value;
        }

        break;
      }

      default:
        break;
      }

      value_stack[stack_count++] = result;
    }
  }

  return stack_count > 0 ? value_stack[stack_count - 1u] : 0u;
}

/*
 * Evaluates reverse Polish notation using a sign mask for add and subtract and
 * a square-and-multiply loop. Returns the value on top of the stack, or 0 if
 * the stack is empty.
 */
uint32_t evaluate_reverse_polish_branchless(const struct Token *rpn_tokens,
                                            size_t token_count) {
  uint32_t value_stack[STACK_CAPACITY];
  size_t stack_count = 0;

  for (size_t i = 0; i < token_count; ++i) {
    uint8_t kind = rpn_tokens[i].kind;

    if (kind == TOKEN_KIND_NUMBER) {
      if (stack_count < STACK_CAPACITY) {
        value_stack[stack_count++] = rpn_tokens[i].value;
      }
    } else if (kind == TOKEN_KIND_UNARY_MINUS && stack_count > 0) {
      value_stack[stack_count - 1u] = 0u - value_stack[stack_count - 1u];
    } else if (stack_count >= 2u) {
      uint32_t right_value = value_stack[--stack_count];
      uint32_t left_value = value_stack[--stack_count];
      uint32_t result = 0;

      switch (kind) {
      case TOKEN_KIND_ADD:
      case TOKEN_KIND_SUBTRACT: {
        uint32_t subtraction_mask =
            0u - (uint32_t)(kind == TOKEN_KIND_SUBTRACT);

        result =
            left_value + ((right_value ^ subtraction_mask) - subtraction_mask);
        break;
      }

      case TOKEN_KIND_MULTIPLY:
        result = left_value * right_value;
        break;

      case TOKEN_KIND_DIVIDE:
        result = right_value == 0u ? 0u : left_value / right_value;
        break;

      case TOKEN_KIND_POWER: {
        uint32_t exponent = right_value & POWER_EXPONENT_MASK;

        result = 1u;

        while (exponent > 0u) {
          if (exponent & 0x1u) {
            result *= left_value;
          }

          left_value *= left_value;
          exponent >>= 1;
        }

        break;
      }

      default:
        break;
      }

      value_stack[stack_count++] = result;
    }
  }

  return stack_count > 0 ? value_stack[stack_count - 1u] : 0u;
}

/*
 * Checks that an RPN token list never pops an empty stack and ends with exactly
 * one value, without evaluating it. Returns 1 if the list is balanced, else 0.
 */
uint8_t is_reverse_polish_stack_balanced(const struct Token *rpn_tokens,
                                         size_t token_count) {
  size_t stack_depth = 0;

  for (size_t i = 0; i < token_count; ++i) {
    switch (rpn_tokens[i].kind) {
    case TOKEN_KIND_NUMBER:
      ++stack_depth;
      break;

    case TOKEN_KIND_UNARY_MINUS:
      if (stack_depth < 1u) {
        return 0;
      }

      break;

    case TOKEN_KIND_ADD:
    case TOKEN_KIND_SUBTRACT:
    case TOKEN_KIND_MULTIPLY:
    case TOKEN_KIND_DIVIDE:
    case TOKEN_KIND_POWER:
      if (stack_depth < 2u) {
        return 0;
      }

      --stack_depth;
      break;

    default:
      return 0;
    }
  }

  return stack_depth == 1u ? 1u : 0u;
}

/*
 * Runs every shunting-yard variant on the same tokens and builds an exit code
 * from their results. Returns a value from 0 to 128, with 1 added if argv[0] is
 * an empty string.
 */
int main(int argc, char **argv) {
  uint32_t argument_count = (uint32_t)argc;
  struct Token expression_tokens[17] = {
      {TOKEN_KIND_SUBTRACT, 0},
      {TOKEN_KIND_LEFT_PARENTHESIS, 0},
      {TOKEN_KIND_NUMBER, argument_count + 2u},
      {TOKEN_KIND_ADD, 0},
      {TOKEN_KIND_NUMBER, argument_count + 5u},
      {TOKEN_KIND_RIGHT_PARENTHESIS, 0},
      {TOKEN_KIND_MULTIPLY, 0},
      {TOKEN_KIND_NUMBER, 3u},
      {TOKEN_KIND_SUBTRACT, 0},
      {TOKEN_KIND_NUMBER, 2u},
      {TOKEN_KIND_POWER, 0},
      {TOKEN_KIND_NUMBER, 2u},
      {TOKEN_KIND_POWER, 0},
      {TOKEN_KIND_NUMBER, (argument_count & 0x3u) + 1u},
      {TOKEN_KIND_ADD, 0},
      {TOKEN_KIND_NUMBER, 8u},
      {TOKEN_KIND_DIVIDE, 0}};
  struct Token flat_tokens[9] = {{TOKEN_KIND_NUMBER, argument_count + 3u},
                                 {TOKEN_KIND_ADD, 0},
                                 {TOKEN_KIND_NUMBER, argument_count + 4u},
                                 {TOKEN_KIND_MULTIPLY, 0},
                                 {TOKEN_KIND_NUMBER, 2u},
                                 {TOKEN_KIND_SUBTRACT, 0},
                                 {TOKEN_KIND_NUMBER, 6u},
                                 {TOKEN_KIND_DIVIDE, 0},
                                 {TOKEN_KIND_NUMBER, 3u}};

  struct Token basic_rpn[RPN_CAPACITY];
  struct Token associativity_rpn[RPN_CAPACITY];
  struct Token parentheses_rpn[RPN_CAPACITY];
  struct Token pointer_rpn[RPN_CAPACITY];
  struct Token unary_rpn[RPN_CAPACITY];

  size_t basic_count =
      convert_to_reverse_polish_basic(flat_tokens, 9, basic_rpn, RPN_CAPACITY);
  size_t associativity_count = convert_to_reverse_polish_with_associativity(
      expression_tokens + 2, 13, associativity_rpn, RPN_CAPACITY);
  size_t parentheses_count = convert_to_reverse_polish_with_parentheses(
      expression_tokens + 1, 14, parentheses_rpn, RPN_CAPACITY);
  size_t pointer_count = convert_to_reverse_polish_with_pointers(
      expression_tokens + 1, 14, pointer_rpn, RPN_CAPACITY);
  size_t unary_count = convert_to_reverse_polish_with_unary_minus(
      expression_tokens, 15, unary_rpn, RPN_CAPACITY);

  uint32_t accumulator =
      evaluate_reverse_polish_with_switch(basic_rpn, basic_count) +
      evaluate_reverse_polish_with_switch(associativity_rpn,
                                          associativity_count) +
      evaluate_reverse_polish_branchless(parentheses_rpn, parentheses_count) +
      evaluate_reverse_polish_with_switch(pointer_rpn, pointer_count) +
      evaluate_reverse_polish_branchless(unary_rpn, unary_count);

  for (uint8_t operator_kind = 0; operator_kind < TOKEN_KIND_COUNT;
       ++operator_kind) {
    accumulator += (uint32_t)precedence_with_switch(operator_kind) +
                   (uint32_t)precedence_with_table(operator_kind) +
                   (uint32_t)operator_metadata_packed(operator_kind) +
                   (uint32_t)is_right_associative_with_branch(operator_kind) +
                   (uint32_t)is_right_associative_with_mask(operator_kind);
  }

  accumulator += is_reverse_polish_stack_balanced(unary_rpn, unary_count);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
