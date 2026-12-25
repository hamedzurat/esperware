// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define MAX_REQUEST_COUNT 48
#define BITSET_WIDTH 64u
#define REQUEST_COUNT 32u
#define TRACK_RANGE 200u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define MAX_WAIT_STEPS 8u
#define SCAN_WINDOW_SIZE 6u

/*
 * Returns the index of the unvisited request nearest to head, using a branch
 * for the distance. Ties keep the earliest index. Returns count when every
 * request is visited.
 */
size_t nearest_linear_branch(const uint32_t *requests, const uint8_t *visited,
                             size_t request_count, uint32_t head) {
  size_t best_index = request_count;
  uint32_t best_distance = UINT32_MAX;

  for (size_t i = 0; i < request_count; ++i) {
    if (visited[i] != 0u) {
      continue;
    }

    uint32_t distance =
        requests[i] > head ? requests[i] - head : head - requests[i];

    if (distance < best_distance) {
      best_distance = distance;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Returns the index of the unvisited request nearest to head, computing the
 * distance without a branch. Ties keep the earliest index. Returns
 * request_count when every request is visited.
 */
size_t nearest_linear_branchless(const uint32_t *requests,
                                 const uint8_t *visited, size_t request_count,
                                 uint32_t head) {
  size_t best_index = request_count;
  uint32_t best_distance = UINT32_MAX;

  for (size_t i = 0; i < request_count; ++i) {
    int64_t signed_difference = (int64_t)requests[i] - (int64_t)head;
    uint64_t sign_mask = (uint64_t)0 - (uint64_t)(signed_difference < 0);
    uint32_t distance =
        (uint32_t)(((uint64_t)signed_difference ^ sign_mask) - sign_mask);
    size_t take = (size_t)((visited[i] == 0u) & (distance < best_distance));
    size_t take_mask = (size_t)0 - take;

    best_index = (best_index & ~take_mask) | (i & take_mask);
    best_distance = (best_distance & ~(uint32_t)take_mask) |
                    (distance & (uint32_t)take_mask);
  }

  return best_index;
}

/*
 * Returns the index of the pending request nearest to head, scanning the set
 * bits of pending_mask. Returns BITSET_WIDTH when pending_mask is empty.
 */
size_t nearest_bitset_scan(const uint32_t *requests, uint64_t pending_mask,
                           uint32_t head) {
  size_t best_index = BITSET_WIDTH;
  uint32_t best_distance = UINT32_MAX;

  while (pending_mask != 0u) {
    uint64_t lowest_set_bit = pending_mask & (0u - pending_mask);
    size_t bit_index = 0;
    uint64_t shifted_bit = lowest_set_bit;

    while (shifted_bit > 1u) {
      shifted_bit >>= 1u;
      ++bit_index;
    }

    uint32_t distance = requests[bit_index] > head ? requests[bit_index] - head
                                                   : head - requests[bit_index];

    if (distance < best_distance) {
      best_distance = distance;
      best_index = bit_index;
    }

    pending_mask &= ~lowest_set_bit;
  }

  return best_index;
}

/*
 * Serves the requests in shortest-seek-first order, marking each one in a
 * visited array. Writes the service order and returns the total head movement.
 */
uint64_t sstf_visited_array(const uint32_t *requests, size_t request_count,
                            uint32_t head, uint32_t *service_order) {
  uint8_t visited[MAX_REQUEST_COUNT];

  for (size_t i = 0; i < request_count; ++i) {
    visited[i] = 0;
  }

  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    size_t next_index =
        nearest_linear_branch(requests, visited, request_count, current_track);

    visited[next_index] = 1;

    uint32_t target_track = requests[next_index];

    total +=
        (uint64_t)(target_track > current_track ? target_track - current_track
                                                : current_track - target_track);
    current_track = target_track;
    service_order[step] = target_track;
  }

  return total;
}

/*
 * Serves the requests in shortest-seek-first order by swapping each served
 * request to the end of the array. Writes the service order and returns the
 * total head movement.
 */
uint64_t sstf_swap_compact(uint32_t *requests, size_t request_count,
                           uint32_t head, uint32_t *service_order) {
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    size_t remaining_count = request_count - step;
    size_t best_index = 0;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < remaining_count; ++i) {
      uint32_t distance = requests[i] > current_track
                              ? requests[i] - current_track
                              : current_track - requests[i];

      if (distance < best_distance) {
        best_distance = distance;
        best_index = i;
      }
    }

    uint32_t target_track = requests[best_index];

    requests[best_index] = requests[remaining_count - 1u];
    requests[remaining_count - 1u] = target_track;
    total += (uint64_t)best_distance;
    current_track = target_track;
    service_order[step] = target_track;
  }

  return total;
}

/*
 * Serves the requests in shortest-seek-first order, tracking pending requests
 * in a bitset. Writes the service order and returns the total head movement.
 */
uint64_t sstf_bitset(const uint32_t *requests, size_t request_count,
                     uint32_t head, uint32_t *service_order) {
  uint64_t pending_mask = (UINT64_C(1) << request_count) - 1u;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    size_t next_index =
        nearest_bitset_scan(requests, pending_mask, current_track);

    pending_mask &= ~(UINT64_C(1) << next_index);

    uint32_t target_track = requests[next_index];

    total +=
        (uint64_t)(target_track > current_track ? target_track - current_track
                                                : current_track - target_track);
    current_track = target_track;
    service_order[step] = target_track;
  }

  return total;
}

/*
 * Serves the requests in shortest-seek-first order by walking outward from head
 * in a sorted array. Writes the service order and returns the total head
 * movement.
 */
uint64_t sstf_sorted_two_pointer(const uint32_t *sorted_requests,
                                 size_t request_count, uint32_t head,
                                 uint32_t *service_order) {
  size_t right_index = 0;

  while (right_index < request_count && sorted_requests[right_index] < head) {
    ++right_index;
  }

  size_t left_index = right_index;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    uint32_t target_track;

    if (left_index == 0u) {
      target_track = sorted_requests[right_index++];
    } else if (right_index == request_count) {
      target_track = sorted_requests[--left_index];
    } else {
      uint32_t left_distance = current_track - sorted_requests[left_index - 1u];
      uint32_t right_distance = sorted_requests[right_index] - current_track;

      if (left_distance <= right_distance) {
        target_track = sorted_requests[--left_index];
      } else {
        target_track = sorted_requests[right_index++];
      }
    }

    total +=
        (uint64_t)(target_track > current_track ? target_track - current_track
                                                : current_track - target_track);
    current_track = target_track;
    service_order[step] = target_track;
  }

  return total;
}

/*
 * Serves the requests in shortest-seek-first order, breaking distance ties
 * toward the lower track. Returns the total head movement.
 */
uint64_t sstf_tie_low_track(const uint32_t *requests, size_t request_count,
                            uint32_t head) {
  uint8_t visited[MAX_REQUEST_COUNT];

  for (size_t i = 0; i < request_count; ++i) {
    visited[i] = 0;
  }

  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    size_t best_index = request_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < request_count; ++i) {
      if (visited[i] != 0u) {
        continue;
      }

      uint32_t distance = requests[i] > current_track
                              ? requests[i] - current_track
                              : current_track - requests[i];

      if (distance < best_distance ||
          (distance == best_distance && requests[i] < requests[best_index])) {
        best_distance = distance;
        best_index = i;
      }
    }

    visited[best_index] = 1;
    total += (uint64_t)best_distance;
    current_track = requests[best_index];
  }

  return total;
}

/*
 * Serves the requests in shortest-seek-first order, breaking distance ties
 * toward the current direction. Returns the total head movement.
 */
uint64_t sstf_tie_keep_direction(const uint32_t *requests, size_t request_count,
                                 uint32_t head, int initial_direction) {
  uint8_t visited[MAX_REQUEST_COUNT];

  for (size_t i = 0; i < request_count; ++i) {
    visited[i] = 0;
  }

  uint64_t total = 0;
  uint32_t current_track = head;
  int direction = initial_direction;

  for (size_t step = 0; step < request_count; ++step) {
    size_t best_index = request_count;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = 0; i < request_count; ++i) {
      if (visited[i] != 0u) {
        continue;
      }

      uint32_t distance = requests[i] > current_track
                              ? requests[i] - current_track
                              : current_track - requests[i];
      int is_same_direction =
          (direction >= 0 && requests[i] >= current_track) ||
          (direction < 0 && requests[i] <= current_track);

      if (distance < best_distance ||
          (distance == best_distance && is_same_direction)) {
        best_distance = distance;
        best_index = i;
      }
    }

    visited[best_index] = 1;

    if (requests[best_index] != current_track) {
      direction = requests[best_index] > current_track ? 1 : -1;
    }

    total += (uint64_t)best_distance;
    current_track = requests[best_index];
  }

  return total;
}

/*
 * Serves the requests in shortest-seek-first order, but serves any request that
 * has waited max_wait steps first. Returns the total head movement.
 */
uint64_t sstf_bounded_wait(const uint32_t *requests, size_t request_count,
                           uint32_t head, uint32_t max_wait) {
  uint8_t visited[MAX_REQUEST_COUNT];
  uint32_t waited_steps[MAX_REQUEST_COUNT];

  for (size_t i = 0; i < request_count; ++i) {
    visited[i] = 0;
    waited_steps[i] = 0;
  }

  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    size_t next_index = request_count;

    for (size_t i = 0; i < request_count; ++i) {
      if (visited[i] == 0u && waited_steps[i] >= max_wait) {
        next_index = i;
        break;
      }
    }

    if (next_index == request_count) {
      next_index = nearest_linear_branchless(requests, visited, request_count,
                                             current_track);
    }

    visited[next_index] = 1;

    for (size_t i = 0; i < request_count; ++i) {
      if (visited[i] == 0u) {
        ++waited_steps[i];
      }
    }

    total += (uint64_t)(requests[next_index] > current_track
                            ? requests[next_index] - current_track
                            : current_track - requests[next_index]);
    current_track = requests[next_index];
  }

  return total;
}

/*
 * Serves the requests in order, picking the nearest one inside a sliding window
 * of window requests. Reorders requests in place and returns the total head
 * movement.
 */
uint64_t sstf_window_greedy(uint32_t *requests, size_t request_count,
                            uint32_t head, size_t window) {
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t step = 0; step < request_count; ++step) {
    size_t window_end = step + window;

    if (window_end > request_count) {
      window_end = request_count;
    }

    size_t best_index = step;
    uint32_t best_distance = UINT32_MAX;

    for (size_t i = step; i < window_end; ++i) {
      uint32_t distance = requests[i] > current_track
                              ? requests[i] - current_track
                              : current_track - requests[i];

      if (distance < best_distance) {
        best_distance = distance;
        best_index = i;
      }
    }

    uint32_t target_track = requests[best_index];

    requests[best_index] = requests[step];
    requests[step] = target_track;
    total += (uint64_t)best_distance;
    current_track = target_track;
  }

  return total;
}

/*
 * Runs every shortest-seek-first variant on generated requests and returns an
 * exit code from the results.
 */
int main(int argc, char **argv) {
  const size_t request_count = REQUEST_COUNT;
  uint32_t requests[REQUEST_COUNT];
  uint32_t swap_compact_requests[REQUEST_COUNT];
  uint32_t window_greedy_requests[REQUEST_COUNT];
  uint32_t sorted_requests[REQUEST_COUNT];
  uint32_t service_order[REQUEST_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < request_count; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    uint32_t track = (seed >> 16) % TRACK_RANGE;

    requests[i] = track;
    swap_compact_requests[i] = track;
    window_greedy_requests[i] = track;
    sorted_requests[i] = track;
  }

  for (size_t i = 1u; i < request_count; ++i) {
    uint32_t key = sorted_requests[i];
    size_t insert_index = i;

    while (insert_index > 0u && sorted_requests[insert_index - 1u] > key) {
      sorted_requests[insert_index] = sorted_requests[insert_index - 1u];
      --insert_index;
    }

    sorted_requests[insert_index] = key;
  }

  uint32_t head = 50u + ((uint32_t)argc & 0x1fu);

  uint64_t visited_array_total =
      sstf_visited_array(requests, request_count, head, service_order);
  uint64_t swap_compact_total = sstf_swap_compact(
      swap_compact_requests, request_count, head, service_order);
  uint64_t bitset_total =
      sstf_bitset(requests, request_count, head, service_order);
  uint64_t sorted_two_pointer_total = sstf_sorted_two_pointer(
      sorted_requests, request_count, head, service_order);
  uint64_t tie_low_track_total =
      sstf_tie_low_track(requests, request_count, head);
  uint64_t tie_keep_direction_total = sstf_tie_keep_direction(
      requests, request_count, head, (argc & 0x1) ? 1 : -1);
  uint64_t bounded_wait_total =
      sstf_bounded_wait(requests, request_count, head, MAX_WAIT_STEPS);
  uint64_t window_greedy_total = sstf_window_greedy(
      window_greedy_requests, request_count, head, SCAN_WINDOW_SIZE);

  uint64_t accumulated_value = visited_array_total + swap_compact_total +
                               bitset_total + sorted_two_pointer_total +
                               tie_low_track_total + tie_keep_direction_total +
                               bounded_wait_total + window_greedy_total;

  return (int)(accumulated_value & 0x7fu) + (argv[0][0] == 0);
}
