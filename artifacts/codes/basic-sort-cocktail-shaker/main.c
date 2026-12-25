// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define EARLY_EXIT_WEIGHT 3u
#define LAST_SWAP_WEIGHT 5u
#define BRANCHLESS_WEIGHT 7u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts the values with a cocktail shaker that always runs half the count in
 * rounds. Returns the number of swaps made.
 */
size_t cocktail_sort_full_range(int32_t *values, size_t count) {
  size_t swap_count = 0;

  for (size_t round_index = 0; round_index < count / 2; ++round_index) {
    for (size_t i = 1; i < count; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t saved_value = values[i - 1];

        values[i - 1] = values[i];
        values[i] = saved_value;
        ++swap_count;
      }
    }

    for (size_t i = count - 1; i > 0; --i) {
      if (values[i - 1] > values[i]) {
        int32_t saved_value = values[i - 1];

        values[i - 1] = values[i];
        values[i] = saved_value;
        ++swap_count;
      }
    }
  }

  return swap_count;
}

/*
 * Sorts the values with a cocktail shaker that stops after a round with no
 * swaps. Returns the number of passes made.
 */
size_t cocktail_sort_early_exit(int32_t *values, size_t count) {
  size_t pass_count = 0;
  int has_swapped = 1;
  size_t range_begin = 0;
  size_t range_end = count;

  while (has_swapped && range_end - range_begin > 1) {
    has_swapped = 0;

    for (size_t i = range_begin + 1; i < range_end; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t saved_value = values[i - 1];

        values[i - 1] = values[i];
        values[i] = saved_value;
        has_swapped = 1;
      }
    }

    ++pass_count;

    if (!has_swapped) {
      break;
    }

    has_swapped = 0;

    for (size_t i = range_end - 1; i > range_begin; --i) {
      if (values[i - 1] > values[i]) {
        int32_t saved_value = values[i - 1];

        values[i - 1] = values[i];
        values[i] = saved_value;
        has_swapped = 1;
      }
    }

    ++pass_count;
    ++range_begin;
    --range_end;
  }

  return pass_count;
}

/*
 * Sorts the values with a cocktail shaker that shrinks the range to the last
 * swap in each direction. Returns the number of comparisons made.
 */
size_t cocktail_sort_last_swap(int32_t *values, size_t count) {
  size_t range_begin = 0;
  size_t last_index = count > 0 ? count - 1 : 0;
  size_t comparison_count = 0;

  while (range_begin < last_index) {
    size_t last_swap_index = range_begin;

    for (size_t i = range_begin; i < last_index; ++i) {
      if (values[i] > values[i + 1]) {
        int32_t saved_value = values[i];

        values[i] = values[i + 1];
        values[i + 1] = saved_value;
        last_swap_index = i;
      }

      ++comparison_count;
    }

    last_index = last_swap_index;

    for (size_t i = last_index; i > range_begin; --i) {
      if (values[i - 1] > values[i]) {
        int32_t saved_value = values[i - 1];

        values[i - 1] = values[i];
        values[i] = saved_value;
        last_swap_index = i;
      }

      ++comparison_count;
    }

    range_begin = last_swap_index;
  }

  return comparison_count;
}

/*
 * Sorts the values with a cocktail shaker that writes each pair back with
 * conditional selects. Returns the number of pairs that were out of order.
 */
size_t cocktail_sort_branchless(int32_t *values, size_t count) {
  size_t swap_count = 0;
  size_t range_begin = 0;
  size_t range_end = count;

  while (range_end - range_begin > 1) {
    for (size_t i = range_begin + 1; i < range_end; ++i) {
      int32_t left_value = values[i - 1];
      int32_t right_value = values[i];

      values[i - 1] = left_value > right_value ? right_value : left_value;
      values[i] = left_value > right_value ? left_value : right_value;
      swap_count += (size_t)(left_value > right_value);
    }

    for (size_t i = range_end - 1; i > range_begin; --i) {
      int32_t left_value = values[i - 1];
      int32_t right_value = values[i];

      values[i - 1] = left_value > right_value ? right_value : left_value;
      values[i] = left_value > right_value ? left_value : right_value;
      swap_count += (size_t)(left_value > right_value);
    }

    ++range_begin;
    --range_end;
  }

  return swap_count;
}

/*
 * Runs every cocktail shaker variant on the same generated values.
 * Returns an exit code derived from the work counts and the sorted values.
 */
int main(int argc, char **argv) {
  int32_t full_range_values[VALUE_COUNT];
  int32_t early_exit_values[VALUE_COUNT];
  int32_t last_swap_values[VALUE_COUNT];
  int32_t branchless_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value =
        (int32_t)(((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS) -
        VALUE_BIAS;

    full_range_values[i] = value;
    early_exit_values[i] = value;
    last_swap_values[i] = value;
    branchless_values[i] = value;
  }

  size_t total_work = cocktail_sort_full_range(full_range_values, VALUE_COUNT);

  total_work += cocktail_sort_early_exit(early_exit_values, VALUE_COUNT) *
                EARLY_EXIT_WEIGHT;
  total_work +=
      cocktail_sort_last_swap(last_swap_values, VALUE_COUNT) * LAST_SWAP_WEIGHT;
  total_work += cocktail_sort_branchless(branchless_values, VALUE_COUNT) *
                BRANCHLESS_WEIGHT;

  uint32_t value_digest = (uint32_t)total_work;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)full_range_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)early_exit_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)last_swap_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)branchless_values[i];
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
