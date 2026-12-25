// @esw loop signed array char enum struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_STRIDE 37u
#define SEED_STRIDE 11u
#define VALUE_MODULUS 101u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

enum { INPUT_VALUE_COUNT = 64, SHELF_SLOT_COUNT = 128 };

struct Shelf {
  uint32_t slot_values[SHELF_SLOT_COUNT];
  uint8_t is_slot_used[SHELF_SLOT_COUNT];
};

/*
 * Writes the sorted values into every second slot and clears the slots in
 * between. Returns the span end, which is twice the value count.
 */
size_t spread_with_gaps(struct Shelf *shelf, const uint32_t *sorted_values,
                        size_t value_count) {
  for (size_t i = 0; i < SHELF_SLOT_COUNT; ++i) {
    shelf->is_slot_used[i] = 0;
  }

  for (size_t i = 0; i < value_count; ++i) {
    shelf->slot_values[2 * i] = sorted_values[i];
    shelf->is_slot_used[2 * i] = 1;
  }

  return 2 * value_count;
}

/*
 * Binary searches the used slots below span_end for the first value greater
 * than search_key. Returns the slot index where search_key belongs.
 */
size_t find_gapped_insertion_index(const struct Shelf *shelf, size_t span_end,
                                   uint32_t search_key) {
  size_t low_index = 0;
  size_t high_index = span_end;

  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2;
    size_t probe_index = middle_index;

    while (probe_index < high_index && !shelf->is_slot_used[probe_index]) {
      ++probe_index;
    }

    if (probe_index < high_index &&
        shelf->slot_values[probe_index] <= search_key) {
      low_index = probe_index + 1;
    } else {
      high_index = middle_index;
    }
  }

  return low_index;
}

/*
 * Inserts new_value at insertion_index by shifting values into the nearest free
 * slot. Returns the index just past the slot that was filled.
 */
size_t insert_shifting_to_gap(struct Shelf *shelf, size_t insertion_index,
                              uint32_t new_value) {
  size_t free_slot_index = insertion_index;

  // The rebalance schedule guarantees a free slot at or after the insertion
  // index.
  while (shelf->is_slot_used[free_slot_index]) {
    ++free_slot_index;
  }

  for (size_t i = free_slot_index; i > insertion_index; --i) {
    shelf->slot_values[i] = shelf->slot_values[i - 1];
  }

  shelf->slot_values[insertion_index] = new_value;
  shelf->is_slot_used[free_slot_index] = 1;
  return free_slot_index + 1;
}

/*
 * Copies every used slot value into packed_values in slot order, without
 * branching. Returns the number of used slots.
 */
size_t collect_occupied_branchless(const struct Shelf *shelf,
                                   uint32_t packed_values[SHELF_SLOT_COUNT]) {
  size_t occupied_count = 0;

  for (size_t i = 0; i < SHELF_SLOT_COUNT; ++i) {
    packed_values[occupied_count] = shelf->slot_values[i];
    occupied_count += shelf->is_slot_used[i];
  }

  return occupied_count;
}

/*
 * Sorts up to INPUT_VALUE_COUNT values in place using a gapped shelf,
 * rebalancing at powers of two. Returns the number of sorted values written
 * back.
 */
size_t library_sort(uint32_t *values, size_t value_count) {
  struct Shelf shelf = {0};
  uint32_t packed_values[SHELF_SLOT_COUNT] = {0};
  size_t span_end = 0;
  size_t next_rebalance_index = 1;

  for (size_t i = 0; i < value_count && i < INPUT_VALUE_COUNT; ++i) {
    if (i == next_rebalance_index) {
      size_t held_count = collect_occupied_branchless(&shelf, packed_values);
      span_end = spread_with_gaps(&shelf, packed_values, held_count);
      next_rebalance_index *= 2;
    }

    size_t insertion_index =
        find_gapped_insertion_index(&shelf, span_end, values[i]);
    size_t insertion_end =
        insert_shifting_to_gap(&shelf, insertion_index, values[i]);
    if (insertion_end > span_end) {
      span_end = insertion_end;
    }
  }

  size_t sorted_count = collect_occupied_branchless(&shelf, packed_values);
  for (size_t i = 0; i < sorted_count; ++i) {
    values[i] = packed_values[i];
  }

  return sorted_count;
}

/*
 * Sorts generated values, inserts one more key, and digests the resulting
 * shelf. Returns an exit code derived from the insertion positions and the
 * digest.
 */
int main(int argc, char **argv) {
  uint32_t values[INPUT_VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < INPUT_VALUE_COUNT; ++i) {
    values[i] =
        ((uint32_t)i * VALUE_STRIDE + seed * SEED_STRIDE) % VALUE_MODULUS;
  }

  size_t sorted_count = library_sort(values, INPUT_VALUE_COUNT);

  struct Shelf shelf = {0};
  size_t span_end = spread_with_gaps(&shelf, values, sorted_count);
  uint32_t search_key = seed % VALUE_MODULUS;
  size_t insertion_index =
      find_gapped_insertion_index(&shelf, span_end, search_key);
  size_t insertion_end =
      insert_shifting_to_gap(&shelf, insertion_index, search_key);

  uint32_t packed_values[SHELF_SLOT_COUNT] = {0};
  size_t total_count = collect_occupied_branchless(&shelf, packed_values);
  uint32_t value_digest = 0;
  for (size_t i = 0; i < total_count; ++i) {
    value_digest = value_digest * DIGEST_MULTIPLIER + packed_values[i];
  }

  uint32_t position_sum =
      (uint32_t)(insertion_index + insertion_end + total_count);
  int masked_digest = (int)((value_digest + position_sum) & EXIT_CODE_MASK);
  return masked_digest + (argv[0][0] == 0);
}
