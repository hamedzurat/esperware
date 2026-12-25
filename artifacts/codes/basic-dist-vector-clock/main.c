// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define NODE_COUNT 4u
#define EVENT_COUNT 8u
#define DELTA_COUNT 2u
#define EXIT_CODE_MASK 0x7fu

/*
 * Adds one to the entry of the node that owns the clock.
 */
void tick_vector_clock(uint32_t *vector_clock, size_t self_index) {
  vector_clock[self_index] += 1u;
}

/*
 * Stores the larger value of each entry in the destination clock, using a
 * branch.
 */
void merge_vector_clock_with_branch(uint32_t *destination_clock,
                                    const uint32_t *source_clock,
                                    size_t node_count) {
  for (size_t i = 0; i < node_count; ++i) {
    if (source_clock[i] > destination_clock[i]) {
      destination_clock[i] = source_clock[i];
    }
  }
}

/*
 * Stores the larger value of each entry in the destination clock, using a bit
 * mask.
 */
void merge_vector_clock_branchless(uint32_t *destination_clock,
                                   const uint32_t *source_clock,
                                   size_t node_count) {
  for (size_t i = 0; i < node_count; ++i) {
    uint32_t is_source_greater =
        (uint32_t)(source_clock[i] > destination_clock[i]);
    uint32_t selection_mask = (uint32_t)0 - is_source_greater;

    destination_clock[i] = (destination_clock[i] & ~selection_mask) |
                           (source_clock[i] & selection_mask);
  }
}

/*
 * Stores the larger value of each of the four entries in the destination clock.
 */
void merge_vector_clock_four_entries(uint32_t *destination_clock,
                                     const uint32_t *source_clock) {
  if (source_clock[0] > destination_clock[0]) {
    destination_clock[0] = source_clock[0];
  }

  if (source_clock[1] > destination_clock[1]) {
    destination_clock[1] = source_clock[1];
  }

  if (source_clock[2] > destination_clock[2]) {
    destination_clock[2] = source_clock[2];
  }

  if (source_clock[3] > destination_clock[3]) {
    destination_clock[3] = source_clock[3];
  }
}

/*
 * Returns 1 if every entry of the two clocks is equal, or 0 at the first
 * difference.
 */
int are_vector_clocks_equal_with_branch(const uint32_t *first_clock,
                                        const uint32_t *second_clock,
                                        size_t node_count) {
  for (size_t i = 0; i < node_count; ++i) {
    if (first_clock[i] != second_clock[i]) {
      return 0;
    }
  }

  return 1;
}

/*
 * Returns 1 if every entry of the two clocks is equal, checking all entries
 * before deciding.
 */
int are_vector_clocks_equal_with_xor_or(const uint32_t *first_clock,
                                        const uint32_t *second_clock,
                                        size_t node_count) {
  uint32_t difference_bits = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    difference_bits |= first_clock[i] ^ second_clock[i];
  }

  return difference_bits == 0u ? 1 : 0;
}

/*
 * Returns 1 if the first clock happens before the second, or 0 otherwise.
 */
int does_vector_clock_happen_before(const uint32_t *first_clock,
                                    const uint32_t *second_clock,
                                    size_t node_count) {
  uint32_t has_strictly_less_entry = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    if (first_clock[i] > second_clock[i]) {
      return 0;
    }

    if (first_clock[i] < second_clock[i]) {
      has_strictly_less_entry = 1u;
    }
  }

  return (int)has_strictly_less_entry;
}

/*
 * Returns -1 if the first clock is before the second, 1 if after, 0 if equal,
 * or 2 if concurrent.
 */
int compare_vector_clocks_in_single_pass(const uint32_t *first_clock,
                                         const uint32_t *second_clock,
                                         size_t node_count) {
  uint32_t has_less_entry = 0u;
  uint32_t has_greater_entry = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    has_less_entry |= (uint32_t)(first_clock[i] < second_clock[i]);
    has_greater_entry |= (uint32_t)(first_clock[i] > second_clock[i]);
  }

  if (has_less_entry != 0u && has_greater_entry != 0u) {
    return 2;
  }

  if (has_less_entry != 0u) {
    return -1;
  }

  if (has_greater_entry != 0u) {
    return 1;
  }

  return 0;
}

/*
 * Returns 1 if neither clock happens before the other, or 0 otherwise.
 */
int are_vector_clocks_concurrent(const uint32_t *first_clock,
                                 const uint32_t *second_clock,
                                 size_t node_count) {
  uint32_t has_less_entry = 0u;
  uint32_t has_greater_entry = 0u;

  for (size_t i = 0; i < node_count; ++i) {
    has_less_entry |= (uint32_t)(first_clock[i] < second_clock[i]);
    has_greater_entry |= (uint32_t)(first_clock[i] > second_clock[i]);
  }

  return (int)(has_less_entry & has_greater_entry);
}

/*
 * Ticks the sender, sends its clock to the receiver, and ticks the receiver.
 */
void send_and_receive_matrix_clocks(uint32_t *clock_matrix, size_t node_count,
                                    size_t source_index,
                                    size_t destination_index) {
  uint32_t *sender_clock = clock_matrix + source_index * node_count;
  uint32_t *receiver_clock = clock_matrix + destination_index * node_count;

  tick_vector_clock(sender_clock, source_index);
  merge_vector_clock_branchless(receiver_clock, sender_clock, node_count);
  tick_vector_clock(receiver_clock, destination_index);
}

/*
 * Returns the number of event pairs whose clocks are concurrent.
 */
uint32_t count_concurrent_vector_clock_pairs(const uint32_t *event_clocks,
                                             size_t event_count,
                                             size_t node_count) {
  uint32_t concurrent_pair_count = 0u;

  for (size_t i = 0; i < event_count; ++i) {
    const uint32_t *first_event = event_clocks + i * node_count;

    for (size_t j = i + 1u; j < event_count; ++j) {
      const uint32_t *second_event = event_clocks + j * node_count;

      concurrent_pair_count += (uint32_t)are_vector_clocks_concurrent(
          first_event, second_event, node_count);
    }
  }

  return concurrent_pair_count;
}

/*
 * Merges only the listed node entries of a sparse delta into the destination
 * clock.
 */
void merge_sparse_vector_clock_delta(uint32_t *destination_clock,
                                     const uint8_t *node_indices,
                                     const uint32_t *delta_values,
                                     size_t delta_count) {
  for (size_t i = 0; i < delta_count; ++i) {
    size_t node_index = (size_t)node_indices[i];

    if (delta_values[i] > destination_clock[node_index]) {
      destination_clock[node_index] = delta_values[i];
    }
  }
}

/*
 * Runs every vector clock operation on generated clocks.
 * Returns an exit code derived from the concurrent pair count and the merged
 * clock.
 */
int main(int argc, char **argv) {
  const size_t node_count = NODE_COUNT;
  uint32_t clock_matrix[NODE_COUNT * NODE_COUNT];
  uint32_t scratch_clock[NODE_COUNT];
  uint32_t event_clocks[EVENT_COUNT * NODE_COUNT];
  uint8_t delta_node_indices[DELTA_COUNT];
  uint32_t delta_values[DELTA_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < node_count * node_count; ++i) {
    clock_matrix[i] = (seed + (uint32_t)i) & 0x3u;
  }

  for (size_t i = 0; i < node_count; ++i) {
    scratch_clock[i] = clock_matrix[i];
  }

  send_and_receive_matrix_clocks(clock_matrix, node_count, 0u, 1u);
  send_and_receive_matrix_clocks(clock_matrix, node_count, 2u, 3u);
  merge_vector_clock_with_branch(scratch_clock, clock_matrix + node_count,
                                 node_count);
  merge_vector_clock_four_entries(scratch_clock,
                                  clock_matrix + 3u * node_count);

  delta_node_indices[0] = 1u;
  delta_node_indices[1] = 3u;
  delta_values[0] = (seed & 0x7u) + 5u;
  delta_values[1] = (seed & 0x3u) + 2u;
  merge_sparse_vector_clock_delta(scratch_clock, delta_node_indices,
                                  delta_values, DELTA_COUNT);

  for (size_t event_index = 0; event_index < EVENT_COUNT; ++event_index) {
    for (size_t node_index = 0; node_index < node_count; ++node_index) {
      size_t source_row = (event_index + node_index) & 0x3u;
      uint32_t is_diagonal = (uint32_t)(event_index == node_index);

      event_clocks[event_index * node_count + node_index] =
          clock_matrix[source_row * node_count + node_index] + is_diagonal;
    }
  }

  int are_branch_clocks_equal = are_vector_clocks_equal_with_branch(
      clock_matrix, scratch_clock, node_count);
  int are_xor_or_clocks_equal = are_vector_clocks_equal_with_xor_or(
      clock_matrix + node_count, scratch_clock, node_count);
  int does_happen_before = does_vector_clock_happen_before(
      clock_matrix, clock_matrix + node_count, node_count);
  int relation = compare_vector_clocks_in_single_pass(
      clock_matrix + node_count, clock_matrix + 3u * node_count, node_count);
  uint32_t concurrent_pair_count = count_concurrent_vector_clock_pairs(
      event_clocks, EVENT_COUNT, node_count);

  int flag_total = are_branch_clocks_equal + are_xor_or_clocks_equal +
                   does_happen_before + relation + 2;
  uint32_t checksum = concurrent_pair_count + (uint32_t)flag_total;

  for (size_t i = 0; i < node_count; ++i) {
    checksum += scratch_clock[i] * (uint32_t)(i + 1u);
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
