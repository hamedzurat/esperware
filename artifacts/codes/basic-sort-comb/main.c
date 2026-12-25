// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define GAP_SHRINK_NUMERATOR 10u
#define GAP_SHRINK_DENOMINATOR 13u
#define RULE_OF_ELEVEN_GAP 11
#define SHIFT_SHRINK_WEIGHT 3u
#define RULE_OF_ELEVEN_WEIGHT 5u
#define GAP_TABLE_WEIGHT 7u
#define BRANCHLESS_SWAP_WEIGHT 11u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts the values with comb sort, shrinking the gap by 10/13 each pass.
 * Returns the number of swaps made.
 */
size_t comb_sort_divide_shrink(int32_t *values, size_t count) {
  size_t gap = count;
  size_t swap_count = 0;
  int has_swapped = 1;

  while (gap > 1 || has_swapped) {
    if (gap > 1) {
      gap = gap * GAP_SHRINK_NUMERATOR / GAP_SHRINK_DENOMINATOR;
    }

    has_swapped = 0;

    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved_value = values[i];

        values[i] = values[i + gap];
        values[i + gap] = saved_value;
        has_swapped = 1;
        ++swap_count;
      }
    }
  }

  return swap_count;
}

/*
 * Sorts the values with comb sort, shrinking the gap to about three quarters
 * each pass. Returns the number of passes made.
 */
size_t comb_sort_shift_shrink(int32_t *values, size_t count) {
  size_t gap = count;
  size_t pass_count = 0;
  int has_swapped = 1;

  while (gap > 1 || has_swapped) {
    if (gap > 1) {
      gap = (gap >> 1) + (gap >> 2);
    }

    has_swapped = 0;

    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved_value = values[i];

        values[i] = values[i + gap];
        values[i + gap] = saved_value;
        has_swapped = 1;
      }
    }

    ++pass_count;
  }

  return pass_count;
}

/*
 * Sorts the values with comb sort, using the rule of eleven for gaps of 9
 * and 10. Returns the sum of the gaps used.
 */
size_t comb_sort_rule_of_eleven(int32_t *values, size_t count) {
  size_t gap = count;
  size_t gap_sum = 0;
  int has_swapped = 1;

  while (gap > 1 || has_swapped) {
    if (gap > 1) {
      gap = gap * GAP_SHRINK_NUMERATOR / GAP_SHRINK_DENOMINATOR;

      if (gap == 9 || gap == 10) {
        gap = RULE_OF_ELEVEN_GAP;
      }
    }

    gap_sum += gap;
    has_swapped = 0;

    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved_value = values[i];

        values[i] = values[i + gap];
        values[i + gap] = saved_value;
        has_swapped = 1;
      }
    }
  }

  return gap_sum;
}

/*
 * Sorts the values with comb sort, taking each gap from a fixed table.
 * Returns the number of swaps made.
 */
size_t comb_sort_gap_table(int32_t *values, size_t count) {
  const size_t gaps[] = {48, 36, 27, 20, 15, 11, 8, 6, 4, 3, 2, 1};
  const size_t gap_count = sizeof gaps / sizeof gaps[0];
  size_t gap_index = 0;
  size_t swap_count = 0;
  int has_swapped = 1;

  while (gap_index + 1 < gap_count || has_swapped) {
    size_t gap = gaps[gap_index];

    has_swapped = 0;

    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved_value = values[i];

        values[i] = values[i + gap];
        values[i + gap] = saved_value;
        has_swapped = 1;
        ++swap_count;
      }
    }

    if (gap_index + 1 < gap_count) {
      ++gap_index;
    }
  }

  return swap_count;
}

/*
 * Sorts the values with comb sort, writing each pair back with branchless
 * selects. Returns the number of pairs that were out of order.
 */
size_t comb_sort_branchless_swap(int32_t *values, size_t count) {
  size_t gap = count;
  size_t swap_count = 0;
  int has_swapped = 1;

  while (gap > 1 || has_swapped) {
    if (gap > 1) {
      gap = gap * GAP_SHRINK_NUMERATOR / GAP_SHRINK_DENOMINATOR;
    }

    has_swapped = 0;

    for (size_t i = 0; i + gap < count; ++i) {
      int32_t left_value = values[i];
      int32_t right_value = values[i + gap];
      int is_out_of_order = left_value > right_value;

      values[i] = is_out_of_order ? right_value : left_value;
      values[i + gap] = is_out_of_order ? left_value : right_value;
      has_swapped |= is_out_of_order;
      swap_count += (size_t)is_out_of_order;
    }
  }

  return swap_count;
}

/*
 * Runs every comb sort variant on the same generated values.
 * Returns an exit code derived from the work counts and the sorted values.
 */
int main(int argc, char **argv) {
  int32_t divide_shrink_values[VALUE_COUNT];
  int32_t shift_shrink_values[VALUE_COUNT];
  int32_t rule_of_eleven_values[VALUE_COUNT];
  int32_t gap_table_values[VALUE_COUNT];
  int32_t branchless_swap_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value =
        (int32_t)(((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS) -
        VALUE_BIAS;

    divide_shrink_values[i] = value;
    shift_shrink_values[i] = value;
    rule_of_eleven_values[i] = value;
    gap_table_values[i] = value;
    branchless_swap_values[i] = value;
  }

  size_t total_work =
      comb_sort_divide_shrink(divide_shrink_values, VALUE_COUNT);

  total_work += comb_sort_shift_shrink(shift_shrink_values, VALUE_COUNT) *
                SHIFT_SHRINK_WEIGHT;
  total_work += comb_sort_rule_of_eleven(rule_of_eleven_values, VALUE_COUNT) *
                RULE_OF_ELEVEN_WEIGHT;
  total_work +=
      comb_sort_gap_table(gap_table_values, VALUE_COUNT) * GAP_TABLE_WEIGHT;
  total_work += comb_sort_branchless_swap(branchless_swap_values, VALUE_COUNT) *
                BRANCHLESS_SWAP_WEIGHT;

  uint32_t value_digest = (uint32_t)total_work;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)divide_shrink_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)shift_shrink_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)rule_of_eleven_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)gap_table_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)branchless_swap_values[i];
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
