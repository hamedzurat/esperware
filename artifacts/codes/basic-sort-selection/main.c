// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define SEED_STRIDE 11u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define KEY_MODULUS 8u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t key;
  uint32_t tag;
} SortItem;

/*
 * Sorts values by selecting the minimum of each suffix and swapping it into
 * place. Returns nothing.
 */
void selection_sort_swap(int32_t *values, size_t value_count) {
  for (size_t i = 0; i + 1 < value_count; ++i) {
    size_t min_index = i;
    for (size_t j = i + 1; j < value_count; ++j) {
      if (values[j] < values[min_index]) {
        min_index = j;
      }
    }

    if (min_index != i) {
      int32_t swapped_value = values[i];
      values[i] = values[min_index];
      values[min_index] = swapped_value;
    }
  }
}

/*
 * Sorts values by selecting each suffix minimum with conditional expressions
 * instead of branches. Returns nothing.
 */
void selection_sort_branchless(int32_t *values, size_t value_count) {
  for (size_t i = 0; i + 1 < value_count; ++i) {
    size_t min_index = i;
    int32_t smallest_value = values[i];
    for (size_t j = i + 1; j < value_count; ++j) {
      int32_t current_value = values[j];
      min_index = current_value < smallest_value ? j : min_index;
      smallest_value =
          current_value < smallest_value ? current_value : smallest_value;
    }

    values[min_index] = values[i];
    values[i] = smallest_value;
  }
}

/*
 * Sorts values by selecting the minimum and maximum from both ends inward.
 * Returns nothing.
 */
void selection_sort_double_ended(int32_t *values, size_t value_count) {
  size_t left_index = 0;
  size_t right_index = value_count;
  while (right_index - left_index > 1) {
    size_t min_index = left_index;
    size_t max_index = left_index;
    for (size_t i = left_index + 1; i < right_index; ++i) {
      if (values[i] < values[min_index]) {
        min_index = i;
      }

      if (values[i] > values[max_index]) {
        max_index = i;
      }
    }

    --right_index;
    int32_t smallest_value = values[min_index];
    values[min_index] = values[left_index];
    values[left_index] = smallest_value;
    if (max_index == left_index) {
      // The first swap moved the maximum to min_index.
      max_index = min_index;
    }

    int32_t largest_value = values[max_index];
    values[max_index] = values[right_index];
    values[right_index] = largest_value;
    ++left_index;
  }
}

/*
 * Sorts items by key, shifting the others right so equal keys keep their order.
 * Returns nothing.
 */
void selection_sort_stable_shift(SortItem *items, size_t item_count) {
  for (size_t i = 0; i + 1 < item_count; ++i) {
    size_t min_index = i;
    for (size_t j = i + 1; j < item_count; ++j) {
      if (items[j].key < items[min_index].key) {
        min_index = j;
      }
    }

    SortItem smallest_item = items[min_index];
    for (size_t k = min_index; k > i; --k) {
      items[k] = items[k - 1];
    }

    items[i] = smallest_item;
  }
}

/*
 * Sorts values by moving the minimum to the front, then recursing on the rest.
 * Returns nothing.
 */
void selection_sort_tail_recursive(int32_t *values, size_t value_count) {
  if (value_count < 2) {
    return;
  }

  size_t min_index = 0;
  for (size_t i = 1; i < value_count; ++i) {
    if (values[i] < values[min_index]) {
      min_index = i;
    }
  }

  int32_t swapped_value = values[0];
  values[0] = values[min_index];
  values[min_index] = swapped_value;
  selection_sort_tail_recursive(values + 1, value_count - 1);
}

/*
 * Runs every selection sort variant on generated values and digests the
 * results. Returns an exit code derived from the digest.
 */
int main(int argc, char **argv) {
  int32_t swap_values[VALUE_COUNT];
  int32_t branchless_values[VALUE_COUNT];
  int32_t double_ended_values[VALUE_COUNT];
  int32_t recursive_values[VALUE_COUNT];
  SortItem items[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t mixed_value =
        ((uint32_t)i * VALUE_STRIDE + seed * SEED_STRIDE) % VALUE_MODULUS;
    int32_t base_value = (int32_t)mixed_value - VALUE_BIAS;
    swap_values[i] = base_value;
    branchless_values[i] = base_value;
    double_ended_values[i] = base_value;
    recursive_values[i] = base_value;
    items[i].key = (int32_t)(mixed_value % KEY_MODULUS);
    items[i].tag = (uint32_t)i;
  }

  selection_sort_swap(swap_values, VALUE_COUNT);
  selection_sort_branchless(branchless_values, VALUE_COUNT);
  selection_sort_double_ended(double_ended_values, VALUE_COUNT);
  selection_sort_stable_shift(items, VALUE_COUNT);
  selection_sort_tail_recursive(recursive_values, VALUE_COUNT);

  uint32_t value_digest = 0;
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest = value_digest * DIGEST_MULTIPLIER + (uint32_t)swap_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)branchless_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)double_ended_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)recursive_values[i];
    value_digest = value_digest * DIGEST_MULTIPLIER + (uint32_t)items[i].key +
                   items[i].tag;
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
