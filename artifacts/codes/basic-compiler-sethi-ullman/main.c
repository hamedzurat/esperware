// @esw loop switch array struct
#include <stddef.h>
#include <stdint.h>

#define NODE_COUNT 15u
#define LEAF_NODE_COUNT 7u
#define MAX_STACK_SIZE 64u
#define NO_CHILD 0xffu
#define OPERATION_LEAF 0u
#define OPERATION_ADD 1u
#define OPERATION_SUB 2u
#define OPERATION_MUL 3u
#define OPERATION_XOR 4u
#define OPERATION_NEGATE 5u
#define LEAF_VALUE_STEP 3u
#define MAX_DEPTH_SHIFT 4u
#define SPILL_COUNT_SHIFT 12u
#define DIFFERENCE_SUM_SHIFT 8u
#define EXIT_CODE_MASK 0x7fu

struct ExpressionNode {
  uint8_t operation;
  uint8_t left_index;
  uint8_t right_index;
  uint32_t value;
};

/*
 * Labels the subtree at node_index with the number of registers it needs,
 * recursing into both children. Returns the label of node_index.
 */
uint8_t sethi_ullman_label_recursive(const struct ExpressionNode *nodes,
                                     uint8_t node_index, uint8_t *labels) {
  const struct ExpressionNode *node = &nodes[node_index];

  switch (node->operation) {
  case OPERATION_LEAF: {
    labels[node_index] = 1u;
    return 1u;
  }

  case OPERATION_NEGATE: {
    uint8_t child_label =
        sethi_ullman_label_recursive(nodes, node->left_index, labels);

    labels[node_index] = child_label;
    return child_label;
  }

  default:
    break;
  }

  uint8_t left_label =
      sethi_ullman_label_recursive(nodes, node->left_index, labels);
  uint8_t right_label =
      sethi_ullman_label_recursive(nodes, node->right_index, labels);
  uint8_t required_label =
      left_label == right_label
          ? (uint8_t)(left_label + 1u)
          : (left_label > right_label ? left_label : right_label);

  labels[node_index] = required_label;
  return required_label;
}

/*
 * Labels the subtree at node_index, giving a leaf label 1 if it is a left child
 * and 0 otherwise. Returns the label of node_index.
 */
uint8_t sethi_ullman_label_leaf_zero(const struct ExpressionNode *nodes,
                                     uint8_t node_index, uint8_t is_left_child,
                                     uint8_t *labels) {
  const struct ExpressionNode *node = &nodes[node_index];

  switch (node->operation) {
  case OPERATION_LEAF: {
    uint8_t leaf_label = is_left_child != 0u ? 1u : 0u;

    labels[node_index] = leaf_label;
    return leaf_label;
  }

  case OPERATION_NEGATE: {
    uint8_t child_label =
        sethi_ullman_label_leaf_zero(nodes, node->left_index, 1u, labels);

    labels[node_index] = child_label;
    return child_label;
  }

  default:
    break;
  }

  uint8_t left_label =
      sethi_ullman_label_leaf_zero(nodes, node->left_index, 1u, labels);
  uint8_t right_label =
      sethi_ullman_label_leaf_zero(nodes, node->right_index, 0u, labels);
  uint8_t required_label =
      left_label == right_label
          ? (uint8_t)(left_label + 1u)
          : (left_label > right_label ? left_label : right_label);

  labels[node_index] = required_label;
  return required_label;
}

/*
 * Labels every node reachable from root_index using two explicit stacks,
 * children before parents. Returns the label of root_index.
 */
uint8_t sethi_ullman_label_two_stack(const struct ExpressionNode *nodes,
                                     uint8_t root_index, uint8_t *labels) {
  uint8_t first_stack[MAX_STACK_SIZE];
  uint8_t second_stack[MAX_STACK_SIZE];
  size_t first_stack_size = 0;
  size_t second_stack_size = 0;

  first_stack[first_stack_size++] = root_index;

  while (first_stack_size > 0) {
    uint8_t current_index = first_stack[--first_stack_size];

    second_stack[second_stack_size++] = current_index;

    if (nodes[current_index].left_index != NO_CHILD) {
      first_stack[first_stack_size++] = nodes[current_index].left_index;
    }

    if (nodes[current_index].right_index != NO_CHILD) {
      first_stack[first_stack_size++] = nodes[current_index].right_index;
    }
  }

  while (second_stack_size > 0) {
    uint8_t current_index = second_stack[--second_stack_size];
    const struct ExpressionNode *node = &nodes[current_index];

    switch (node->operation) {
    case OPERATION_LEAF:
      labels[current_index] = 1u;
      break;

    case OPERATION_NEGATE:
      labels[current_index] = labels[node->left_index];
      break;

    default: {
      uint8_t left_label = labels[node->left_index];
      uint8_t right_label = labels[node->right_index];

      labels[current_index] =
          left_label == right_label
              ? (uint8_t)(left_label + 1u)
              : (left_label > right_label ? left_label : right_label);
      break;
    }
    }
  }

  return labels[root_index];
}

/*
 * Labels every node reachable from root_index with a single stack and a visited
 * flag per node. Returns the label of root_index.
 */
uint8_t sethi_ullman_label_one_stack(const struct ExpressionNode *nodes,
                                     uint8_t root_index, uint8_t *labels) {
  uint8_t stack[MAX_STACK_SIZE];
  uint8_t is_expanded[MAX_STACK_SIZE];
  size_t stack_size = 0;

  for (size_t i = 0; i < MAX_STACK_SIZE; ++i) {
    is_expanded[i] = 0;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    uint8_t current_index = stack[stack_size - 1u];
    const struct ExpressionNode *node = &nodes[current_index];

    if (is_expanded[current_index] != 0u || node->operation == OPERATION_LEAF) {
      --stack_size;

      switch (node->operation) {
      case OPERATION_LEAF:
        labels[current_index] = 1u;
        break;

      case OPERATION_NEGATE:
        labels[current_index] = labels[node->left_index];
        break;

      default: {
        uint8_t left_label = labels[node->left_index];
        uint8_t right_label = labels[node->right_index];

        labels[current_index] =
            left_label == right_label
                ? (uint8_t)(left_label + 1u)
                : (left_label > right_label ? left_label : right_label);
        break;
      }
      }

      continue;
    }

    is_expanded[current_index] = 1u;

    if (node->right_index != NO_CHILD) {
      stack[stack_size++] = node->right_index;
    }

    if (node->left_index != NO_CHILD) {
      stack[stack_size++] = node->left_index;
    }
  }

  return labels[root_index];
}

/*
 * Labels nodes in array order, relying on every child appearing before its
 * parent. Returns the label of the last node, or 0 if count is 0.
 */
uint8_t sethi_ullman_label_bottom_up_flat(const struct ExpressionNode *nodes,
                                          size_t count, uint8_t *labels) {
  for (size_t i = 0; i < count; ++i) {
    const struct ExpressionNode *node = &nodes[i];

    switch (node->operation) {
    case OPERATION_LEAF:
      labels[i] = 1u;
      break;

    case OPERATION_NEGATE:
      labels[i] = labels[node->left_index];
      break;

    default: {
      uint8_t left_label = labels[node->left_index];
      uint8_t right_label = labels[node->right_index];

      labels[i] = left_label == right_label
                      ? (uint8_t)(left_label + 1u)
                      : (left_label > right_label ? left_label : right_label);
      break;
    }
    }
  }

  return count > 0 ? labels[count - 1u] : 0u;
}

/*
 * Labels nodes in array order and flags commutative nodes whose right label is
 * larger for swapping. Returns the label of the last node, or 0 if count is 0.
 */
uint8_t sethi_ullman_label_commutative_cost(const struct ExpressionNode *nodes,
                                            size_t count, uint8_t *labels,
                                            uint8_t *swap_flags) {
  for (size_t i = 0; i < count; ++i) {
    const struct ExpressionNode *node = &nodes[i];

    swap_flags[i] = 0;

    switch (node->operation) {
    case OPERATION_LEAF:
      labels[i] = 1u;
      break;

    case OPERATION_NEGATE:
      labels[i] = labels[node->left_index];
      break;

    default: {
      uint8_t left_label = labels[node->left_index];
      uint8_t right_label = labels[node->right_index];
      uint8_t is_commutative = (uint8_t)(node->operation == OPERATION_ADD ||
                                         node->operation == OPERATION_MUL ||
                                         node->operation == OPERATION_XOR);

      if (is_commutative != 0u && right_label > left_label) {
        swap_flags[i] = 1u;
      }

      labels[i] = left_label == right_label
                      ? (uint8_t)(left_label + 1u)
                      : (left_label > right_label ? left_label : right_label);
      break;
    }
    }
  }

  return count > 0 ? labels[count - 1u] : 0u;
}

/*
 * Estimates the peak register count when the left subtree is always evaluated
 * first. Returns the estimated register count of the subtree at node_index.
 */
uint8_t sethi_ullman_peak_regs_naive_left(const struct ExpressionNode *nodes,
                                          uint8_t node_index) {
  const struct ExpressionNode *node = &nodes[node_index];

  switch (node->operation) {
  case OPERATION_LEAF:
    return 1u;

  case OPERATION_NEGATE:
    return sethi_ullman_peak_regs_naive_left(nodes, node->left_index);

  default:
    break;
  }

  uint8_t left_registers =
      sethi_ullman_peak_regs_naive_left(nodes, node->left_index);
  uint8_t right_registers =
      sethi_ullman_peak_regs_naive_left(nodes, node->right_index);
  uint8_t right_required_registers = (uint8_t)(right_registers + 1u);

  return left_registers > right_required_registers ? left_registers
                                                   : right_required_registers;
}

/*
 * Writes a post-order evaluation sequence, evaluating the child with the larger
 * label first. Returns the next free position in out_order.
 */
size_t sethi_ullman_gen_order_recursive(const struct ExpressionNode *nodes,
                                        const uint8_t *labels,
                                        uint8_t node_index, uint8_t *out_order,
                                        size_t order_position) {
  const struct ExpressionNode *node = &nodes[node_index];

  switch (node->operation) {
  case OPERATION_LEAF: {
    out_order[order_position++] = node_index;
    return order_position;
  }

  case OPERATION_NEGATE: {
    order_position = sethi_ullman_gen_order_recursive(
        nodes, labels, node->left_index, out_order, order_position);
    out_order[order_position++] = node_index;
    return order_position;
  }

  default:
    break;
  }

  if (labels[node->right_index] > labels[node->left_index]) {
    order_position = sethi_ullman_gen_order_recursive(
        nodes, labels, node->right_index, out_order, order_position);
    order_position = sethi_ullman_gen_order_recursive(
        nodes, labels, node->left_index, out_order, order_position);
  } else {
    order_position = sethi_ullman_gen_order_recursive(
        nodes, labels, node->left_index, out_order, order_position);
    order_position = sethi_ullman_gen_order_recursive(
        nodes, labels, node->right_index, out_order, order_position);
  }

  out_order[order_position++] = node_index;
  return order_position;
}

/*
 * Writes a post-order evaluation sequence using an explicit stack, matching the
 * recursive order. Returns the number of entries written to out_order.
 */
size_t sethi_ullman_gen_order_iterative(const struct ExpressionNode *nodes,
                                        const uint8_t *labels,
                                        uint8_t root_index,
                                        uint8_t *out_order) {
  uint8_t stack[MAX_STACK_SIZE];
  uint8_t is_visited[MAX_STACK_SIZE];
  size_t stack_size = 0;
  size_t order_size = 0;

  for (size_t i = 0; i < MAX_STACK_SIZE; ++i) {
    is_visited[i] = 0;
  }

  stack[stack_size++] = root_index;

  while (stack_size > 0) {
    uint8_t current_index = stack[stack_size - 1u];
    const struct ExpressionNode *node = &nodes[current_index];

    if (is_visited[current_index] != 0u || node->operation == OPERATION_LEAF) {
      --stack_size;
      out_order[order_size++] = current_index;
      continue;
    }

    is_visited[current_index] = 1u;

    switch (node->operation) {
    case OPERATION_NEGATE:
      stack[stack_size++] = node->left_index;
      break;

    default:
      if (labels[node->right_index] > labels[node->left_index]) {
        stack[stack_size++] = node->left_index;
        stack[stack_size++] = node->right_index;
      } else {
        stack[stack_size++] = node->right_index;
        stack[stack_size++] = node->left_index;
      }
      break;
    }
  }

  return order_size;
}

/*
 * Counts the binary nodes whose two children both need at least budget
 * registers. Returns that count.
 */
uint32_t sethi_ullman_count_spills(const struct ExpressionNode *nodes,
                                   const uint8_t *labels, size_t count,
                                   uint8_t budget) {
  uint32_t spill_count = 0;

  for (size_t i = 0; i < count; ++i) {
    const struct ExpressionNode *node = &nodes[i];

    if (node->operation >= OPERATION_ADD && node->operation <= OPERATION_XOR) {
      if (labels[node->left_index] >= budget &&
          labels[node->right_index] >= budget) {
        ++spill_count;
      }
    }
  }

  return spill_count;
}

/*
 * Evaluates the nodes in the given order on a value stack, counting maximum
 * depth and stack overflows. Returns a hash of the final top value, the maximum
 * depth and the spill count.
 */
uint32_t sethi_ullman_eval_schedule(const struct ExpressionNode *nodes,
                                    const uint8_t *order, size_t count,
                                    uint8_t budget) {
  uint32_t values[MAX_STACK_SIZE];
  size_t value_stack_size = 0;
  uint32_t max_depth = 0;
  uint32_t spill_count = 0;

  for (size_t i = 0; i < count; ++i) {
    const struct ExpressionNode *node = &nodes[order[i]];

    switch (node->operation) {
    case OPERATION_LEAF:
      values[value_stack_size++] = node->value;
      break;

    case OPERATION_NEGATE:
      values[value_stack_size - 1u] = 0u - values[value_stack_size - 1u];
      break;

    default: {
      uint32_t right_operand = values[--value_stack_size];
      uint32_t left_operand = values[value_stack_size - 1u];

      switch (node->operation) {
      case OPERATION_ADD:
        values[value_stack_size - 1u] = left_operand + right_operand;
        break;

      case OPERATION_SUB:
        values[value_stack_size - 1u] = left_operand - right_operand;
        break;

      case OPERATION_MUL:
        values[value_stack_size - 1u] = left_operand * right_operand;
        break;

      default:
        values[value_stack_size - 1u] = left_operand ^ right_operand;
        break;
      }

      break;
    }
    }

    if ((uint32_t)value_stack_size > max_depth) {
      max_depth = (uint32_t)value_stack_size;
    }

    if (value_stack_size > (size_t)budget) {
      ++spill_count;
    }
  }

  return values[0] ^ (max_depth << MAX_DEPTH_SHIFT) ^
         (spill_count << SPILL_COUNT_SHIFT);
}

/*
 * Compares the labels of the two children of every binary node.
 * Returns the number of nodes with equal child labels plus the shifted sum of
 * the label differences.
 */
uint32_t sethi_ullman_balance_stats(const struct ExpressionNode *nodes,
                                    const uint8_t *labels, size_t count) {
  uint32_t equal_node_count = 0;
  uint32_t label_difference_sum = 0;

  for (size_t i = 0; i < count; ++i) {
    const struct ExpressionNode *node = &nodes[i];

    if (node->operation >= OPERATION_ADD && node->operation <= OPERATION_XOR) {
      uint8_t left_label = labels[node->left_index];
      uint8_t right_label = labels[node->right_index];

      if (left_label == right_label) {
        ++equal_node_count;
      } else {
        label_difference_sum +=
            (uint32_t)(left_label > right_label ? left_label - right_label
                                                : right_label - left_label);
      }
    }
  }

  return equal_node_count + (label_difference_sum << DIFFERENCE_SUM_SHIFT);
}

/*
 * Runs every labeling, ordering, spill and evaluation routine on one generated
 * expression tree. Returns an exit code derived from the results and the first
 * byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];
  struct ExpressionNode nodes[NODE_COUNT];

  // Topological order: leaves 0..6, unary 7, inner 8..13, root 14.
  for (size_t i = 0; i < LEAF_NODE_COUNT; ++i) {
    nodes[i].operation = OPERATION_LEAF;
    nodes[i].left_index = NO_CHILD;
    nodes[i].right_index = NO_CHILD;
    nodes[i].value = seed + (uint32_t)(i * LEAF_VALUE_STEP + 1u);
  }

  nodes[7] = (struct ExpressionNode){OPERATION_NEGATE, 6u, NO_CHILD, 0u};
  nodes[8] = (struct ExpressionNode){OPERATION_ADD, 0u, 1u, 0u};
  nodes[9] = (struct ExpressionNode){OPERATION_SUB, 2u, 3u, 0u};
  nodes[10] = (struct ExpressionNode){OPERATION_MUL, 4u, 5u, 0u};
  nodes[11] = (struct ExpressionNode){OPERATION_ADD, 7u, 10u, 0u};
  nodes[12] = (struct ExpressionNode){OPERATION_XOR, 8u, 9u, 0u};
  nodes[13] = (struct ExpressionNode){OPERATION_NEGATE, 12u, NO_CHILD, 0u};
  nodes[14] = (struct ExpressionNode){(uint8_t)(OPERATION_ADD + (seed & 3u)),
                                      13u, 11u, 0u};

  uint8_t recursive_labels[NODE_COUNT] = {0};
  uint8_t leaf_zero_labels[NODE_COUNT] = {0};
  uint8_t two_stack_labels[NODE_COUNT] = {0};
  uint8_t one_stack_labels[NODE_COUNT] = {0};
  uint8_t flat_labels[NODE_COUNT] = {0};
  uint8_t commutative_labels[NODE_COUNT] = {0};
  uint8_t swap_flags[NODE_COUNT] = {0};
  uint8_t recursive_order[NODE_COUNT] = {0};
  uint8_t iterative_order[NODE_COUNT] = {0};

  uint32_t combined_result = 0;

  combined_result += sethi_ullman_label_recursive(nodes, 14u, recursive_labels);
  combined_result ^=
      sethi_ullman_label_leaf_zero(nodes, 14u, 1u, leaf_zero_labels);
  combined_result += sethi_ullman_label_two_stack(nodes, 14u, two_stack_labels);
  combined_result ^= sethi_ullman_label_one_stack(nodes, 14u, one_stack_labels);
  combined_result +=
      sethi_ullman_label_bottom_up_flat(nodes, NODE_COUNT, flat_labels);
  combined_result ^= sethi_ullman_label_commutative_cost(
      nodes, NODE_COUNT, commutative_labels, swap_flags);
  combined_result += sethi_ullman_peak_regs_naive_left(nodes, 14u);

  size_t recursive_order_length = sethi_ullman_gen_order_recursive(
      nodes, recursive_labels, 14u, recursive_order, 0u);
  size_t iterative_order_length = sethi_ullman_gen_order_iterative(
      nodes, flat_labels, 14u, iterative_order);

  combined_result ^= (uint32_t)recursive_order_length;
  combined_result += (uint32_t)iterative_order_length;
  combined_result ^= sethi_ullman_count_spills(
      nodes, recursive_labels, NODE_COUNT, 2u + (uint8_t)(seed & 1u));
  combined_result += sethi_ullman_eval_schedule(nodes, recursive_order,
                                                recursive_order_length, 3u);
  combined_result ^= sethi_ullman_eval_schedule(nodes, iterative_order,
                                                iterative_order_length, 2u);
  combined_result +=
      sethi_ullman_balance_stats(nodes, recursive_labels, NODE_COUNT);

  for (size_t i = 0; i < NODE_COUNT; ++i) {
    combined_result ^= swap_flags[i];
  }

  return (int)((combined_result + (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
