// @esw loop switch signed array char struct
#include <stddef.h>
#include <stdint.h>

#define SCORE_INFINITY 100000
#define LEAF_COUNT 32u
#define NODE_CAPACITY 40u
#define BRANCHING_FACTOR 3u
#define NODE_KIND_COUNT 3u
#define STACK_CAPACITY 32u
#define BOTTOM_UP_CAPACITY 64u
#define PHASE_START 0u
#define PHASE_LEFT_DONE 1u
#define PHASE_RIGHT_DONE 2u
#define SEED_ARGC_MULTIPLIER 29u
#define LEAF_STRIDE 37u
#define LEAF_MODULUS 201u
#define LEAF_BIAS 100
#define NODE_SCORE_STEP 10u
#define NODE_SCORE_BIAS 20
#define NODE_LEAF_SCORE_STRIDE 41u
#define NODE_LEAF_SCORE_MODULUS 199u
#define NODE_LEAF_SCORE_BIAS 99
#define UNROLLED_BASE_MASK 0x1cu
#define EXIT_CODE_MASK 0x7fu

struct MinimaxNode {
  int32_t score;
  uint16_t first_child;
  uint16_t child_count;
};

/*
 * Returns the minimax value of a balanced leaf range, recursing on both halves.
 */
int32_t minimax_binary_recursive(const int32_t *leaves, size_t low_index,
                                 size_t high_index, uint32_t is_max) {
  if (high_index - low_index <= 1u) {
    return leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;
  int32_t left_value =
      minimax_binary_recursive(leaves, low_index, middle_index, is_max ^ 1u);
  int32_t right_value =
      minimax_binary_recursive(leaves, middle_index, high_index, is_max ^ 1u);

  if (is_max != 0u) {
    return left_value > right_value ? left_value : right_value;
  }

  return left_value < right_value ? left_value : right_value;
}

/*
 * Returns the negamax value of a balanced leaf range, recursing on both halves.
 */
int32_t negamax_binary_recursive(const int32_t *leaves, size_t low_index,
                                 size_t high_index, int32_t sign) {
  if (high_index - low_index <= 1u) {
    return sign * leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;
  int32_t left_value =
      -negamax_binary_recursive(leaves, low_index, middle_index, -sign);
  int32_t right_value =
      -negamax_binary_recursive(leaves, middle_index, high_index, -sign);

  return left_value > right_value ? left_value : right_value;
}

/*
 * Returns the minimax value of a balanced leaf range, selecting each result
 * without branches.
 */
int32_t minimax_branchless_pair(const int32_t *leaves, size_t low_index,
                                size_t high_index, uint32_t is_max) {
  if (high_index - low_index <= 1u) {
    return leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;
  int32_t left_value =
      minimax_branchless_pair(leaves, low_index, middle_index, is_max ^ 1u);
  int32_t right_value =
      minimax_branchless_pair(leaves, middle_index, high_index, is_max ^ 1u);
  int32_t larger_value = left_value > right_value ? left_value : right_value;
  int32_t smaller_value = left_value < right_value ? left_value : right_value;

  return is_max != 0u ? larger_value : smaller_value;
}

/*
 * Returns the minimax value of the leaves, combining one level at a time from
 * the bottom up.
 */
int32_t minimax_bottom_up_levels(const int32_t *leaves, size_t leaf_count) {
  int32_t level_values[BOTTOM_UP_CAPACITY];

  for (size_t i = 0; i < leaf_count; ++i) {
    level_values[i] = leaves[i];
  }

  size_t width = leaf_count;
  size_t depth = 0u;

  for (size_t remaining = leaf_count; remaining > 1u; remaining >>= 1u) {
    ++depth;
  }

  uint32_t is_max = (uint32_t)(depth & 1u);

  while (width > 1u) {
    size_t half_width = width >> 1u;

    for (size_t i = 0; i < half_width; ++i) {
      int32_t left_value = level_values[i * 2u];
      int32_t right_value = level_values[i * 2u + 1u];

      level_values[i] =
          is_max != 0u ? (left_value > right_value ? left_value : right_value)
                       : (left_value < right_value ? left_value : right_value);
    }

    width = half_width;
    is_max ^= 1u;
  }

  return level_values[0];
}

/*
 * Returns the minimax value of four leaves starting at base_index, with the
 * tree unrolled to depth two.
 */
int32_t minimax_unrolled_depth2(const int32_t *leaves, size_t base_index) {
  int32_t first_leaf = leaves[base_index];
  int32_t second_leaf = leaves[base_index + 1u];
  int32_t third_leaf = leaves[base_index + 2u];
  int32_t fourth_leaf = leaves[base_index + 3u];
  int32_t first_minimum = first_leaf < second_leaf ? first_leaf : second_leaf;
  int32_t second_minimum = third_leaf < fourth_leaf ? third_leaf : fourth_leaf;

  return first_minimum > second_minimum ? first_minimum : second_minimum;
}

/*
 * Returns the minimax value of a balanced leaf range, using an explicit stack
 * instead of recursion.
 */
int32_t minimax_iterative_explicit_stack(const int32_t *leaves,
                                         size_t leaf_count) {
  size_t stack_low_index[STACK_CAPACITY];
  size_t stack_high_index[STACK_CAPACITY];
  uint8_t stack_is_max[STACK_CAPACITY];
  uint8_t stack_phase[STACK_CAPACITY];
  int32_t stack_left_value[STACK_CAPACITY];
  int32_t returned_value = 0;
  size_t stack_top = 0;

  stack_low_index[0] = 0u;
  stack_high_index[0] = leaf_count;
  stack_is_max[0] = 1u;
  stack_phase[0] = PHASE_START;

  for (;;) {
    size_t low_index = stack_low_index[stack_top];
    size_t high_index = stack_high_index[stack_top];

    switch (stack_phase[stack_top]) {
    case PHASE_START:
      if (high_index - low_index <= 1u) {
        returned_value = leaves[low_index];

        if (stack_top == 0u) {
          return returned_value;
        }

        --stack_top;
        continue;
      }

      stack_phase[stack_top] = PHASE_LEFT_DONE;

      size_t left_middle_index = low_index + (high_index - low_index) / 2u;

      ++stack_top;
      stack_low_index[stack_top] = low_index;
      stack_high_index[stack_top] = left_middle_index;
      stack_is_max[stack_top] = (uint8_t)(stack_is_max[stack_top - 1u] ^ 1u);
      stack_phase[stack_top] = PHASE_START;
      break;

    case PHASE_LEFT_DONE:
      stack_left_value[stack_top] = returned_value;
      stack_phase[stack_top] = PHASE_RIGHT_DONE;

      size_t right_middle_index = low_index + (high_index - low_index) / 2u;

      ++stack_top;
      stack_low_index[stack_top] = right_middle_index;
      stack_high_index[stack_top] = high_index;
      stack_is_max[stack_top] = (uint8_t)(stack_is_max[stack_top - 1u] ^ 1u);
      stack_phase[stack_top] = PHASE_START;
      break;

    default:
      /* PHASE_RIGHT_DONE: combine the left and right values. */
      {
        int32_t left_value = stack_left_value[stack_top];
        int32_t right_value = returned_value;

        returned_value =
            stack_is_max[stack_top] != 0u
                ? (left_value > right_value ? left_value : right_value)
                : (left_value < right_value ? left_value : right_value);
      }

      if (stack_top == 0u) {
        return returned_value;
      }

      --stack_top;
      break;
    }
  }
}

/*
 * Returns the minimax value of a general tree, with each node's children
 * visited in order.
 */
int32_t minimax_general_tree_recursive(const struct MinimaxNode *nodes,
                                       size_t node_index, uint32_t is_max) {
  if (nodes[node_index].child_count == 0u) {
    return nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = is_max != 0u ? -SCORE_INFINITY : SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value = minimax_general_tree_recursive(
        nodes, first_child_index + k, is_max ^ 1u);

    if ((is_max != 0u && child_value > best_value) ||
        (is_max == 0u && child_value < best_value)) {
      best_value = child_value;
    }
  }

  return best_value;
}

/*
 * Returns the negamax value of a general tree, with each node's children
 * visited in order.
 */
int32_t negamax_general_tree_recursive(const struct MinimaxNode *nodes,
                                       size_t node_index, int32_t sign) {
  if (nodes[node_index].child_count == 0u) {
    return sign * nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = -SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value =
        -negamax_general_tree_recursive(nodes, first_child_index + k, -sign);

    if (child_value > best_value) {
      best_value = child_value;
    }
  }

  return best_value;
}

/*
 * Returns the best negamax value among the root's children and stores the index
 * of that child.
 */
int32_t minimax_best_move_root(const struct MinimaxNode *nodes,
                               size_t root_index, uint32_t *best_child_index) {
  size_t first_child_index = nodes[root_index].first_child;
  int32_t best_value = -SCORE_INFINITY;
  uint32_t chosen_child_index = 0u;

  for (uint16_t k = 0; k < nodes[root_index].child_count; ++k) {
    int32_t child_value =
        minimax_general_tree_recursive(nodes, first_child_index + k, 0u);

    if (child_value > best_value) {
      best_value = child_value;
      chosen_child_index = (uint32_t)k;
    }
  }

  *best_child_index = chosen_child_index;
  return best_value;
}

/*
 * Returns the minimax value of a general tree, stopping at depth zero and using
 * each node's score there.
 */
int32_t minimax_depth_limited(const struct MinimaxNode *nodes,
                              size_t node_index, uint32_t depth,
                              uint32_t is_max) {
  if (depth == 0u || nodes[node_index].child_count == 0u) {
    return nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = is_max != 0u ? -SCORE_INFINITY : SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value = minimax_depth_limited(nodes, first_child_index + k,
                                                depth - 1u, is_max ^ 1u);

    if ((is_max != 0u && child_value > best_value) ||
        (is_max == 0u && child_value < best_value)) {
      best_value = child_value;
    }
  }

  return best_value;
}

/*
 * Returns the value of a balanced leaf range where nodes cycle through max,
 * min, and average.
 */
int32_t minimax_expectiminimax_average(const int32_t *leaves, size_t low_index,
                                       size_t high_index, uint32_t node_kind) {
  if (high_index - low_index <= 1u) {
    return leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;
  uint32_t next_kind = (node_kind + 1u) % NODE_KIND_COUNT;
  int32_t left_value = minimax_expectiminimax_average(leaves, low_index,
                                                      middle_index, next_kind);
  int32_t right_value = minimax_expectiminimax_average(leaves, middle_index,
                                                       high_index, next_kind);

  switch (node_kind) {
  case 0u:
    return left_value > right_value ? left_value : right_value;
  case 1u:
    return left_value < right_value ? left_value : right_value;
  default:
    return (left_value + right_value) / 2;
  }
}

/*
 * Returns the minimax value of a general tree, with leaf scores pulled toward
 * zero by their depth.
 */
int32_t minimax_tiebreak_shallow(const struct MinimaxNode *nodes,
                                 size_t node_index, uint32_t depth,
                                 uint32_t is_max) {
  if (nodes[node_index].child_count == 0u) {
    int32_t score = nodes[node_index].score;

    return score > 0 ? score - (int32_t)depth
                     : (score < 0 ? score + (int32_t)depth : 0);
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = is_max != 0u ? -SCORE_INFINITY : SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value = minimax_tiebreak_shallow(nodes, first_child_index + k,
                                                   depth + 1u, is_max ^ 1u);

    if ((is_max != 0u && child_value > best_value) ||
        (is_max == 0u && child_value < best_value)) {
      best_value = child_value;
    }
  }

  return best_value;
}

/*
 * Runs every minimax variant on the same generated tree and leaves.
 * Returns an exit code derived from the results, the chosen child, and argv[0].
 */
int main(int argc, char **argv) {
  int32_t leaves[LEAF_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < LEAF_COUNT; ++i) {
    leaves[i] = (int32_t)((seed + (uint32_t)i * LEAF_STRIDE) % LEAF_MODULUS) -
                LEAF_BIAS;
  }

  struct MinimaxNode nodes[NODE_CAPACITY];

  nodes[0] = (struct MinimaxNode){0, 1u, BRANCHING_FACTOR};

  for (size_t i = 1; i <= BRANCHING_FACTOR; ++i) {
    nodes[i] = (struct MinimaxNode){
        (int32_t)(i * NODE_SCORE_STEP) - NODE_SCORE_BIAS,
        (uint16_t)(4u + (i - 1u) * BRANCHING_FACTOR), BRANCHING_FACTOR};
  }

  for (size_t i = 4; i <= 12u; ++i) {
    nodes[i] = (struct MinimaxNode){
        leaves[i % LEAF_COUNT], (uint16_t)(13u + (i - 4u) * BRANCHING_FACTOR),
        BRANCHING_FACTOR};
  }

  for (size_t i = 13; i < NODE_CAPACITY; ++i) {
    nodes[i] = (struct MinimaxNode){
        (int32_t)((seed + (uint32_t)i * NODE_LEAF_SCORE_STRIDE) %
                  NODE_LEAF_SCORE_MODULUS) -
            NODE_LEAF_SCORE_BIAS,
        0u, 0u};
  }

  uint32_t best_child_index = 0u;
  int32_t binary_result = minimax_binary_recursive(leaves, 0u, LEAF_COUNT, 1u);
  int32_t negamax_binary_result =
      negamax_binary_recursive(leaves, 0u, LEAF_COUNT, 1);
  int32_t branchless_pair_result =
      minimax_branchless_pair(leaves, 0u, LEAF_COUNT, 1u);
  int32_t bottom_up_result = minimax_bottom_up_levels(leaves, LEAF_COUNT);
  int32_t unrolled_result =
      minimax_unrolled_depth2(leaves, (size_t)(seed & UNROLLED_BASE_MASK));
  int32_t explicit_stack_result =
      minimax_iterative_explicit_stack(leaves, LEAF_COUNT);
  int32_t general_tree_result = minimax_general_tree_recursive(nodes, 0u, 1u);
  int32_t negamax_general_tree_result =
      negamax_general_tree_recursive(nodes, 0u, 1);
  int32_t best_move_result =
      minimax_best_move_root(nodes, 0u, &best_child_index);
  int32_t depth_limited_result = minimax_depth_limited(nodes, 0u, 2u, 1u);
  int32_t expectiminimax_result =
      minimax_expectiminimax_average(leaves, 0u, LEAF_COUNT, 0u);
  int32_t tiebreak_result = minimax_tiebreak_shallow(nodes, 0u, 0u, 1u);

  uint32_t combined_result =
      (uint32_t)(binary_result + negamax_binary_result +
                 branchless_pair_result + bottom_up_result + unrolled_result +
                 explicit_stack_result) +
      (uint32_t)(general_tree_result + negamax_general_tree_result +
                 best_move_result + depth_limited_result +
                 expectiminimax_result + tiebreak_result) +
      best_child_index;

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
