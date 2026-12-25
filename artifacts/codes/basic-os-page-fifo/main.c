// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define FIFO_EMPTY_PAGE 0xffffffffu
#define FIFO_FRAME_CAPACITY 8u
#define FIFO_MAX_FRAME_COUNT 16u
#define FIFO_STREAM_COUNT 48u
#define FIFO_DISTINCT_PAGE_COUNT 12u
#define FIFO_PAGE_COUNT 32u
#define EXIT_CODE_MASK 0x7fu

struct FifoQueueNode {
  uint32_t page;
  uint32_t next_node;
};

/*
 * Simulates FIFO replacement with a ring buffer that wraps with modulo and
 * returns the number of page faults.
 */
uint32_t fifo_ring_index(const uint32_t *page_stream, size_t stream_count,
                         size_t frame_count) {
  uint32_t frames[FIFO_MAX_FRAME_COUNT];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
  }

  size_t head = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frames[frame_index] == page_stream[i]) {
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      frames[head] = page_stream[i];
      head = (head + 1u) % frame_count;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates FIFO replacement with a ring buffer that wraps with a power-of-two
 * mask. Returns the number of page faults.
 */
uint32_t fifo_ring_mask_power_of_two(const uint32_t *page_stream,
                                     size_t stream_count) {
  uint32_t frames[FIFO_FRAME_CAPACITY];

  for (size_t i = 0; i < FIFO_FRAME_CAPACITY; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
  }

  uint32_t head = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0;

    for (size_t frame_index = 0; frame_index < FIFO_FRAME_CAPACITY;
         ++frame_index) {
      is_hit |= (uint32_t)(frames[frame_index] == page_stream[i]);
    }

    if (!is_hit) {
      frames[head] = page_stream[i];
      head = (head + 1u) & (FIFO_FRAME_CAPACITY - 1u);
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates FIFO replacement with a ring buffer that wraps with a compare and
 * reset. Returns the number of page faults.
 */
uint32_t fifo_ring_wrap_branch(const uint32_t *page_stream, size_t stream_count,
                               size_t frame_count) {
  uint32_t frames[FIFO_MAX_FRAME_COUNT];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
  }

  size_t head = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frames[frame_index] == page_stream[i]) {
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      frames[head] = page_stream[i];
      head += 1u;

      if (head == frame_count) {
        head = 0u;
      }

      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates FIFO replacement by shifting every frame down one slot and returns
 * the number of page faults.
 */
uint32_t fifo_shift_array(const uint32_t *page_stream, size_t stream_count,
                          size_t frame_count) {
  uint32_t frames[FIFO_MAX_FRAME_COUNT];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
  }

  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frames[frame_index] == page_stream[i]) {
        is_hit = 1u;
        break;
      }
    }

    if (!is_hit) {
      for (size_t frame_index = 1; frame_index < frame_count; ++frame_index) {
        frames[frame_index - 1u] = frames[frame_index];
      }

      frames[frame_count - 1u] = page_stream[i];
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Returns 1 if the page is in the frames, found by a branching scan, and 0
 * otherwise.
 */
uint32_t fifo_hit_scan_branch(const uint32_t *frames, size_t frame_count,
                              uint32_t page) {
  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    if (frames[frame_index] == page) {
      return 1u;
    }
  }

  return 0u;
}

/*
 * Returns 1 if the page is in the frames, found by a branchless scan, and 0
 * otherwise.
 */
uint32_t fifo_hit_scan_branchless(const uint32_t *frames, size_t frame_count,
                                  uint32_t page) {
  uint32_t is_hit = 0;

  for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
    is_hit |= (uint32_t)(frames[frame_index] == page);
  }

  return is_hit;
}

/*
 * Returns the one-based position of the page in the frames found by a pointer
 * walk, or 0 if absent.
 */
uint32_t fifo_pointer_walk_hit(const uint32_t *frames, size_t frame_count,
                               uint32_t page) {
  const uint32_t *end_pointer = frames + frame_count;

  for (const uint32_t *frame_pointer = frames; frame_pointer != end_pointer;
       ++frame_pointer) {
    if (*frame_pointer == page) {
      return (uint32_t)(frame_pointer - frames) + 1u;
    }
  }

  return 0u;
}

/*
 * Simulates FIFO replacement with a presence bitmask for hit checks and returns
 * the number of page faults.
 */
uint32_t fifo_hit_lookup_table(const uint32_t *page_stream, size_t stream_count,
                               size_t frame_count) {
  uint32_t frames[FIFO_MAX_FRAME_COUNT];
  uint32_t present_pages = 0u;

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
  }

  size_t head = 0;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t page = page_stream[i] & (FIFO_PAGE_COUNT - 1u);

    if ((present_pages & (1u << page)) == 0u) {
      if (frames[head] != FIFO_EMPTY_PAGE) {
        present_pages &= ~(1u << frames[head]);
      }

      frames[head] = page;
      present_pages |= (1u << page);
      head = (head + 1u) % frame_count;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates FIFO replacement by evicting the frame with the oldest arrival time
 * and returns the number of page faults.
 */
uint32_t fifo_timestamp_oldest(const uint32_t *page_stream, size_t stream_count,
                               size_t frame_count) {
  uint32_t frames[FIFO_MAX_FRAME_COUNT];
  uint32_t arrival_times[FIFO_MAX_FRAME_COUNT];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
    arrival_times[i] = 0u;
  }

  uint32_t next_arrival_time = 1u;
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    if (!fifo_hit_scan_branch(frames, frame_count, page_stream[i])) {
      size_t victim_frame = 0;

      for (size_t frame_index = 1; frame_index < frame_count; ++frame_index) {
        if (arrival_times[frame_index] < arrival_times[victim_frame]) {
          victim_frame = frame_index;
        }
      }

      frames[victim_frame] = page_stream[i];
      arrival_times[victim_frame] = next_arrival_time++;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Simulates FIFO replacement that tracks dirty frames and returns the number of
 * dirty pages written back.
 */
uint32_t fifo_second_pass_dirty(const uint32_t *page_stream,
                                const uint8_t *write_flags, size_t stream_count,
                                size_t frame_count) {
  uint32_t frames[FIFO_MAX_FRAME_COUNT];
  uint8_t dirty_flags[FIFO_MAX_FRAME_COUNT];

  for (size_t i = 0; i < frame_count; ++i) {
    frames[i] = FIFO_EMPTY_PAGE;
    dirty_flags[i] = 0u;
  }

  size_t head = 0;
  uint32_t writeback_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    size_t hit_frame = frame_count;

    for (size_t frame_index = 0; frame_index < frame_count; ++frame_index) {
      if (frames[frame_index] == page_stream[i]) {
        hit_frame = frame_index;
        break;
      }
    }

    if (hit_frame < frame_count) {
      dirty_flags[hit_frame] |= write_flags[i];
    } else {
      writeback_count += dirty_flags[head];
      frames[head] = page_stream[i];
      dirty_flags[head] = write_flags[i];
      head = (head + 1u) % frame_count;
    }
  }

  return writeback_count;
}

/*
 * Returns the absolute difference between the fault counts of two ring buffers
 * of different sizes.
 */
uint32_t fifo_belady_compare(const uint32_t *page_stream, size_t stream_count,
                             size_t frame_count_a, size_t frame_count_b) {
  uint32_t faults_a = fifo_ring_index(page_stream, stream_count, frame_count_a);
  uint32_t faults_b = fifo_ring_index(page_stream, stream_count, frame_count_b);

  return faults_a >= faults_b ? faults_a - faults_b : faults_b - faults_a;
}

/*
 * Simulates FIFO replacement with a linked queue stored in an array and returns
 * the number of page faults.
 */
uint32_t fifo_queue_node_array(const uint32_t *page_stream, size_t stream_count,
                               size_t frame_count) {
  struct FifoQueueNode node_pool[FIFO_MAX_FRAME_COUNT];

  for (size_t i = 0; i < frame_count; ++i) {
    node_pool[i].page = FIFO_EMPTY_PAGE;
    node_pool[i].next_node =
        (i + 1u < frame_count) ? (uint32_t)(i + 1u) : FIFO_EMPTY_PAGE;
  }

  uint32_t head = 0u;
  uint32_t tail = (uint32_t)(frame_count - 1u);
  uint32_t fault_count = 0;

  for (size_t i = 0; i < stream_count; ++i) {
    uint32_t is_hit = 0;
    uint32_t current_node = head;

    while (current_node != FIFO_EMPTY_PAGE) {
      if (node_pool[current_node].page == page_stream[i]) {
        is_hit = 1u;
        break;
      }

      current_node = node_pool[current_node].next_node;
    }

    if (!is_hit) {
      uint32_t victim_node = head;

      head = node_pool[victim_node].next_node;
      node_pool[victim_node].page = page_stream[i];
      node_pool[victim_node].next_node = FIFO_EMPTY_PAGE;
      node_pool[tail].next_node = victim_node;
      tail = victim_node;
      fault_count += 1u;
    }
  }

  return fault_count;
}

/*
 * Runs every FIFO variant on the same generated input.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t page_stream[FIFO_STREAM_COUNT];
  uint8_t write_flags[FIFO_STREAM_COUNT];
  uint32_t sample_pages[FIFO_FRAME_CAPACITY];

  for (size_t i = 0; i < FIFO_STREAM_COUNT; ++i) {
    page_stream[i] =
        (seed + (uint32_t)(i * 7u + (i >> 2) * 3u)) % FIFO_DISTINCT_PAGE_COUNT;
    write_flags[i] = (uint8_t)(((i + seed) % 5u) == 0u);
  }

  for (size_t i = 0; i < FIFO_FRAME_CAPACITY; ++i) {
    sample_pages[i] = (seed + (uint32_t)i * 2u) % FIFO_DISTINCT_PAGE_COUNT;
  }

  uint32_t combined_result = 0;

  combined_result += fifo_ring_index(page_stream, FIFO_STREAM_COUNT, 6u);
  combined_result +=
      fifo_ring_mask_power_of_two(page_stream, FIFO_STREAM_COUNT);
  combined_result += fifo_ring_wrap_branch(page_stream, FIFO_STREAM_COUNT, 5u);
  combined_result += fifo_shift_array(page_stream, FIFO_STREAM_COUNT, 6u);
  combined_result +=
      fifo_hit_scan_branch(sample_pages, FIFO_FRAME_CAPACITY, page_stream[0]);
  combined_result += fifo_hit_scan_branchless(sample_pages, FIFO_FRAME_CAPACITY,
                                              page_stream[1]);
  combined_result +=
      fifo_pointer_walk_hit(sample_pages, FIFO_FRAME_CAPACITY, page_stream[2]);
  combined_result += fifo_hit_lookup_table(page_stream, FIFO_STREAM_COUNT, 6u);
  combined_result += fifo_timestamp_oldest(page_stream, FIFO_STREAM_COUNT, 6u);
  combined_result +=
      fifo_second_pass_dirty(page_stream, write_flags, FIFO_STREAM_COUNT, 6u);
  combined_result +=
      fifo_belady_compare(page_stream, FIFO_STREAM_COUNT, 3u, 4u);
  combined_result += fifo_queue_node_array(page_stream, FIFO_STREAM_COUNT, 6u);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
