// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define TRACK_COUNT 32u
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define MAX_CYLINDER 199u

/*
 * Sorts the tracks in place with insertion sort.
 */
void sort_tracks_insertion(uint32_t *tracks, size_t track_count) {
  for (size_t i = 1u; i < track_count; ++i) {
    uint32_t key = tracks[i];
    size_t insert_index = i;

    while (insert_index > 0u && tracks[insert_index - 1u] > key) {
      tracks[insert_index] = tracks[insert_index - 1u];
      --insert_index;
    }

    tracks[insert_index] = key;
  }
}

/*
 * Sorts the tracks in place with Shell sort, halving the gap each pass.
 */
void sort_tracks_shell(uint32_t *tracks, size_t track_count) {
  for (size_t gap = track_count >> 1u; gap > 0u; gap >>= 1u) {
    for (size_t i = gap; i < track_count; ++i) {
      uint32_t key = tracks[i];
      size_t insert_index = i;

      while (insert_index >= gap && tracks[insert_index - gap] > key) {
        tracks[insert_index] = tracks[insert_index - gap];
        insert_index -= gap;
      }

      tracks[insert_index] = key;
    }
  }
}

/*
 * Returns the index of the first sorted track that is at or after head, using a
 * linear scan. Returns track_count when every track is before head.
 */
size_t lower_bound_linear(const uint32_t *sorted_tracks, size_t track_count,
                          uint32_t head) {
  for (size_t i = 0; i < track_count; ++i) {
    if (sorted_tracks[i] >= head) {
      return i;
    }
  }

  return track_count;
}

/*
 * Returns the index of the first sorted track that is at or after head, using
 * binary search. Returns track_count when every track is before head.
 */
size_t lower_bound_binary(const uint32_t *sorted_tracks, size_t track_count,
                          uint32_t head) {
  size_t lower_index = 0;
  size_t upper_index = track_count;

  while (lower_index < upper_index) {
    size_t middle_index = lower_index + ((upper_index - lower_index) >> 1u);

    if (sorted_tracks[middle_index] < head) {
      lower_index = middle_index + 1u;
    } else {
      upper_index = middle_index;
    }
  }

  return lower_index;
}

/*
 * Returns the total head movement to serve the tracks in service_order, using a
 * branch for the distance.
 */
uint64_t seek_total_branch(uint32_t head, const uint32_t *service_order,
                           size_t track_count) {
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = 0; i < track_count; ++i) {
    uint32_t next_track = service_order[i];

    total +=
        (uint64_t)(next_track > current_track ? next_track - current_track
                                              : current_track - next_track);
    current_track = next_track;
  }

  return total;
}

/*
 * Returns the total head movement to serve the tracks in service_order,
 * computing the distance without a branch.
 */
uint64_t seek_total_branchless(uint32_t head, const uint32_t *service_order,
                               size_t track_count) {
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = 0; i < track_count; ++i) {
    int64_t signed_distance =
        (int64_t)service_order[i] - (int64_t)current_track;
    uint64_t sign_mask = (uint64_t)0 - (uint64_t)(signed_distance < 0);

    total += ((uint64_t)signed_distance ^ sign_mask) - sign_mask;
    current_track = service_order[i];
  }

  return total;
}

/*
 * Serves the tracks upward from head to the end, then jumps to max_cylinder and
 * serves the rest downward. Writes the service order and returns the total head
 * movement.
 */
uint64_t scan_up_then_down(const uint32_t *sorted_tracks, size_t track_count,
                           uint32_t head, uint32_t max_cylinder,
                           uint32_t *service_order) {
  size_t split_index = lower_bound_binary(sorted_tracks, track_count, head);
  size_t output_index = 0;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = split_index; i < track_count; ++i) {
    total += (uint64_t)(sorted_tracks[i] - current_track);
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  if (split_index > 0u) {
    total += (uint64_t)(max_cylinder - current_track);
    current_track = max_cylinder;

    size_t i = split_index;

    while (i > 0u) {
      --i;
      total += (uint64_t)(current_track - sorted_tracks[i]);
      current_track = sorted_tracks[i];
      service_order[output_index++] = current_track;
    }
  }

  return total;
}

/*
 * Serves the tracks downward from head to track 0, then jumps to track 0 and
 * serves the rest upward. Writes the service order and returns the total head
 * movement.
 */
uint64_t scan_down_then_up(const uint32_t *sorted_tracks, size_t track_count,
                           uint32_t head, uint32_t *service_order) {
  size_t split_index = lower_bound_linear(sorted_tracks, track_count, head);
  size_t output_index = 0;
  uint64_t total = 0;
  uint32_t current_track = head;
  size_t i = split_index;

  while (i > 0u) {
    --i;
    total += (uint64_t)(current_track - sorted_tracks[i]);
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  if (split_index < track_count) {
    total += (uint64_t)current_track;
    current_track = 0;

    for (size_t j = split_index; j < track_count; ++j) {
      total += (uint64_t)(sorted_tracks[j] - current_track);
      current_track = sorted_tracks[j];
      service_order[output_index++] = current_track;
    }
  }

  return total;
}

/*
 * Serves the tracks upward from head to the end, returns to track 0 with a
 * full-stroke jump, then serves the rest. Writes the service order and returns
 * the total head movement.
 */
uint64_t cscan_up_wrap(const uint32_t *sorted_tracks, size_t track_count,
                       uint32_t head, uint32_t max_cylinder,
                       uint32_t *service_order) {
  size_t split_index = lower_bound_binary(sorted_tracks, track_count, head);
  size_t output_index = 0;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = split_index; i < track_count; ++i) {
    total += (uint64_t)(sorted_tracks[i] - current_track);
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  if (split_index > 0u) {
    total += (uint64_t)(max_cylinder - current_track) + (uint64_t)max_cylinder;
    current_track = 0;

    for (size_t i = 0; i < split_index; ++i) {
      total += (uint64_t)(sorted_tracks[i] - current_track);
      current_track = sorted_tracks[i];
      service_order[output_index++] = current_track;
    }
  }

  return total;
}

/*
 * Serves the tracks upward from head to the end, then jumps to track 0 without
 * counting the return jump. Writes the service order and returns the total head
 * movement.
 */
uint64_t cscan_up_no_wrap_cost(const uint32_t *sorted_tracks,
                               size_t track_count, uint32_t head,
                               uint32_t max_cylinder, uint32_t *service_order) {
  size_t split_index = lower_bound_binary(sorted_tracks, track_count, head);
  size_t output_index = 0;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = split_index; i < track_count; ++i) {
    total += (uint64_t)(sorted_tracks[i] - current_track);
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  if (split_index > 0u) {
    total += (uint64_t)(max_cylinder - current_track);
    current_track = 0;

    for (size_t i = 0; i < split_index; ++i) {
      total += (uint64_t)(sorted_tracks[i] - current_track);
      current_track = sorted_tracks[i];
      service_order[output_index++] = current_track;
    }
  }

  return total;
}

/*
 * Serves the tracks upward from head to the end, then downward to the lowest
 * remaining track. Writes the service order and returns the total head
 * movement.
 */
uint64_t look_up_then_down(const uint32_t *sorted_tracks, size_t track_count,
                           uint32_t head, uint32_t *service_order) {
  size_t split_index = lower_bound_binary(sorted_tracks, track_count, head);
  size_t output_index = 0;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = split_index; i < track_count; ++i) {
    total += (uint64_t)(sorted_tracks[i] - current_track);
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  size_t i = split_index;

  while (i > 0u) {
    --i;

    uint32_t distance = current_track > sorted_tracks[i]
                            ? current_track - sorted_tracks[i]
                            : sorted_tracks[i] - current_track;

    total += (uint64_t)distance;
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  return total;
}

/*
 * Serves the tracks upward from head to the end, then jumps to the lowest track
 * and serves the rest upward. Writes the service order and returns the total
 * head movement.
 */
uint64_t clook_up_wrap(const uint32_t *sorted_tracks, size_t track_count,
                       uint32_t head, uint32_t *service_order) {
  size_t split_index = lower_bound_binary(sorted_tracks, track_count, head);
  size_t output_index = 0;
  uint64_t total = 0;
  uint32_t current_track = head;

  for (size_t i = split_index; i < track_count; ++i) {
    total += (uint64_t)(sorted_tracks[i] - current_track);
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  for (size_t i = 0; i < split_index; ++i) {
    uint32_t distance = current_track > sorted_tracks[i]
                            ? current_track - sorted_tracks[i]
                            : sorted_tracks[i] - current_track;

    total += (uint64_t)distance;
    current_track = sorted_tracks[i];
    service_order[output_index++] = current_track;
  }

  return total;
}

/*
 * Returns the SCAN head movement from head in closed form, without writing a
 * service order. Returns 0 when there are no tracks.
 */
uint64_t scan_seek_closed_form(const uint32_t *sorted_tracks,
                               size_t track_count, uint32_t head,
                               uint32_t max_cylinder) {
  if (track_count == 0u) {
    return 0;
  }

  if (sorted_tracks[0] >= head) {
    return (uint64_t)(sorted_tracks[track_count - 1u] - head);
  }

  return (uint64_t)(max_cylinder - head) +
         (uint64_t)(max_cylinder - sorted_tracks[0]);
}

/*
 * Runs every disk scheduling variant on generated tracks and returns an exit
 * code from the results.
 */
int main(int argc, char **argv) {
  uint32_t insertion_tracks[TRACK_COUNT];
  uint32_t shell_tracks[TRACK_COUNT];
  uint32_t service_order[TRACK_COUNT];
  const uint32_t max_cylinder = MAX_CYLINDER;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TRACK_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    uint32_t track = (seed >> 16) % (max_cylinder + 1u);

    insertion_tracks[i] = track;
    shell_tracks[i] = track;
  }

  uint32_t head = 53u + ((uint32_t)argc & 0x1fu);

  sort_tracks_insertion(insertion_tracks, TRACK_COUNT);
  sort_tracks_shell(shell_tracks, TRACK_COUNT);

  uint64_t scan_up_total = scan_up_then_down(insertion_tracks, TRACK_COUNT,
                                             head, max_cylinder, service_order);
  uint64_t branch_seek_total =
      seek_total_branch(head, service_order, TRACK_COUNT);
  uint64_t scan_down_total =
      scan_down_then_up(shell_tracks, TRACK_COUNT, head, service_order);
  uint64_t branchless_seek_total =
      seek_total_branchless(head, service_order, TRACK_COUNT);
  uint64_t cscan_wrap_total = cscan_up_wrap(insertion_tracks, TRACK_COUNT, head,
                                            max_cylinder, service_order);
  uint64_t cscan_no_wrap_total = cscan_up_no_wrap_cost(
      insertion_tracks, TRACK_COUNT, head, max_cylinder, service_order);
  uint64_t look_total =
      look_up_then_down(insertion_tracks, TRACK_COUNT, head, service_order);
  uint64_t clook_total =
      clook_up_wrap(insertion_tracks, TRACK_COUNT, head, service_order);
  uint64_t scan_closed_form_total =
      scan_seek_closed_form(insertion_tracks, TRACK_COUNT, head, max_cylinder);

  uint64_t accumulated_value =
      scan_up_total + branch_seek_total + scan_down_total +
      branchless_seek_total + cscan_wrap_total + cscan_no_wrap_total +
      look_total + clook_total + scan_closed_form_total;

  return (int)(accumulated_value & 0x7fu) + (argv[0][0] == 0);
}
