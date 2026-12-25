// @esw loop switch signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define PARSED_TOKEN_COUNT 14
#define SIMPLE_TOKEN_COUNT 9
#define TOKEN_ARRAY_SIZE 15
#define STACK_CAPACITY 64
#define NO_NODE_INDEX 0xffffu
#define POWER_EXPONENT_MASK 0x7u

#define ADDITIVE_LEVEL 0
#define MULTIPLICATIVE_LEVEL 1
#define POWER_LEVEL 2
#define UNARY_LEVEL 3

enum TokenKind {
  TOKEN_KIND_NUMBER = 0,
  TOKEN_KIND_ADD = 1,
  TOKEN_KIND_SUBTRACT = 2,
  TOKEN_KIND_MULTIPLY = 3,
  TOKEN_KIND_DIVIDE = 4,
  TOKEN_KIND_POWER = 5,
  TOKEN_KIND_LEFT_PARENTHESIS = 6,
  TOKEN_KIND_RIGHT_PARENTHESIS = 7
};

struct Token {
  uint8_t kind;
  uint32_t value;
};

struct TokenCursor {
  const struct Token *tokens;
  size_t token_count;
  size_t position;
  uint8_t error_flag;
};

struct SyntaxNode {
  uint8_t kind;
  uint32_t value;
  uint16_t left_child;
  uint16_t right_child;
};

uint32_t parse_additive_left(struct TokenCursor *cursor);
uint16_t build_ast_expression(struct TokenCursor *cursor,
                              struct SyntaxNode *node_pool,
                              uint16_t *node_count, uint16_t node_capacity);

/*
 * Parses a number or a parenthesized expression, recording an error on
 * malformed input. Returns the value of the primary expression.
 */
uint32_t parse_primary(struct TokenCursor *cursor) {
  if (cursor->position >= cursor->token_count) {
    cursor->error_flag = 1;
    return 0;
  }

  struct Token token = cursor->tokens[cursor->position++];

  if (token.kind == TOKEN_KIND_NUMBER) {
    return token.value;
  }

  if (token.kind == TOKEN_KIND_LEFT_PARENTHESIS) {
    uint32_t value = parse_additive_left(cursor);

    if (cursor->position < cursor->token_count &&
        cursor->tokens[cursor->position].kind == TOKEN_KIND_RIGHT_PARENTHESIS) {
      ++cursor->position;
    } else {
      cursor->error_flag = 1;
    }

    return value;
  }

  cursor->error_flag = 1;
  return 0;
}

/*
 * Parses prefix minus signs by recursing on each one.
 * Returns the negated or plain primary value.
 */
uint32_t parse_unary_recursive(struct TokenCursor *cursor) {
  if (cursor->position < cursor->token_count &&
      cursor->tokens[cursor->position].kind == TOKEN_KIND_SUBTRACT) {
    ++cursor->position;
    return 0u - parse_unary_recursive(cursor);
  }

  return parse_primary(cursor);
}

/*
 * Parses prefix minus signs with a loop that tracks the sign as a bit.
 * Returns the negated or plain primary value.
 */
uint32_t parse_unary_with_loop(struct TokenCursor *cursor) {
  uint32_t is_negated = 0;

  while (cursor->position < cursor->token_count &&
         cursor->tokens[cursor->position].kind == TOKEN_KIND_SUBTRACT) {
    ++cursor->position;
    is_negated ^= 1u;
  }

  uint32_t value = parse_primary(cursor);
  uint32_t sign_mask = 0u - is_negated;

  return (value ^ sign_mask) - sign_mask;
}

/*
 * Parses a chain of powers recursively, with the right operand binding first.
 * Returns the value of the chain.
 */
uint32_t parse_power_right_recursive(struct TokenCursor *cursor) {
  uint32_t base = parse_unary_recursive(cursor);

  if (cursor->position < cursor->token_count &&
      cursor->tokens[cursor->position].kind == TOKEN_KIND_POWER) {
    ++cursor->position;

    uint32_t exponent =
        parse_power_right_recursive(cursor) & POWER_EXPONENT_MASK;
    uint32_t result = 1u;

    for (uint32_t i = 0; i < exponent; ++i) {
      result *= base;
    }

    return result;
  }

  return base;
}

/*
 * Parses a chain of multiplications and divisions, left to right.
 * Returns the value of the chain, with division by zero giving 0.
 */
uint32_t parse_multiplicative_left(struct TokenCursor *cursor) {
  uint32_t lhs = parse_power_right_recursive(cursor);

  while (cursor->position < cursor->token_count) {
    uint8_t kind = cursor->tokens[cursor->position].kind;

    if (kind != TOKEN_KIND_MULTIPLY && kind != TOKEN_KIND_DIVIDE) {
      break;
    }

    ++cursor->position;
    uint32_t rhs = parse_power_right_recursive(cursor);
    lhs = (kind == TOKEN_KIND_MULTIPLY) ? (lhs * rhs)
                                        : (rhs == 0u ? 0u : lhs / rhs);
  }

  return lhs;
}

/*
 * Parses a chain of additions and subtractions, left to right.
 * Returns the value of the chain.
 */
uint32_t parse_additive_left(struct TokenCursor *cursor) {
  uint32_t lhs = parse_multiplicative_left(cursor);

  while (cursor->position < cursor->token_count) {
    uint8_t kind = cursor->tokens[cursor->position].kind;

    if (kind != TOKEN_KIND_ADD && kind != TOKEN_KIND_SUBTRACT) {
      break;
    }

    ++cursor->position;
    uint32_t rhs = parse_multiplicative_left(cursor);
    lhs = (kind == TOKEN_KIND_ADD) ? (lhs + rhs) : (lhs - rhs);
  }

  return lhs;
}

/*
 * Parses a whole expression recursively and flags input that is not fully
 * consumed. Stores 1 in error_flag on malformed input and returns the value.
 */
uint32_t parse_expression_recursive(const struct Token *tokens,
                                    size_t token_count, uint8_t *error_flag) {
  struct TokenCursor cursor = {tokens, token_count, 0, 0};
  uint32_t value = parse_additive_left(&cursor);

  if (cursor.position != token_count) {
    cursor.error_flag = 1;
  }

  *error_flag = cursor.error_flag;
  return value;
}

/*
 * Parses the rest of an additive chain recursively, one operator per call.
 * Returns the value of the chain, starting from lhs.
 */
uint32_t parse_additive_tail_recursive(struct TokenCursor *cursor,
                                       uint32_t lhs) {
  if (cursor->position >= cursor->token_count) {
    return lhs;
  }

  uint8_t kind = cursor->tokens[cursor->position].kind;

  if (kind != TOKEN_KIND_ADD && kind != TOKEN_KIND_SUBTRACT) {
    return lhs;
  }

  ++cursor->position;
  uint32_t rhs = parse_multiplicative_left(cursor);
  uint32_t next = (kind == TOKEN_KIND_ADD) ? (lhs + rhs) : (lhs - rhs);

  return parse_additive_tail_recursive(cursor, next);
}

uint32_t parse_expression_with_pointer(const struct Token **token_pointer,
                                       const struct Token *end,
                                       uint8_t *error_flag);

/*
 * Parses a number, a prefix minus or a parenthesized expression through a token
 * pointer. Stores 1 in error_flag on malformed input and returns the value.
 */
uint32_t parse_factor_with_pointer(const struct Token **token_pointer,
                                   const struct Token *end,
                                   uint8_t *error_flag) {
  if (*token_pointer >= end) {
    *error_flag = 1;
    return 0;
  }

  struct Token token = *(*token_pointer)++;

  if (token.kind == TOKEN_KIND_NUMBER) {
    return token.value;
  }

  if (token.kind == TOKEN_KIND_SUBTRACT) {
    return 0u - parse_factor_with_pointer(token_pointer, end, error_flag);
  }

  if (token.kind == TOKEN_KIND_LEFT_PARENTHESIS) {
    uint32_t value =
        parse_expression_with_pointer(token_pointer, end, error_flag);

    if (*token_pointer < end &&
        (*token_pointer)->kind == TOKEN_KIND_RIGHT_PARENTHESIS) {
      ++(*token_pointer);
    } else {
      *error_flag = 1;
    }

    return value;
  }

  *error_flag = 1;
  return 0;
}

/*
 * Parses an expression of additions, subtractions, multiplications and
 * divisions through a token pointer. Stores 1 in error_flag on malformed input
 * and returns the value.
 */
uint32_t parse_expression_with_pointer(const struct Token **token_pointer,
                                       const struct Token *end,
                                       uint8_t *error_flag) {
  uint32_t lhs = parse_factor_with_pointer(token_pointer, end, error_flag);

  while (*token_pointer < end) {
    uint8_t kind = (*token_pointer)->kind;

    if (kind != TOKEN_KIND_ADD && kind != TOKEN_KIND_SUBTRACT &&
        kind != TOKEN_KIND_MULTIPLY && kind != TOKEN_KIND_DIVIDE) {
      break;
    }

    ++(*token_pointer);
    uint32_t rhs = parse_factor_with_pointer(token_pointer, end, error_flag);

    switch (kind) {
    case TOKEN_KIND_ADD:
      lhs += rhs;
      break;

    case TOKEN_KIND_SUBTRACT:
      lhs -= rhs;
      break;

    case TOKEN_KIND_MULTIPLY:
      lhs *= rhs;
      break;

    default:
      lhs = rhs == 0u ? 0u : lhs / rhs;
      break;
    }
  }

  return lhs;
}

/*
 * Parses an expression level by level with a loop per precedence level.
 * Returns the value of the expression at the given precedence level.
 */
uint32_t parse_expression_with_precedence_loop(struct TokenCursor *cursor,
                                               uint8_t level) {
  if (level >= UNARY_LEVEL) {
    return parse_unary_with_loop(cursor);
  }

  uint32_t lhs =
      parse_expression_with_precedence_loop(cursor, (uint8_t)(level + 1u));

  while (cursor->position < cursor->token_count) {
    uint8_t kind = cursor->tokens[cursor->position].kind;
    uint8_t is_matching_operator =
        (level == ADDITIVE_LEVEL &&
         (kind == TOKEN_KIND_ADD || kind == TOKEN_KIND_SUBTRACT)) ||
        (level == MULTIPLICATIVE_LEVEL &&
         (kind == TOKEN_KIND_MULTIPLY || kind == TOKEN_KIND_DIVIDE)) ||
        (level == POWER_LEVEL && kind == TOKEN_KIND_POWER);

    if (!is_matching_operator) {
      break;
    }

    ++cursor->position;
    uint32_t rhs = parse_expression_with_precedence_loop(
        cursor, level == POWER_LEVEL ? POWER_LEVEL : (uint8_t)(level + 1u));

    switch (kind) {
    case TOKEN_KIND_ADD:
      lhs += rhs;
      break;

    case TOKEN_KIND_SUBTRACT:
      lhs -= rhs;
      break;

    case TOKEN_KIND_MULTIPLY:
      lhs *= rhs;
      break;

    case TOKEN_KIND_DIVIDE:
      lhs = rhs == 0u ? 0u : lhs / rhs;
      break;

    default: {
      uint32_t exponent = rhs & POWER_EXPONENT_MASK;
      uint32_t result = 1u;

      for (uint32_t i = 0; i < exponent; ++i) {
        result *= lhs;
      }

      lhs = result;
      break;
    }
    }
  }

  return lhs;
}

/*
 * Builds an AST node for a number or a parenthesized expression.
 * Returns the index of the node, or NO_NODE_INDEX on error.
 */
uint16_t build_ast_primary(struct TokenCursor *cursor,
                           struct SyntaxNode *node_pool, uint16_t *node_count,
                           uint16_t node_capacity) {
  if (cursor->position >= cursor->token_count || *node_count >= node_capacity) {
    cursor->error_flag = 1;
    return NO_NODE_INDEX;
  }

  struct Token token = cursor->tokens[cursor->position++];

  if (token.kind == TOKEN_KIND_NUMBER) {
    uint16_t node_index = (*node_count)++;

    node_pool[node_index] = (struct SyntaxNode){TOKEN_KIND_NUMBER, token.value,
                                                NO_NODE_INDEX, NO_NODE_INDEX};
    return node_index;
  }

  if (token.kind == TOKEN_KIND_LEFT_PARENTHESIS) {
    uint16_t inner_node =
        build_ast_expression(cursor, node_pool, node_count, node_capacity);

    if (cursor->position < cursor->token_count &&
        cursor->tokens[cursor->position].kind == TOKEN_KIND_RIGHT_PARENTHESIS) {
      ++cursor->position;
    } else {
      cursor->error_flag = 1;
    }

    return inner_node;
  }

  cursor->error_flag = 1;
  return NO_NODE_INDEX;
}

/*
 * Builds an AST for a chain of additions, subtractions and multiplications.
 * Returns the index of the root node of the chain.
 */
uint16_t build_ast_expression(struct TokenCursor *cursor,
                              struct SyntaxNode *node_pool,
                              uint16_t *node_count, uint16_t node_capacity) {
  uint16_t lhs =
      build_ast_primary(cursor, node_pool, node_count, node_capacity);

  while (cursor->position < cursor->token_count &&
         *node_count < node_capacity) {
    uint8_t kind = cursor->tokens[cursor->position].kind;

    if (kind != TOKEN_KIND_ADD && kind != TOKEN_KIND_SUBTRACT &&
        kind != TOKEN_KIND_MULTIPLY) {
      break;
    }

    ++cursor->position;
    uint16_t rhs =
        build_ast_primary(cursor, node_pool, node_count, node_capacity);
    uint16_t node_index = (*node_count)++;

    node_pool[node_index] = (struct SyntaxNode){kind, 0, lhs, rhs};
    lhs = node_index;
  }

  return lhs;
}

/*
 * Evaluates an AST with an explicit stack, visiting nodes in pre-order and
 * computing them in reverse. Returns the value of the root node, or 0 if the
 * tree is invalid.
 */
uint32_t evaluate_ast_with_stack(const struct SyntaxNode *node_pool,
                                 uint16_t root, uint16_t node_count) {
  if (root >= node_count || node_count > STACK_CAPACITY) {
    return 0;
  }

  uint16_t order[STACK_CAPACITY];
  uint16_t visit_stack[STACK_CAPACITY];
  size_t visit_count = 0;
  size_t order_count = 0;

  visit_stack[visit_count++] = root;

  while (visit_count > 0 && order_count < STACK_CAPACITY) {
    uint16_t node_index = visit_stack[--visit_count];

    order[order_count++] = node_index;

    if (node_pool[node_index].left_child < node_count &&
        visit_count < STACK_CAPACITY) {
      visit_stack[visit_count++] = node_pool[node_index].left_child;
    }

    if (node_pool[node_index].right_child < node_count &&
        visit_count < STACK_CAPACITY) {
      visit_stack[visit_count++] = node_pool[node_index].right_child;
    }
  }

  uint32_t values[STACK_CAPACITY] = {0};

  for (size_t i = order_count; i > 0; --i) {
    uint16_t node_index = order[i - 1u];
    const struct SyntaxNode *node = &node_pool[node_index];

    if (node->kind == TOKEN_KIND_NUMBER) {
      values[node_index] = node->value;
    } else if (node->left_child < node_count &&
               node->right_child < node_count) {
      uint32_t left_value = values[node->left_child];
      uint32_t right_value = values[node->right_child];

      switch (node->kind) {
      case TOKEN_KIND_ADD:
        values[node_index] = left_value + right_value;
        break;

      case TOKEN_KIND_SUBTRACT:
        values[node_index] = left_value - right_value;
        break;

      default:
        values[node_index] = left_value * right_value;
        break;
      }
    }
  }

  return values[root];
}

/*
 * Runs every recursive-descent variant on the same tokens and builds an exit
 * code from their results. Returns a value from 0 to 128, with 1 added if
 * argv[0] is an empty string.
 */
int main(int argc, char **argv) {
  uint32_t argument_count = (uint32_t)argc;
  struct Token tokens[TOKEN_ARRAY_SIZE] = {
      {TOKEN_KIND_SUBTRACT, 0},
      {TOKEN_KIND_LEFT_PARENTHESIS, 0},
      {TOKEN_KIND_NUMBER, argument_count + 3u},
      {TOKEN_KIND_ADD, 0},
      {TOKEN_KIND_NUMBER, argument_count + 2u},
      {TOKEN_KIND_RIGHT_PARENTHESIS, 0},
      {TOKEN_KIND_MULTIPLY, 0},
      {TOKEN_KIND_NUMBER, 4u},
      {TOKEN_KIND_SUBTRACT, 0},
      {TOKEN_KIND_NUMBER, 2u},
      {TOKEN_KIND_POWER, 0},
      {TOKEN_KIND_NUMBER, 2u},
      {TOKEN_KIND_ADD, 0},
      {TOKEN_KIND_NUMBER, 7u},
      {TOKEN_KIND_DIVIDE, 0}};
  struct Token simple_tokens[SIMPLE_TOKEN_COUNT] = {
      {TOKEN_KIND_LEFT_PARENTHESIS, 0},
      {TOKEN_KIND_NUMBER, argument_count + 5u},
      {TOKEN_KIND_ADD, 0},
      {TOKEN_KIND_NUMBER, 3u},
      {TOKEN_KIND_RIGHT_PARENTHESIS, 0},
      {TOKEN_KIND_MULTIPLY, 0},
      {TOKEN_KIND_NUMBER, 2u},
      {TOKEN_KIND_SUBTRACT, 0},
      {TOKEN_KIND_NUMBER, argument_count + 1u}};

  uint8_t error_flag = 0;
  uint32_t accumulator =
      parse_expression_recursive(tokens, PARSED_TOKEN_COUNT, &error_flag);

  struct TokenCursor tail_cursor = {tokens, PARSED_TOKEN_COUNT, 0, 0};
  uint32_t first_term = parse_multiplicative_left(&tail_cursor);
  accumulator += parse_additive_tail_recursive(&tail_cursor, first_term);

  struct TokenCursor loop_cursor = {tokens, PARSED_TOKEN_COUNT, 0, 0};
  accumulator +=
      parse_expression_with_precedence_loop(&loop_cursor, ADDITIVE_LEVEL);

  const struct Token *token_pointer = simple_tokens;
  accumulator += parse_expression_with_pointer(
      &token_pointer, simple_tokens + SIMPLE_TOKEN_COUNT, &error_flag);

  struct TokenCursor ast_cursor = {simple_tokens, SIMPLE_TOKEN_COUNT, 0, 0};
  struct SyntaxNode node_pool[STACK_CAPACITY];
  uint16_t node_count = 0;
  uint16_t root_node =
      build_ast_expression(&ast_cursor, node_pool, &node_count, STACK_CAPACITY);
  accumulator += evaluate_ast_with_stack(node_pool, root_node, node_count);

  uint32_t error_total = error_flag + tail_cursor.error_flag +
                         loop_cursor.error_flag + ast_cursor.error_flag;

  return (int)((accumulator + error_total) & 0x7fu) + (argv[0][0] == 0);
}
