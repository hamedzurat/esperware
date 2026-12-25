// @esw loop switch signed array float static_local enum struct
#include <stddef.h>
#include <stdint.h>

#define INT_VALUE_BIAS 100
#define PAYLOAD_BYTE_COUNT 8u
#define VALUE_COUNT 64u
#define VALUE_KIND_COUNT 5u
#define PAIRED_INDEX_MULTIPLIER 5u
#define NODE_COUNT 7
#define ROOT_NODE_INDEX 6
#define EVENT_CODE_MULTIPLIER 3u
#define EXIT_CODE_MASK 0x7fu

enum ValueKind { VALUE_INT, VALUE_UINT, VALUE_FLOAT, VALUE_PAIR, VALUE_BYTES };

struct Pair {
  uint32_t first;
  uint32_t second;
};

struct Value {
  enum ValueKind kind;
  union {
    int32_t signed_value;
    uint32_t unsigned_value;
    float float_value;
    struct Pair pair;
    uint8_t bytes[PAYLOAD_BYTE_COUNT];
  } as;
};

enum NumberKind { NUMBER_UINT, NUMBER_FLOAT };

struct Number {
  enum NumberKind kind;
  union {
    uint32_t unsigned_value;
    float float_value;
  } as;
};

enum EventKind { EVENT_KEY, EVENT_CLICK };

union Event {
  struct {
    uint32_t kind;
    uint32_t code;
  } key;
  struct {
    uint32_t kind;
    uint16_t x_coordinate;
    uint16_t y_coordinate;
  } click;
};

enum ExpressionKind { EXPR_LITERAL, EXPR_ADD, EXPR_MUL, EXPR_XOR };

struct Expression {
  enum ExpressionKind kind;
  union {
    uint32_t literal;
    struct {
      uint8_t left;
      uint8_t right;
    } children;
  } as;
};

/*
 * Builds a value of the given kind from the seed.
 * Returns the constructed value, with unset bytes zeroed.
 */
struct Value construct_value_by_value(enum ValueKind kind, uint32_t seed) {
  struct Value constructed_value = {kind, {0}};

  switch (kind) {
  case VALUE_INT:
    constructed_value.as.signed_value =
        (int32_t)(seed & 0xffffu) - INT_VALUE_BIAS;
    break;
  case VALUE_UINT:
    constructed_value.as.unsigned_value = seed * 17u;
    break;
  case VALUE_FLOAT:
    constructed_value.as.float_value = (float)(seed & 0xffu) * 0.5f;
    break;
  case VALUE_PAIR:
    constructed_value.as.pair = (struct Pair){seed, seed ^ 0x55u};
    break;
  case VALUE_BYTES:
    for (uint32_t i = 0; i < PAYLOAD_BYTE_COUNT; ++i) {
      constructed_value.as.bytes[i] = (uint8_t)(seed + i);
    }
    break;
  }

  return constructed_value;
}

/*
 * Returns a number derived from the value's kind and payload.
 * Returns 0 for an unknown kind.
 */
uint32_t compute_result_by_kind(const struct Value *value) {
  switch (value->kind) {
  case VALUE_INT:
    return (uint32_t)value->as.signed_value + 11u;
  case VALUE_UINT:
    return value->as.unsigned_value ^ 0xa5u;
  case VALUE_FLOAT:
    return (uint32_t)(value->as.float_value * 4.0f);
  case VALUE_PAIR:
    return value->as.pair.first * value->as.pair.second;
  case VALUE_BYTES:
    return (uint32_t)value->as.bytes[0] +
           value->as.bytes[PAYLOAD_BYTE_COUNT - 1];
  default:
    return 0;
  }
}

/*
 * Returns the unsigned payload when the value is unsigned, otherwise the
 * fallback.
 */
uint32_t guarded_member_access(const struct Value *value, uint32_t fallback) {
  if (value->kind == VALUE_UINT) {
    return value->as.unsigned_value;
  }

  return fallback;
}

/*
 * Returns the payload size in bytes for the value's kind, read from a static
 * table.
 */
uint32_t lookup_payload_size_by_tag(const struct Value *value) {
  static const uint8_t payload_sizes[] = {4, 4, 4, 8, 8};

  return payload_sizes[value->kind];
}

/*
 * Returns 1 if the value's kind is int, unsigned or float, otherwise 0.
 */
uint32_t test_tag_in_numeric_mask(const struct Value *value) {
  const uint32_t numeric_mask =
      (1u << VALUE_INT) | (1u << VALUE_UINT) | (1u << VALUE_FLOAT);

  return (numeric_mask >> (uint32_t)value->kind) & 1u;
}

/*
 * Compares two values by kind and then by payload.
 * Returns 1 if they are equal, otherwise 0.
 */
uint32_t are_tagged_values_equal(const struct Value *left,
                                 const struct Value *right) {
  if (left->kind != right->kind) {
    return 0;
  }

  switch (left->kind) {
  case VALUE_INT:
    return left->as.signed_value == right->as.signed_value;
  case VALUE_UINT:
    return left->as.unsigned_value == right->as.unsigned_value;
  case VALUE_FLOAT:
    return left->as.float_value == right->as.float_value;
  case VALUE_PAIR:
    return left->as.pair.first == right->as.pair.first &&
           left->as.pair.second == right->as.pair.second;
  case VALUE_BYTES:
    for (size_t i = 0; i < PAYLOAD_BYTE_COUNT; ++i) {
      if (left->as.bytes[i] != right->as.bytes[i]) {
        return 0;
      }
    }

    return 1;
  default:
    return 0;
  }
}

/*
 * Changes an int value into an unsigned value holding its absolute value, in
 * place. Leaves values of other kinds unchanged.
 */
void retag_value_in_place(struct Value *value) {
  if (value->kind != VALUE_INT) {
    return;
  }

  int32_t original_value = value->as.signed_value;
  value->kind = VALUE_UINT;
  value->as.unsigned_value = original_value < 0 ? 0u - (uint32_t)original_value
                                                : (uint32_t)original_value;
}

/*
 * Returns the float number plus 1.5 truncated, or the unsigned number plus 3.
 */
uint32_t read_number_passed_by_value(struct Number number) {
  if (number.kind == NUMBER_FLOAT) {
    return (uint32_t)(number.as.float_value + 1.5f);
  }

  return number.as.unsigned_value + 3u;
}

/*
 * Returns the key code for a key event, or the packed click position otherwise.
 */
uint32_t read_common_initial_tag(const union Event *event) {
  // The shared first member may be read through either struct.
  if (event->key.kind == EVENT_KEY) {
    return event->key.code;
  }

  return (uint32_t)event->click.x_coordinate +
         ((uint32_t)event->click.y_coordinate << 8);
}

/*
 * Evaluates the expression node at the index, recursing into its children.
 * Returns the node's result as an unsigned value.
 */
uint32_t evaluate_expression_tree(const struct Expression *nodes,
                                  size_t index) {
  const struct Expression *node = &nodes[index];

  if (node->kind == EXPR_LITERAL) {
    return node->as.literal;
  }

  uint32_t left = evaluate_expression_tree(nodes, node->as.children.left);
  uint32_t right = evaluate_expression_tree(nodes, node->as.children.right);

  if (node->kind == EXPR_ADD) {
    return left + right;
  }

  if (node->kind == EXPR_MUL) {
    return left * right;
  }

  return left ^ right;
}

/*
 * Builds values, a number, an event and an expression tree from the arguments.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint32_t salt = (uint32_t)argc + (uint8_t)argv[0][0];
  struct Value values[VALUE_COUNT];

  for (uint32_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = construct_value_by_value(
        (enum ValueKind)((i + salt) % VALUE_KIND_COUNT), i + salt);
  }

  uint32_t total = 0;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    size_t paired_index =
        (i + (size_t)argc * PAIRED_INDEX_MULTIPLIER) % VALUE_COUNT;

    total += guarded_member_access(&values[i], salt);
    total += lookup_payload_size_by_tag(&values[i]);
    total += test_tag_in_numeric_mask(&values[i]);
    total += are_tagged_values_equal(&values[i], &values[paired_index]);
    retag_value_in_place(&values[i]);
    total += compute_result_by_kind(&values[i]);
  }

  struct Number number = {NUMBER_UINT, {salt}};

  if (argc & 1) {
    number.kind = NUMBER_FLOAT;
    number.as.float_value = (float)(salt & 0xffu);
  }

  union Event event;

  if (salt & 0x2u) {
    event.key.kind = EVENT_KEY;
    event.key.code = salt * EVENT_CODE_MULTIPLIER;
  } else {
    event.click.kind = EVENT_CLICK;
    event.click.x_coordinate = (uint16_t)(salt & 0xffu);
    event.click.y_coordinate = (uint16_t)argc;
  }

  const struct Expression nodes[NODE_COUNT] = {
      {EXPR_LITERAL, {.literal = salt}},
      {EXPR_LITERAL, {.literal = (uint32_t)argc}},
      {EXPR_LITERAL, {.literal = salt + 7u}},
      {EXPR_LITERAL, {.literal = 3u}},
      {EXPR_ADD, {.children = {0, 1}}},
      {EXPR_MUL, {.children = {2, 3}}},
      {EXPR_XOR, {.children = {4, 5}}},
  };

  total += read_number_passed_by_value(number);
  total += read_common_initial_tag(&event);
  total += evaluate_expression_tree(nodes, ROOT_NODE_INDEX);

  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
