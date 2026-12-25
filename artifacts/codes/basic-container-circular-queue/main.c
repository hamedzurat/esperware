// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define ARBITRARY_CAPACITY 13u
#define POWER_OF_TWO_CAPACITY 16u
#define POWER_OF_TWO_MASK (POWER_OF_TWO_CAPACITY - 1u)
#define INPUT_COUNT 24u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t data[ARBITRARY_CAPACITY];
  size_t head;
  size_t tail;
  size_t count;
} ArbitraryCapacityQueue;

typedef struct {
  int32_t data[POWER_OF_TWO_CAPACITY];
  size_t head;
  size_t tail;
  size_t count;
} PowerOfTwoCapacityQueue;

typedef struct {
  int32_t data[POWER_OF_TWO_CAPACITY];
  uint32_t head;
  uint32_t tail;
} MirrorIndexQueue;

/*
 * Pushes a value at the tail, wrapping the tail index with a modulo.
 * Returns 1 if the value was pushed, or 0 if the queue is full.
 */
int push_circular_queue_with_modulo(ArbitraryCapacityQueue *queue,
                                    int32_t value) {
  if (queue->count == ARBITRARY_CAPACITY) {
    return 0;
  }

  queue->data[queue->tail] = value;
  queue->tail = (queue->tail + 1u) % ARBITRARY_CAPACITY;
  queue->count += 1u;
  return 1;
}

/*
 * Pushes a value at the tail, wrapping the tail index with a compare and reset.
 * Returns 1 if the value was pushed, or 0 if the queue is full.
 */
int push_circular_queue_with_branch(ArbitraryCapacityQueue *queue,
                                    int32_t value) {
  if (queue->count == ARBITRARY_CAPACITY) {
    return 0;
  }

  queue->data[queue->tail] = value;

  size_t next_tail = queue->tail + 1u;
  if (next_tail == ARBITRARY_CAPACITY) {
    next_tail = 0u;
  }

  queue->tail = next_tail;
  queue->count += 1u;
  return 1;
}

/*
 * Pushes a value at the tail, wrapping the tail index with a bit mask.
 * Returns 1 if the value was pushed, or 0 if the queue is full.
 */
int push_circular_queue_with_mask(PowerOfTwoCapacityQueue *queue,
                                  int32_t value) {
  if (queue->count == POWER_OF_TWO_CAPACITY) {
    return 0;
  }

  queue->data[queue->tail] = value;
  queue->tail = (queue->tail + 1u) & POWER_OF_TWO_MASK;
  queue->count += 1u;
  return 1;
}

/*
 * Pops the value at the head, tracking fullness with the count field.
 * Returns 1 if a value was popped, or 0 if the queue is empty.
 */
int pop_circular_queue_with_count(PowerOfTwoCapacityQueue *queue,
                                  int32_t *output_value) {
  if (queue->count == 0u) {
    return 0;
  }

  *output_value = queue->data[queue->head];
  queue->head = (queue->head + 1u) & POWER_OF_TWO_MASK;
  queue->count -= 1u;
  return 1;
}

/*
 * Pushes a value at the tail, keeping one slot empty to tell full from empty.
 * Returns 1 if the value was pushed, or 0 if the queue is full.
 */
int push_circular_queue_with_sentinel_slot(MirrorIndexQueue *queue,
                                           int32_t value) {
  uint32_t next_tail = (queue->tail + 1u) & POWER_OF_TWO_MASK;
  if (next_tail == (queue->head & POWER_OF_TWO_MASK)) {
    return 0;
  }

  queue->data[queue->tail & POWER_OF_TWO_MASK] = value;
  queue->tail += 1u;
  return 1;
}

/*
 * Pushes a value at the tail, using free-running unsigned indexes to detect a
 * full queue. Returns 1 if the value was pushed, or 0 if the queue is full.
 */
int push_circular_queue_with_mirror_index(MirrorIndexQueue *queue,
                                          int32_t value) {
  // Free-running unsigned counters distinguish empty (==) from full (diff ==
  // CAP) without a count field.
  if ((uint32_t)(queue->tail - queue->head) == POWER_OF_TWO_CAPACITY) {
    return 0;
  }

  queue->data[queue->tail & POWER_OF_TWO_MASK] = value;
  queue->tail += 1u;
  return 1;
}

/*
 * Pops the value at the head, using free-running unsigned indexes to detect an
 * empty queue. Returns 1 if a value was popped, or 0 if the queue is empty.
 */
int pop_circular_queue_with_mirror_index(MirrorIndexQueue *queue,
                                         int32_t *output_value) {
  if (queue->head == queue->tail) {
    return 0;
  }

  *output_value = queue->data[queue->head & POWER_OF_TWO_MASK];
  queue->head += 1u;
  return 1;
}

/*
 * Pushes a value at the tail, dropping the oldest value when the queue is full.
 * Returns 1 if an old value was dropped, or 0 otherwise.
 */
int push_circular_queue_with_overwrite(MirrorIndexQueue *queue, int32_t value) {
  int is_value_dropped = 0;
  if ((uint32_t)(queue->tail - queue->head) == POWER_OF_TWO_CAPACITY) {
    queue->head += 1u;
    is_value_dropped = 1;
  }

  queue->data[queue->tail & POWER_OF_TWO_MASK] = value;
  queue->tail += 1u;
  return is_value_dropped;
}

/*
 * Copies as many source values as fit into the queue, one value per loop step.
 * Returns the number of values written.
 */
size_t bulk_write_circular_queue_with_loop(PowerOfTwoCapacityQueue *queue,
                                           const int32_t *source_values,
                                           size_t value_count) {
  size_t free_slot_count = POWER_OF_TWO_CAPACITY - queue->count;
  size_t write_count =
      value_count < free_slot_count ? value_count : free_slot_count;
  for (size_t i = 0u; i < write_count; ++i) {
    queue->data[queue->tail] = source_values[i];
    queue->tail = (queue->tail + 1u) & POWER_OF_TWO_MASK;
  }

  queue->count += write_count;
  return write_count;
}

/*
 * Copies as many source values as fit into the queue, in at most two contiguous
 * segments. Returns the number of values written.
 */
size_t bulk_write_circular_queue_with_split(PowerOfTwoCapacityQueue *queue,
                                            const int32_t *source_values,
                                            size_t value_count) {
  size_t free_slot_count = POWER_OF_TWO_CAPACITY - queue->count;
  size_t write_count =
      value_count < free_slot_count ? value_count : free_slot_count;
  size_t first_segment_count = POWER_OF_TWO_CAPACITY - queue->tail;
  if (first_segment_count > write_count) {
    first_segment_count = write_count;
  }

  for (size_t i = 0u; i < first_segment_count; ++i) {
    queue->data[queue->tail + i] = source_values[i];
  }

  size_t second_segment_count = write_count - first_segment_count;
  for (size_t i = 0u; i < second_segment_count; ++i) {
    queue->data[i] = source_values[first_segment_count + i];
  }

  queue->tail = (queue->tail + write_count) & POWER_OF_TWO_MASK;
  queue->count += write_count;
  return write_count;
}

/*
 * Sums the stored values, wrapping each index with a modulo.
 * Returns the sum of the stored values as unsigned integers.
 */
uint32_t sum_circular_queue_with_index(const ArbitraryCapacityQueue *queue) {
  uint32_t value_sum = 0u;
  for (size_t i = 0u; i < queue->count; ++i) {
    size_t index = (queue->head + i) % ARBITRARY_CAPACITY;
    value_sum += (uint32_t)queue->data[index];
  }

  return value_sum;
}

/*
 * Sums the stored values, reading the head and wrapped segments separately.
 * Returns the sum of the stored values as unsigned integers.
 */
uint32_t sum_circular_queue_with_split(const PowerOfTwoCapacityQueue *queue) {
  uint32_t value_sum = 0u;
  size_t first_segment_count = POWER_OF_TWO_CAPACITY - queue->head;
  if (first_segment_count > queue->count) {
    first_segment_count = queue->count;
  }

  for (size_t i = 0u; i < first_segment_count; ++i) {
    value_sum += (uint32_t)queue->data[queue->head + i];
  }

  size_t second_segment_count = queue->count - first_segment_count;
  for (size_t i = 0u; i < second_segment_count; ++i) {
    value_sum += (uint32_t)queue->data[i];
  }

  return value_sum;
}

/*
 * Reads the value at an offset from the head without removing it.
 * Returns the value, or 0 if the offset is outside the stored values.
 */
int32_t peek_circular_queue_at_offset(const MirrorIndexQueue *queue,
                                      uint32_t offset) {
  uint32_t used_count = (uint32_t)(queue->tail - queue->head);
  if (used_count == 0u || offset >= used_count) {
    return 0;
  }

  return queue->data[(queue->head + offset) & POWER_OF_TWO_MASK];
}

#define SEQUENCE_WINDOW_SIZE 16u

/*
 * Counts sequence numbers that left a 16-slot window of recent frames without
 * arriving. Returns the number of lost sequence numbers, counted when they
 * leave the window.
 */
uint32_t
count_lost_sequence_numbers_with_window(const uint8_t *sequence_numbers,
                                        size_t count) {
  // Slots start as received, so numbers before the first frame are never
  // counted as lost.
  uint8_t received[SEQUENCE_WINDOW_SIZE];
  uint32_t lost_count = 0;
  if (count == 0) {
    return 0;
  }

  for (size_t slot = 0; slot < SEQUENCE_WINDOW_SIZE; ++slot) {
    received[slot] = 1;
  }

  uint8_t highest = sequence_numbers[0];
  received[highest % SEQUENCE_WINDOW_SIZE] = 1;
  for (size_t i = 1; i < count; ++i) {
    uint8_t number = sequence_numbers[i];
    uint8_t ahead = (uint8_t)(number - highest);
    uint8_t behind = (uint8_t)(highest - number);
    if (ahead != 0 && ahead < 128u) {
      // Each step moves the window forward one number and evicts the number
      // that falls out of it.
      for (uint8_t step = 1; step <= ahead; ++step) {
        size_t slot = (uint8_t)(highest + step) % SEQUENCE_WINDOW_SIZE;
        if (received[slot] == 0) {
          ++lost_count;
        }

        received[slot] = 0;
      }

      highest = number;
      received[highest % SEQUENCE_WINDOW_SIZE] = 1;
    } else if (behind < SEQUENCE_WINDOW_SIZE) {
      // A late or duplicate frame still inside the window.
      received[number % SEQUENCE_WINDOW_SIZE] = 1;
    }
  }

  return lost_count;
}

/*
 * Runs every circular queue variant on generated input values.
 * Returns an exit code derived from the accumulated checksum.
 */
int main(int argc, char **argv) {
  int32_t seed = (int32_t)argc + (int32_t)(unsigned char)argv[0][0];
  int32_t input_values[INPUT_COUNT];
  for (size_t i = 0u; i < INPUT_COUNT; ++i) {
    input_values[i] = seed + (int32_t)(i * 3u + 1u);
  }

  uint32_t checksum = 0u;

  ArbitraryCapacityQueue arbitrary_queue = {{0}, 0u, 0u, 0u};
  arbitrary_queue.head = (size_t)((uint32_t)seed % ARBITRARY_CAPACITY);
  arbitrary_queue.tail = arbitrary_queue.head;
  for (size_t i = 0u; i < 8u; ++i) {
    checksum += (uint32_t)push_circular_queue_with_modulo(&arbitrary_queue,
                                                          input_values[i]);
  }

  for (size_t i = 8u; i < 16u; ++i) {
    checksum += (uint32_t)push_circular_queue_with_branch(&arbitrary_queue,
                                                          input_values[i]);
  }

  checksum += sum_circular_queue_with_index(&arbitrary_queue);

  PowerOfTwoCapacityQueue power_of_two_queue = {{0}, 0u, 0u, 0u};
  power_of_two_queue.head = (size_t)((uint32_t)seed & POWER_OF_TWO_MASK);
  power_of_two_queue.tail = power_of_two_queue.head;
  for (size_t i = 0u; i < 6u; ++i) {
    checksum += (uint32_t)push_circular_queue_with_mask(&power_of_two_queue,
                                                        input_values[i]);
  }

  int32_t popped_value = 0;
  if (pop_circular_queue_with_count(&power_of_two_queue, &popped_value)) {
    checksum += (uint32_t)popped_value;
  }

  checksum += (uint32_t)bulk_write_circular_queue_with_loop(
      &power_of_two_queue, input_values + 6u, 5u);
  checksum += (uint32_t)bulk_write_circular_queue_with_split(
      &power_of_two_queue, input_values + 11u, 8u);
  checksum += sum_circular_queue_with_split(&power_of_two_queue);

  MirrorIndexQueue sentinel_slot_queue = {{0}, 0u, 0u};
  sentinel_slot_queue.head = (uint32_t)seed & POWER_OF_TWO_MASK;
  sentinel_slot_queue.tail = sentinel_slot_queue.head;
  for (size_t i = 0u; i < 18u; ++i) {
    checksum += (uint32_t)push_circular_queue_with_sentinel_slot(
        &sentinel_slot_queue, input_values[i]);
  }

  checksum += (uint32_t)peek_circular_queue_at_offset(&sentinel_slot_queue,
                                                      (uint32_t)seed & 0x7u);

  MirrorIndexQueue mirror_index_queue = {{0}, 0u, 0u};
  mirror_index_queue.head = (uint32_t)seed * 17u;
  mirror_index_queue.tail = mirror_index_queue.head;
  for (size_t i = 0u; i < 18u; ++i) {
    checksum += (uint32_t)push_circular_queue_with_mirror_index(
        &mirror_index_queue, input_values[i]);
  }

  for (size_t i = 18u; i < INPUT_COUNT; ++i) {
    checksum += (uint32_t)push_circular_queue_with_overwrite(
        &mirror_index_queue, input_values[i]);
  }

  if (pop_circular_queue_with_mirror_index(&mirror_index_queue,
                                           &popped_value)) {
    checksum += (uint32_t)popped_value;
  }

  checksum += (uint32_t)peek_circular_queue_at_offset(
      &mirror_index_queue, (uint32_t)(seed + 3) & 0x7u);

  uint8_t frame_numbers[40];
  for (size_t i = 0u; i < 40u; ++i) {
    frame_numbers[i] = (uint8_t)(seed * 3u + i + (i >= 12u ? 1u : 0u));
  }

  uint32_t lost_frame_count =
      count_lost_sequence_numbers_with_window(frame_numbers, 40u);
  return (int)((checksum ^ lost_frame_count) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
