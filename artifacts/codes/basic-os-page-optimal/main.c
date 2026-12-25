// @esw loop signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define REFERENCE_STREAM_COUNT 64u
#define FRAME_CAPACITY 8u
#define PAGE_COUNT 16u
#define SIMULATED_FRAME_COUNT 6u
#define WINDOW_START_POSITION 3u
#define WINDOW_SIZE 12u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define PAGE_INDEX_MASK 0x3fu
#define PAGE_MASK 0xfu
#define EXIT_CODE_MASK 0x7fu

struct OptStats {
  uint32_t faults;
  uint32_t hits;
  uint32_t evictions;
};

/*
 * Returns the index of the page in the frames, found with a linear scan, or
 * frame_count if absent.
 */
size_t frame_find_linear(const uint32_t *frames, size_t frame_count,
                         uint32_t page) {
  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    if (frames[frame_index] == page) {
      return frame_index;
    }
  }

  return frame_count;
}

/*
 * Returns the index of the page in the frames, found with a pointer walk, or
 * frame_count if absent.
 */
size_t frame_find_pointer(const uint32_t *frames, size_t frame_count,
                          uint32_t page) {
  const uint32_t *end_pointer = frames + frame_count;

  for (const uint32_t *frame_pointer = frames; frame_pointer != end_pointer;
       ++frame_pointer) {
    if (*frame_pointer == page) {
      return (size_t)(frame_pointer - frames);
    }
  }

  return frame_count;
}

/*
 * Returns the index of the page in the frames, found with a branchless scan, or
 * frame_count if absent.
 */
size_t frame_find_branchless(const uint32_t *frames, size_t frame_count,
                             uint32_t page) {
  size_t found_index = frame_count;

  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    size_t match = (size_t)(frames[frame_index] == page);
    size_t selection_mask = (size_t)0 - match;

    found_index =
        (found_index & ~selection_mask) | (frame_index & selection_mask);
  }

  return found_index;
}

/*
 * Returns the position of the next reference to the page after
 * current_position, or stream_count if none.
 */
size_t next_use_scan_forward(const uint32_t *reference_stream,
                             size_t stream_count, size_t current_position,
                             uint32_t page) {
  for (size_t position = current_position + 1u; position < stream_count;
       ++position) {
    if (reference_stream[position] == page) {
      return position;
    }
  }

  return stream_count;
}

/*
 * Returns the position of the next reference to the page within a fixed window,
 * or stream_count if none.
 */
size_t next_use_scan_window(const uint32_t *reference_stream,
                            size_t stream_count, size_t current_position,
                            size_t window_size, uint32_t page) {
  size_t window_end = current_position + 1u + window_size;

  if (window_end > stream_count) {
    window_end = stream_count;
  }

  for (size_t position = current_position + 1u; position < window_end;
       ++position) {
    if (reference_stream[position] == page) {
      return position;
    }
  }

  return stream_count;
}

/*
 * Fills next_use with the position of each reference's next use, scanning the
 * stream in reverse.
 */
void build_next_use_reverse(const uint32_t *reference_stream,
                            size_t stream_count, size_t page_count,
                            size_t *last_seen, size_t *next_use) {
  for (size_t page = 0; page < page_count; ++page) {
    last_seen[page] = stream_count;
  }

  size_t position = stream_count;

  while (position > 0u) {
    --position;

    uint32_t page = reference_stream[position];

    next_use[position] = last_seen[page];
    last_seen[page] = position;
  }
}

/*
 * Returns the frame index whose page is needed farthest in the future, or the
 * first frame that is never used again.
 */
size_t select_victim_scan(const uint32_t *frames, size_t frame_count,
                          const uint32_t *reference_stream, size_t stream_count,
                          size_t current_position) {
  size_t victim_frame = 0;
  size_t farthest_use = 0;

  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    size_t next_use_index = next_use_scan_forward(
        reference_stream, stream_count, current_position, frames[frame_index]);

    if (next_use_index == stream_count) {
      return frame_index;
    }

    if (next_use_index > farthest_use) {
      farthest_use = next_use_index;
      victim_frame = frame_index;
    }
  }

  return victim_frame;
}

/*
 * Returns the frame index with the farthest next use from a table, or the first
 * frame never used again.
 */
size_t select_victim_table(const size_t *frame_next_use, size_t frame_count,
                           size_t stream_count) {
  size_t victim_frame = 0;
  size_t farthest_use = frame_next_use[0];

  if (farthest_use == stream_count) {
    return 0;
  }

  for (size_t frame_index = 1u; frame_index < frame_count; ++frame_index) {
    if (frame_next_use[frame_index] == stream_count) {
      return frame_index;
    }

    if (frame_next_use[frame_index] > farthest_use) {
      farthest_use = frame_next_use[frame_index];
      victim_frame = frame_index;
    }
  }

  return victim_frame;
}

/*
 * Returns the frame index with the farthest next use, chosen with a branchless
 * update.
 */
size_t select_victim_branchless(const size_t *frame_next_use,
                                size_t frame_count) {
  size_t victim_frame = 0;
  size_t farthest_use = frame_next_use[0];

  for (size_t frame_index = 1u; frame_index < frame_count; ++frame_index) {
    size_t is_farther = (size_t)(frame_next_use[frame_index] > farthest_use);
    size_t selection_mask = (size_t)0 - is_farther;

    farthest_use = (farthest_use & ~selection_mask) |
                   (frame_next_use[frame_index] & selection_mask);
    victim_frame =
        (victim_frame & ~selection_mask) | (frame_index & selection_mask);
  }

  return victim_frame;
}

/*
 * Simulates OPT by scanning the future for each eviction and returns the hit,
 * fault and eviction counts.
 */
struct OptStats opt_simulate_online(const uint32_t *reference_stream,
                                    size_t stream_count, size_t frame_count,
                                    uint32_t *frames) {
  struct OptStats stats = {0, 0, 0};
  size_t used_count = 0;

  for (size_t position = 0; position < stream_count; ++position) {
    uint32_t page = reference_stream[position];

    if (frame_find_linear(frames, used_count, page) < used_count) {
      ++stats.hits;
      continue;
    }

    ++stats.faults;

    if (used_count < frame_count) {
      frames[used_count++] = page;
    } else {
      size_t victim_frame = select_victim_scan(
          frames, frame_count, reference_stream, stream_count, position);

      frames[victim_frame] = page;
      ++stats.evictions;
    }
  }

  return stats;
}

/*
 * Simulates OPT with a precomputed next-use table and returns the hit, fault
 * and eviction counts.
 */
struct OptStats
opt_simulate_precomputed(const uint32_t *reference_stream, size_t stream_count,
                         size_t frame_count, const size_t *next_use,
                         uint32_t *frames, size_t *frame_next_use) {
  struct OptStats stats = {0, 0, 0};
  size_t used_count = 0;

  for (size_t position = 0; position < stream_count; ++position) {
    uint32_t page = reference_stream[position];
    size_t hit_index = frame_find_pointer(frames, used_count, page);

    if (hit_index < used_count) {
      frame_next_use[hit_index] = next_use[position];
      ++stats.hits;
      continue;
    }

    ++stats.faults;

    if (used_count < frame_count) {
      frames[used_count] = page;
      frame_next_use[used_count] = next_use[position];
      ++used_count;
    } else {
      size_t victim_frame =
          select_victim_table(frame_next_use, frame_count, stream_count);

      frames[victim_frame] = page;
      frame_next_use[victim_frame] = next_use[position];
      ++stats.evictions;
    }
  }

  return stats;
}

/*
 * Simulates OPT with a 64-bit residency bitset and returns the hit, fault and
 * eviction counts.
 */
struct OptStats opt_simulate_bitset(const uint32_t *reference_stream,
                                    size_t stream_count, size_t frame_count,
                                    const size_t *next_use, uint32_t *frames,
                                    size_t *frame_next_use) {
  struct OptStats stats = {0, 0, 0};
  uint64_t resident_page_bits = 0;
  size_t used_count = 0;

  for (size_t position = 0; position < stream_count; ++position) {
    uint32_t page = reference_stream[position];
    uint64_t page_bit = UINT64_C(1) << (page & PAGE_INDEX_MASK);

    if ((resident_page_bits & page_bit) != 0u) {
      size_t hit_index = frame_find_branchless(frames, used_count, page);

      frame_next_use[hit_index] = next_use[position];
      ++stats.hits;
      continue;
    }

    ++stats.faults;

    if (used_count < frame_count) {
      frames[used_count] = page;
      frame_next_use[used_count] = next_use[position];
      ++used_count;
    } else {
      size_t victim_frame =
          select_victim_branchless(frame_next_use, frame_count);

      resident_page_bits &=
          ~(UINT64_C(1) << (frames[victim_frame] & PAGE_INDEX_MASK));
      frames[victim_frame] = page;
      frame_next_use[victim_frame] = next_use[position];
      ++stats.evictions;
    }

    resident_page_bits |= page_bit;
  }

  return stats;
}

/*
 * Runs every OPT variant on the same generated reference stream.
 * Returns an exit code derived from the combined counts.
 */
int main(int argc, char **argv) {
  uint32_t reference_stream[REFERENCE_STREAM_COUNT];
  uint32_t frames[FRAME_CAPACITY];
  size_t last_seen[PAGE_COUNT];
  size_t next_use[REFERENCE_STREAM_COUNT];
  size_t frame_next_use[FRAME_CAPACITY];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < REFERENCE_STREAM_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    reference_stream[i] = ((seed >> 16) + (uint32_t)i) & PAGE_MASK;
  }

  build_next_use_reverse(reference_stream, REFERENCE_STREAM_COUNT, PAGE_COUNT,
                         last_seen, next_use);

  struct OptStats online_stats = opt_simulate_online(
      reference_stream, REFERENCE_STREAM_COUNT, SIMULATED_FRAME_COUNT, frames);
  struct OptStats precomputed_stats = opt_simulate_precomputed(
      reference_stream, REFERENCE_STREAM_COUNT, SIMULATED_FRAME_COUNT, next_use,
      frames, frame_next_use);
  struct OptStats bitset_stats = opt_simulate_bitset(
      reference_stream, REFERENCE_STREAM_COUNT, SIMULATED_FRAME_COUNT, next_use,
      frames, frame_next_use);
  size_t window_next_use = next_use_scan_window(
      reference_stream, REFERENCE_STREAM_COUNT, WINDOW_START_POSITION,
      WINDOW_SIZE, reference_stream[WINDOW_START_POSITION]);

  uint32_t combined_result = online_stats.faults + online_stats.hits * 3u +
                             online_stats.evictions * 5u;

  combined_result += precomputed_stats.faults + precomputed_stats.hits * 7u +
                     precomputed_stats.evictions * 11u;
  combined_result += bitset_stats.faults + bitset_stats.hits * 13u +
                     bitset_stats.evictions * 17u;
  combined_result += (uint32_t)window_next_use;

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
