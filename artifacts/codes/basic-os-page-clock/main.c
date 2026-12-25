// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define CLOCK_EMPTY_PAGE 0xffffffffu
#define CLOCK_FRAME_CAPACITY 8u
#define CLOCK_STREAM_COUNT 48u
#define PAGE_NUMBER_COUNT 12u
#define MAX_REFERENCE_COUNTER 3u
#define INITIAL_REFERENCE_COUNTER 2u
#define UNSET_SCORE 4u
#define ENHANCED_CLOCK_PASS_COUNT 2
#define EXIT_CODE_MASK 0x7fu

struct ClockFrame {
  uint32_t page;
  uint8_t is_referenced;
  uint8_t is_dirty;
};

/*
 * Simulates CLOCK replacement with a modulo hand wrap and returns the number of
 * page faults.
 */
uint32_t clock_basic_sweep(const uint32_t *page_stream, size_t stream_count,
                           size_t frame_count) {
  uint32_t pages[CLOCK_FRAME_CAPACITY];
  uint8_t reference_flags[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    pages[i] = CLOCK_EMPTY_PAGE;
    reference_flags[i] = 0u;
  }

  size_t hand = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    size_t hit_frame = frame_count;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (pages[frame_index] == page_stream[i]) {
        hit_frame = frame_index;
        break;
      }
    }

    if (hit_frame < frame_count) {
      reference_flags[hit_frame] = 1u;
    } else {
      while (reference_flags[hand] != 0u) {
        reference_flags[hand] = 0u;
        hand = (hand + 1u) % frame_count;
      }

      pages[hand] = page_stream[i];
      reference_flags[hand] = 1u;
      hand = (hand + 1u) % frame_count;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates CLOCK replacement with a power-of-two mask hand wrap and returns
 * the number of page faults.
 */
uint32_t clock_mask_power_of_two(const uint32_t *page_stream,
                                 size_t stream_count) {
  uint32_t pages[CLOCK_FRAME_CAPACITY];
  uint8_t reference_flags[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < CLOCK_FRAME_CAPACITY; ++i) {
    pages[i] = CLOCK_EMPTY_PAGE;
    reference_flags[i] = 0u;
  }

  uint32_t hand = 0u;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (size_t frame_index = 0; frame_index < CLOCK_FRAME_CAPACITY;
         ++frame_index) {
      if (pages[frame_index] == page_stream[i]) {
        reference_flags[frame_index] = 1u;
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      while (reference_flags[hand] != 0u) {
        reference_flags[hand] = 0u;
        hand = (hand + 1u) & (CLOCK_FRAME_CAPACITY - 1u);
      }

      pages[hand] = page_stream[i];
      reference_flags[hand] = 1u;
      hand = (hand + 1u) & (CLOCK_FRAME_CAPACITY - 1u);
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates CLOCK replacement with a compare-and-reset hand wrap and returns
 * the number of page faults.
 */
uint32_t clock_branch_wrap(const uint32_t *page_stream, size_t stream_count,
                           size_t frame_count) {
  uint32_t pages[CLOCK_FRAME_CAPACITY];
  uint8_t reference_flags[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    pages[i] = CLOCK_EMPTY_PAGE;
    reference_flags[i] = 0u;
  }

  size_t hand = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (pages[frame_index] == page_stream[i]) {
        reference_flags[frame_index] = 1u;
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      while (reference_flags[hand] != 0u) {
        reference_flags[hand] = 0u;
        hand = (hand + 1u == frame_count) ? 0u : hand + 1u;
      }

      pages[hand] = page_stream[i];
      reference_flags[hand] = 1u;
      hand = (hand + 1u == frame_count) ? 0u : hand + 1u;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates CLOCK replacement with a two-bit reference counter per frame and
 * returns the number of page faults.
 */
uint32_t clock_two_bit_reference(const uint32_t *page_stream,
                                 size_t stream_count, size_t frame_count) {
  uint32_t pages[CLOCK_FRAME_CAPACITY];
  uint8_t reference_counters[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    pages[i] = CLOCK_EMPTY_PAGE;
    reference_counters[i] = 0u;
  }

  size_t hand = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (pages[frame_index] == page_stream[i]) {
        uint8_t current_counter = reference_counters[frame_index];

        reference_counters[frame_index] =
            current_counter < MAX_REFERENCE_COUNTER
                ? (uint8_t)(current_counter + 1u)
                : MAX_REFERENCE_COUNTER;
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      while (reference_counters[hand] != 0u) {
        reference_counters[hand] = (uint8_t)(reference_counters[hand] - 1u);
        hand = (hand + 1u) % frame_count;
      }

      pages[hand] = page_stream[i];
      reference_counters[hand] = INITIAL_REFERENCE_COUNTER;
      hand = (hand + 1u) % frame_count;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates CLOCK replacement that prefers unreferenced clean frames over dirty
 * ones and returns the number of page faults.
 */
uint32_t clock_enhanced_reference_dirty_two_pass(const uint32_t *page_stream,
                                                 const uint8_t *write_flags,
                                                 size_t stream_count,
                                                 size_t frame_count) {
  struct ClockFrame frames[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i].page = CLOCK_EMPTY_PAGE;
    frames[i].is_referenced = 0u;
    frames[i].is_dirty = 0u;
  }

  size_t hand = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frames[frame_index].page == page_stream[i]) {
        frames[frame_index].is_referenced = 1u;
        frames[frame_index].is_dirty |= write_flags[i];
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      size_t victim_frame = frame_count;

      for (int pass_number = 0; pass_number < ENHANCED_CLOCK_PASS_COUNT &&
                                victim_frame == frame_count;
           ++pass_number) {
        for (size_t step = 0; step < frame_count; ++step) {
          size_t frame_index = (hand + step) % frame_count;

          if (frames[frame_index].is_referenced == 0u &&
              frames[frame_index].is_dirty == 0u) {
            victim_frame = frame_index;
            break;
          }
        }

        if (victim_frame != frame_count) {
          break;
        }

        for (size_t step = 0; step < frame_count; ++step) {
          size_t frame_index = (hand + step) % frame_count;

          if (frames[frame_index].is_referenced == 0u &&
              frames[frame_index].is_dirty != 0u) {
            victim_frame = frame_index;
            break;
          }

          frames[frame_index].is_referenced = 0u;
        }
      }

      if (victim_frame == frame_count) {
        victim_frame = hand;
      }

      frames[victim_frame].page = page_stream[i];
      frames[victim_frame].is_referenced = 1u;
      frames[victim_frame].is_dirty = write_flags[i];
      hand = (victim_frame + 1u) % frame_count;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Returns the frame index with the lowest reference and dirty score, scanning
 * from the hand.
 */
uint32_t clock_enhanced_score_min(const struct ClockFrame *frames,
                                  size_t frame_count, size_t hand) {
  size_t best_index = hand;
  uint32_t best_score = UNSET_SCORE;

  for (size_t step = 0; step < frame_count; ++step) {
    size_t frame_index = (hand + step) % frame_count;
    const struct ClockFrame *frame = &frames[frame_index];
    uint32_t candidate_score =
        ((uint32_t)frame->is_referenced << 1) | frame->is_dirty;

    if (candidate_score < best_score) {
      best_score = candidate_score;
      best_index = frame_index;
    }
  }

  return (uint32_t)best_index;
}

/*
 * Simulates CLOCK-Pro style replacement that clears hot bits before reference
 * bits and returns the number of page faults.
 */
uint32_t clock_pro_cold_hot_split(const uint32_t *page_stream,
                                  size_t stream_count, size_t frame_count) {
  uint32_t pages[CLOCK_FRAME_CAPACITY];
  uint8_t reference_flags[CLOCK_FRAME_CAPACITY];
  uint8_t hot_flags[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    pages[i] = CLOCK_EMPTY_PAGE;
    reference_flags[i] = 0u;
    hot_flags[i] = 0u;
  }

  size_t hand = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (pages[frame_index] == page_stream[i]) {
        hot_flags[frame_index] |= reference_flags[frame_index];
        reference_flags[frame_index] = 1u;
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      while (hot_flags[hand] != 0u || reference_flags[hand] != 0u) {
        if (hot_flags[hand] != 0u) {
          hot_flags[hand] = 0u;
        } else {
          reference_flags[hand] = 0u;
        }

        hand = (hand + 1u) % frame_count;
      }

      pages[hand] = page_stream[i];
      reference_flags[hand] = 1u;
      hand = (hand + 1u) % frame_count;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates CLOCK replacement with reference bits packed into one word and
 * returns the number of page faults.
 */
uint32_t clock_bitset_reference_words(const uint32_t *page_stream,
                                      size_t stream_count) {
  uint32_t pages[CLOCK_FRAME_CAPACITY];
  uint32_t reference_bits = 0u;

  for (size_t i = 0; i < CLOCK_FRAME_CAPACITY; ++i) {
    pages[i] = CLOCK_EMPTY_PAGE;
  }

  uint32_t hand = 0u;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (uint32_t frame_index = 0; frame_index < CLOCK_FRAME_CAPACITY;
         ++frame_index) {
      if (pages[frame_index] == page_stream[i]) {
        reference_bits |= (1u << frame_index);
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      while ((reference_bits & (1u << hand)) != 0u) {
        reference_bits &= ~(1u << hand);
        hand = (hand + 1u) & (CLOCK_FRAME_CAPACITY - 1u);
      }

      pages[hand] = page_stream[i];
      reference_bits |= (1u << hand);
      hand = (hand + 1u) & (CLOCK_FRAME_CAPACITY - 1u);
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Replaces a page in the separate page and reference arrays and returns the
 * frame index used.
 */
uint32_t clock_soa_sweep(uint32_t *pages, uint8_t *reference_flags,
                         size_t frame_count, size_t *hand, uint32_t page) {
  size_t current_hand = *hand;

  while (reference_flags[current_hand] != 0u) {
    reference_flags[current_hand] = 0u;
    current_hand = (current_hand + 1u) % frame_count;
  }

  pages[current_hand] = page;
  reference_flags[current_hand] = 1u;
  *hand = (current_hand + 1u) % frame_count;

  return (uint32_t)current_hand;
}

/*
 * Replaces a page in the array of frame structs and returns the frame index
 * used.
 */
uint32_t clock_aos_sweep(struct ClockFrame *frames, size_t frame_count,
                         size_t *hand, uint32_t page) {
  size_t current_hand = *hand;

  while (frames[current_hand].is_referenced != 0u) {
    frames[current_hand].is_referenced = 0u;
    current_hand = (current_hand + 1u) % frame_count;
  }

  frames[current_hand].page = page;
  frames[current_hand].is_referenced = 1u;
  *hand = (current_hand + 1u) % frame_count;

  return (uint32_t)current_hand;
}

/*
 * Clears reference flags in a window without branches and returns how many
 * flags were cleared.
 */
uint32_t clock_branchless_clear(uint8_t *reference_flags, size_t frame_count,
                                size_t hand, uint32_t window) {
  uint32_t cleared_count = 0u;

  for (size_t step = 0; step < frame_count; ++step) {
    size_t frame_index = (hand + step) % frame_count;
    uint32_t is_in_window = (uint32_t)(step < window);
    uint8_t was_referenced = reference_flags[frame_index];

    reference_flags[frame_index] =
        (uint8_t)(was_referenced & (uint8_t)(is_in_window ^ 1u));
    cleared_count += (uint32_t)(was_referenced & is_in_window);
  }

  return cleared_count;
}

/*
 * Simulates CLOCK replacement and counts the dirty pages written back to disk
 * on eviction.
 */
uint32_t clock_dirty_writeback_count(const uint32_t *page_stream,
                                     const uint8_t *write_flags,
                                     size_t stream_count, size_t frame_count) {
  struct ClockFrame frames[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i].page = CLOCK_EMPTY_PAGE;
    frames[i].is_referenced = 0u;
    frames[i].is_dirty = 0u;
  }

  size_t hand = 0;
  uint32_t writeback_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0u;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frames[frame_index].page == page_stream[i]) {
        frames[frame_index].is_referenced = 1u;
        frames[frame_index].is_dirty |= write_flags[i];
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      while (frames[hand].is_referenced != 0u) {
        frames[hand].is_referenced = 0u;
        hand = (hand + 1u) % frame_count;
      }

      writeback_count += frames[hand].is_dirty;
      frames[hand].page = page_stream[i];
      frames[hand].is_referenced = 1u;
      frames[hand].is_dirty = write_flags[i];
      hand = (hand + 1u) % frame_count;
    }
  }

  return writeback_count;
}

/*
 * Runs every CLOCK variant on the same generated input.
 * Returns an exit code derived from the fault and writeback counts.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t page_stream[CLOCK_STREAM_COUNT];
  uint8_t write_flags[CLOCK_STREAM_COUNT];
  uint32_t soa_pages[CLOCK_FRAME_CAPACITY];
  uint8_t soa_reference_flags[CLOCK_FRAME_CAPACITY];
  struct ClockFrame aos_frames[CLOCK_FRAME_CAPACITY];

  for (size_t i = 0; i < CLOCK_STREAM_COUNT; ++i) {
    page_stream[i] =
        (seed + (uint32_t)(i * 5u + (i >> 2) * 3u)) % PAGE_NUMBER_COUNT;
    write_flags[i] = (uint8_t)(((i + seed) % 4u) == 0u);
  }

  for (size_t i = 0; i < CLOCK_FRAME_CAPACITY; ++i) {
    soa_pages[i] = (seed + (uint32_t)i) % PAGE_NUMBER_COUNT;
    soa_reference_flags[i] = (uint8_t)((i + seed) & 0x1u);
    aos_frames[i].page = soa_pages[i];
    aos_frames[i].is_referenced = soa_reference_flags[i];
    aos_frames[i].is_dirty = (uint8_t)(((i + seed) % 3u) == 0u);
  }

  soa_reference_flags[CLOCK_FRAME_CAPACITY - 1u] = 0u;
  aos_frames[CLOCK_FRAME_CAPACITY - 1u].is_referenced = 0u;

  size_t soa_hand = seed % CLOCK_FRAME_CAPACITY;
  size_t aos_hand = seed % CLOCK_FRAME_CAPACITY;
  uint32_t combined_result = 0;

  combined_result += clock_basic_sweep(page_stream, CLOCK_STREAM_COUNT, 6u);
  combined_result += clock_mask_power_of_two(page_stream, CLOCK_STREAM_COUNT);
  combined_result += clock_branch_wrap(page_stream, CLOCK_STREAM_COUNT, 5u);
  combined_result +=
      clock_two_bit_reference(page_stream, CLOCK_STREAM_COUNT, 6u);
  combined_result += clock_enhanced_reference_dirty_two_pass(
      page_stream, write_flags, CLOCK_STREAM_COUNT, 6u);
  combined_result +=
      clock_enhanced_score_min(aos_frames, CLOCK_FRAME_CAPACITY, soa_hand);
  combined_result +=
      clock_pro_cold_hot_split(page_stream, CLOCK_STREAM_COUNT, 6u);
  combined_result +=
      clock_bitset_reference_words(page_stream, CLOCK_STREAM_COUNT);
  combined_result +=
      clock_soa_sweep(soa_pages, soa_reference_flags, CLOCK_FRAME_CAPACITY,
                      &soa_hand, page_stream[0]);
  combined_result += clock_aos_sweep(aos_frames, CLOCK_FRAME_CAPACITY,
                                     &aos_hand, page_stream[1]);
  combined_result += clock_branchless_clear(
      soa_reference_flags, CLOCK_FRAME_CAPACITY, soa_hand, 2u + (seed & 0x3u));
  combined_result += clock_dirty_writeback_count(page_stream, write_flags,
                                                 CLOCK_STREAM_COUNT, 6u);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
