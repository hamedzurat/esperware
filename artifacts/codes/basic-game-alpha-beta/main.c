// @esw loop switch signed array char struct
#include <stddef.h>
#include <stdint.h>

#define SCORE_INFINITY 10000
#define MTDF_SEARCH_BOUND 1000
#define LEAF_COUNT 32u
#define NODE_CAPACITY 40u
#define BRANCHING_FACTOR 3u
#define CHILD_ORDER_CAPACITY 8u
#define STACK_CAPACITY 32u
#define PHASE_START 0u
#define PHASE_LEFT_DONE 1u
#define PHASE_RIGHT_DONE 2u
#define TRANSPOSITION_TABLE_SIZE 64u
#define TRANSPOSITION_SLOT_MASK 0x3fu
#define TRANSPOSITION_EXACT 1u
#define TRANSPOSITION_LOWER_BOUND 2u
#define TRANSPOSITION_UPPER_BOUND 3u
#define SEED_ARGC_MULTIPLIER 31u
#define LEAF_STRIDE 43u
#define LEAF_MODULUS 201u
#define LEAF_BIAS 100
#define LEAF_SPARSE_MULTIPLIER 17u
#define NODE_SCORE_MODULUS 81u
#define NODE_SCORE_BIAS 40
#define NODE_LEAF_SCORE_MULTIPLIER 47u
#define NODE_LEAF_SCORE_MODULUS 199u
#define NODE_LEAF_SCORE_BIAS 99
#define EXIT_CODE_MASK 0x7fu

struct AlphaBetaNode {
  int32_t score;
  uint16_t first_child;
  uint16_t child_count;
};

/*
 * Searches a balanced leaf range with fail-hard windows, returning a value
 * clamped to the window.
 */
int32_t alphabeta_fail_hard_recursive(const int32_t *leaves, size_t low_index,
                                      size_t high_index, int32_t alpha,
                                      int32_t beta, uint32_t is_max) {
  if (high_index - low_index <= 1u) {
    return leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;

  if (is_max != 0u) {
    int32_t child_value = alphabeta_fail_hard_recursive(
        leaves, low_index, middle_index, alpha, beta, 0u);

    if (child_value > alpha) {
      alpha = child_value;
    }

    if (alpha >= beta) {
      return beta;
    }

    child_value = alphabeta_fail_hard_recursive(leaves, middle_index,
                                                high_index, alpha, beta, 0u);
    return child_value > alpha ? (child_value >= beta ? beta : child_value)
                               : alpha;
  }

  int32_t child_value = alphabeta_fail_hard_recursive(
      leaves, low_index, middle_index, alpha, beta, 1u);

  if (child_value < beta) {
    beta = child_value;
  }

  if (alpha >= beta) {
    return alpha;
  }

  child_value = alphabeta_fail_hard_recursive(leaves, middle_index, high_index,
                                              alpha, beta, 1u);
  return child_value < beta ? (child_value <= alpha ? alpha : child_value)
                            : beta;
}

/*
 * Searches a balanced leaf range with fail-soft windows, returning the best
 * value found.
 */
int32_t alphabeta_fail_soft_recursive(const int32_t *leaves, size_t low_index,
                                      size_t high_index, int32_t alpha,
                                      int32_t beta, uint32_t is_max) {
  if (high_index - low_index <= 1u) {
    return leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;

  if (is_max != 0u) {
    int32_t best_value = alphabeta_fail_soft_recursive(
        leaves, low_index, middle_index, alpha, beta, 0u);

    if (best_value >= beta) {
      return best_value;
    }

    if (best_value > alpha) {
      alpha = best_value;
    }

    int32_t child_value = alphabeta_fail_soft_recursive(
        leaves, middle_index, high_index, alpha, beta, 0u);
    return child_value > best_value ? child_value : best_value;
  }

  int32_t best_value = alphabeta_fail_soft_recursive(
      leaves, low_index, middle_index, alpha, beta, 1u);

  if (best_value <= alpha) {
    return best_value;
  }

  if (best_value < beta) {
    beta = best_value;
  }

  int32_t child_value = alphabeta_fail_soft_recursive(
      leaves, middle_index, high_index, alpha, beta, 1u);
  return child_value < best_value ? child_value : best_value;
}

/*
 * Searches a balanced leaf range in negamax form, with sign flipping at each
 * level.
 */
int32_t negamax_alphabeta_recursive(const int32_t *leaves, size_t low_index,
                                    size_t high_index, int32_t alpha,
                                    int32_t beta, int32_t sign) {
  if (high_index - low_index <= 1u) {
    return sign * leaves[low_index];
  }

  size_t middle_index = low_index + (high_index - low_index) / 2u;
  int32_t best_value = -negamax_alphabeta_recursive(
      leaves, low_index, middle_index, -beta, -alpha, -sign);

  if (best_value >= beta) {
    return best_value;
  }

  if (best_value > alpha) {
    alpha = best_value;
  }

  int32_t child_value = -negamax_alphabeta_recursive(
      leaves, middle_index, high_index, -beta, -alpha, -sign);
  return child_value > best_value ? child_value : best_value;
}

/*
 * Searches a general tree in node order and returns the minimax value, counting
 * visited nodes.
 */
int32_t alphabeta_general_tree(const struct AlphaBetaNode *nodes,
                               size_t node_index, int32_t alpha, int32_t beta,
                               uint32_t is_max, uint32_t *visited) {
  (*visited)++;

  if (nodes[node_index].child_count == 0u) {
    return nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = is_max != 0u ? -SCORE_INFINITY : SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value = alphabeta_general_tree(
        nodes, first_child_index + k, alpha, beta, is_max ^ 1u, visited);

    if (is_max != 0u) {
      if (child_value > best_value) {
        best_value = child_value;
      }

      if (best_value > alpha) {
        alpha = best_value;
      }
    } else {
      if (child_value < best_value) {
        best_value = child_value;
      }

      if (best_value < beta) {
        beta = best_value;
      }
    }

    if (alpha >= beta) {
      break;
    }
  }

  return best_value;
}

/*
 * Searches the children from last to first and returns the minimax value,
 * counting visited nodes.
 */
int32_t alphabeta_reverse_order(const struct AlphaBetaNode *nodes,
                                size_t node_index, int32_t alpha, int32_t beta,
                                uint32_t is_max, uint32_t *visited) {
  (*visited)++;

  if (nodes[node_index].child_count == 0u) {
    return nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = is_max != 0u ? -SCORE_INFINITY : SCORE_INFINITY;

  for (size_t k = nodes[node_index].child_count; k > 0u; --k) {
    int32_t child_value = alphabeta_reverse_order(
        nodes, first_child_index + k - 1u, alpha, beta, is_max ^ 1u, visited);

    if (is_max != 0u) {
      if (child_value > best_value) {
        best_value = child_value;
      }

      if (best_value > alpha) {
        alpha = best_value;
      }
    } else {
      if (child_value < best_value) {
        best_value = child_value;
      }

      if (best_value < beta) {
        beta = best_value;
      }
    }

    if (alpha >= beta) {
      break;
    }
  }

  return best_value;
}

/*
 * Sorts the children by static score, searches them in that order, and returns
 * the minimax value.
 */
int32_t alphabeta_ordered_children(const struct AlphaBetaNode *nodes,
                                   size_t node_index, int32_t alpha,
                                   int32_t beta, uint32_t is_max,
                                   uint32_t *visited) {
  (*visited)++;

  uint16_t child_count = nodes[node_index].child_count;

  if (child_count == 0u) {
    return nodes[node_index].score;
  }

  uint16_t child_order[CHILD_ORDER_CAPACITY];
  size_t first_child_index = nodes[node_index].first_child;

  for (uint16_t i = 0; i < child_count; ++i) {
    child_order[i] = (uint16_t)(first_child_index + i);
  }

  for (uint16_t i = 1; i < child_count; ++i) {
    uint16_t node_to_insert = child_order[i];
    uint16_t j = i;

    while (j > 0u && ((is_max != 0u && nodes[child_order[j - 1u]].score <
                                           nodes[node_to_insert].score) ||
                      (is_max == 0u && nodes[child_order[j - 1u]].score >
                                           nodes[node_to_insert].score))) {
      child_order[j] = child_order[j - 1u];
      --j;
    }

    child_order[j] = node_to_insert;
  }

  int32_t best_value = is_max != 0u ? -SCORE_INFINITY : SCORE_INFINITY;

  for (uint16_t i = 0; i < child_count; ++i) {
    int32_t child_value = alphabeta_ordered_children(
        nodes, child_order[i], alpha, beta, is_max ^ 1u, visited);

    if (is_max != 0u) {
      if (child_value > best_value) {
        best_value = child_value;
      }

      if (best_value > alpha) {
        alpha = best_value;
      }
    } else {
      if (child_value < best_value) {
        best_value = child_value;
      }

      if (best_value < beta) {
        beta = best_value;
      }
    }

    if (alpha >= beta) {
      break;
    }
  }

  return best_value;
}

/*
 * Searches with principal variation search, using null windows after the first
 * child, and returns the negamax value.
 */
int32_t alphabeta_pvs_recursive(const struct AlphaBetaNode *nodes,
                                size_t node_index, int32_t alpha, int32_t beta,
                                int32_t sign, uint32_t *visited) {
  (*visited)++;

  if (nodes[node_index].child_count == 0u) {
    return sign * nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = -SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value;

    if (k == 0u) {
      child_value = -alphabeta_pvs_recursive(nodes, first_child_index, -beta,
                                             -alpha, -sign, visited);
    } else {
      child_value = -alphabeta_pvs_recursive(
          nodes, first_child_index + k, -alpha - 1, -alpha, -sign, visited);

      if (child_value > alpha && child_value < beta) {
        child_value = -alphabeta_pvs_recursive(
            nodes, first_child_index + k, -beta, -child_value, -sign, visited);
      }
    }

    if (child_value > best_value) {
      best_value = child_value;
    }

    if (best_value > alpha) {
      alpha = best_value;
    }

    if (alpha >= beta) {
      break;
    }
  }

  return best_value;
}

/*
 * Searches the root in a window around guess, re-searching the full range if
 * the result falls outside it.
 */
int32_t alphabeta_aspiration_window(const struct AlphaBetaNode *nodes,
                                    size_t root_index, int32_t guess,
                                    int32_t delta, uint32_t *visited) {
  int32_t lower_bound = guess - delta;
  int32_t upper_bound = guess + delta;
  int32_t value = alphabeta_general_tree(nodes, root_index, lower_bound,
                                         upper_bound, 1u, visited);

  if (value <= lower_bound || value >= upper_bound) {
    return alphabeta_general_tree(nodes, root_index, -SCORE_INFINITY,
                                  SCORE_INFINITY, 1u, visited);
  }

  return value;
}

/*
 * Tests whether the negamax value of the node reaches bound, using a null
 * window. Returns the best value.
 */
int32_t alphabeta_null_window_test(const struct AlphaBetaNode *nodes,
                                   size_t node_index, int32_t bound,
                                   int32_t sign) {
  if (nodes[node_index].child_count == 0u) {
    return sign * nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = -SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value = -alphabeta_null_window_test(
        nodes, first_child_index + k, 1 - bound, -sign);

    if (child_value > best_value) {
      best_value = child_value;
    }

    if (best_value >= bound) {
      return best_value;
    }
  }

  return best_value;
}

/*
 * Finds the root value with MTD(f), repeating null-window searches around the
 * guess.
 */
int32_t alphabeta_mtdf_driver(const struct AlphaBetaNode *nodes,
                              size_t root_index, int32_t guess) {
  int32_t lower_bound = -MTDF_SEARCH_BOUND;
  int32_t upper_bound = MTDF_SEARCH_BOUND;
  int32_t current_score = guess;

  while (lower_bound < upper_bound) {
    int32_t beta =
        current_score == lower_bound ? current_score + 1 : current_score;

    current_score = alphabeta_null_window_test(nodes, root_index, beta, 1);

    if (current_score < beta) {
      upper_bound = current_score;
    } else {
      lower_bound = current_score;
    }
  }

  return current_score;
}

/*
 * Computes the max-min value of a balanced leaf range with an explicit stack
 * instead of recursion.
 */
int32_t alphabeta_iterative_stack(const int32_t *leaves, size_t leaf_count) {
  size_t stack_low_index[STACK_CAPACITY];
  size_t stack_high_index[STACK_CAPACITY];
  int32_t stack_alpha[STACK_CAPACITY];
  int32_t stack_beta[STACK_CAPACITY];
  int32_t stack_best[STACK_CAPACITY];
  uint8_t stack_is_max[STACK_CAPACITY];
  uint8_t stack_phase[STACK_CAPACITY];
  int32_t returned_value = 0;
  size_t stack_top = 0;

  stack_low_index[0] = 0u;
  stack_high_index[0] = leaf_count;
  stack_alpha[0] = -SCORE_INFINITY;
  stack_beta[0] = SCORE_INFINITY;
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
      ++stack_top;
      stack_low_index[stack_top] = low_index;
      stack_high_index[stack_top] = low_index + (high_index - low_index) / 2u;
      stack_alpha[stack_top] = stack_alpha[stack_top - 1u];
      stack_beta[stack_top] = stack_beta[stack_top - 1u];
      stack_is_max[stack_top] = (uint8_t)(stack_is_max[stack_top - 1u] ^ 1u);
      stack_phase[stack_top] = PHASE_START;
      break;

    case PHASE_LEFT_DONE:
      stack_best[stack_top] = returned_value;

      if (stack_is_max[stack_top] != 0u) {
        if (returned_value > stack_alpha[stack_top]) {
          stack_alpha[stack_top] = returned_value;
        }
      } else if (returned_value < stack_beta[stack_top]) {
        stack_beta[stack_top] = returned_value;
      }

      if (stack_alpha[stack_top] >= stack_beta[stack_top]) {
        returned_value = stack_best[stack_top];

        if (stack_top == 0u) {
          return returned_value;
        }

        --stack_top;
        continue;
      }

      stack_phase[stack_top] = PHASE_RIGHT_DONE;
      ++stack_top;
      stack_low_index[stack_top] = low_index + (high_index - low_index) / 2u;
      stack_high_index[stack_top] = high_index;
      stack_alpha[stack_top] = stack_alpha[stack_top - 1u];
      stack_beta[stack_top] = stack_beta[stack_top - 1u];
      stack_is_max[stack_top] = (uint8_t)(stack_is_max[stack_top - 1u] ^ 1u);
      stack_phase[stack_top] = PHASE_START;
      break;

    default:
      /* PHASE_RIGHT_DONE: combine the two child values. */
      returned_value =
          stack_is_max[stack_top] != 0u
              ? (returned_value > stack_best[stack_top] ? returned_value
                                                        : stack_best[stack_top])
              : (returned_value < stack_best[stack_top]
                     ? returned_value
                     : stack_best[stack_top]);

      if (stack_top == 0u) {
        return returned_value;
      }

      --stack_top;
      break;
    }
  }
}

/*
 * Searches with a transposition table keyed by node index, and returns the
 * negamax value.
 */
int32_t alphabeta_transposition_memo_recursive(
    const struct AlphaBetaNode *nodes, size_t node_index, int32_t alpha,
    int32_t beta, int32_t sign, int32_t *transposition_values,
    uint8_t *transposition_flags) {
  int32_t original_alpha = alpha;
  size_t slot = node_index & TRANSPOSITION_SLOT_MASK;

  if (transposition_flags[slot] == TRANSPOSITION_EXACT) {
    return transposition_values[slot];
  }

  if (transposition_flags[slot] == TRANSPOSITION_LOWER_BOUND &&
      transposition_values[slot] > alpha) {
    alpha = transposition_values[slot];
  } else if (transposition_flags[slot] == TRANSPOSITION_UPPER_BOUND &&
             transposition_values[slot] < beta) {
    beta = transposition_values[slot];
  }

  if (alpha >= beta) {
    return transposition_values[slot];
  }

  if (nodes[node_index].child_count == 0u) {
    return sign * nodes[node_index].score;
  }

  size_t first_child_index = nodes[node_index].first_child;
  int32_t best_value = -SCORE_INFINITY;

  for (uint16_t k = 0; k < nodes[node_index].child_count; ++k) {
    int32_t child_value = -alphabeta_transposition_memo_recursive(
        nodes, first_child_index + k, -beta, -alpha, -sign,
        transposition_values, transposition_flags);

    if (child_value > best_value) {
      best_value = child_value;
    }

    if (best_value > alpha) {
      alpha = best_value;
    }

    if (alpha >= beta) {
      break;
    }
  }

  transposition_values[slot] = best_value;

  if (best_value <= original_alpha) {
    transposition_flags[slot] = TRANSPOSITION_UPPER_BOUND;
  } else if (best_value >= beta) {
    transposition_flags[slot] = TRANSPOSITION_LOWER_BOUND;
  } else {
    transposition_flags[slot] = TRANSPOSITION_EXACT;
  }

  return best_value;
}

/*
 * Runs every search variant on the same generated tree and leaves.
 * Returns an exit code derived from the results, the visit counts, and argv[0].
 */
int main(int argc, char **argv) {
  int32_t leaves[LEAF_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < LEAF_COUNT; ++i) {
    leaves[i] = (int32_t)((seed + (uint32_t)i * LEAF_STRIDE) % LEAF_MODULUS) -
                LEAF_BIAS;
  }

  struct AlphaBetaNode nodes[NODE_CAPACITY];

  nodes[0] = (struct AlphaBetaNode){0, 1u, BRANCHING_FACTOR};

  for (size_t i = 1; i <= BRANCHING_FACTOR; ++i) {
    nodes[i] = (struct AlphaBetaNode){
        (int32_t)((seed + (uint32_t)i * LEAF_SPARSE_MULTIPLIER) %
                  NODE_SCORE_MODULUS) -
            NODE_SCORE_BIAS,
        (uint16_t)(4u + (i - 1u) * BRANCHING_FACTOR), BRANCHING_FACTOR};
  }

  for (size_t i = 4; i <= 12u; ++i) {
    nodes[i] = (struct AlphaBetaNode){
        leaves[i % LEAF_COUNT], (uint16_t)(13u + (i - 4u) * BRANCHING_FACTOR),
        BRANCHING_FACTOR};
  }

  for (size_t i = 13; i < NODE_CAPACITY; ++i) {
    nodes[i] = (struct AlphaBetaNode){
        (int32_t)((seed + (uint32_t)i * NODE_LEAF_SCORE_MULTIPLIER) %
                  NODE_LEAF_SCORE_MODULUS) -
            NODE_LEAF_SCORE_BIAS,
        0u, 0u};
  }

  int32_t transposition_values[TRANSPOSITION_TABLE_SIZE];
  uint8_t transposition_flags[TRANSPOSITION_TABLE_SIZE];

  for (size_t i = 0; i < TRANSPOSITION_TABLE_SIZE; ++i) {
    transposition_values[i] = 0;
    transposition_flags[i] = 0u;
  }

  uint32_t general_tree_visited = 0u;
  uint32_t reverse_order_visited = 0u;
  uint32_t ordered_children_visited = 0u;
  uint32_t pvs_visited = 0u;
  uint32_t aspiration_visited = 0u;

  int32_t fail_hard_result = alphabeta_fail_hard_recursive(
      leaves, 0u, LEAF_COUNT, -SCORE_INFINITY, SCORE_INFINITY, 1u);
  int32_t fail_soft_result = alphabeta_fail_soft_recursive(
      leaves, 0u, LEAF_COUNT, -SCORE_INFINITY, SCORE_INFINITY, 1u);
  int32_t negamax_result = negamax_alphabeta_recursive(
      leaves, 0u, LEAF_COUNT, -SCORE_INFINITY, SCORE_INFINITY, 1);
  int32_t general_tree_result = alphabeta_general_tree(
      nodes, 0u, -SCORE_INFINITY, SCORE_INFINITY, 1u, &general_tree_visited);
  int32_t reverse_order_result = alphabeta_reverse_order(
      nodes, 0u, -SCORE_INFINITY, SCORE_INFINITY, 1u, &reverse_order_visited);
  int32_t ordered_children_result =
      alphabeta_ordered_children(nodes, 0u, -SCORE_INFINITY, SCORE_INFINITY, 1u,
                                 &ordered_children_visited);
  int32_t pvs_result = alphabeta_pvs_recursive(nodes, 0u, -SCORE_INFINITY,
                                               SCORE_INFINITY, 1, &pvs_visited);
  int32_t aspiration_window_result = alphabeta_aspiration_window(
      nodes, 0u, general_tree_result, 10, &aspiration_visited);
  int32_t null_window_test_result = alphabeta_null_window_test(nodes, 0u, 0, 1);
  int32_t mtdf_driver_result = alphabeta_mtdf_driver(nodes, 0u, 0);
  int32_t iterative_stack_result =
      alphabeta_iterative_stack(leaves, LEAF_COUNT);
  int32_t transposition_memo_result = alphabeta_transposition_memo_recursive(
      nodes, 0u, -SCORE_INFINITY, SCORE_INFINITY, 1, transposition_values,
      transposition_flags);

  uint32_t combined_result =
      (uint32_t)(fail_hard_result + fail_soft_result + negamax_result +
                 general_tree_result + reverse_order_result +
                 ordered_children_result) +
      (uint32_t)(pvs_result + aspiration_window_result +
                 null_window_test_result + mtdf_driver_result +
                 iterative_stack_result + transposition_memo_result) +
      general_tree_visited + reverse_order_visited + ordered_children_visited +
      pvs_visited + aspiration_visited;

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
