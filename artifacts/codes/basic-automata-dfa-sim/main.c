// @esw loop switch signed array char struct
#include <stddef.h>
#include <stdint.h>

#define STATE_COUNT 8u
#define SYMBOL_COUNT 4u
#define INPUT_LENGTH 48u
#define DEAD_STATE 7u
#define EQUIVALENCE_MAP_SIZE 256u
#define EXIT_CODE_MASK 0x7fu

struct DfaEdge {
  uint8_t input_symbol;
  uint8_t next_state;
};

/*
 * Looks up the next state in a dense transition table.
 * Returns the next state.
 */
uint8_t compute_dfa_step_table(uint8_t state, uint8_t symbol,
                               const uint8_t *transitions,
                               size_t alphabet_size) {
  return transitions[(size_t)state * alphabet_size + symbol];
}

/*
 * Looks up the next state with a switch over the current state.
 * Returns the next state.
 */
uint8_t compute_dfa_step_switch(uint8_t state, uint8_t symbol) {
  switch (state) {
  case 0:
    return symbol == 0 ? 1 : (symbol == 1 ? 2 : 0);
  case 1:
    return symbol == 1 ? 3 : (symbol == 2 ? 4 : 1);
  case 2:
    return symbol == 0 ? 4 : (symbol == 3 ? 5 : 2);
  case 3:
    return symbol == 2 ? 6 : (symbol == 3 ? 0 : 1);
  case 4:
    return symbol == 3 ? 6 : (symbol == 0 ? 2 : 5);
  case 5:
    return symbol == 1 ? 6 : (symbol == 2 ? 0 : 7);
  case 6:
    return symbol == 0 ? 6 : (symbol == 1 ? 6 : 7);
  default:
    return 7;
  }
}

/*
 * Reads the next state from a 4-bit nibble packed into the 32-bit row of the
 * current state. Returns the next state.
 */
uint8_t compute_dfa_step_packed(uint8_t state, uint8_t symbol,
                                const uint32_t *packed_rows) {
  return (uint8_t)((packed_rows[state] >> ((uint32_t)(symbol & 0x7u) * 4u)) &
                   0xfu);
}

/*
 * Looks up the next state in a sparse edge list, falling back when the symbol
 * has no edge. Returns the next state, or the fallback state.
 */
uint8_t compute_dfa_step_sparse(uint8_t state, uint8_t symbol,
                                const uint16_t *row_offsets,
                                const struct DfaEdge *edges,
                                uint8_t fallback_state) {
  uint16_t edge_begin = row_offsets[state];
  uint16_t edge_end = row_offsets[state + 1u];

  for (uint16_t i = edge_begin; i < edge_end; ++i) {
    if (edges[i].input_symbol == symbol) {
      return edges[i].next_state;
    }
  }

  return fallback_state;
}

/*
 * Runs the DFA over the input with a dense transition table.
 * Returns the accept flag in bit 0 and the final state above it.
 */
uint32_t run_dfa_table(uint8_t start_state, const uint8_t *input,
                       size_t input_length, const uint8_t *transitions,
                       size_t alphabet_size, uint32_t accept_mask) {
  uint8_t state = start_state;

  for (size_t i = 0; i < input_length; ++i) {
    state = transitions[(size_t)state * alphabet_size + input[i]];
  }

  return ((accept_mask >> state) & 1u) | ((uint32_t)state << 1);
}

/*
 * Runs the DFA over the input by walking a pointer through it.
 * Returns the accept flag in bit 0 and the final state above it.
 */
uint32_t run_dfa_pointer(uint8_t start_state, const uint8_t *input,
                         size_t input_length, const uint8_t *transitions,
                         size_t alphabet_size, uint32_t accept_mask) {
  uint8_t state = start_state;
  const uint8_t *input_end = input + input_length;

  for (const uint8_t *input_pointer = input; input_pointer < input_end;
       ++input_pointer) {
    state = transitions[(size_t)state * alphabet_size + *input_pointer];
  }

  return ((accept_mask >> state) & 1u) | ((uint32_t)state << 1);
}

/*
 * Runs the DFA over the input with the transition loop unrolled by two.
 * Returns the accept flag in bit 0 and the final state above it.
 */
uint32_t run_dfa_unrolled_by_two(uint8_t start_state, const uint8_t *input,
                                 size_t input_length,
                                 const uint8_t *transitions,
                                 size_t alphabet_size, uint32_t accept_mask) {
  uint8_t state = start_state;
  size_t i = 0;

  for (; i + 1u < input_length; i += 2u) {
    state = transitions[(size_t)state * alphabet_size + input[i]];
    state = transitions[(size_t)state * alphabet_size + input[i + 1u]];
  }

  if (i < input_length) {
    state = transitions[(size_t)state * alphabet_size + input[i]];
  }

  return ((accept_mask >> state) & 1u) | ((uint32_t)state << 1);
}

/*
 * Runs the DFA over the input and stops as soon as it reaches the dead state.
 * Returns the dead state shifted left on early exit, otherwise the accept flag
 * and final state.
 */
uint32_t run_dfa_dead_exit(uint8_t start_state, const uint8_t *input,
                           size_t input_length, const uint8_t *transitions,
                           size_t alphabet_size, uint8_t dead_state,
                           uint32_t accept_mask) {
  uint8_t state = start_state;

  for (size_t i = 0; i < input_length; ++i) {
    state = transitions[(size_t)state * alphabet_size + input[i]];

    if (state == dead_state) {
      return (uint32_t)dead_state << 1;
    }
  }

  return ((accept_mask >> state) & 1u) | ((uint32_t)state << 1);
}

/*
 * Runs the DFA over the input using the switch-based step function.
 * Returns the accept flag in bit 0 and the final state above it.
 */
uint32_t run_dfa_switch(uint8_t start_state, const uint8_t *input,
                        size_t input_length, uint32_t accept_mask) {
  uint8_t state = start_state;

  for (size_t i = 0; i < input_length; ++i) {
    state = compute_dfa_step_switch(state, input[i]);
  }

  return ((accept_mask >> state) & 1u) | ((uint32_t)state << 1);
}

/*
 * Maps each raw input byte to its equivalence class, then runs the DFA over the
 * classes. Returns the accept flag in bit 0 and the final state above it.
 */
uint32_t run_dfa_equivalence_class(uint8_t start_state,
                                   const uint8_t *raw_input,
                                   size_t input_length,
                                   const uint8_t *equivalence_map,
                                   const uint8_t *transitions,
                                   size_t alphabet_size, uint32_t accept_mask) {
  uint8_t state = start_state;

  for (size_t i = 0; i < input_length; ++i) {
    uint8_t equivalence_class = equivalence_map[raw_input[i]];

    state = transitions[(size_t)state * alphabet_size + equivalence_class];
  }

  return ((accept_mask >> state) & 1u) | ((uint32_t)state << 1);
}

/*
 * Runs the DFA over the input and tracks the longest prefix that ends in an
 * accepting state. Returns the length of that prefix, or 0 if none accepts.
 */
size_t run_dfa_longest_match(uint8_t start_state, const uint8_t *input,
                             size_t input_length, const uint8_t *transitions,
                             size_t alphabet_size, uint32_t accept_mask) {
  uint8_t state = start_state;
  size_t longest_match_length = 0;

  for (size_t i = 0; i < input_length; ++i) {
    state = transitions[(size_t)state * alphabet_size + input[i]];

    if ((accept_mask >> state) & 1u) {
      longest_match_length = i + 1u;
    }
  }

  return longest_match_length;
}

/*
 * Runs two start states over the same input in lockstep.
 * Returns the two final states packed into one value, the first in the high
 * nibble.
 */
uint32_t run_dfa_parallel_pair(uint8_t first_start_state,
                               uint8_t second_start_state, const uint8_t *input,
                               size_t input_length, const uint8_t *transitions,
                               size_t alphabet_size) {
  uint8_t first_state = first_start_state;
  uint8_t second_state = second_start_state;

  for (size_t i = 0; i < input_length; ++i) {
    uint8_t symbol = input[i];

    first_state = transitions[(size_t)first_state * alphabet_size + symbol];
    second_state = transitions[(size_t)second_state * alphabet_size + symbol];
  }

  return ((uint32_t)first_state << 4) | (uint32_t)second_state;
}

/*
 * Counts the prefixes of the input that end in an accepting state.
 * Returns the count.
 */
uint32_t count_dfa_accept_prefixes(uint8_t start_state, const uint8_t *input,
                                   size_t input_length,
                                   const uint8_t *transitions,
                                   size_t alphabet_size,
                                   const uint8_t *accept_flags) {
  uint8_t state = start_state;
  uint32_t accepting_prefix_count = 0;

  for (size_t i = 0; i < input_length; ++i) {
    state = transitions[(size_t)state * alphabet_size + input[i]];
    accepting_prefix_count += accept_flags[state];
  }

  return accepting_prefix_count;
}

/*
 * Marks every pair of states that some input string tells apart, filling the
 * table to a fixpoint. Returns the number of distinguishable unordered pairs.
 */
size_t mark_dfa_distinguishable_pairs(const uint8_t *transitions,
                                      size_t state_count, size_t alphabet_size,
                                      uint32_t accept_mask,
                                      uint8_t *distinguishable_pairs) {
  for (size_t i = 0; i < state_count; ++i) {
    uint32_t i_accepting = (accept_mask >> i) & 1u;

    for (size_t j = 0; j < state_count; ++j) {
      distinguishable_pairs[i * state_count + j] =
          (uint8_t)(i_accepting != ((accept_mask >> j) & 1u));
    }
  }

  uint8_t has_changed = 1;

  while (has_changed) {
    has_changed = 0;

    for (size_t i = 0; i < state_count; ++i) {
      for (size_t j = i + 1u; j < state_count; ++j) {
        if (distinguishable_pairs[i * state_count + j]) {
          continue;
        }

        for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
          size_t next_state_i = transitions[i * alphabet_size + symbol];
          size_t next_state_j = transitions[j * alphabet_size + symbol];

          if (distinguishable_pairs[next_state_i * state_count +
                                    next_state_j]) {
            distinguishable_pairs[i * state_count + j] = 1;
            distinguishable_pairs[j * state_count + i] = 1;
            has_changed = 1;
            break;
          }
        }
      }
    }
  }

  size_t pair_count = 0;

  for (size_t i = 0; i < state_count; ++i) {
    for (size_t j = i + 1u; j < state_count; ++j) {
      pair_count += distinguishable_pairs[i * state_count + j];
    }
  }

  return pair_count;
}

/*
 * Runs every DFA stepping, running and distinguishability variant on a
 * generated automaton. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint8_t transitions[STATE_COUNT * SYMBOL_COUNT];
  uint32_t packed_rows[STATE_COUNT] = {0};
  uint16_t row_offsets[STATE_COUNT + 1u] = {0};
  struct DfaEdge edges[STATE_COUNT * SYMBOL_COUNT];
  size_t edge_position = 0;

  for (uint8_t state = 0; state < STATE_COUNT; ++state) {
    row_offsets[state] = (uint16_t)edge_position;

    for (uint8_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
      uint8_t next_state = compute_dfa_step_switch(state, symbol);

      transitions[(size_t)state * SYMBOL_COUNT + symbol] = next_state;
      packed_rows[state] |= (uint32_t)next_state << ((uint32_t)symbol * 4u);
      edges[edge_position++] = (struct DfaEdge){symbol, next_state};
    }
  }

  row_offsets[STATE_COUNT] = (uint16_t)edge_position;

  uint8_t equivalence_map[EQUIVALENCE_MAP_SIZE];

  for (size_t i = 0; i < EQUIVALENCE_MAP_SIZE; ++i) {
    equivalence_map[i] = (uint8_t)(i & 0x3u);
  }

  uint8_t accept_flags[STATE_COUNT] = {0, 0, 0, 1, 0, 0, 1, 0};
  uint32_t accept_mask = (1u << 3) | (1u << 6);
  uint8_t input[INPUT_LENGTH];
  uint8_t raw_input[INPUT_LENGTH];

  for (size_t i = 0; i < INPUT_LENGTH; ++i) {
    raw_input[i] = (uint8_t)(((unsigned)i * 7u + (unsigned)argc * 3u) & 0xffu);
    input[i] = (uint8_t)(raw_input[i] & 0x3u);
  }

  uint8_t start_state = (uint8_t)((unsigned)argc & 0x3u);
  uint8_t distinguishable_pairs[STATE_COUNT * STATE_COUNT];
  uint32_t accumulator =
      (uint32_t)compute_dfa_step_table(start_state, input[0], transitions,
                                       SYMBOL_COUNT) +
      (uint32_t)compute_dfa_step_packed(start_state, input[1], packed_rows) +
      (uint32_t)compute_dfa_step_sparse(start_state, input[2], row_offsets,
                                        edges, DEAD_STATE) +
      run_dfa_table(start_state, input, INPUT_LENGTH, transitions, SYMBOL_COUNT,
                    accept_mask) +
      run_dfa_pointer(start_state, input, INPUT_LENGTH, transitions,
                      SYMBOL_COUNT, accept_mask) +
      run_dfa_unrolled_by_two(start_state, input, INPUT_LENGTH, transitions,
                              SYMBOL_COUNT, accept_mask) +
      run_dfa_dead_exit(start_state, input, INPUT_LENGTH, transitions,
                        SYMBOL_COUNT, DEAD_STATE, accept_mask) +
      run_dfa_switch(start_state, input, INPUT_LENGTH, accept_mask) +
      run_dfa_equivalence_class(start_state, raw_input, INPUT_LENGTH,
                                equivalence_map, transitions, SYMBOL_COUNT,
                                accept_mask) +
      (uint32_t)run_dfa_longest_match(start_state, input, INPUT_LENGTH,
                                      transitions, SYMBOL_COUNT, accept_mask) +
      run_dfa_parallel_pair(start_state, (uint8_t)(start_state ^ 1u), input,
                            INPUT_LENGTH, transitions, SYMBOL_COUNT) +
      count_dfa_accept_prefixes(start_state, input, INPUT_LENGTH, transitions,
                                SYMBOL_COUNT, accept_flags) +
      (uint32_t)mark_dfa_distinguishable_pairs(transitions, STATE_COUNT,
                                               SYMBOL_COUNT, accept_mask,
                                               distinguishable_pairs);

  return (int)(accumulator & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
