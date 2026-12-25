// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define LRU_EMPTY_PAGE 0xffffffffu
#define LRU_FRAME_CAPACITY 8u
#define LRU_STREAM_COUNT 48u
#define LRU_HASH_CAPACITY 16u
#define LRU_DISTINCT_PAGE_COUNT 12u
#define LRU_UPDATED_STAMP 99u
#define LRU_RESCALE_THRESHOLD 20u
#define EXIT_CODE_MASK 0x7fu

struct LruFrame {
  uint32_t page;
  uint32_t stamp;
};

struct LruListNode {
  uint32_t page;
  uint32_t previous_node;
  uint32_t next_node;
};

/*
 * Simulates LRU replacement with a per-frame stamp counter and returns the
 * number of page faults.
 */
uint32_t lru_counter_scan(const uint32_t *page_stream, size_t stream_count,
                          size_t frame_count) {
  uint32_t frame_pages[LRU_FRAME_CAPACITY];
  uint32_t stamps[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    frame_pages[i] = LRU_EMPTY_PAGE;
    stamps[i] = 0u;
  }

  uint32_t next_stamp = 1u;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    size_t hit_frame = frame_count;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frame_pages[frame_index] == page_stream[i]) {
        hit_frame = frame_index;
        break;
      }
    }

    if (hit_frame < frame_count) {
      stamps[hit_frame] = next_stamp++;
    } else {
      size_t victim_frame = 0;

      for (size_t frame_index = 1; frame_index < frame_count; ++frame_index) {
        if (stamps[frame_index] < stamps[victim_frame]) {
          victim_frame = frame_index;
        }
      }

      frame_pages[victim_frame] = page_stream[i];
      stamps[victim_frame] = next_stamp++;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Returns the index of the smallest stamp, found with a branchless minimum
 * update.
 */
uint32_t lru_counter_branchless_min(const uint32_t *stamps,
                                    size_t frame_count) {
  uint32_t best_index = 0u;
  uint32_t best_stamp = stamps[0];

  for (size_t frame_index = 1; frame_index < frame_count; ++frame_index) {
    uint32_t is_new_minimum = (uint32_t)(stamps[frame_index] < best_stamp);

    best_index = is_new_minimum ? (uint32_t)frame_index : best_index;
    best_stamp = is_new_minimum ? stamps[frame_index] : best_stamp;
  }

  return best_index;
}

/*
 * Simulates LRU replacement with a reference bit matrix and returns the number
 * of page faults.
 */
uint32_t lru_matrix_aging(const uint32_t *page_stream, size_t stream_count) {
  uint32_t frame_pages[LRU_FRAME_CAPACITY];
  uint8_t reference_rows[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < LRU_FRAME_CAPACITY; ++i) {
    frame_pages[i] = LRU_EMPTY_PAGE;
    reference_rows[i] = 0u;
  }

  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    size_t target_frame = LRU_FRAME_CAPACITY;

    for (size_t frame_index = 0; frame_index < LRU_FRAME_CAPACITY;
         ++frame_index) {
      if (frame_pages[frame_index] == page_stream[i]) {
        target_frame = frame_index;
        break;
      }
    }

    if (target_frame == LRU_FRAME_CAPACITY) {
      target_frame = 0;

      for (size_t frame_index = 1; frame_index < LRU_FRAME_CAPACITY;
           ++frame_index) {
        if (reference_rows[frame_index] < reference_rows[target_frame]) {
          target_frame = frame_index;
        }
      }

      frame_pages[target_frame] = page_stream[i];
      fault_count += 1u;
    }

    reference_rows[target_frame] = 0xffu;

    uint8_t clear_mask = (uint8_t)(~(1u << target_frame));

    for (size_t frame_index = 0; frame_index < LRU_FRAME_CAPACITY;
         ++frame_index) {
      reference_rows[frame_index] &= clear_mask;
    }
  }

  return fault_count;
}

/*
 * Simulates LRU replacement with eight-bit aging counters and returns the
 * number of page faults.
 */
uint32_t lru_aging_shift_eight_bit(const uint32_t *page_stream,
                                   size_t stream_count, size_t frame_count) {
  uint32_t frame_pages[LRU_FRAME_CAPACITY];
  uint8_t age_bits[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    frame_pages[i] = LRU_EMPTY_PAGE;
    age_bits[i] = 0u;
  }

  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      age_bits[frame_index] >>= 1;
    }

    size_t target_frame = frame_count;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frame_pages[frame_index] == page_stream[i]) {
        target_frame = frame_index;
        break;
      }
    }

    if (target_frame == frame_count) {
      target_frame = 0;

      for (size_t frame_index = 1; frame_index < frame_count; ++frame_index) {
        if (age_bits[frame_index] < age_bits[target_frame]) {
          target_frame = frame_index;
        }
      }

      frame_pages[target_frame] = page_stream[i];
      fault_count += 1u;
    }

    age_bits[target_frame] |= 0x80u;
  }

  return fault_count;
}

/*
 * Simulates LRU replacement with an array stack that moves hits to the front
 * and returns the number of page faults.
 */
uint32_t lru_stack_array_move(const uint32_t *page_stream, size_t stream_count,
                              size_t frame_count) {
  uint32_t stack[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    stack[i] = LRU_EMPTY_PAGE;
  }

  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    size_t found_index = frame_count;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (stack[frame_index] == page_stream[i]) {
        found_index = frame_index;
        break;
      }
    }

    if (found_index == frame_count) {
      fault_count += 1u;
      found_index = frame_count - 1u;
    }

    for (size_t frame_index = found_index; frame_index > 0u; --frame_index) {
      stack[frame_index] = stack[frame_index - 1u];
    }

    stack[0] = page_stream[i];
  }

  return fault_count;
}

/*
 * Simulates LRU replacement with a doubly linked list that moves hits to the
 * front and returns the number of page faults.
 */
uint32_t lru_dlist_move_front(const uint32_t *page_stream, size_t stream_count,
                              size_t frame_count) {
  struct LruListNode list_nodes[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    list_nodes[i].page = LRU_EMPTY_PAGE;
    list_nodes[i].previous_node = i > 0u ? (uint32_t)(i - 1u) : LRU_EMPTY_PAGE;
    list_nodes[i].next_node =
        i + 1u < frame_count ? (uint32_t)(i + 1u) : LRU_EMPTY_PAGE;
  }

  uint32_t head = 0u;
  uint32_t tail = (uint32_t)(frame_count - 1u);
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t node_index = head;

    while (node_index != LRU_EMPTY_PAGE &&
           list_nodes[node_index].page != page_stream[i]) {
      node_index = list_nodes[node_index].next_node;
    }

    if (node_index == LRU_EMPTY_PAGE) {
      node_index = tail;
      list_nodes[node_index].page = page_stream[i];
      fault_count += 1u;
    }

    if (node_index != head) {
      uint32_t previous_index = list_nodes[node_index].previous_node;
      uint32_t next_index = list_nodes[node_index].next_node;

      if (previous_index != LRU_EMPTY_PAGE) {
        list_nodes[previous_index].next_node = next_index;
      }

      if (next_index != LRU_EMPTY_PAGE) {
        list_nodes[next_index].previous_node = previous_index;
      } else {
        tail = previous_index;
      }

      list_nodes[node_index].previous_node = LRU_EMPTY_PAGE;
      list_nodes[node_index].next_node = head;
      list_nodes[head].previous_node = node_index;
      head = node_index;
    }
  }

  return fault_count;
}

/*
 * Simulates an MRU eviction policy on an array stack and returns the number of
 * page faults.
 */
uint32_t lru_mru_vs_lru_evict(const uint32_t *page_stream, size_t stream_count,
                              size_t frame_count) {
  uint32_t stack[LRU_FRAME_CAPACITY];
  size_t used_count = 0;
  uint32_t mru_fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    size_t found_index = frame_count;

    for (size_t frame_index = 0; frame_index < used_count; ++frame_index) {
      if (stack[frame_index] == page_stream[i]) {
        found_index = frame_index;
        break;
      }
    }

    if (found_index == frame_count) {
      mru_fault_count += 1u;

      if (used_count < frame_count) {
        found_index = used_count++;
      } else {
        found_index = 0u;
      }
    }

    for (size_t frame_index = found_index; frame_index > 0u; --frame_index) {
      stack[frame_index] = stack[frame_index - 1u];
    }

    stack[0] = page_stream[i];
  }

  return mru_fault_count;
}

/*
 * Updates the stamp of a page held in the separate page and stamp arrays.
 * Returns the one-based frame position of the page, or 0 if it is absent.
 */
uint32_t lru_soa_hit_update(uint32_t *frame_pages, uint32_t *stamps,
                            size_t frame_count, uint32_t page,
                            uint32_t current_stamp) {
  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    if (frame_pages[frame_index] == page) {
      stamps[frame_index] = current_stamp;
      return (uint32_t)frame_index + 1u;
    }
  }

  return 0u;
}

/*
 * Updates the stamp of a page held in the array of frame structs.
 * Returns the one-based frame position of the page, or 0 if it is absent.
 */
uint32_t lru_aos_hit_update(struct LruFrame *frames, size_t frame_count,
                            uint32_t page, uint32_t current_stamp) {
  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    if (frames[frame_index].page == page) {
      frames[frame_index].stamp = current_stamp;
      return (uint32_t)frame_index + 1u;
    }
  }

  return 0u;
}

/*
 * Simulates LRU replacement with a small hash table for hit lookups and returns
 * the number of page faults.
 */
uint32_t lru_two_level_hash_hit(const uint32_t *page_stream,
                                size_t stream_count, size_t frame_count) {
  uint32_t frame_pages[LRU_FRAME_CAPACITY];
  uint32_t stamps[LRU_FRAME_CAPACITY];
  uint32_t hashed_pages[LRU_HASH_CAPACITY];
  uint32_t hashed_slots[LRU_HASH_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    frame_pages[i] = LRU_EMPTY_PAGE;
    stamps[i] = 0u;
  }

  for (size_t i = 0; i < LRU_HASH_CAPACITY; ++i) {
    hashed_pages[i] = LRU_EMPTY_PAGE;
    hashed_slots[i] = 0u;
  }

  uint32_t next_stamp = 1u;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t page = page_stream[i];
    uint32_t hash_index = (page * 5u) & (LRU_HASH_CAPACITY - 1u);

    if (hashed_pages[hash_index] == page) {
      stamps[hashed_slots[hash_index]] = next_stamp++;
    } else {
      size_t victim_frame = lru_counter_branchless_min(stamps, frame_count);

      if (frame_pages[victim_frame] != LRU_EMPTY_PAGE) {
        uint32_t old_hash_index =
            (frame_pages[victim_frame] * 5u) & (LRU_HASH_CAPACITY - 1u);

        if (hashed_pages[old_hash_index] == frame_pages[victim_frame]) {
          hashed_pages[old_hash_index] = LRU_EMPTY_PAGE;
        }
      }

      frame_pages[victim_frame] = page;
      stamps[victim_frame] = next_stamp++;
      hashed_pages[hash_index] = page;
      hashed_slots[hash_index] = (uint32_t)victim_frame;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates LRU-2 replacement that evicts the page with the oldest second-last
 * access and returns the number of page faults.
 */
uint32_t lru_k2_backward_distance(const uint32_t *page_stream,
                                  size_t stream_count, size_t frame_count) {
  uint32_t frame_pages[LRU_FRAME_CAPACITY];
  uint32_t last_access_times[LRU_FRAME_CAPACITY];
  uint32_t second_last_access_times[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < frame_count; ++i) {
    frame_pages[i] = LRU_EMPTY_PAGE;
    last_access_times[i] = 0u;
    second_last_access_times[i] = 0u;
  }

  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t access_time = (uint32_t)(i + 1u);
    size_t target_frame = frame_count;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frame_pages[frame_index] == page_stream[i]) {
        target_frame = frame_index;
        break;
      }
    }

    if (target_frame < frame_count) {
      second_last_access_times[target_frame] = last_access_times[target_frame];
      last_access_times[target_frame] = access_time;
    } else {
      target_frame =
          lru_counter_branchless_min(second_last_access_times, frame_count);
      frame_pages[target_frame] = page_stream[i];
      second_last_access_times[target_frame] = 0u;
      last_access_times[target_frame] = access_time;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Halves every stamp when any stamp reaches the threshold and returns the sum
 * of the stamps.
 */
uint32_t lru_counter_wrap_rescale(uint32_t *stamps, size_t frame_count,
                                  uint32_t threshold) {
  uint32_t stamp_sum = 0;
  uint32_t needs_rescale = 0;

  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    needs_rescale |= (uint32_t)(stamps[frame_index] >= threshold);
  }

  if (needs_rescale) {
    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      stamps[frame_index] >>= 1;
    }
  }

  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    stamp_sum += stamps[frame_index];
  }

  return stamp_sum;
}

/*
 * Runs every LRU variant on the same generated input.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t page_stream[LRU_STREAM_COUNT];
  uint32_t soa_pages[LRU_FRAME_CAPACITY];
  uint32_t soa_stamps[LRU_FRAME_CAPACITY];
  struct LruFrame aos_frames[LRU_FRAME_CAPACITY];

  for (size_t i = 0; i < LRU_STREAM_COUNT; ++i) {
    page_stream[i] =
        (seed + (uint32_t)(i * 5u + (i % 7u))) % LRU_DISTINCT_PAGE_COUNT;
  }

  for (size_t i = 0; i < LRU_FRAME_CAPACITY; ++i) {
    soa_pages[i] = (seed + (uint32_t)i) % LRU_DISTINCT_PAGE_COUNT;
    soa_stamps[i] = 10u + ((seed + (uint32_t)i * 3u) & 0x1fu);
    aos_frames[i].page = soa_pages[i];
    aos_frames[i].stamp = soa_stamps[i];
  }

  uint32_t combined_result = 0;

  combined_result += lru_counter_scan(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result += lru_counter_branchless_min(soa_stamps, LRU_FRAME_CAPACITY);
  combined_result += lru_matrix_aging(page_stream, LRU_STREAM_COUNT);
  combined_result +=
      lru_aging_shift_eight_bit(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result += lru_stack_array_move(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result += lru_dlist_move_front(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result += lru_mru_vs_lru_evict(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result +=
      lru_soa_hit_update(soa_pages, soa_stamps, LRU_FRAME_CAPACITY,
                         page_stream[0], LRU_UPDATED_STAMP);
  combined_result += lru_aos_hit_update(aos_frames, LRU_FRAME_CAPACITY,
                                        page_stream[1], LRU_UPDATED_STAMP);
  combined_result += lru_two_level_hash_hit(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result +=
      lru_k2_backward_distance(page_stream, LRU_STREAM_COUNT, 6u);
  combined_result += lru_counter_wrap_rescale(soa_stamps, LRU_FRAME_CAPACITY,
                                              LRU_RESCALE_THRESHOLD);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
