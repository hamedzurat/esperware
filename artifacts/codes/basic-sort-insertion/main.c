// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts the values with insertion sort, swapping each value down into place.
 * Returns the number of swaps made.
 */
size_t insertion_sort_swap(int32_t *values, size_t count) {
  size_t swap_count = 0;

  for (size_t i = 1; i < count; ++i) {
    for (size_t j = i; j > 0 && values[j - 1] > values[j]; --j) {
      int32_t held_value = values[j];

      values[j] = values[j - 1];
      values[j - 1] = held_value;
      ++swap_count;
    }
  }

  return swap_count;
}

/*
 * Sorts the values with insertion sort, shifting larger values up before
 * writing each key. Returns the total distance the keys moved.
 */
size_t insertion_sort_shift(int32_t *values, size_t count) {
  size_t shift_count = 0;

  for (size_t i = 1; i < count; ++i) {
    int32_t key_value = values[i];
    size_t j = i;

    while (j > 0 && values[j - 1] > key_value) {
      values[j] = values[j - 1];
      --j;
    }

    values[j] = key_value;
    shift_count += i - j;
  }

  return shift_count;
}

/*
 * Sorts the values with insertion sort, finding each insert position by binary
 * search. Returns the number of binary search probes made.
 */
size_t insertion_sort_binary_search(int32_t *values, size_t count) {
  size_t probe_count = 0;

  for (size_t i = 1; i < count; ++i) {
    int32_t key_value = values[i];
    size_t low_index = 0;
    size_t high_index = i;

    while (low_index < high_index) {
      size_t middle_index = low_index + (high_index - low_index) / 2;

      if (values[middle_index] <= key_value) {
        low_index = middle_index + 1;
      } else {
        high_index = middle_index;
      }

      ++probe_count;
    }

    for (size_t j = i; j > low_index; --j) {
      values[j] = values[j - 1];
    }

    values[low_index] = key_value;
  }

  return probe_count;
}

/*
 * Sorts the values with insertion sort, after moving the minimum to the front
 * as a sentinel. Returns the number of shifts made.
 */
size_t insertion_sort_sentinel(int32_t *values, size_t count) {
  if (count < 2) {
    return 0;
  }

  size_t smallest_index = 0;

  for (size_t i = 1; i < count; ++i) {
    if (values[i] < values[smallest_index]) {
      smallest_index = i;
    }
  }

  int32_t minimum_value = values[smallest_index];

  values[smallest_index] = values[0];
  values[0] = minimum_value;

  size_t shift_count = 0;

  for (size_t i = 2; i < count; ++i) {
    int32_t key_value = values[i];
    size_t j = i;

    // values[0] is the minimum, so this loop needs no bounds check.
    while (values[j - 1] > key_value) {
      values[j] = values[j - 1];
      --j;
      ++shift_count;
    }

    values[j] = key_value;
  }

  return shift_count;
}

/*
 * Runs every insertion sort variant on the same generated values.
 * Returns an exit code derived from the work counts and the sorted values.
 */
int main(int argc, char **argv) {
  int32_t swap_values[VALUE_COUNT];
  int32_t shift_values[VALUE_COUNT];
  int32_t search_values[VALUE_COUNT];
  int32_t guarded_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value =
        (int32_t)(((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS) -
        VALUE_BIAS;

    swap_values[i] = value;
    shift_values[i] = value;
    search_values[i] = value;
    guarded_values[i] = value;
  }

  size_t total_work = insertion_sort_swap(swap_values, VALUE_COUNT) +
                      insertion_sort_shift(shift_values, VALUE_COUNT);

  total_work += insertion_sort_binary_search(search_values, VALUE_COUNT) +
                insertion_sort_sentinel(guarded_values, VALUE_COUNT);

  uint32_t value_digest = (uint32_t)total_work;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest = value_digest * DIGEST_MULTIPLIER + (uint32_t)swap_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + (uint32_t)shift_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)search_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)guarded_values[i];
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
