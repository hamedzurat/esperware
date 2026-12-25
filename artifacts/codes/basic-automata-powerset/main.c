// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define INPUT_LENGTH 16
#define MAX_DFA_STATES 32u
#define MAX_ALPHABET_SIZE 4u
#define HASH_SLOT_CAPACITY 64u
#define INVALID_SUBSET_ID 0xffu
#define UNCACHED_TRANSITION 0xfeu
#define LINEAR_PROBE_HASH_MULTIPLIER 2654435761u
#define QUADRATIC_PROBE_HASH_MULTIPLIER 2246822519u
#define EXIT_CODE_MASK 0x7fu

struct SubsetSlot {
  uint32_t subset_mask;
  uint8_t subset_id;
  uint8_t is_used;
};

struct PowersetStats {
  size_t state_count;
  uint32_t accept_mask;
  uint32_t transition_hash;
};

/*
 * Adds every state reachable through epsilon edges from the given state mask.
 * Returns the closed state mask.
 */
static uint32_t compute_epsilon_closure(uint32_t state_mask,
                                        const uint32_t *epsilon_masks,
                                        size_t state_count) {
  uint32_t current_mask = state_mask;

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
 * Collects the states reached from the given state mask on one symbol, without
 * epsilon closure. Returns the mask of reached states.
 */
uint32_t compute_subset_move_mask(uint32_t state_mask, uint8_t symbol,
                                  const uint32_t *transitions,
                                  size_t state_count, size_t alphabet_size) {
  uint32_t output_mask = 0;

  for (size_t state = 0; state < state_count; ++state) {
    if (((state_mask >> state) & 1u) != 0u) {
      output_mask |= transitions[state * alphabet_size + symbol];
    }
  }

  return output_mask;
}

/*
 * Collects the states reached on one symbol and then takes their epsilon
 * closure. Returns the closed mask of reached states.
 */
uint32_t compute_subset_move_with_epsilon(uint32_t state_mask, uint8_t symbol,
                                          const uint32_t *transitions,
                                          const uint32_t *epsilon_masks,
                                          size_t state_count,
                                          size_t alphabet_size) {
  uint32_t moved_mask = compute_subset_move_mask(
      state_mask, symbol, transitions, state_count, alphabet_size);

  return compute_epsilon_closure(moved_mask, epsilon_masks, state_count);
}

/*
 * Returns the id of a subset in a dense list, appending it with the next id
 * when it is new. Returns the subset id, or INVALID_SUBSET_ID when the list is
 * full.
 */
uint8_t intern_subset_linear(uint32_t subset_mask, uint32_t *subsets,
                             size_t *subset_count, size_t capacity) {
  for (size_t i = 0; i < *subset_count; ++i) {
    if (subsets[i] == subset_mask) {
      return (uint8_t)i;
    }
  }

  if (*subset_count >= capacity) {
    return INVALID_SUBSET_ID;
  }

  uint8_t id = (uint8_t)(*subset_count);

  subsets[*subset_count] = subset_mask;
  *subset_count += 1u;

  return id;
}

/*
 * Returns the id of a subset using a hash table with linear probing, inserting
 * it when it is new. Returns the subset id, or INVALID_SUBSET_ID when the table
 * or list is full.
 */
uint8_t intern_subset_hash_linear(uint32_t subset_mask,
                                  struct SubsetSlot *slots,
                                  size_t capacity_power_of_two,
                                  uint32_t *dense_subsets, size_t *subset_count,
                                  size_t max_subset_count) {
  uint32_t hash_index = (subset_mask * LINEAR_PROBE_HASH_MULTIPLIER) &
                        (uint32_t)(capacity_power_of_two - 1u);

  for (size_t probe = 0; probe < capacity_power_of_two; ++probe) {
    size_t slot_index = (hash_index + probe) & (capacity_power_of_two - 1u);

    if (slots[slot_index].is_used == 0u) {
      if (*subset_count >= max_subset_count) {
        return INVALID_SUBSET_ID;
      }

      uint8_t id = (uint8_t)(*subset_count);

      slots[slot_index].subset_mask = subset_mask;
      slots[slot_index].subset_id = id;
      slots[slot_index].is_used = 1u;
      dense_subsets[*subset_count] = subset_mask;
      *subset_count += 1u;

      return id;
    }

    if (slots[slot_index].subset_mask == subset_mask) {
      return slots[slot_index].subset_id;
    }
  }

  return INVALID_SUBSET_ID;
}

/*
 * Returns the id of a subset using a hash table with quadratic probing,
 * inserting it when it is new. Returns the subset id, or INVALID_SUBSET_ID when
 * the table or list is full.
 */
uint8_t intern_subset_hash_quadratic(uint32_t subset_mask,
                                     struct SubsetSlot *slots,
                                     size_t capacity_power_of_two,
                                     uint32_t *dense_subsets,
                                     size_t *subset_count,
                                     size_t max_subset_count) {
  uint32_t hash_index = (subset_mask * QUADRATIC_PROBE_HASH_MULTIPLIER) &
                        (uint32_t)(capacity_power_of_two - 1u);

  for (size_t probe = 0; probe < capacity_power_of_two; ++probe) {
    size_t slot_index = (hash_index + (probe * probe + probe) / 2u) &
                        (capacity_power_of_two - 1u);

    if (slots[slot_index].is_used == 0u) {
      if (*subset_count >= max_subset_count) {
        return INVALID_SUBSET_ID;
      }

      uint8_t id = (uint8_t)(*subset_count);

      slots[slot_index].subset_mask = subset_mask;
      slots[slot_index].subset_id = id;
      slots[slot_index].is_used = 1u;
      dense_subsets[*subset_count] = subset_mask;
      *subset_count += 1u;

      return id;
    }

    if (slots[slot_index].subset_mask == subset_mask) {
      return slots[slot_index].subset_id;
    }
  }

  return INVALID_SUBSET_ID;
}

/*
 * Finds a subset in a sorted array by binary search.
 * Returns its index, or INVALID_SUBSET_ID when it is absent.
 */
uint8_t find_subset_binary_sorted(uint32_t subset_mask,
                                  const uint32_t *sorted_subsets,
                                  size_t subset_count) {
  size_t low_index = 0;
  size_t high_index = subset_count;

  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2u;

    if (sorted_subsets[middle_index] == subset_mask) {
      return (uint8_t)middle_index;
    }

    if (sorted_subsets[middle_index] < subset_mask) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  return INVALID_SUBSET_ID;
}

/*
 * Builds the powerset DFA breadth-first, interning subsets in a linear list.
 * Returns the state count, accept mask and transition hash of the built DFA.
 */
struct PowersetStats
build_powerset_bfs_linear(uint8_t start_state, const uint32_t *transitions,
                          const uint32_t *epsilon_masks, size_t state_count,
                          size_t alphabet_size, uint32_t nfa_accept_mask,
                          uint8_t *output_transitions, uint32_t *output_subsets,
                          size_t max_dfa_states) {
  struct PowersetStats stats = {0, 0, 0};
  size_t subset_count = 0;
  uint32_t initial_mask =
      compute_epsilon_closure(1u << start_state, epsilon_masks, state_count);

  intern_subset_linear(initial_mask, output_subsets, &subset_count,
                       max_dfa_states);

  for (size_t head = 0; head < subset_count; ++head) {
    if ((output_subsets[head] & nfa_accept_mask) != 0u) {
      stats.accept_mask |= 1u << (head & 0x1fu);
    }

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t next_mask = compute_subset_move_with_epsilon(
          output_subsets[head], (uint8_t)symbol, transitions, epsilon_masks,
          state_count, alphabet_size);
      uint8_t id = intern_subset_linear(next_mask, output_subsets,
                                        &subset_count, max_dfa_states);

      output_transitions[head * alphabet_size + symbol] = id;
      stats.transition_hash = stats.transition_hash * 33u + (uint32_t)id;
    }
  }

  stats.state_count = subset_count;

  return stats;
}

/*
 * Builds the powerset DFA breadth-first, interning subsets in a linear-probing
 * hash table. Returns the state count, accept mask and transition hash of the
 * built DFA.
 */
struct PowersetStats
build_powerset_bfs_hash(uint8_t start_state, const uint32_t *transitions,
                        const uint32_t *epsilon_masks, size_t state_count,
                        size_t alphabet_size, uint32_t nfa_accept_mask,
                        uint8_t *output_transitions, size_t max_dfa_states) {
  struct SubsetSlot slots[HASH_SLOT_CAPACITY];
  uint32_t dense_subsets[MAX_DFA_STATES];

  for (size_t i = 0; i < HASH_SLOT_CAPACITY; ++i) {
    slots[i].is_used = 0;
  }

  struct PowersetStats stats = {0, 0, 0};
  size_t subset_count = 0;
  uint32_t initial_mask =
      compute_epsilon_closure(1u << start_state, epsilon_masks, state_count);

  intern_subset_hash_linear(initial_mask, slots, HASH_SLOT_CAPACITY,
                            dense_subsets, &subset_count, max_dfa_states);

  for (size_t head = 0; head < subset_count; ++head) {
    if ((dense_subsets[head] & nfa_accept_mask) != 0u) {
      stats.accept_mask |= 1u << (head & 0x1fu);
    }

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t next_mask = compute_subset_move_with_epsilon(
          dense_subsets[head], (uint8_t)symbol, transitions, epsilon_masks,
          state_count, alphabet_size);
      uint8_t id = intern_subset_hash_linear(next_mask, slots,
                                             HASH_SLOT_CAPACITY, dense_subsets,
                                             &subset_count, max_dfa_states);

      output_transitions[head * alphabet_size + symbol] = id;
      stats.transition_hash = stats.transition_hash * 31u + (uint32_t)id;
    }
  }

  stats.state_count = subset_count;

  return stats;
}

/*
 * Builds the powerset DFA depth-first with an explicit stack, interning subsets
 * in a linear list. Returns the state count, accept mask and transition hash of
 * the built DFA.
 */
struct PowersetStats
build_powerset_dfs_stack(uint8_t start_state, const uint32_t *transitions,
                         const uint32_t *epsilon_masks, size_t state_count,
                         size_t alphabet_size, uint32_t nfa_accept_mask,
                         uint8_t *output_transitions, size_t max_dfa_states) {
  uint32_t dense_subsets[MAX_DFA_STATES];
  uint8_t stack[MAX_DFA_STATES];
  size_t subset_count = 0;
  size_t stack_size = 0;
  struct PowersetStats stats = {0, 0, 0};
  uint32_t initial_mask =
      compute_epsilon_closure(1u << start_state, epsilon_masks, state_count);
  uint8_t initial_id = intern_subset_linear(initial_mask, dense_subsets,
                                            &subset_count, max_dfa_states);

  stack[stack_size++] = initial_id;

  while (stack_size > 0) {
    uint8_t current_index = stack[--stack_size];

    if ((dense_subsets[current_index] & nfa_accept_mask) != 0u) {
      stats.accept_mask |= 1u << (current_index & 0x1fu);
    }

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t next_mask = compute_subset_move_with_epsilon(
          dense_subsets[current_index], (uint8_t)symbol, transitions,
          epsilon_masks, state_count, alphabet_size);
      size_t count_before = subset_count;
      uint8_t next_id = intern_subset_linear(next_mask, dense_subsets,
                                             &subset_count, max_dfa_states);

      output_transitions[(size_t)current_index * alphabet_size + symbol] =
          next_id;
      stats.transition_hash = stats.transition_hash * 17u + (uint32_t)next_id;

      if (subset_count > count_before && next_id != INVALID_SUBSET_ID &&
          stack_size < MAX_DFA_STATES) {
        stack[stack_size++] = next_id;
      }
    }
  }

  stats.state_count = subset_count;

  return stats;
}

/*
 * Builds the powerset DFA breadth-first, leaving out the empty subset as a dead
 * transition. Returns the state count, accept mask and transition hash of the
 * built DFA.
 */
struct PowersetStats
build_powerset_skip_dead(uint8_t start_state, const uint32_t *transitions,
                         const uint32_t *epsilon_masks, size_t state_count,
                         size_t alphabet_size, uint32_t nfa_accept_mask,
                         uint8_t *output_transitions, size_t max_dfa_states) {
  uint32_t dense_subsets[MAX_DFA_STATES];
  struct PowersetStats stats = {0, 0, 0};
  size_t subset_count = 0;
  uint32_t initial_mask =
      compute_epsilon_closure(1u << start_state, epsilon_masks, state_count);

  if (initial_mask != 0u) {
    intern_subset_linear(initial_mask, dense_subsets, &subset_count,
                         max_dfa_states);
  }

  for (size_t head = 0; head < subset_count; ++head) {
    if ((dense_subsets[head] & nfa_accept_mask) != 0u) {
      stats.accept_mask |= 1u << (head & 0x1fu);
    }

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t next_mask = compute_subset_move_with_epsilon(
          dense_subsets[head], (uint8_t)symbol, transitions, epsilon_masks,
          state_count, alphabet_size);
      uint8_t id = next_mask == 0u
                       ? INVALID_SUBSET_ID
                       : intern_subset_linear(next_mask, dense_subsets,
                                              &subset_count, max_dfa_states);

      output_transitions[head * alphabet_size + symbol] = id;
      stats.transition_hash = stats.transition_hash * 29u + (uint32_t)id;
    }
  }

  stats.state_count = subset_count;

  return stats;
}

/*
 * Runs the input through the powerset DFA, building each transition only when
 * first needed. Returns the accept flag in bit 0, the subset count shifted by 1
 * and the final id shifted by 7.
 */
uint32_t run_powerset_memo_lazy(uint8_t start_state, const uint8_t *input,
                                size_t input_length,
                                const uint32_t *transitions,
                                const uint32_t *epsilon_masks,
                                size_t state_count, size_t alphabet_size,
                                uint32_t nfa_accept_mask) {
  struct SubsetSlot slots[HASH_SLOT_CAPACITY];
  uint32_t dense_subsets[MAX_DFA_STATES];
  uint8_t cache[MAX_DFA_STATES * MAX_ALPHABET_SIZE];

  for (size_t i = 0; i < HASH_SLOT_CAPACITY; ++i) {
    slots[i].is_used = 0;
  }

  for (size_t i = 0; i < MAX_DFA_STATES * MAX_ALPHABET_SIZE; ++i) {
    cache[i] = UNCACHED_TRANSITION;
  }

  size_t subset_count = 0;
  uint32_t initial_mask =
      compute_epsilon_closure(1u << start_state, epsilon_masks, state_count);
  uint8_t current_id = intern_subset_hash_quadratic(
      initial_mask, slots, HASH_SLOT_CAPACITY, dense_subsets, &subset_count,
      MAX_DFA_STATES);

  for (size_t i = 0; i < input_length && current_id < MAX_DFA_STATES; ++i) {
    uint8_t symbol = input[i];
    uint8_t next_id = cache[(size_t)current_id * alphabet_size + symbol];

    if (next_id == UNCACHED_TRANSITION) {
      uint32_t moved_mask = compute_subset_move_with_epsilon(
          dense_subsets[current_id], symbol, transitions, epsilon_masks,
          state_count, alphabet_size);

      next_id = intern_subset_hash_quadratic(moved_mask, slots,
                                             HASH_SLOT_CAPACITY, dense_subsets,
                                             &subset_count, MAX_DFA_STATES);
      cache[(size_t)current_id * alphabet_size + symbol] = next_id;
    }

    current_id = next_id;
  }

  uint32_t is_accepting = (current_id < MAX_DFA_STATES &&
                           (dense_subsets[current_id] & nfa_accept_mask) != 0u)
                              ? 1u
                              : 0u;

  return is_accepting | ((uint32_t)subset_count << 1u) |
         ((uint32_t)(current_id & 0x1fu) << 7u);
}

/*
 * Counts the transitions that loop back to their own state, and the accepting
 * states. Returns the loop count plus the accepting state count shifted left
 * by 8.
 */
uint32_t count_powerset_self_loops(const uint8_t *dfa_transitions,
                                   size_t state_count, size_t alphabet_size,
                                   uint32_t accept_mask) {
  uint32_t self_loop_count = 0;
  uint32_t accepting_state_count = 0;

  for (size_t state = 0; state < state_count; ++state) {
    if (((accept_mask >> (state & 0x1fu)) & 1u) != 0u) {
      ++accepting_state_count;
    }

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      if (dfa_transitions[state * alphabet_size + symbol] == (uint8_t)state) {
        ++self_loop_count;
      }
    }
  }

  return self_loop_count + (accepting_state_count << 8u);
}

/*
 * Runs every powerset construction, subset lookup and run variant on a
 * generated NFA. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const size_t state_count = 5;
  const size_t alphabet_size = 2;
  uint32_t transitions[5 * 2];
  uint32_t epsilon_masks[5];
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  for (size_t state = 0; state < state_count; ++state) {
    epsilon_masks[state] =
        (state + 1u < state_count && ((seed + state) & 1u) != 0u)
            ? (1u << (state + 1u))
            : 0u;

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t first_target = (uint32_t)((state + symbol + 1u) % state_count);
      uint32_t second_target =
          (uint32_t)((state * 2u + symbol + (seed & 3u)) % state_count);

      transitions[state * alphabet_size + symbol] =
          (1u << first_target) | (state == 0u ? (1u << second_target) : 0u);
    }
  }

  uint8_t input[INPUT_LENGTH];

  for (size_t i = 0; i < INPUT_LENGTH; ++i) {
    input[i] = (uint8_t)((seed + i * 3u) & 1u);
  }

  uint32_t nfa_accept_mask = (1u << (state_count - 1u)) | (1u << 2);
  uint8_t linear_transitions[MAX_DFA_STATES * 2];
  uint8_t hash_transitions[MAX_DFA_STATES * 2];
  uint8_t stack_transitions[MAX_DFA_STATES * 2];
  uint8_t skip_dead_transitions[MAX_DFA_STATES * 2];
  uint32_t output_subsets[MAX_DFA_STATES];

  struct PowersetStats linear_stats = build_powerset_bfs_linear(
      (uint8_t)(seed & 1u), transitions, epsilon_masks, state_count,
      alphabet_size, nfa_accept_mask, linear_transitions, output_subsets,
      MAX_DFA_STATES);
  struct PowersetStats hash_stats = build_powerset_bfs_hash(
      (uint8_t)(seed & 1u), transitions, epsilon_masks, state_count,
      alphabet_size, nfa_accept_mask, hash_transitions, MAX_DFA_STATES);
  struct PowersetStats stack_stats = build_powerset_dfs_stack(
      (uint8_t)(seed & 1u), transitions, epsilon_masks, state_count,
      alphabet_size, nfa_accept_mask, stack_transitions, MAX_DFA_STATES);
  struct PowersetStats skip_dead_stats = build_powerset_skip_dead(
      (uint8_t)(seed & 1u), transitions, epsilon_masks, state_count,
      alphabet_size, nfa_accept_mask, skip_dead_transitions, MAX_DFA_STATES);

  uint32_t sorted_subsets[8] = {1u, 3u, 6u, 9u, 12u, 15u, 22u, 30u};
  uint32_t probe_key = (seed % 32u);
  uint32_t accumulator = 0;

  accumulator ^= compute_subset_move_mask(1u | 4u, input[0], transitions,
                                          state_count, alphabet_size);
  accumulator += compute_subset_move_with_epsilon(1u | 2u, input[1],
                                                  transitions, epsilon_masks,
                                                  state_count, alphabet_size);
  accumulator ^= find_subset_binary_sorted(probe_key, sorted_subsets, 8u);
  accumulator +=
      (uint32_t)(linear_stats.state_count + hash_stats.state_count +
                 stack_stats.state_count + skip_dead_stats.state_count);
  accumulator ^= linear_stats.accept_mask ^ hash_stats.accept_mask ^
                 stack_stats.accept_mask ^ skip_dead_stats.accept_mask;
  accumulator += linear_stats.transition_hash + hash_stats.transition_hash +
                 stack_stats.transition_hash + skip_dead_stats.transition_hash;
  accumulator ^= run_powerset_memo_lazy(
      (uint8_t)(seed & 1u), input, INPUT_LENGTH, transitions, epsilon_masks,
      state_count, alphabet_size, nfa_accept_mask);
  accumulator +=
      count_powerset_self_loops(linear_transitions, linear_stats.state_count,
                                alphabet_size, linear_stats.accept_mask);

  return (int)((accumulator + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
