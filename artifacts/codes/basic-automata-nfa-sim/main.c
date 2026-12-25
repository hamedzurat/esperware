// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define INPUT_LENGTH 16
#define BACKTRACK_INPUT_LENGTH 12
#define EDGE_CAPACITY 64u
#define BACKTRACK_FRAME_CAPACITY 512u
#define BACKTRACK_POSITION_CAPACITY 65
#define EXIT_CODE_MASK 0x7fu

struct NfaEdge {
  uint8_t source_state;
  uint8_t input_symbol;
  uint8_t destination_state;
};

struct NfaFrame {
  uint8_t input_position;
  uint8_t state;
};

/*
 * Computes the epsilon closure of a state set with a breadth-first queue.
 * Returns the bit mask of every reachable state.
 */
uint32_t compute_epsilon_closure_bfs_queue(uint32_t start_mask,
                                           const uint32_t *epsilon_masks,
                                           size_t state_count) {
  uint32_t visited_mask = start_mask;
  uint8_t queue[32];
  size_t head = 0;
  size_t tail = 0;

  for (uint8_t state = 0; state < (uint8_t)state_count; ++state) {
    if (((start_mask >> state) & 1u) != 0u) {
      queue[tail++] = state;
    }
  }

  while (head < tail) {
    uint8_t current_state = queue[head++];
    uint32_t next_mask = epsilon_masks[current_state] & ~visited_mask;

    for (uint8_t target_state = 0; target_state < (uint8_t)state_count;
         ++target_state) {
      uint32_t state_bit = 1u << target_state;

      if ((next_mask & state_bit) != 0u) {
        visited_mask |= state_bit;
        queue[tail++] = target_state;
      }
    }
  }

  return visited_mask;
}

/*
 * Computes the epsilon closure of a state set with an explicit stack.
 * Returns the bit mask of every reachable state.
 */
uint32_t compute_epsilon_closure_dfs_stack(uint32_t start_mask,
                                           const uint32_t *epsilon_masks,
                                           size_t state_count) {
  uint32_t visited_mask = start_mask;
  uint8_t stack[32];
  size_t stack_size = 0;

  for (uint8_t state = 0; state < (uint8_t)state_count; ++state) {
    if (((start_mask >> state) & 1u) != 0u) {
      stack[stack_size++] = state;
    }
  }

  while (stack_size > 0) {
    uint8_t current_state = stack[--stack_size];
    uint32_t next_mask = epsilon_masks[current_state] & ~visited_mask;

    for (uint8_t target_state = 0; target_state < (uint8_t)state_count;
         ++target_state) {
      uint32_t state_bit = 1u << target_state;

      if ((next_mask & state_bit) != 0u) {
        visited_mask |= state_bit;
        stack[stack_size++] = target_state;
      }
    }
  }

  return visited_mask;
}

/*
 * Computes the epsilon closure of a state set by repeating the union until
 * nothing changes. Returns the bit mask of every reachable state.
 */
uint32_t compute_epsilon_closure_fixpoint(uint32_t start_mask,
                                          const uint32_t *epsilon_masks,
                                          size_t state_count) {
  uint32_t current_mask = start_mask;

  for (;;) {
    uint32_t next_mask = current_mask;

    for (size_t state = 0; state < state_count; ++state) {
      if (((current_mask >> state) & 1u) != 0u) {
        next_mask |= epsilon_masks[state];
      }
    }

    if (next_mask == current_mask) {
      return current_mask;
    }

    current_mask = next_mask;
  }
}

/*
 * Visits every state reachable from one state through epsilon edges, using
 * recursion. Returns the visited bit mask with the new states added.
 */
static uint32_t visit_epsilon_dfs(uint8_t state, uint32_t visited_mask,
                                  const uint32_t *epsilon_masks,
                                  size_t state_count) {
  uint32_t next_mask = epsilon_masks[state] & ~visited_mask;

  for (uint8_t target_state = 0; target_state < (uint8_t)state_count;
       ++target_state) {
    uint32_t state_bit = 1u << target_state;

    if ((next_mask & state_bit) != 0u) {
      visited_mask |= state_bit;
      visited_mask = visit_epsilon_dfs(target_state, visited_mask,
                                       epsilon_masks, state_count);
    }
  }

  return visited_mask;
}

/*
 * Computes the epsilon closure of a state set with recursive depth-first
 * visits. Returns the bit mask of every reachable state.
 */
uint32_t compute_epsilon_closure_recursive(uint32_t start_mask,
                                           const uint32_t *epsilon_masks,
                                           size_t state_count) {
  uint32_t visited_mask = start_mask;

  for (uint8_t state = 0; state < (uint8_t)state_count; ++state) {
    if (((start_mask >> state) & 1u) != 0u) {
      visited_mask =
          visit_epsilon_dfs(state, visited_mask, epsilon_masks, state_count);
    }
  }

  return visited_mask;
}

/*
 * Steps every active state on the symbol by walking the set bits of the active
 * mask. Returns the bit mask of the next states.
 */
uint32_t compute_nfa_step_bitmask_shift(uint32_t active_mask, uint8_t symbol,
                                        const uint32_t *transition_masks,
                                        size_t alphabet_size) {
  uint32_t next_mask = 0;
  size_t state = 0;

  while (active_mask != 0u) {
    if ((active_mask & 1u) != 0u) {
      next_mask |= transition_masks[state * alphabet_size + symbol];
    }

    active_mask >>= 1u;
    ++state;
  }

  return next_mask;
}

/*
 * Steps every active state on the symbol by scanning all states.
 * Returns the bit mask of the next states.
 */
uint32_t compute_nfa_step_bitmask_scan(uint32_t active_mask, uint8_t symbol,
                                       const uint32_t *transition_masks,
                                       size_t state_count,
                                       size_t alphabet_size) {
  uint32_t next_mask = 0;

  for (size_t state = 0; state < state_count; ++state) {
    if (((active_mask >> state) & 1u) != 0u) {
      next_mask |= transition_masks[state * alphabet_size + symbol];
    }
  }

  return next_mask;
}

/*
 * Steps the active states by checking every edge in the edge list.
 * Returns the bit mask of the next states.
 */
uint32_t compute_nfa_step_edge_list(uint32_t active_mask, uint8_t symbol,
                                    const struct NfaEdge *edges,
                                    size_t edge_count) {
  uint32_t next_mask = 0;

  for (size_t i = 0; i < edge_count; ++i) {
    if (edges[i].input_symbol == symbol &&
        ((active_mask >> edges[i].source_state) & 1u) != 0u) {
      next_mask |= 1u << edges[i].destination_state;
    }
  }

  return next_mask;
}

/*
 * Steps the active states using a compressed sparse row layout of the edges.
 * Returns the bit mask of the next states.
 */
uint32_t compute_nfa_step_csr(uint32_t active_mask, uint8_t symbol,
                              const uint16_t *row_offsets,
                              const uint8_t *edge_symbols,
                              const uint8_t *edge_destinations,
                              size_t state_count) {
  uint32_t next_mask = 0;

  for (size_t state = 0; state < state_count; ++state) {
    if (((active_mask >> state) & 1u) == 0u) {
      continue;
    }

    for (uint16_t i = row_offsets[state]; i < row_offsets[state + 1u]; ++i) {
      if (edge_symbols[i] == symbol) {
        next_mask |= 1u << edge_destinations[i];
      }
    }
  }

  return next_mask;
}

/*
 * Steps every state in the current list, then writes each new state into the
 * output list once. Returns the number of states written to the output list.
 */
size_t compute_nfa_step_list_dedup(const uint8_t *current_list,
                                   size_t current_length, uint8_t symbol,
                                   const uint32_t *transition_masks,
                                   const uint32_t *epsilon_masks,
                                   size_t state_count, size_t alphabet_size,
                                   uint8_t *output_list) {
  uint8_t seen[32];

  for (size_t i = 0; i < state_count; ++i) {
    seen[i] = 0;
  }

  size_t output_length = 0;

  for (size_t i = 0; i < current_length; ++i) {
    uint32_t reachable_mask =
        transition_masks[(size_t)current_list[i] * alphabet_size + symbol];

    reachable_mask = compute_epsilon_closure_fixpoint(
        reachable_mask, epsilon_masks, state_count);

    for (uint8_t state = 0; state < (uint8_t)state_count; ++state) {
      if (((reachable_mask >> state) & 1u) != 0u && seen[state] == 0u) {
        seen[state] = 1u;
        output_list[output_length++] = state;
      }
    }
  }

  return output_length;
}

/*
 * Runs the NFA over the input with bit masks, closing over epsilon edges after
 * each step. Returns the accept flag in bit 0 and the active mask above it.
 */
uint32_t run_nfa_thompson_bitmask(uint8_t start_state, const uint8_t *input,
                                  size_t input_length,
                                  const uint32_t *transition_masks,
                                  const uint32_t *epsilon_masks,
                                  size_t state_count, size_t alphabet_size,
                                  uint32_t accept_mask) {
  uint32_t active_mask = compute_epsilon_closure_fixpoint(
      1u << start_state, epsilon_masks, state_count);

  for (size_t i = 0; i < input_length; ++i) {
    uint32_t moved_mask = compute_nfa_step_bitmask_shift(
        active_mask, input[i], transition_masks, alphabet_size);

    active_mask = compute_epsilon_closure_fixpoint(moved_mask, epsilon_masks,
                                                   state_count);
  }

  uint32_t is_accepting = (active_mask & accept_mask) != 0u ? 1u : 0u;

  return is_accepting | (active_mask << 1u);
}

/*
 * Runs the NFA over the input and stops as soon as no state is active.
 * Returns the accept flag in bit 0 and the active mask above it, or 0 on early
 * exit.
 */
uint32_t run_nfa_early_exit(uint8_t start_state, const uint8_t *input,
                            size_t input_length,
                            const uint32_t *transition_masks,
                            const uint32_t *epsilon_masks, size_t state_count,
                            size_t alphabet_size, uint32_t accept_mask) {
  uint32_t active_mask = compute_epsilon_closure_bfs_queue(
      1u << start_state, epsilon_masks, state_count);

  for (size_t i = 0; i < input_length; ++i) {
    uint32_t moved_mask = compute_nfa_step_bitmask_scan(
        active_mask, input[i], transition_masks, state_count, alphabet_size);

    active_mask = compute_epsilon_closure_bfs_queue(moved_mask, epsilon_masks,
                                                    state_count);

    if (active_mask == 0u) {
      return 0u;
    }
  }

  uint32_t is_accepting = (active_mask & accept_mask) != 0u ? 1u : 0u;

  return is_accepting | (active_mask << 1u);
}

/*
 * Searches every path through the NFA with an explicit backtracking stack.
 * Returns 1 with the accepting state above it when an accepting path is found,
 * otherwise 0.
 */
uint32_t run_nfa_backtrack_stack(uint8_t start_state, const uint8_t *input,
                                 size_t input_length,
                                 const uint32_t *transition_masks,
                                 const uint32_t *epsilon_masks,
                                 size_t state_count, size_t alphabet_size,
                                 uint32_t accept_mask) {
  uint32_t visited[BACKTRACK_POSITION_CAPACITY];

  for (size_t i = 0; i <= input_length; ++i) {
    visited[i] = 0;
  }

  struct NfaFrame stack[BACKTRACK_FRAME_CAPACITY];
  size_t stack_size = 0;

  stack[stack_size].input_position = 0;
  stack[stack_size].state = start_state;
  ++stack_size;
  visited[0] |= 1u << start_state;

  while (stack_size > 0) {
    struct NfaFrame frame = stack[--stack_size];

    if (frame.input_position == (uint8_t)input_length &&
        ((accept_mask >> frame.state) & 1u) != 0u) {
      return 1u | ((uint32_t)frame.state << 1u);
    }

    uint32_t next_epsilon_mask = epsilon_masks[frame.state];
    uint8_t next_position = frame.input_position;

    if (frame.input_position < (uint8_t)input_length) {
      uint32_t moved_mask =
          transition_masks[(size_t)frame.state * alphabet_size +
                           input[frame.input_position]];

      for (uint8_t target_state = 0; target_state < (uint8_t)state_count;
           ++target_state) {
        uint32_t state_bit = 1u << target_state;

        if ((moved_mask & state_bit) != 0u &&
            (visited[frame.input_position + 1u] & state_bit) == 0u &&
            stack_size < BACKTRACK_FRAME_CAPACITY) {
          visited[frame.input_position + 1u] |= state_bit;
          stack[stack_size].input_position =
              (uint8_t)(frame.input_position + 1u);
          stack[stack_size].state = target_state;
          ++stack_size;
        }
      }
    }

    for (uint8_t target_state = 0; target_state < (uint8_t)state_count;
         ++target_state) {
      uint32_t state_bit = 1u << target_state;

      if ((next_epsilon_mask & state_bit) != 0u &&
          (visited[next_position] & state_bit) == 0u &&
          stack_size < BACKTRACK_FRAME_CAPACITY) {
        visited[next_position] |= state_bit;
        stack[stack_size].input_position = next_position;
        stack[stack_size].state = target_state;
        ++stack_size;
      }
    }
  }

  return 0u;
}

/*
 * Runs the NFA over the input and tracks the longest prefix that ends in an
 * accepting state. Returns the length of that prefix, or 0 if none accepts.
 */
size_t run_nfa_longest_match(uint8_t start_state, const uint8_t *input,
                             size_t input_length,
                             const uint32_t *transition_masks,
                             const uint32_t *epsilon_masks, size_t state_count,
                             size_t alphabet_size, uint32_t accept_mask) {
  uint32_t active_mask = compute_epsilon_closure_dfs_stack(
      1u << start_state, epsilon_masks, state_count);
  size_t longest_match_length = (active_mask & accept_mask) != 0u ? 1u : 0u;

  for (size_t i = 0; i < input_length; ++i) {
    uint32_t moved_mask = compute_nfa_step_bitmask_shift(
        active_mask, input[i], transition_masks, alphabet_size);

    active_mask = compute_epsilon_closure_dfs_stack(moved_mask, epsilon_masks,
                                                    state_count);

    if (active_mask == 0u) {
      break;
    }

    if ((active_mask & accept_mask) != 0u) {
      longest_match_length = i + 2u;
    }
  }

  return longest_match_length;
}

/*
 * Runs every NFA epsilon-closure, step and run variant on a generated
 * automaton. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const size_t state_count = 8;
  const size_t alphabet_size = 3;
  uint32_t transition_masks[8 * 3];
  uint32_t epsilon_masks[8];
  struct NfaEdge edges[EDGE_CAPACITY];
  size_t edge_count = 0;
  uint16_t row_offsets[9];
  uint8_t edge_symbols[EDGE_CAPACITY];
  uint8_t edge_destinations[EDGE_CAPACITY];
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  row_offsets[0] = 0;

  for (size_t state = 0; state < state_count; ++state) {
    epsilon_masks[state] =
        (state + 1u < state_count && ((seed + state) % 3u == 0u))
            ? (1u << (state + 1u))
            : 0u;

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t first_target =
          (uint32_t)((state + symbol + (seed & 3u)) % state_count);
      uint32_t second_target =
          (uint32_t)((state * 3u + symbol + 1u) % state_count);
      uint32_t mask =
          (1u << first_target) |
          (((state + symbol + seed) & 1u) != 0u ? (1u << second_target) : 0u);

      transition_masks[state * alphabet_size + symbol] = mask;

      for (uint8_t destination = 0; destination < (uint8_t)state_count;
           ++destination) {
        if (((mask >> destination) & 1u) != 0u && edge_count < EDGE_CAPACITY) {
          edges[edge_count].source_state = (uint8_t)state;
          edges[edge_count].input_symbol = (uint8_t)symbol;
          edges[edge_count].destination_state = destination;
          edge_symbols[edge_count] = (uint8_t)symbol;
          edge_destinations[edge_count] = destination;
          ++edge_count;
        }
      }
    }

    row_offsets[state + 1u] = (uint16_t)edge_count;
  }

  uint8_t input[INPUT_LENGTH];

  for (size_t i = 0; i < INPUT_LENGTH; ++i) {
    input[i] = (uint8_t)((seed + i * 5u + (i >> 1)) % alphabet_size);
  }

  uint8_t start_state = (uint8_t)(seed & 3u);
  uint32_t start_mask = 1u << (seed & 3u);
  uint32_t accept_mask = (1u << 6) | (1u << 7);
  uint8_t current_list[32] = {0, 2};
  uint8_t output_list[32];
  size_t output_length = compute_nfa_step_list_dedup(
      current_list, 2, input[0], transition_masks, epsilon_masks, state_count,
      alphabet_size, output_list);

  uint32_t accumulator = 0;
  accumulator ^=
      compute_epsilon_closure_bfs_queue(start_mask, epsilon_masks, state_count);
  accumulator +=
      compute_epsilon_closure_dfs_stack(start_mask, epsilon_masks, state_count);
  accumulator ^=
      compute_epsilon_closure_fixpoint(start_mask, epsilon_masks, state_count);
  accumulator +=
      compute_epsilon_closure_recursive(start_mask, epsilon_masks, state_count);
  accumulator ^= compute_nfa_step_bitmask_shift(
      start_mask, input[0], transition_masks, alphabet_size);
  accumulator += compute_nfa_step_bitmask_scan(
      start_mask, input[1], transition_masks, state_count, alphabet_size);
  accumulator ^=
      compute_nfa_step_edge_list(start_mask, input[2], edges, edge_count);
  accumulator +=
      compute_nfa_step_csr(start_mask, input[3], row_offsets, edge_symbols,
                           edge_destinations, state_count);
  accumulator ^= (uint32_t)output_length;

  for (size_t i = 0; i < output_length; ++i) {
    accumulator += output_list[i];
  }

  accumulator += run_nfa_thompson_bitmask(
      start_state, input, INPUT_LENGTH, transition_masks, epsilon_masks,
      state_count, alphabet_size, accept_mask);
  accumulator ^= run_nfa_early_exit(start_state, input, INPUT_LENGTH,
                                    transition_masks, epsilon_masks,
                                    state_count, alphabet_size, accept_mask);
  accumulator += run_nfa_backtrack_stack(
      start_state, input, BACKTRACK_INPUT_LENGTH, transition_masks,
      epsilon_masks, state_count, alphabet_size, accept_mask);
  accumulator ^= (uint32_t)run_nfa_longest_match(
      start_state, input, INPUT_LENGTH, transition_masks, epsilon_masks,
      state_count, alphabet_size, accept_mask);

  return (int)((accumulator + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
