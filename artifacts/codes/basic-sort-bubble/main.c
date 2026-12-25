// @esw loop signed array char
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VARIANT_COUNT 5
#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Bubble sorts the values, always running every pass over the unsorted range.
 * Returns the number of swaps made.
 */
size_t bubble_sort_with_full_passes(int32_t *values, size_t value_count) {
  size_t swap_count = 0;

  for (size_t pass_number = 1; pass_number < value_count; ++pass_number) {
    for (size_t i = 1; i <= value_count - pass_number; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t swapped_value = values[i - 1];
        values[i - 1] = values[i];
        values[i] = swapped_value;
        ++swap_count;
      }
    }
  }

  return swap_count;
}

/*
 * Bubble sorts the values, stopping after the first pass that makes no swap.
 * Returns the number of passes made.
 */
size_t bubble_sort_with_early_exit(int32_t *values, size_t value_count) {
  size_t pass_count = 0;
  size_t unsorted_count = value_count;
  bool has_swapped = true;

  while (unsorted_count > 1 && has_swapped) {
    has_swapped = false;

    for (size_t i = 1; i < unsorted_count; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t swapped_value = values[i - 1];
        values[i - 1] = values[i];
        values[i] = swapped_value;
        has_swapped = true;
      }
    }

    ++pass_count;
    --unsorted_count;
  }

  return pass_count;
}

/*
 * Bubble sorts the values, shrinking the unsorted range to the position of the
 * last swap. Returns the number of passes made.
 */
size_t bubble_sort_with_last_swap_bound(int32_t *values, size_t value_count) {
  size_t pass_count = 0;
  size_t unsorted_count = value_count;

  while (unsorted_count > 1) {
    size_t last_swap_index = 0;

    for (size_t i = 1; i < unsorted_count; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t swapped_value = values[i - 1];
        values[i - 1] = values[i];
        values[i] = swapped_value;
        last_swap_index = i;
      }
    }

    // Elements at and after the last swap are already in their final positions.
    unsorted_count = last_swap_index;
    ++pass_count;
  }

  return pass_count;
}

/*
 * Bubble sorts the values, writing each adjacent pair back in order with
 * conditional expressions. Returns the number of pairs that were out of order.
 */
size_t bubble_sort_with_branchless_swap(int32_t *values, size_t value_count) {
  size_t swap_count = 0;

  for (size_t unsorted_count = value_count; unsorted_count > 1;
       --unsorted_count) {
    for (size_t i = 1; i < unsorted_count; ++i) {
      int32_t left_value = values[i - 1];
      int32_t right_value = values[i];

      values[i - 1] = left_value < right_value ? left_value : right_value;
      values[i] = left_value < right_value ? right_value : left_value;
      swap_count += (size_t)(left_value > right_value);
    }
  }

  return swap_count;
}

/*
 * Bubble sorts the values with one pass per recursive call.
 * Returns swap_count plus the number of swaps made.
 */
size_t bubble_sort_with_tail_recursion(int32_t *values, size_t value_count,
                                       size_t swap_count) {
  if (value_count < 2) {
    return swap_count;
  }

  for (size_t i = 1; i < value_count; ++i) {
    if (values[i - 1] > values[i]) {
      int32_t swapped_value = values[i - 1];
      values[i - 1] = values[i];
      values[i] = swapped_value;
      ++swap_count;
    }
  }

  return bubble_sort_with_tail_recursion(values, value_count - 1, swap_count);
}

/*
 * Runs every bubble sort variant on the same generated values.
 * Returns an exit code derived from the work counts and the sorted values.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  int32_t value_sets[VARIANT_COUNT][VALUE_COUNT];

  for (size_t variant_index = 0; variant_index < VARIANT_COUNT;
       ++variant_index) {
    for (size_t i = 0; i < VALUE_COUNT; ++i) {
      uint32_t mixed_value = (uint32_t)i * VALUE_STRIDE + seed;
      value_sets[variant_index][i] =
          (int32_t)(mixed_value % VALUE_MODULUS) - VALUE_BIAS;
    }
  }

  size_t total_work = bubble_sort_with_full_passes(value_sets[0], VALUE_COUNT);
  total_work += bubble_sort_with_early_exit(value_sets[1], VALUE_COUNT);
  total_work += bubble_sort_with_last_swap_bound(value_sets[2], VALUE_COUNT);
  total_work += bubble_sort_with_branchless_swap(value_sets[3], VALUE_COUNT);
  total_work += bubble_sort_with_tail_recursion(value_sets[4], VALUE_COUNT, 0);

  uint32_t value_digest = (uint32_t)total_work;

  for (size_t variant_index = 0; variant_index < VARIANT_COUNT;
       ++variant_index) {
    for (size_t i = 0; i < VALUE_COUNT; ++i) {
      value_digest = value_digest * DIGEST_MULTIPLIER +
                     (uint32_t)value_sets[variant_index][i];
    }
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
