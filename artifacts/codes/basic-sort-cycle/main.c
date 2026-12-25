// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_MASK 0x3fu
#define DISTINCT_SCALE 3u
#define DISTINCT_STRIDE 37u
#define DUPLICATE_STRIDE 11u
#define DUPLICATE_MODULUS 9u
#define PERMUTATION_STRIDE 29u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts distinct values with cycle sort, ranking each item with a scan of the
 * unsorted values. Returns the number of writes made.
 */
size_t cycle_sort_distinct(uint32_t *values, size_t count) {
  size_t write_count = 0;

  for (size_t start_index = 0; start_index + 1 < count; ++start_index) {
    uint32_t current_item = values[start_index];
    size_t target_index = start_index;

    for (size_t i = start_index + 1; i < count; ++i) {
      target_index += values[i] < current_item;
    }

    if (target_index == start_index) {
      continue;
    }

    do {
      uint32_t displaced_item = values[target_index];

      values[target_index] = current_item;
      current_item = displaced_item;
      ++write_count;
      target_index = start_index;

      for (size_t i = start_index + 1; i < count; ++i) {
        target_index += values[i] < current_item;
      }
    } while (target_index != start_index);

    values[start_index] = current_item;
    ++write_count;
  }

  return write_count;
}

/*
 * Sorts values that may repeat with cycle sort, skipping past equal values when
 * choosing a slot. Returns the number of writes made.
 */
size_t cycle_sort_duplicates(uint32_t *values, size_t count) {
  size_t write_count = 0;

  for (size_t start_index = 0; start_index + 1 < count; ++start_index) {
    uint32_t current_item = values[start_index];
    size_t target_index = start_index;

    do {
      target_index = start_index;

      for (size_t i = start_index + 1; i < count; ++i) {
        target_index += values[i] < current_item;
      }

      // An item ranked at start on the first pass is already in place.
      if (target_index == start_index && current_item == values[start_index]) {
        break;
      }

      while (current_item == values[target_index]) {
        ++target_index;
      }

      uint32_t displaced_item = values[target_index];

      values[target_index] = current_item;
      current_item = displaced_item;
      ++write_count;
    } while (target_index != start_index);
  }

  return write_count;
}

/*
 * Sorts a permutation of 0 to count minus 1 by sending each value to its home
 * index. Returns the number of writes made.
 */
size_t cycle_sort_permutation(uint32_t *values, size_t count) {
  size_t write_count = 0;

  for (size_t i = 0; i < count; ++i) {
    while (values[i] != i) {
      uint32_t home_index = values[i];

      values[i] = values[home_index];
      values[home_index] = home_index;
      ++write_count;
    }
  }

  return write_count;
}

/*
 * Runs every cycle sort variant on the same generated values.
 * Returns an exit code derived from the write count and the sorted values.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t distinct_values[VALUE_COUNT];
  uint32_t duplicate_values[VALUE_COUNT];
  uint32_t permutation_values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    distinct_values[i] =
        (((uint32_t)i * DISTINCT_STRIDE + seed) & VALUE_MASK) * DISTINCT_SCALE;
    duplicate_values[i] =
        ((uint32_t)i * DUPLICATE_STRIDE + seed) % DUPLICATE_MODULUS;
    permutation_values[i] =
        ((uint32_t)i * PERMUTATION_STRIDE + seed) & VALUE_MASK;
  }

  size_t write_count = cycle_sort_distinct(distinct_values, VALUE_COUNT);

  write_count += cycle_sort_duplicates(duplicate_values, VALUE_COUNT);
  write_count += cycle_sort_permutation(permutation_values, VALUE_COUNT);

  uint32_t value_digest = (uint32_t)write_count;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest = value_digest * DIGEST_MULTIPLIER + distinct_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + duplicate_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + permutation_values[i];
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
