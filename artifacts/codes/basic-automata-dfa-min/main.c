// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu
#define MAX_PAIR_QUEUE_SIZE 256u

struct DfaPair {
  uint8_t first_state;
  uint8_t second_state;
};

/*
 * Finds every state reachable from the start state with a breadth-first search.
 * Returns a bit mask of the reachable states.
 */
uint32_t compute_dfa_reachable_states_bfs(uint8_t start_state,
                                          const uint8_t *transitions,
                                          size_t state_count,
                                          size_t alphabet_size) {
  uint32_t reachable_mask = 1u << start_state;
  uint8_t queue[32];
  size_t head = 0;
  size_t tail = 0;

  queue[tail++] = start_state;

  while (head < tail) {
    uint8_t state = queue[head++];

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint8_t next_state = transitions[(size_t)state * alphabet_size + symbol];

      if (next_state < state_count &&
          ((reachable_mask >> next_state) & 1u) == 0u) {
        reachable_mask |= 1u << next_state;
        queue[tail++] = next_state;
      }
    }
  }

  return reachable_mask;
}

/*
 * Finds the states that can reach an accepting state by iterating until no new
 * state is added. Returns a bit mask of the productive states.
 */
uint32_t compute_dfa_productive_states_fixpoint(const uint8_t *transitions,
                                                size_t state_count,
                                                size_t alphabet_size,
                                                uint32_t accept_mask) {
  uint32_t productive_mask = accept_mask;

  for (;;) {
    uint32_t next_mask = productive_mask;

    for (size_t state = 0; state < state_count; ++state) {
      for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
        uint8_t next_state = transitions[state * alphabet_size + symbol];

        if (next_state < state_count &&
            ((productive_mask >> next_state) & 1u) != 0u) {
          next_mask |= 1u << state;
        }
      }
    }

    if (next_mask == productive_mask) {
      return productive_mask;
    }

    productive_mask = next_mask;
  }
}

/*
 * Keeps the states that are both reachable from the start state and productive.
 * Returns a bit mask of the trimmed states.
 */
uint32_t compute_dfa_trim_mask(uint8_t start_state, const uint8_t *transitions,
                               size_t state_count, size_t alphabet_size,
                               uint32_t accept_mask) {
  uint32_t reachable_mask = compute_dfa_reachable_states_bfs(
      start_state, transitions, state_count, alphabet_size);
  uint32_t productive_mask = compute_dfa_productive_states_fixpoint(
      transitions, state_count, alphabet_size, accept_mask);

  return reachable_mask & productive_mask;
}

/*
 * Builds the Moore signature of a state from its partition class and the
 * classes of its successors. Returns the packed signature.
 */
uint32_t compute_dfa_state_signature(size_t state, const uint8_t *partition,
                                     const uint8_t *transitions,
                                     size_t alphabet_size) {
  uint32_t signature = (uint32_t)partition[state];

  for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
    signature =
        (signature << 6u) |
        (uint32_t)(partition[transitions[state * alphabet_size + symbol]] &
                   0x3fu);
  }

  return signature;
}

/*
 * Refines the state partition by Moore signatures until the class count stops
 * changing. Returns the number of states in the minimal DFA.
 */
size_t compute_dfa_minimal_state_count_moore_partition(
    const uint8_t *transitions, size_t state_count, size_t alphabet_size,
    uint32_t accept_mask, uint8_t *output_partition) {
  uint8_t next_partition[32];
  size_t partition_count = 0;

  for (size_t state = 0; state < state_count; ++state) {
    output_partition[state] = (uint8_t)((accept_mask >> state) & 1u);
  }

  for (;;) {
    uint32_t signatures[32];
    size_t class_count = 0;

    for (size_t state = 0; state < state_count; ++state) {
      uint32_t signature = compute_dfa_state_signature(
          state, output_partition, transitions, alphabet_size);
      size_t class_id = 0;

      while (class_id < class_count && signatures[class_id] != signature) {
        ++class_id;
      }

      if (class_id == class_count) {
        signatures[class_count++] = signature;
      }

      next_partition[state] = (uint8_t)class_id;
    }

    for (size_t state = 0; state < state_count; ++state) {
      output_partition[state] = next_partition[state];
    }

    if (class_count == partition_count) {
      return class_count;
    }

    partition_count = class_count;
  }
}

/*
 * Refines the state partition by Moore signatures, keeping the states sorted by
 * signature. Returns the number of states in the minimal DFA.
 */
size_t compute_dfa_minimal_state_count_moore_sorted(const uint8_t *transitions,
                                                    size_t state_count,
                                                    size_t alphabet_size,
                                                    uint32_t accept_mask,
                                                    uint8_t *output_partition) {
  uint8_t sorted_states[32];
  uint32_t signatures[32];
  uint8_t next_partition[32];

  for (size_t state = 0; state < state_count; ++state) {
    output_partition[state] = (uint8_t)((accept_mask >> state) & 1u);
    sorted_states[state] = (uint8_t)state;
  }

  size_t previous_class_count = 0;

  for (;;) {
    for (size_t state = 0; state < state_count; ++state) {
      signatures[state] = compute_dfa_state_signature(
          state, output_partition, transitions, alphabet_size);
    }

    for (size_t i = 1; i < state_count; ++i) {
      uint8_t key_state = sorted_states[i];
      size_t j = i;

      while (j > 0 &&
             signatures[sorted_states[j - 1u]] > signatures[key_state]) {
        sorted_states[j] = sorted_states[j - 1u];
        --j;
      }

      sorted_states[j] = key_state;
    }

    size_t class_count = 0;

    for (size_t i = 0; i < state_count; ++i) {
      if (i > 0 &&
          signatures[sorted_states[i]] != signatures[sorted_states[i - 1u]]) {
        ++class_count;
      }

      next_partition[sorted_states[i]] = (uint8_t)class_count;
    }

    ++class_count;

    for (size_t state = 0; state < state_count; ++state) {
      output_partition[state] = next_partition[state];
    }

    if (class_count == previous_class_count) {
      return class_count;
    }

    previous_class_count = class_count;
  }
}

/*
 * Marks distinguishable state pairs by table filling, rescanning every pair
 * until nothing changes. Returns the number of pairs marked by propagation, not
 * counting the initial accept mismatches.
 */
size_t compute_dfa_minimal_state_count_table_fill_naive(
    const uint8_t *transitions, size_t state_count, size_t alphabet_size,
    uint32_t accept_mask, uint8_t *distinguishable_pairs) {
  for (size_t i = 0; i < state_count; ++i) {
    for (size_t j = i + 1u; j < state_count; ++j) {
      uint8_t i_accepting = (uint8_t)((accept_mask >> i) & 1u);
      uint8_t j_accepting = (uint8_t)((accept_mask >> j) & 1u);

      distinguishable_pairs[i * state_count + j] =
          (uint8_t)(i_accepting != j_accepting ? 1u : 0u);
    }
  }

  size_t marked_count = 0;

  for (;;) {
    uint8_t has_changed = 0;

    for (size_t i = 0; i < state_count; ++i) {
      for (size_t j = i + 1u; j < state_count; ++j) {
        if (distinguishable_pairs[i * state_count + j] != 0u) {
          continue;
        }

        for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
          size_t next_state_i = transitions[i * alphabet_size + symbol];
          size_t next_state_j = transitions[j * alphabet_size + symbol];

          if (next_state_i == next_state_j) {
            continue;
          }

          size_t lower_state =
              next_state_i < next_state_j ? next_state_i : next_state_j;
          size_t higher_state =
              next_state_i < next_state_j ? next_state_j : next_state_i;

          if (distinguishable_pairs[lower_state * state_count + higher_state] !=
              0u) {
            distinguishable_pairs[i * state_count + j] = 1u;
            has_changed = 1u;
            ++marked_count;
            break;
          }
        }
      }
    }

    if (has_changed == 0u) {
      return marked_count;
    }
  }
}

/*
 * Marks distinguishable state pairs by table filling, propagating each new pair
 * through a worklist. Returns the number of queue entries added, including the
 * initial accept mismatches.
 */
size_t compute_dfa_minimal_state_count_table_fill_worklist(
    const uint8_t *transitions, size_t state_count, size_t alphabet_size,
    uint32_t accept_mask, uint8_t *distinguishable_pairs) {
  struct DfaPair queue[MAX_PAIR_QUEUE_SIZE];
  size_t head = 0;
  size_t tail = 0;

  for (size_t i = 0; i < state_count; ++i) {
    for (size_t j = i + 1u; j < state_count; ++j) {
      uint8_t is_distinguishable =
          (uint8_t)(((accept_mask >> i) & 1u) != ((accept_mask >> j) & 1u));

      distinguishable_pairs[i * state_count + j] = is_distinguishable;

      if (is_distinguishable != 0u && tail < MAX_PAIR_QUEUE_SIZE) {
        queue[tail].first_state = (uint8_t)i;
        queue[tail].second_state = (uint8_t)j;
        ++tail;
      }
    }
  }

  while (head < tail) {
    struct DfaPair pair = queue[head++];

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      for (size_t state = 0; state < state_count; ++state) {
        uint8_t target_state = transitions[state * alphabet_size + symbol];

        if (target_state != pair.first_state &&
            target_state != pair.second_state) {
          continue;
        }

        uint8_t partner_state = target_state == pair.first_state
                                    ? pair.second_state
                                    : pair.first_state;

        for (size_t other_state = state + 1u; other_state < state_count;
             ++other_state) {
          if (transitions[other_state * alphabet_size + symbol] ==
                  partner_state &&
              distinguishable_pairs[state * state_count + other_state] == 0u) {
            distinguishable_pairs[state * state_count + other_state] = 1u;

            if (tail < MAX_PAIR_QUEUE_SIZE) {
              queue[tail].first_state = (uint8_t)state;
              queue[tail].second_state = (uint8_t)other_state;
              ++tail;
            }
          }
        }
      }
    }
  }

  return tail;
}

/*
 * Refines the accepting and rejecting blocks by splitting them on each
 * predecessor set, as in Hopcroft. Returns the number of blocks in the minimal
 * DFA.
 */
size_t compute_dfa_minimal_state_count_hopcroft_split(
    const uint8_t *transitions, size_t state_count, size_t alphabet_size,
    uint32_t accept_mask) {
  uint32_t all_states_mask = (1u << state_count) - 1u;
  uint32_t blocks[32];
  size_t block_count = 0;
  uint32_t work_stack[32];
  size_t work_count = 0;

  if (accept_mask != 0u) {
    blocks[block_count++] = accept_mask;
  }

  if ((all_states_mask & ~accept_mask) != 0u) {
    blocks[block_count++] = all_states_mask & ~accept_mask;
  }

  for (size_t i = 0; i < block_count; ++i) {
    work_stack[work_count++] = blocks[i];
  }

  while (work_count > 0) {
    uint32_t splitter = work_stack[--work_count];

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint32_t predecessor_mask = 0;

      for (size_t state = 0; state < state_count; ++state) {
        if (((splitter >> transitions[state * alphabet_size + symbol]) & 1u) !=
            0u) {
          predecessor_mask |= 1u << state;
        }
      }

      for (size_t block_index = 0; block_index < block_count; ++block_index) {
        uint32_t intersection_mask = blocks[block_index] & predecessor_mask;
        uint32_t difference_mask = blocks[block_index] & ~predecessor_mask;

        if (intersection_mask != 0u && difference_mask != 0u &&
            block_count < 32u) {
          blocks[block_index] = intersection_mask;
          blocks[block_count++] = difference_mask;

          if (work_count < 32u) {
            work_stack[work_count++] = difference_mask;
          }
        }
      }
    }
  }

  return block_count;
}

/*
 * Runs one Brzozowski reverse step by building the reversed transition masks.
 * Returns a checksum of the reversed masks combined with the accept mask.
 */
uint32_t compute_dfa_brzozowski_reverse_step(const uint8_t *transitions,
                                             size_t state_count,
                                             size_t alphabet_size,
                                             uint32_t accept_mask,
                                             uint32_t *reverse_transitions) {
  for (size_t i = 0; i < state_count * alphabet_size; ++i) {
    reverse_transitions[i] = 0;
  }

  for (size_t state = 0; state < state_count; ++state) {
    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint8_t destination = transitions[state * alphabet_size + symbol];

      if (destination < state_count) {
        reverse_transitions[(size_t)destination * alphabet_size + symbol] |=
            1u << state;
      }
    }
  }

  uint32_t edges = 0;

  for (size_t i = 0; i < state_count * alphabet_size; ++i) {
    edges ^= reverse_transitions[i];
  }

  return edges ^ accept_mask;
}

/*
 * Finds the root of a state in the union-find forest and halves the path on the
 * way. Returns the root state.
 */
static uint8_t find_union_find_root(uint8_t *parent, uint8_t state) {
  while (parent[state] != state) {
    parent[state] = parent[parent[state]];
    state = parent[state];
  }

  return state;
}

/*
 * Merges every pair of states not marked distinguishable and writes each
 * state's class root. Returns the number of equivalence classes.
 */
size_t
compute_dfa_minimal_state_count_union_find(const uint8_t *distinguishable_pairs,
                                           size_t state_count,
                                           uint8_t *class_id) {
  uint8_t parent[32];

  for (uint8_t i = 0; i < (uint8_t)state_count; ++i) {
    parent[i] = i;
  }

  for (size_t i = 0; i < state_count; ++i) {
    for (size_t j = i + 1u; j < state_count; ++j) {
      if (distinguishable_pairs[i * state_count + j] == 0u) {
        uint8_t root_i = find_union_find_root(parent, (uint8_t)i);
        uint8_t root_j = find_union_find_root(parent, (uint8_t)j);

        if (root_i != root_j) {
          parent[root_j] = root_i;
        }
      }
    }
  }

  size_t class_count = 0;

  for (size_t i = 0; i < state_count; ++i) {
    uint8_t root = find_union_find_root(parent, (uint8_t)i);

    if (root == (uint8_t)i) {
      ++class_count;
    }

    class_id[i] = root;
  }

  return class_count;
}

/*
 * Hashes the minimal automaton rebuilt from the class ids and its accepting
 * classes. Returns the combined checksum.
 */
uint32_t compute_dfa_minimal_rebuild_checksum(const uint8_t *transitions,
                                              size_t state_count,
                                              size_t alphabet_size,
                                              uint32_t accept_mask,
                                              const uint8_t *class_id) {
  uint32_t minimal_accept_mask = 0;
  uint32_t rebuild_hash = 0;

  for (size_t state = 0; state < state_count; ++state) {
    uint8_t current_class = class_id[state];

    if (((accept_mask >> state) & 1u) != 0u) {
      minimal_accept_mask |= 1u << (current_class & 0x1fu);
    }

    for (size_t symbol = 0; symbol < alphabet_size; ++symbol) {
      uint8_t next_class =
          class_id[transitions[state * alphabet_size + symbol]];

      rebuild_hash =
          rebuild_hash * 33u + (uint32_t)(current_class * 4u + next_class);
    }
  }

  return rebuild_hash ^ (minimal_accept_mask << 3u);
}

/*
 * Runs every DFA reachability, minimization and checksum variant on a generated
 * automaton. Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const size_t state_count = 8;
  const size_t alphabet_size = 2;
  uint8_t transitions[8 * 2];
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  for (size_t state = 0; state < state_count; ++state) {
    transitions[state * alphabet_size + 0u] =
        (uint8_t)((state + 1u + (seed & 1u)) % state_count);
    transitions[state * alphabet_size + 1u] =
        (uint8_t)((state ^ 1u) % state_count);
  }

  // Copy two state rows so the automaton has real equivalence classes.
  transitions[4u * alphabet_size + 0u] = transitions[0u * alphabet_size + 0u];
  transitions[4u * alphabet_size + 1u] = transitions[0u * alphabet_size + 1u];
  transitions[5u * alphabet_size + 0u] = transitions[1u * alphabet_size + 0u];
  transitions[5u * alphabet_size + 1u] = transitions[1u * alphabet_size + 1u];

  uint32_t accept_mask = (1u << 2) | (1u << 6) | (1u << (seed & 1u ? 3u : 7u));
  uint8_t moore_partition[32];
  uint8_t sorted_partition[32];
  uint8_t naive_distinguishable_pairs[64];
  uint8_t worklist_distinguishable_pairs[64];
  uint32_t reverse_transitions[16];
  uint8_t union_find_classes[32];

  uint32_t accumulator = 0;
  accumulator ^= compute_dfa_reachable_states_bfs(0, transitions, state_count,
                                                  alphabet_size);
  accumulator += compute_dfa_productive_states_fixpoint(
      transitions, state_count, alphabet_size, accept_mask);
  accumulator ^= compute_dfa_trim_mask(0, transitions, state_count,
                                       alphabet_size, accept_mask);
  accumulator += (uint32_t)compute_dfa_minimal_state_count_moore_partition(
      transitions, state_count, alphabet_size, accept_mask, moore_partition);
  accumulator ^= (uint32_t)compute_dfa_minimal_state_count_moore_sorted(
      transitions, state_count, alphabet_size, accept_mask, sorted_partition);
  accumulator += (uint32_t)compute_dfa_minimal_state_count_table_fill_naive(
      transitions, state_count, alphabet_size, accept_mask,
      naive_distinguishable_pairs);
  accumulator ^= (uint32_t)compute_dfa_minimal_state_count_table_fill_worklist(
      transitions, state_count, alphabet_size, accept_mask,
      worklist_distinguishable_pairs);
  accumulator += (uint32_t)compute_dfa_minimal_state_count_hopcroft_split(
      transitions, state_count, alphabet_size, accept_mask);
  accumulator ^= compute_dfa_brzozowski_reverse_step(transitions, state_count,
                                                     alphabet_size, accept_mask,
                                                     reverse_transitions);
  accumulator += (uint32_t)compute_dfa_minimal_state_count_union_find(
      naive_distinguishable_pairs, state_count, union_find_classes);
  accumulator ^= compute_dfa_minimal_rebuild_checksum(
      transitions, state_count, alphabet_size, accept_mask, moore_partition);
  accumulator += compute_dfa_minimal_rebuild_checksum(
      transitions, state_count, alphabet_size, accept_mask, union_find_classes);

  return (int)((accumulator + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
