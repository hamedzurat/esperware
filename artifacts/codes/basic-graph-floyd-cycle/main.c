// @esw loop array enum struct
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t tail_length;
  uint32_t cycle_length;
} CycleInfo;

typedef struct LinkNode {
  uint32_t value;
  struct LinkNode *next;
} LinkNode;

/*
 * Detects a cycle in a successor array with Floyd's tortoise and hare, starting
 * at start. Returns 1 if a cycle is detected, otherwise 0.
 */
static uint32_t detect_cycle_floyd_array(const uint32_t *successors,
                                         size_t node_count, uint32_t start) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t slow = start;
  uint32_t fast = start;

  while (fast < node_count && successors[fast] < node_count) {
    slow = successors[slow];
    fast = successors[successors[fast]];

    if (slow == fast) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Finds the node where the tortoise and hare meet inside the cycle.
 * Returns the meeting index, or node_count if no cycle is found.
 */
static uint32_t find_meeting_index_floyd_array(const uint32_t *successors,
                                               size_t node_count,
                                               uint32_t start) {
  if (node_count == 0u || start >= node_count) {
    return (uint32_t)node_count;
  }

  uint32_t slow = start;
  uint32_t fast = start;

  while (fast < node_count && successors[fast] < node_count) {
    slow = successors[slow];
    fast = successors[successors[fast]];

    if (slow == fast) {
      return slow;
    }
  }

  return (uint32_t)node_count;
}

/*
 * Finds the first node of the cycle reached from start.
 * Returns that node's index, or node_count if no cycle is found.
 */
static uint32_t find_cycle_entry_floyd_array(const uint32_t *successors,
                                             size_t node_count,
                                             uint32_t start) {
  uint32_t meeting_index =
      find_meeting_index_floyd_array(successors, node_count, start);

  if (meeting_index >= node_count) {
    return (uint32_t)node_count;
  }

  uint32_t pointer = start;

  while (pointer != meeting_index) {
    pointer = successors[pointer];
    meeting_index = successors[meeting_index];
  }

  return pointer;
}

/*
 * Measures the number of steps before the path from start enters its cycle.
 * Returns the tail length, or node_count if no cycle is found.
 */
static uint32_t measure_tail_length_floyd_array(const uint32_t *successors,
                                                size_t node_count,
                                                uint32_t start) {
  uint32_t meeting_index =
      find_meeting_index_floyd_array(successors, node_count, start);

  if (meeting_index >= node_count) {
    return (uint32_t)node_count;
  }

  uint32_t pointer = start;
  uint32_t tail_length = 0u;

  while (pointer != meeting_index) {
    pointer = successors[pointer];
    meeting_index = successors[meeting_index];
    tail_length += 1u;
  }

  return tail_length;
}

/*
 * Measures the length of the cycle that the meeting point lies on.
 * Returns the cycle length, or 0 if no cycle is found.
 */
static uint32_t measure_cycle_length_floyd_array(const uint32_t *successors,
                                                 size_t node_count,
                                                 uint32_t start) {
  uint32_t meeting_index =
      find_meeting_index_floyd_array(successors, node_count, start);

  if (meeting_index >= node_count) {
    return 0u;
  }

  uint32_t current = successors[meeting_index];
  uint32_t cycle_length = 1u;

  while (current != meeting_index) {
    current = successors[current];
    cycle_length += 1u;
  }

  return cycle_length;
}

/*
 * Computes the tail length and cycle length of the path from start.
 * Returns a CycleInfo with node_count and 0 if no cycle is found.
 */
static CycleInfo compute_cycle_info_floyd_array(const uint32_t *successors,
                                                size_t node_count,
                                                uint32_t start) {
  CycleInfo info = {(uint32_t)node_count, 0u};
  uint32_t meeting_index =
      find_meeting_index_floyd_array(successors, node_count, start);

  if (meeting_index >= node_count) {
    return info;
  }

  uint32_t pointer = start;
  uint32_t tail_length = 0u;

  while (pointer != meeting_index) {
    pointer = successors[pointer];
    meeting_index = successors[meeting_index];
    tail_length += 1u;
  }

  uint32_t current = successors[pointer];
  uint32_t cycle_length = 1u;

  while (current != pointer) {
    current = successors[current];
    cycle_length += 1u;
  }

  info.tail_length = tail_length;
  info.cycle_length = cycle_length;

  return info;
}

/*
 * Detects a cycle in a successor array, giving up after max_steps tortoise
 * steps. Returns 1 if a cycle is detected within the step limit, otherwise 0.
 */
static uint32_t detect_cycle_bounded_floyd_array(const uint32_t *successors,
                                                 size_t node_count,
                                                 uint32_t start,
                                                 uint32_t max_steps) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t slow = start;
  uint32_t fast = start;

  for (uint32_t step = 0u; step < max_steps; ++step) {
    if (fast >= node_count || successors[fast] >= node_count) {
      return 0u;
    }

    slow = successors[slow];
    fast = successors[successors[fast]];

    if (slow == fast) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Detects a cycle in a linked list with Floyd's tortoise and hare.
 * Returns 1 if a cycle is detected, otherwise 0.
 */
static uint32_t detect_cycle_floyd_linked_list(const LinkNode *head) {
  const LinkNode *slow = head;
  const LinkNode *fast = head;

  while (fast != NULL && fast->next != NULL) {
    slow = slow->next;
    fast = fast->next->next;

    if (slow == fast) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Measures the number of links from the head to the first node of the cycle in
 * a linked list. Returns the tail length, or UINT32_MAX if no cycle is found.
 */
static uint32_t measure_tail_length_floyd_linked_list(const LinkNode *head) {
  const LinkNode *slow = head;
  const LinkNode *fast = head;

  while (fast != NULL && fast->next != NULL) {
    slow = slow->next;
    fast = fast->next->next;

    if (slow == fast) {
      const LinkNode *pointer = head;
      uint32_t tail_length = 0u;

      while (pointer != slow) {
        pointer = pointer->next;
        slow = slow->next;
        tail_length += 1u;
      }

      return tail_length;
    }
  }

  return UINT32_MAX;
}

/*
 * Measures the cycle length of a linear congruential sequence with Floyd's
 * algorithm. Returns the cycle length, or 0 if modulus is 0.
 */
static uint32_t measure_cycle_length_floyd_linear_congruential(
    uint32_t seed, uint32_t multiplier, uint32_t increment, uint32_t modulus) {
  if (modulus == 0u) {
    return 0u;
  }

  uint32_t slow =
      (uint32_t)(((uint64_t)multiplier * seed + increment) % modulus);
  uint32_t fast =
      (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);

  while (slow != fast) {
    slow = (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
  }

  uint32_t cycle_length = 1u;

  fast = (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);

  while (slow != fast) {
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
    cycle_length += 1u;
  }

  return cycle_length;
}

/*
 * Measures the tail length plus the cycle length of a linear congruential
 * sequence. Returns the sum, or 0 if modulus is 0.
 */
static uint32_t measure_tail_plus_cycle_length_floyd_linear_congruential(
    uint32_t seed, uint32_t multiplier, uint32_t increment, uint32_t modulus) {
  if (modulus == 0u) {
    return 0u;
  }

  uint32_t slow =
      (uint32_t)(((uint64_t)multiplier * seed + increment) % modulus);
  uint32_t fast =
      (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);

  while (slow != fast) {
    slow = (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
  }

  uint32_t tail_length = 0u;

  slow = seed % modulus;

  while (slow != fast) {
    slow = (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
    tail_length += 1u;
  }

  uint32_t cycle_length = 1u;

  fast = (uint32_t)(((uint64_t)multiplier * slow + increment) % modulus);

  while (slow != fast) {
    fast = (uint32_t)(((uint64_t)multiplier * fast + increment) % modulus);
    cycle_length += 1u;
  }

  return tail_length + cycle_length;
}

/*
 * Measures the cycle length of a successor array using an unrolled tortoise and
 * hare loop. Returns the cycle length, or 0 if no cycle is found.
 */
static uint32_t
measure_cycle_length_unrolled_floyd_array(const uint32_t *successors,
                                          size_t node_count, uint32_t start) {
  if (node_count == 0u || start >= node_count) {
    return 0u;
  }

  uint32_t slow = start;
  uint32_t fast = start;
  uint32_t has_met = 0u;

  while (fast < node_count && successors[fast] < node_count) {
    slow = successors[slow];
    fast = successors[successors[fast]];

    if (slow == fast) {
      has_met = 1u;
      break;
    }

    if (fast >= node_count || successors[fast] >= node_count) {
      return 0u;
    }

    slow = successors[slow];
    fast = successors[successors[fast]];

    if (slow == fast) {
      has_met = 1u;
      break;
    }
  }

  if (has_met == 0u) {
    return 0u;
  }

  uint32_t current = successors[slow];
  uint32_t cycle_length = 1u;

  while (current != slow) {
    current = successors[current];
    cycle_length += 1u;
  }

  return cycle_length;
}

/*
 * Runs every Floyd cycle detection variant on generated successor arrays and
 * linked nodes. Returns an exit code derived from the results.
 */
int main(int argc, char **argv) {
  enum { NODE_COUNT = 32 };

  uint32_t seed = (uint32_t)argc;
  uint32_t first_character = (argc > 0 && argv != NULL && argv[0] != NULL)
                                 ? (uint32_t)(unsigned char)argv[0][0]
                                 : 0u;
  uint32_t cyclic_successors[NODE_COUNT];
  uint32_t acyclic_successors[NODE_COUNT];
  LinkNode nodes[NODE_COUNT];
  uint32_t entry_target = 6u + (first_character % 10u);

  for (uint32_t i = 0u; i < NODE_COUNT; ++i) {
    cyclic_successors[i] = (i + 1u < NODE_COUNT) ? (i + 1u) : entry_target;
    acyclic_successors[i] =
        (i + 1u < NODE_COUNT) ? (i + 1u) : (uint32_t)NODE_COUNT;
    nodes[i].value = i ^ seed;
    nodes[i].next =
        (i + 1u < NODE_COUNT) ? &nodes[i + 1u] : &nodes[entry_target];
  }

  CycleInfo info =
      compute_cycle_info_floyd_array(cyclic_successors, NODE_COUNT, 0u);
  uint32_t checksum = 0u;

  checksum += detect_cycle_floyd_array(cyclic_successors, NODE_COUNT, 0u);
  checksum += detect_cycle_floyd_array(acyclic_successors, NODE_COUNT, 0u) * 3u;
  checksum += find_meeting_index_floyd_array(cyclic_successors, NODE_COUNT, 0u);
  checksum += find_cycle_entry_floyd_array(cyclic_successors, NODE_COUNT, 0u);
  checksum +=
      measure_tail_length_floyd_array(cyclic_successors, NODE_COUNT, 0u);
  checksum +=
      measure_cycle_length_floyd_array(cyclic_successors, NODE_COUNT, 0u);
  checksum += info.tail_length * 5u + info.cycle_length * 7u;
  checksum += detect_cycle_bounded_floyd_array(cyclic_successors, NODE_COUNT,
                                               0u, 8u + (seed % 40u));
  checksum += detect_cycle_floyd_linked_list(&nodes[0]);
  checksum += measure_tail_length_floyd_linked_list(&nodes[0]);
  checksum += measure_cycle_length_floyd_linear_congruential(
      seed + first_character, 17u, 11u, 97u);
  checksum += measure_tail_plus_cycle_length_floyd_linear_congruential(
      seed + first_character, 17u, 11u, 97u);
  checksum += measure_cycle_length_unrolled_floyd_array(cyclic_successors,
                                                        NODE_COUNT, 0u);
  checksum += (first_character == 0u) ? 1u : 0u;

  return (int)(checksum & EXIT_CODE_MASK);
}
