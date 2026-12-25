// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define MAX_RING_SIZE 32u
#define RING_SIZE 16u

/*
 * Returns the index of the next node on a ring, using modulo.
 */
size_t ring_next_modulo(size_t node_index, size_t node_count) {
  return (node_index + 1u) % node_count;
}

/*
 * Returns the index of the next node on a ring, using a branch to wrap around.
 */
size_t ring_next_branch(size_t node_index, size_t node_count) {
  size_t next_index = node_index + 1u;

  return next_index == node_count ? 0u : next_index;
}

/*
 * Returns the index of the next node on a ring, using a bit mask.
 * The node count must be a power of two.
 */
size_t ring_next_mask(size_t node_index, size_t node_count) {
  return (node_index + 1u) & (node_count - 1u);
}

/*
 * Returns the index of the largest identifier, found with a linear scan.
 */
size_t ring_leader_max_scan(const uint32_t *node_ids, size_t node_count) {
  size_t best_index = 0;

  for (size_t i = 1u; i < node_count; ++i) {
    if (node_ids[i] > node_ids[best_index]) {
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Runs the synchronous LCR election for node_count rounds.
 * Returns the identifier that node 0 holds at the end.
 */
uint32_t ring_lcr_synchronous(const uint32_t *node_ids, size_t node_count) {
  uint32_t send_ids[MAX_RING_SIZE];
  uint32_t recv_ids[MAX_RING_SIZE];

  for (size_t i = 0; i < node_count; ++i) {
    send_ids[i] = node_ids[i];
  }

  for (size_t round_index = 0; round_index < node_count; ++round_index) {
    for (size_t i = 0; i < node_count; ++i) {
      recv_ids[ring_next_branch(i, node_count)] = send_ids[i];
    }

    for (size_t i = 0; i < node_count; ++i) {
      send_ids[i] = recv_ids[i] > send_ids[i] ? recv_ids[i] : send_ids[i];
    }
  }

  return send_ids[0];
}

/*
 * Runs the synchronous LCR election until no identifier changes, up to
 * node_count rounds. Returns the number of rounds used.
 */
size_t ring_lcr_rounds_count(const uint32_t *node_ids, size_t node_count) {
  uint32_t send_ids[MAX_RING_SIZE];
  uint32_t recv_ids[MAX_RING_SIZE];

  for (size_t i = 0; i < node_count; ++i) {
    send_ids[i] = node_ids[i];
  }

  for (size_t round_number = 1u; round_number <= node_count; ++round_number) {
    int has_changed = 0;

    for (size_t i = 0; i < node_count; ++i) {
      recv_ids[ring_next_modulo(i, node_count)] = send_ids[i];
    }

    for (size_t i = 0; i < node_count; ++i) {
      if (recv_ids[i] > send_ids[i]) {
        send_ids[i] = recv_ids[i];
        has_changed = 1;
      }
    }

    if (!has_changed) {
      return round_number;
    }
  }

  return node_count;
}

/*
 * Counts the messages sent by the Chang-Roberts algorithm.
 * Returns the message count.
 */
uint32_t ring_chang_roberts_msgs(const uint32_t *node_ids, size_t node_count) {
  uint32_t message_count = 0u;

  for (size_t origin_index = 0; origin_index < node_count; ++origin_index) {
    uint32_t token_id = node_ids[origin_index];
    size_t current_index = ring_next_mask(origin_index, node_count);

    message_count += 1u;

    while (current_index != origin_index) {
      if (token_id > node_ids[current_index]) {
        current_index = ring_next_mask(current_index, node_count);
        message_count += 1u;
      } else {
        break;
      }
    }
  }

  return message_count;
}

/*
 * Runs the Chang-Roberts election and marks each surviving node in
 * elected_flags. Returns the number of surviving nodes.
 */
size_t ring_chang_roberts_survivors(const uint32_t *node_ids, size_t node_count,
                                    uint8_t *elected_flags) {
  size_t survivor_count = 0;

  for (size_t i = 0; i < node_count; ++i) {
    elected_flags[i] = 0;
  }

  for (size_t origin_index = 0; origin_index < node_count; ++origin_index) {
    uint32_t token_id = node_ids[origin_index];
    size_t current_index = ring_next_branch(origin_index, node_count);

    while (current_index != origin_index &&
           token_id > node_ids[current_index]) {
      current_index = ring_next_branch(current_index, node_count);
    }

    if (current_index == origin_index) {
      elected_flags[origin_index] = 1;
      ++survivor_count;
    }
  }

  return survivor_count;
}

/*
 * Runs one Hirschberg-Sinclair phase at the given distance, updating
 * active_flags. Returns the number of nodes still active.
 */
size_t ring_hs_phase_probe(const uint32_t *node_ids, size_t node_count,
                           uint8_t *active_flags, size_t distance) {
  uint8_t next_active_flags[MAX_RING_SIZE];
  size_t alive_count = 0;

  for (size_t i = 0; i < node_count; ++i) {
    next_active_flags[i] = 0;
  }

  for (size_t i = 0; i < node_count; ++i) {
    if (active_flags[i] == 0u) {
      continue;
    }

    int is_winner = 1;

    for (size_t hop = 1u; hop <= distance; ++hop) {
      size_t clockwise_index = (i + hop) % node_count;
      size_t counterclockwise_index =
          (i + node_count - (hop % node_count)) % node_count;

      if (node_ids[clockwise_index] > node_ids[i] ||
          node_ids[counterclockwise_index] > node_ids[i]) {
        is_winner = 0;
        break;
      }
    }

    if (is_winner) {
      next_active_flags[i] = 1;
      ++alive_count;
    }
  }

  for (size_t i = 0; i < node_count; ++i) {
    active_flags[i] = next_active_flags[i];
  }

  return alive_count;
}

/*
 * Counts the messages sent by the Hirschberg-Sinclair algorithm across all
 * phases. Returns the total message count.
 */
uint32_t ring_hs_total_msgs(const uint32_t *node_ids, size_t node_count) {
  uint8_t active_flags[MAX_RING_SIZE];

  for (size_t i = 0; i < node_count; ++i) {
    active_flags[i] = 1;
  }

  uint32_t total_message_count = 0u;
  size_t distance = 1u;

  while (distance < node_count) {
    for (size_t i = 0; i < node_count; ++i) {
      if (active_flags[i] != 0u) {
        total_message_count += (uint32_t)(distance * 4u);
      }
    }

    if (ring_hs_phase_probe(node_ids, node_count, active_flags, distance) <=
        1u) {
      break;
    }

    distance <<= 1u;
  }

  return total_message_count;
}

/*
 * Walks the ring once from start and returns the index of the largest
 * identifier.
 */
size_t ring_token_collect_max(const uint32_t *node_ids, size_t node_count,
                              size_t start_index) {
  size_t best_index = start_index;
  uint32_t best_id = node_ids[start_index];
  size_t current_index = ring_next_mask(start_index, node_count);

  while (current_index != start_index) {
    if (node_ids[current_index] > best_id) {
      best_id = node_ids[current_index];
      best_index = current_index;
    }

    current_index = ring_next_mask(current_index, node_count);
  }

  return best_index;
}

/*
 * Checks that exactly one node is elected and that it holds the largest
 * identifier. Returns 1 if both hold, otherwise 0.
 */
int ring_verify_unique_leader(const uint32_t *node_ids,
                              const uint8_t *elected_flags, size_t node_count) {
  size_t leader_count = 0;
  size_t leader_index = 0;
  uint32_t max_id = node_ids[0];

  for (size_t i = 0; i < node_count; ++i) {
    if (node_ids[i] > max_id) {
      max_id = node_ids[i];
    }

    if (elected_flags[i] != 0u) {
      leader_index = i;
      ++leader_count;
    }
  }

  return (leader_count == 1u && node_ids[leader_index] == max_id) ? 1 : 0;
}

/*
 * Returns the first alive node clockwise from node_index, skipping dead nodes.
 * Returns node_count if no other node is alive.
 */
size_t ring_next_alive_node(size_t node_index, size_t node_count,
                            const uint8_t *alive_flags) {
  size_t candidate_index = node_index;

  for (size_t step = 1u; step < node_count; ++step) {
    candidate_index = ring_next_branch(candidate_index, node_count);

    if (alive_flags[candidate_index] != 0u) {
      return candidate_index;
    }
  }

  return node_count;
}

/*
 * Runs every ring election variant on a shuffled set of identifiers and returns
 * an exit code.
 */
int main(int argc, char **argv) {
  const size_t ring_size = RING_SIZE;
  uint32_t node_ids[RING_SIZE];
  uint8_t elected_flags[RING_SIZE];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < ring_size; ++i) {
    node_ids[i] = (uint32_t)(i + 1u) * 17u;
  }

  for (size_t i = ring_size - 1u; i > 0u; --i) {
    seed = seed * 1664525u + 1013904223u;

    size_t j = (size_t)((seed >> 16) % (uint32_t)(i + 1u));
    uint32_t swap_value = node_ids[i];

    node_ids[i] = node_ids[j];
    node_ids[j] = swap_value;
  }

  size_t max_scan_leader_index = ring_leader_max_scan(node_ids, ring_size);
  uint32_t lcr_leader_id = ring_lcr_synchronous(node_ids, ring_size);
  size_t lcr_round_count = ring_lcr_rounds_count(node_ids, ring_size);
  uint32_t chang_roberts_message_count =
      ring_chang_roberts_msgs(node_ids, ring_size);
  size_t survivor_count =
      ring_chang_roberts_survivors(node_ids, ring_size, elected_flags);
  uint32_t hirschberg_sinclair_message_count =
      ring_hs_total_msgs(node_ids, ring_size);
  size_t token_collect_index = ring_token_collect_max(
      node_ids, ring_size, (size_t)((unsigned)argc & 0xfu));
  int is_unique_leader =
      ring_verify_unique_leader(node_ids, elected_flags, ring_size);

  uint32_t accumulator =
      (uint32_t)max_scan_leader_index + lcr_leader_id +
      (uint32_t)lcr_round_count + chang_roberts_message_count +
      (uint32_t)survivor_count + hirschberg_sinclair_message_count +
      (uint32_t)token_collect_index + (uint32_t)is_unique_leader;

  uint8_t alive_flags[RING_SIZE];
  size_t start_node = (size_t)(seed % ring_size);

  for (size_t i = 0; i < ring_size; ++i) {
    alive_flags[i] = (i == (start_node + 1u) % ring_size ||
                      i == (start_node + 2u) % ring_size)
                         ? 0u
                         : 1u;
  }

  size_t next_alive_index =
      ring_next_alive_node(start_node, ring_size, alive_flags);

  return (int)((accumulator ^ (uint32_t)next_alive_index) & 0x7fu) +
         (argv[0][0] == 0);
}
