// @esw loop switch array enum struct static_local switch_const
#include <stddef.h>
#include <stdint.h>

#define TOKEN_ARRAY_SIZE 15
#define PARSED_TOKEN_COUNT 14
#define STACK_CAPACITY 64
#define NODE_CAPACITY 64
#define RPN_CAPACITY 32
#define NO_NODE_INDEX 0xffffu
#define POWER_EXPONENT_MASK 0x7u
#define BINDING_POWER_KIND_COUNT 9

#define ADD_LEFT_BINDING_POWER 10
#define ADD_RIGHT_BINDING_POWER 11
#define MULTIPLY_LEFT_BINDING_POWER 20
#define MULTIPLY_RIGHT_BINDING_POWER 21
#define POWER_BINDING_POWER 30
#define NEGATE_BINDING_POWER 25

enum PrattKind {
  PRATT_KIND_NUMBER = 0,
  PRATT_KIND_ADD = 1,
  PRATT_KIND_SUBTRACT = 2,
  PRATT_KIND_MULTIPLY = 3,
  PRATT_KIND_DIVIDE = 4,
  PRATT_KIND_POWER = 5,
  PRATT_KIND_LEFT_PARENTHESIS = 6,
  PRATT_KIND_RIGHT_PARENTHESIS = 7,
  PRATT_KIND_NEGATE = 8
};

struct PrattToken {
  uint8_t kind;
  uint32_t value;
};

struct PrattNode {
  uint8_t kind;
  uint32_t value;
  uint16_t left_child;
  uint16_t right_child;
};

/*
 * Returns the left binding power of an infix operator, using a switch.
 * Returns 0 for any kind that is not an infix operator.
 */
uint8_t left_binding_power_with_switch(uint8_t kind) {
  switch (kind) {
  case PRATT_KIND_ADD:
  case PRATT_KIND_SUBTRACT:
    return ADD_LEFT_BINDING_POWER;

  case PRATT_KIND_MULTIPLY:
  case PRATT_KIND_DIVIDE:
    return MULTIPLY_LEFT_BINDING_POWER;

  case PRATT_KIND_POWER:
    return POWER_BINDING_POWER;

  default:
    return 0;
  }
}

/*
 * Returns the right binding power of an infix operator, using a switch.
 * Returns 0 for any kind that is not an infix operator.
 */
uint8_t right_binding_power_with_switch(uint8_t kind) {
  switch (kind) {
  case PRATT_KIND_ADD:
  case PRATT_KIND_SUBTRACT:
    return ADD_RIGHT_BINDING_POWER;

  case PRATT_KIND_MULTIPLY:
  case PRATT_KIND_DIVIDE:
    return MULTIPLY_RIGHT_BINDING_POWER;

  case PRATT_KIND_POWER:
    return POWER_BINDING_POWER;

  default:
    return 0;
  }
}

/*
 * Stores the left and right binding powers of a kind, read from lookup tables.
 * Writes 0 to both outputs for any kind outside the table.
 */
void binding_powers_with_table(uint8_t kind, uint8_t *left_binding_power,
                               uint8_t *right_binding_power) {
  static const uint8_t left_binding_powers[BINDING_POWER_KIND_COUNT] = {
      0,
      ADD_LEFT_BINDING_POWER,
      ADD_LEFT_BINDING_POWER,
      MULTIPLY_LEFT_BINDING_POWER,
      MULTIPLY_LEFT_BINDING_POWER,
      POWER_BINDING_POWER,
      0,
      0,
      0};
  static const uint8_t right_binding_powers[BINDING_POWER_KIND_COUNT] = {
      0,
      ADD_RIGHT_BINDING_POWER,
      ADD_RIGHT_BINDING_POWER,
      MULTIPLY_RIGHT_BINDING_POWER,
      MULTIPLY_RIGHT_BINDING_POWER,
      POWER_BINDING_POWER,
      0,
      0,
      0};

  if (kind < BINDING_POWER_KIND_COUNT) {
    *left_binding_power = left_binding_powers[kind];
    *right_binding_power = right_binding_powers[kind];
  } else {
    *left_binding_power = 0;
    *right_binding_power = 0;
  }
}

/*
 * Returns the left binding power in the high byte and the right binding power
 * in the low byte. Returns 0 for any kind outside the table.
 */
uint16_t binding_powers_with_packed_lookup(uint8_t kind) {
  static const uint16_t packed_binding_powers[BINDING_POWER_KIND_COUNT] = {
      0,
      (ADD_LEFT_BINDING_POWER << 8) | ADD_RIGHT_BINDING_POWER,
      (ADD_LEFT_BINDING_POWER << 8) | ADD_RIGHT_BINDING_POWER,
      (MULTIPLY_LEFT_BINDING_POWER << 8) | MULTIPLY_RIGHT_BINDING_POWER,
      (MULTIPLY_LEFT_BINDING_POWER << 8) | MULTIPLY_RIGHT_BINDING_POWER,
      (POWER_BINDING_POWER << 8) | POWER_BINDING_POWER,
      0,
      0,
      0};

  return kind < BINDING_POWER_KIND_COUNT ? packed_binding_powers[kind] : 0u;
}

/*
 * Applies an infix operator to two values with a switch.
 * Returns the result, or lhs for an unknown operator.
 */
uint32_t pratt_apply_infix(uint8_t operator_kind, uint32_t lhs, uint32_t rhs) {
  switch (operator_kind) {
  case PRATT_KIND_ADD:
    return lhs + rhs;

  case PRATT_KIND_SUBTRACT:
    return lhs - rhs;

  case PRATT_KIND_MULTIPLY:
    return lhs * rhs;

  case PRATT_KIND_DIVIDE:
    return rhs == 0u ? 0u : lhs / rhs;

  case PRATT_KIND_POWER: {
    uint32_t exponent = rhs & POWER_EXPONENT_MASK;
    uint32_t result = 1u;

    for (uint32_t i = 0; i < exponent; ++i) {
      result *= lhs;
    }

    return result;
  }

  default:
    return lhs;
  }
}

/*
 * Applies an infix operator to two values using masks and a square-and-multiply
 * loop. Returns the result, or the power of lhs for an unknown operator.
 */
uint32_t pratt_apply_infix_branchless(uint8_t operator_kind, uint32_t lhs,
                                      uint32_t rhs) {
  if (operator_kind == PRATT_KIND_ADD || operator_kind == PRATT_KIND_SUBTRACT) {
    uint32_t subtraction_mask =
        0u - (uint32_t)(operator_kind == PRATT_KIND_SUBTRACT);

    return lhs + ((rhs ^ subtraction_mask) - subtraction_mask);
  }

  if (operator_kind == PRATT_KIND_MULTIPLY) {
    return lhs * rhs;
  }

  if (operator_kind == PRATT_KIND_DIVIDE) {
    return rhs == 0u ? 0u : lhs / rhs;
  }

  uint32_t exponent = rhs & POWER_EXPONENT_MASK;
  uint32_t result = 1u;

  while (exponent > 0u) {
    if (exponent & 0x1u) {
      result *= lhs;
    }

    lhs *= lhs;
    exponent >>= 1;
  }

  return result;
}

/*
 * Evaluates an expression with a Pratt parser that looks up binding powers with
 * a switch. Returns the value, and sets error_flag to 1 on malformed input.
 */
uint32_t pratt_evaluate_with_switch(const struct PrattToken *tokens,
                                    size_t token_count, size_t *position,
                                    uint8_t minimum_binding_power,
                                    uint8_t *error_flag) {
  if (*position >= token_count) {
    *error_flag = 1;
    return 0;
  }

  struct PrattToken token = tokens[(*position)++];
  uint32_t lhs = 0;

  switch (token.kind) {
  case PRATT_KIND_NUMBER:
    lhs = token.value;
    break;

  case PRATT_KIND_SUBTRACT:
    lhs = 0u - pratt_evaluate_with_switch(tokens, token_count, position,
                                          NEGATE_BINDING_POWER, error_flag);
    break;

  case PRATT_KIND_LEFT_PARENTHESIS:
    lhs = pratt_evaluate_with_switch(tokens, token_count, position, 0,
                                     error_flag);

    if (*position < token_count &&
        tokens[*position].kind == PRATT_KIND_RIGHT_PARENTHESIS) {
      ++(*position);
    } else {
      *error_flag = 1;
    }

    break;

  default:
    *error_flag = 1;
    break;
  }

  while (*position < token_count) {
    uint8_t operator_kind = tokens[*position].kind;
    uint8_t left_binding_power = left_binding_power_with_switch(operator_kind);

    if (left_binding_power == 0u ||
        left_binding_power < minimum_binding_power) {
      break;
    }

    ++(*position);
    uint32_t rhs = pratt_evaluate_with_switch(
        tokens, token_count, position,
        right_binding_power_with_switch(operator_kind), error_flag);
    lhs = pratt_apply_infix(operator_kind, lhs, rhs);
  }

  return lhs;
}

/*
 * Evaluates an expression with a Pratt parser that reads binding powers from a
 * table. Returns the value, and sets error_flag to 1 on malformed input.
 */
uint32_t pratt_evaluate_with_table(const struct PrattToken *tokens,
                                   size_t token_count, size_t *position,
                                   uint8_t minimum_binding_power,
                                   uint8_t *error_flag) {
  if (*position >= token_count) {
    *error_flag = 1;
    return 0;
  }

  struct PrattToken token = tokens[(*position)++];
  uint32_t lhs = 0;

  switch (token.kind) {
  case PRATT_KIND_NUMBER:
    lhs = token.value;
    break;

  case PRATT_KIND_SUBTRACT:
    lhs = 0u - pratt_evaluate_with_table(tokens, token_count, position,
                                         NEGATE_BINDING_POWER, error_flag);
    break;

  case PRATT_KIND_LEFT_PARENTHESIS:
    lhs =
        pratt_evaluate_with_table(tokens, token_count, position, 0, error_flag);

    if (*position < token_count &&
        tokens[*position].kind == PRATT_KIND_RIGHT_PARENTHESIS) {
      ++(*position);
    } else {
      *error_flag = 1;
    }

    break;

  default:
    *error_flag = 1;
    break;
  }

  while (*position < token_count) {
    uint8_t operator_kind = tokens[*position].kind;
    uint8_t left_binding_power = 0;
    uint8_t right_binding_power = 0;

    binding_powers_with_table(operator_kind, &left_binding_power,
                              &right_binding_power);

    if (left_binding_power == 0u ||
        left_binding_power < minimum_binding_power) {
      break;
    }

    ++(*position);
    uint32_t rhs = pratt_evaluate_with_table(tokens, token_count, position,
                                             right_binding_power, error_flag);
    lhs = pratt_apply_infix_branchless(operator_kind, lhs, rhs);
  }

  return lhs;
}

/*
 * Evaluates an expression with a Pratt parser that reads packed binding powers.
 * Returns the value, and sets error_flag to 1 on malformed input.
 */
uint32_t pratt_evaluate_with_packed_lookup(const struct PrattToken *tokens,
                                           size_t token_count, size_t *position,
                                           uint8_t minimum_binding_power,
                                           uint8_t *error_flag) {
  if (*position >= token_count) {
    *error_flag = 1;
    return 0;
  }

  struct PrattToken token = tokens[(*position)++];
  uint32_t lhs = 0;

  switch (token.kind) {
  case PRATT_KIND_NUMBER:
    lhs = token.value;
    break;

  case PRATT_KIND_SUBTRACT:
    lhs = 0u - pratt_evaluate_with_packed_lookup(tokens, token_count, position,
                                                 NEGATE_BINDING_POWER,
                                                 error_flag);
    break;

  case PRATT_KIND_LEFT_PARENTHESIS:
    lhs = pratt_evaluate_with_packed_lookup(tokens, token_count, position, 0,
                                            error_flag);

    if (*position < token_count &&
        tokens[*position].kind == PRATT_KIND_RIGHT_PARENTHESIS) {
      ++(*position);
    } else {
      *error_flag = 1;
    }

    break;

  default:
    *error_flag = 1;
    break;
  }

  while (*position < token_count) {
    uint8_t operator_kind = tokens[*position].kind;
    uint16_t packed_powers = binding_powers_with_packed_lookup(operator_kind);
    uint8_t left_binding_power = (uint8_t)(packed_powers >> 8);
    uint8_t right_binding_power = (uint8_t)(packed_powers & 0xffu);

    if (left_binding_power == 0u ||
        left_binding_power < minimum_binding_power) {
      break;
    }

    ++(*position);
    uint32_t rhs = pratt_evaluate_with_packed_lookup(
        tokens, token_count, position, right_binding_power, error_flag);
    lhs = pratt_apply_infix(operator_kind, lhs, rhs);
  }

  return lhs;
}

/*
 * Evaluates an expression with a shunting-yard style loop that keeps explicit
 * value and operator stacks. Returns the value on top of the value stack, or 0
 * if it is empty.
 */
uint32_t pratt_evaluate_iterative(const struct PrattToken *tokens,
                                  size_t token_count, uint8_t *error_flag) {
  uint32_t value_stack[STACK_CAPACITY];
  uint8_t operator_stack[STACK_CAPACITY];
  size_t value_stack_count = 0;
  size_t operator_stack_count = 0;
  uint8_t is_expecting_operand = 1;

  for (size_t i = 0; i < token_count; ++i) {
    struct PrattToken token = tokens[i];

    if (is_expecting_operand) {
      if (token.kind == PRATT_KIND_NUMBER &&
          value_stack_count < STACK_CAPACITY) {
        value_stack[value_stack_count++] = token.value;
        is_expecting_operand = 0;
      } else if (token.kind == PRATT_KIND_SUBTRACT &&
                 operator_stack_count < STACK_CAPACITY) {
        operator_stack[operator_stack_count++] = PRATT_KIND_NEGATE;
      } else if (token.kind == PRATT_KIND_LEFT_PARENTHESIS &&
                 operator_stack_count < STACK_CAPACITY) {
        operator_stack[operator_stack_count++] = PRATT_KIND_LEFT_PARENTHESIS;
      } else {
        *error_flag = 1;
      }

      continue;
    }

    uint8_t left_binding_power =
        token.kind == PRATT_KIND_RIGHT_PARENTHESIS
            ? 1u
            : left_binding_power_with_switch(token.kind);

    while (operator_stack_count > 0 &&
           operator_stack[operator_stack_count - 1u] !=
               PRATT_KIND_LEFT_PARENTHESIS) {
      uint8_t top_operator = operator_stack[operator_stack_count - 1u];
      uint8_t top_binding_power =
          top_operator == PRATT_KIND_NEGATE
              ? NEGATE_BINDING_POWER
              : right_binding_power_with_switch(top_operator);

      if (top_binding_power <= left_binding_power) {
        break;
      }

      --operator_stack_count;

      if (top_operator == PRATT_KIND_NEGATE && value_stack_count > 0) {
        value_stack[value_stack_count - 1u] =
            0u - value_stack[value_stack_count - 1u];
      } else if (value_stack_count >= 2u) {
        uint32_t right_value = value_stack[--value_stack_count];

        value_stack[value_stack_count - 1u] = pratt_apply_infix(
            top_operator, value_stack[value_stack_count - 1u], right_value);
      }
    }

    if (token.kind == PRATT_KIND_RIGHT_PARENTHESIS) {
      if (operator_stack_count > 0) {
        --operator_stack_count;
      }
    } else if (operator_stack_count < STACK_CAPACITY) {
      operator_stack[operator_stack_count++] = token.kind;
      is_expecting_operand = 1;
    }
  }

  while (operator_stack_count > 0) {
    uint8_t top_operator = operator_stack[--operator_stack_count];

    if (top_operator == PRATT_KIND_NEGATE && value_stack_count > 0) {
      value_stack[value_stack_count - 1u] =
          0u - value_stack[value_stack_count - 1u];
    } else if (top_operator != PRATT_KIND_LEFT_PARENTHESIS &&
               value_stack_count >= 2u) {
      uint32_t right_value = value_stack[--value_stack_count];

      value_stack[value_stack_count - 1u] = pratt_apply_infix(
          top_operator, value_stack[value_stack_count - 1u], right_value);
    }
  }

  return value_stack_count > 0 ? value_stack[value_stack_count - 1u] : 0u;
}

/*
 * Builds an abstract syntax tree from the tokens and stores its nodes in
 * node_pool. Returns the index of the root node, or NO_NODE_INDEX if none was
 * built.
 */
uint16_t pratt_build_abstract_syntax_tree(const struct PrattToken *tokens,
                                          size_t token_count, size_t *position,
                                          uint8_t minimum_binding_power,
                                          struct PrattNode *node_pool,
                                          uint16_t *node_count,
                                          uint16_t node_capacity) {
  if (*position >= token_count || *node_count >= node_capacity) {
    return NO_NODE_INDEX;
  }

  struct PrattToken token = tokens[(*position)++];
  uint16_t left_node = NO_NODE_INDEX;

  switch (token.kind) {
  case PRATT_KIND_NUMBER:
    left_node = (*node_count)++;
    node_pool[left_node] = (struct PrattNode){PRATT_KIND_NUMBER, token.value,
                                              NO_NODE_INDEX, NO_NODE_INDEX};
    break;

  case PRATT_KIND_SUBTRACT: {
    uint16_t operand_node = pratt_build_abstract_syntax_tree(
        tokens, token_count, position, NEGATE_BINDING_POWER, node_pool,
        node_count, node_capacity);

    if (*node_count < node_capacity) {
      left_node = (*node_count)++;
      node_pool[left_node] =
          (struct PrattNode){PRATT_KIND_NEGATE, 0, operand_node, NO_NODE_INDEX};
    }

    break;
  }

  case PRATT_KIND_LEFT_PARENTHESIS:
    left_node = pratt_build_abstract_syntax_tree(
        tokens, token_count, position, 0, node_pool, node_count, node_capacity);

    if (*position < token_count &&
        tokens[*position].kind == PRATT_KIND_RIGHT_PARENTHESIS) {
      ++(*position);
    }

    break;

  default:
    break;
  }

  while (*position < token_count && *node_count < node_capacity) {
    uint8_t operator_kind = tokens[*position].kind;
    uint16_t packed_powers = binding_powers_with_packed_lookup(operator_kind);
    uint8_t left_binding_power = (uint8_t)(packed_powers >> 8);

    if (left_binding_power == 0u ||
        left_binding_power < minimum_binding_power) {
      break;
    }

    ++(*position);
    uint16_t right_node = pratt_build_abstract_syntax_tree(
        tokens, token_count, position, (uint8_t)(packed_powers & 0xffu),
        node_pool, node_count, node_capacity);
    uint16_t node_index = (*node_count)++;

    node_pool[node_index] =
        (struct PrattNode){operator_kind, 0, left_node, right_node};
    left_node = node_index;
  }

  return left_node;
}

/*
 * Emits the tokens in reverse Polish notation into output.
 * Stops writing once output_count reaches output_capacity; updates output_count
 * in place.
 */
void pratt_emit_reverse_polish_notation(const struct PrattToken *tokens,
                                        size_t token_count, size_t *position,
                                        uint8_t minimum_binding_power,
                                        struct PrattToken *output,
                                        size_t *output_count,
                                        size_t output_capacity) {
  if (*position >= token_count) {
    return;
  }

  struct PrattToken token = tokens[(*position)++];

  switch (token.kind) {
  case PRATT_KIND_NUMBER:
    if (*output_count < output_capacity) {
      output[(*output_count)++] = token;
    }

    break;

  case PRATT_KIND_SUBTRACT:
    pratt_emit_reverse_polish_notation(tokens, token_count, position,
                                       NEGATE_BINDING_POWER, output,
                                       output_count, output_capacity);

    if (*output_count < output_capacity) {
      output[(*output_count)++] = (struct PrattToken){PRATT_KIND_NEGATE, 0};
    }

    break;

  case PRATT_KIND_LEFT_PARENTHESIS:
    pratt_emit_reverse_polish_notation(tokens, token_count, position, 0, output,
                                       output_count, output_capacity);

    if (*position < token_count &&
        tokens[*position].kind == PRATT_KIND_RIGHT_PARENTHESIS) {
      ++(*position);
    }

    break;

  default:
    break;
  }

  while (*position < token_count) {
    uint8_t operator_kind = tokens[*position].kind;
    uint8_t left_binding_power = 0;
    uint8_t right_binding_power = 0;

    binding_powers_with_table(operator_kind, &left_binding_power,
                              &right_binding_power);

    if (left_binding_power == 0u ||
        left_binding_power < minimum_binding_power) {
      break;
    }

    ++(*position);
    pratt_emit_reverse_polish_notation(tokens, token_count, position,
                                       right_binding_power, output,
                                       output_count, output_capacity);

    if (*output_count < output_capacity) {
      output[(*output_count)++] = (struct PrattToken){operator_kind, 0};
    }
  }
}

/*
 * Runs every Pratt parser variant on the same tokens and builds an exit code
 * from their results. Returns a value from 0 to 128, with 1 added if argv[0] is
 * an empty string.
 */
int main(int argc, char **argv) {
  uint32_t argument_count = (uint32_t)argc;
  struct PrattToken tokens[TOKEN_ARRAY_SIZE] = {
      {PRATT_KIND_SUBTRACT, 0},
      {PRATT_KIND_LEFT_PARENTHESIS, 0},
      {PRATT_KIND_NUMBER, argument_count + 2u},
      {PRATT_KIND_ADD, 0},
      {PRATT_KIND_NUMBER, argument_count + 4u},
      {PRATT_KIND_RIGHT_PARENTHESIS, 0},
      {PRATT_KIND_MULTIPLY, 0},
      {PRATT_KIND_NUMBER, 3u},
      {PRATT_KIND_SUBTRACT, 0},
      {PRATT_KIND_NUMBER, 2u},
      {PRATT_KIND_POWER, 0},
      {PRATT_KIND_NUMBER, 2u},
      {PRATT_KIND_POWER, 0},
      {PRATT_KIND_NUMBER, (argument_count & 1u) + 1u},
      {PRATT_KIND_ADD, 0}};

  size_t switch_position = 0;
  size_t table_position = 0;
  size_t packed_position = 0;
  size_t ast_position = 0;
  size_t rpn_position = 0;
  size_t rpn_count = 0;
  uint8_t error_flag = 0;

  uint32_t accumulator = pratt_evaluate_with_switch(
      tokens, PARSED_TOKEN_COUNT, &switch_position, 0, &error_flag);
  accumulator += pratt_evaluate_with_table(tokens, PARSED_TOKEN_COUNT,
                                           &table_position, 0, &error_flag);
  accumulator += pratt_evaluate_with_packed_lookup(
      tokens, PARSED_TOKEN_COUNT, &packed_position, 0, &error_flag);
  accumulator +=
      pratt_evaluate_iterative(tokens, PARSED_TOKEN_COUNT, &error_flag);

  struct PrattNode node_pool[NODE_CAPACITY];
  uint16_t node_count = 0;
  uint16_t root_node = pratt_build_abstract_syntax_tree(
      tokens, PARSED_TOKEN_COUNT, &ast_position, 0, node_pool, &node_count,
      NODE_CAPACITY);

  for (uint16_t i = 0; i < node_count; ++i) {
    accumulator += node_pool[i].kind + node_pool[i].value;
  }

  accumulator += root_node;

  struct PrattToken rpn_tokens[RPN_CAPACITY];

  pratt_emit_reverse_polish_notation(tokens, PARSED_TOKEN_COUNT, &rpn_position,
                                     0, rpn_tokens, &rpn_count, RPN_CAPACITY);

  for (size_t i = 0; i < rpn_count; ++i) {
    accumulator += rpn_tokens[i].kind + rpn_tokens[i].value;
  }

  return (int)((accumulator + error_flag) & 0x7fu) + (argv[0][0] == 0);
}
