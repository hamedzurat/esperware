// @esw loop array char struct bits
#include <stddef.h>
#include <stdint.h>

#define NODE_COUNT 8u
#define MESSAGE_COUNT 16u
#define OPERATION_COUNT 24u
#define INCOMING_COUNT 18u

struct LamportEvent {
  uint32_t time;
  uint32_t node;
};

struct LamportOperation {
  uint8_t kind;
  uint8_t source_node;
  uint8_t destination_node;
  uint8_t message_id;
};

/*
 * Advances a local clock by one tick.
 * Returns the new clock value.
 */
uint32_t clock_tick(uint32_t local_clock) { return local_clock + 1u; }

/*
 * Merges a remote clock into a local clock with a branch.
 * Returns the larger clock plus one.
 */
uint32_t clock_merge_branch(uint32_t local_clock, uint32_t remote_clock) {
  uint32_t max_clock = local_clock > remote_clock ? local_clock : remote_clock;

  return max_clock + 1u;
}

/*
 * Merges a remote clock into a local clock without branches.
 * Returns the larger clock plus one.
 */
uint32_t clock_merge_branchless(uint32_t local_clock, uint32_t remote_clock) {
  uint32_t remote_is_greater_mask =
      (uint32_t)0 - (uint32_t)(remote_clock > local_clock);
  uint32_t max_clock = (local_clock & ~remote_is_greater_mask) |
                       (remote_clock & remote_is_greater_mask);

  return max_clock + 1u;
}

/*
 * Merges a remote clock into a local clock, saturating at UINT32_MAX.
 * Returns the larger clock plus one, or UINT32_MAX.
 */
uint32_t clock_merge_saturate(uint32_t local_clock, uint32_t remote_clock) {
  uint32_t max_clock = local_clock > remote_clock ? local_clock : remote_clock;

  return max_clock == UINT32_MAX ? UINT32_MAX : max_clock + 1u;
}

/*
 * Orders two events by time, then by node.
 * Returns -1, 0 or 1.
 */
int clock_compare_total(struct LamportEvent first_event,
                        struct LamportEvent second_event) {
  if (first_event.time != second_event.time) {
    return first_event.time < second_event.time ? -1 : 1;
  }

  if (first_event.node != second_event.node) {
    return first_event.node < second_event.node ? -1 : 1;
  }

  return 0;
}

/*
 * Checks whether the first event has a strictly smaller time than the second.
 * Returns 1 if it does, otherwise 0.
 */
int clock_happens_before_strict(struct LamportEvent first_event,
                                struct LamportEvent second_event) {
  return first_event.time < second_event.time ? 1 : 0;
}

/*
 * Ticks the sender clock, then merges it into the destination clock.
 * Returns the timestamp carried by the message.
 */
uint32_t clock_sync_send_recv(uint32_t *clocks, size_t source_index,
                              size_t destination_index) {
  clocks[source_index] = clock_tick(clocks[source_index]);

  uint32_t message_timestamp = clocks[source_index];

  clocks[destination_index] =
      clock_merge_branchless(clocks[destination_index], message_timestamp);

  return message_timestamp;
}

/*
 * Receives an array of clocks one at a time into the local clock.
 * Returns the largest clock plus one.
 */
uint32_t clock_batch_recv_array(uint32_t local_clock,
                                const uint32_t *incoming_clocks, size_t count) {
  uint32_t best_clock = local_clock;

  for (size_t i = 0; i < count; ++i) {
    if (incoming_clocks[i] > best_clock) {
      best_clock = incoming_clocks[i];
    }
  }

  return best_clock + 1u;
}

/*
 * Receives an array of clocks into the local clock, folding four lanes per
 * iteration. Returns the largest clock plus one.
 */
uint32_t clock_batch_recv_unrolled(uint32_t local_clock,
                                   const uint32_t *incoming_clocks,
                                   size_t count) {
  uint32_t first_lane_max = local_clock;
  uint32_t second_lane_max = 0u;
  uint32_t third_lane_max = 0u;
  uint32_t fourth_lane_max = 0u;
  size_t i = 0;

  for (; i + 4u <= count; i += 4u) {
    if (incoming_clocks[i] > first_lane_max) {
      first_lane_max = incoming_clocks[i];
    }

    if (incoming_clocks[i + 1u] > second_lane_max) {
      second_lane_max = incoming_clocks[i + 1u];
    }

    if (incoming_clocks[i + 2u] > third_lane_max) {
      third_lane_max = incoming_clocks[i + 2u];
    }

    if (incoming_clocks[i + 3u] > fourth_lane_max) {
      fourth_lane_max = incoming_clocks[i + 3u];
    }
  }

  uint32_t first_pair_max =
      first_lane_max > second_lane_max ? first_lane_max : second_lane_max;
  uint32_t second_pair_max =
      third_lane_max > fourth_lane_max ? third_lane_max : fourth_lane_max;
  uint32_t best_clock =
      first_pair_max > second_pair_max ? first_pair_max : second_pair_max;

  for (; i < count; ++i) {
    if (incoming_clocks[i] > best_clock) {
      best_clock = incoming_clocks[i];
    }
  }

  return best_clock + 1u;
}

/*
 * Replays a list of send, receive and local operations and sums the clocks it
 * sees. Returns the checksum of the replay.
 */
uint32_t clock_trace_simulate(const struct LamportOperation *ops,
                              size_t operation_count, uint32_t *clocks,
                              size_t node_count, uint32_t *message_timestamps) {
  uint32_t checksum = 0;

  for (size_t i = 0; i < operation_count; ++i) {
    uint8_t source_node = ops[i].source_node;
    uint8_t destination_node = ops[i].destination_node;
    uint8_t message_id = ops[i].message_id;

    if (ops[i].kind == 0u) {
      clocks[source_node] = clock_tick(clocks[source_node]);
      checksum += clocks[source_node];
    } else if (ops[i].kind == 1u) {
      clocks[source_node] = clock_tick(clocks[source_node]);
      message_timestamps[message_id] = clocks[source_node];
      checksum += message_timestamps[message_id];
    } else {
      clocks[destination_node] = clock_merge_branch(
          clocks[destination_node], message_timestamps[message_id]);
      checksum += clocks[destination_node];
    }
  }

  for (size_t node_index = 0; node_index < node_count; ++node_index) {
    checksum += clocks[node_index] * (uint32_t)(node_index + 1u);
  }

  return checksum;
}

/*
 * Sorts events in total order with insertion sort.
 */
void clock_sort_events_insertion(struct LamportEvent *events, size_t count) {
  for (size_t i = 1u; i < count; ++i) {
    struct LamportEvent key_event = events[i];
    size_t j = i;

    while (j > 0u && clock_compare_total(events[j - 1u], key_event) > 0) {
      events[j] = events[j - 1u];
      --j;
    }

    events[j] = key_event;
  }
}

/*
 * Checks that every receive timestamp is later than its send timestamp.
 * Returns 1 if all pairs are in causal order, otherwise 0.
 */
int clock_is_valid_causal_order(const uint32_t *send_timestamps,
                                const uint32_t *recv_timestamps, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (recv_timestamps[i] <= send_timestamps[i]) {
      return 0;
    }
  }

  return 1;
}

/*
 * Compares two vector clocks entry by entry.
 * Returns -1 if first happens before second, 1 if second happens before first,
 * 0 if they are equal, or 2 if they are concurrent.
 */
int clock_vector_compare(const uint32_t *first_clocks,
                         const uint32_t *second_clocks, size_t count) {
  int first_is_behind = 0;
  int second_is_behind = 0;

  for (size_t i = 0; i < count; ++i) {
    if (first_clocks[i] < second_clocks[i]) {
      first_is_behind = 1;
    } else if (first_clocks[i] > second_clocks[i]) {
      second_is_behind = 1;
    }
  }

  if (first_is_behind && second_is_behind) {
    return 2;
  }

  if (first_is_behind) {
    return -1;
  }

  if (second_is_behind) {
    return 1;
  }

  return 0;
}

/*
 * Runs every Lamport clock operation on generated inputs and returns an exit
 * code from their results.
 */
int main(int argc, char **argv) {
  uint32_t clocks[NODE_COUNT];
  uint32_t message_timestamps[MESSAGE_COUNT];
  uint32_t send_timestamps[NODE_COUNT];
  uint32_t recv_timestamps[NODE_COUNT];
  uint32_t incoming_clocks[INCOMING_COUNT];
  struct LamportOperation ops[OPERATION_COUNT];
  struct LamportEvent events[NODE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < NODE_COUNT; ++i) {
    clocks[i] = (seed + (uint32_t)i) & 0x7u;
  }

  for (size_t i = 0; i < MESSAGE_COUNT; ++i) {
    message_timestamps[i] = 0u;
  }

  for (size_t i = 0; i < INCOMING_COUNT; ++i) {
    incoming_clocks[i] = ((seed * 3u + (uint32_t)i * 7u) & 0x1fu);
  }

  for (size_t i = 0; i < NODE_COUNT; ++i) {
    ops[i].kind = 1u;
    ops[i].source_node = (uint8_t)(i & 0x7u);
    ops[i].destination_node = (uint8_t)((i + 1u) & 0x7u);
    ops[i].message_id = (uint8_t)i;
    ops[i + 8u].kind = 2u;
    ops[i + 8u].source_node = (uint8_t)(i & 0x7u);
    ops[i + 8u].destination_node = (uint8_t)((i + 1u) & 0x7u);
    ops[i + 8u].message_id = (uint8_t)i;
    ops[i + 16u].kind = 0u;
    ops[i + 16u].source_node = (uint8_t)((i + 3u) & 0x7u);
    ops[i + 16u].destination_node = 0u;
    ops[i + 16u].message_id = 0u;
  }

  uint32_t trace_checksum = clock_trace_simulate(
      ops, OPERATION_COUNT, clocks, NODE_COUNT, message_timestamps);
  uint32_t sync_timestamp = clock_sync_send_recv(clocks, 0u, 3u);
  uint32_t saturated_clock = clock_merge_saturate(UINT32_MAX - 1u, seed);
  uint32_t batch_array_clock =
      clock_batch_recv_array(clocks[1], incoming_clocks, INCOMING_COUNT);
  uint32_t batch_unrolled_clock =
      clock_batch_recv_unrolled(clocks[2], incoming_clocks, INCOMING_COUNT);

  for (size_t i = 0; i < NODE_COUNT; ++i) {
    send_timestamps[i] = message_timestamps[i];
    recv_timestamps[i] = message_timestamps[i] + 1u + (uint32_t)(i & 0x3u);
    events[i].time = clocks[i];
    events[i].node = (uint32_t)i;
  }

  clock_sort_events_insertion(events, NODE_COUNT);

  int is_valid_order =
      clock_is_valid_causal_order(send_timestamps, recv_timestamps, NODE_COUNT);
  int is_happens_before = clock_happens_before_strict(events[0], events[7]);
  uint32_t accumulator =
      trace_checksum + sync_timestamp + saturated_clock + batch_array_clock +
      batch_unrolled_clock + (uint32_t)is_valid_order +
      (uint32_t)is_happens_before + events[3].time + events[3].node;

  int vector_clock_relation =
      clock_vector_compare(send_timestamps, recv_timestamps, NODE_COUNT);

  return (int)((accumulator ^ (uint32_t)vector_clock_relation) & 0x7fu) +
         (argv[0][0] == 0);
}
