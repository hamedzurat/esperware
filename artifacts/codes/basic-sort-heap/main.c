// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define MIX_STRIDE 53u
#define MIX_SEED_MULTIPLIER 13u
#define MIX_MODULUS 97u
#define VALUE_BIAS 48
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu
#define SMALLEST_SELECTION_COUNT 8

/*
 * Sorts the values with heap sort, sifting each element down with a loop.
 */
void heap_sort_iterative(int32_t *values, size_t count) {
  size_t start_index = count / 2;
  size_t end_index = count;

  while (end_index > 1) {
    if (start_index > 0) {
      --start_index;
    } else {
      --end_index;

      int32_t top_value = values[0];

      values[0] = values[end_index];
      values[end_index] = top_value;
    }

    size_t root_index = start_index;

    while (root_index < end_index / 2) {
      size_t child_index = 2 * root_index + 1;

      if (child_index + 1 < end_index &&
          values[child_index] < values[child_index + 1]) {
        ++child_index;
      }

      if (values[root_index] >= values[child_index]) {
        break;
      }

      int32_t saved_value = values[root_index];

      values[root_index] = values[child_index];
      values[child_index] = saved_value;
      root_index = child_index;
    }
  }
}

/*
 * Sifts the value at root down the max heap of the first count values, using
 * recursion.
 */
void sift_down_tail_recursive(int32_t *values, size_t root_index,
                              size_t count) {
  if (root_index >= count / 2) {
    return;
  }

  size_t child_index = 2 * root_index + 1;

  if (child_index + 1 < count &&
      values[child_index] < values[child_index + 1]) {
    ++child_index;
  }

  if (values[root_index] >= values[child_index]) {
    return;
  }

  int32_t saved_value = values[root_index];

  values[root_index] = values[child_index];
  values[child_index] = saved_value;
  sift_down_tail_recursive(values, child_index, count);
}

/*
 * Sorts the values with heap sort, sifting down with the recursive helper.
 */
void heap_sort_recursive(int32_t *values, size_t count) {
  for (size_t start_index = count / 2; start_index > 0; --start_index) {
    sift_down_tail_recursive(values, start_index - 1, count);
  }

  for (size_t end_index = count; end_index > 1; --end_index) {
    int32_t top_value = values[0];

    values[0] = values[end_index - 1];
    values[end_index - 1] = top_value;
    sift_down_tail_recursive(values, 0, end_index - 1);
  }
}

/*
 * Sorts the values with heap sort, sifting down bottom up and then carrying the
 * value back up.
 */
void heap_sort_bottom_up(int32_t *values, size_t count) {
  size_t start_index = count / 2;
  size_t end_index = count;

  while (end_index > 1) {
    if (start_index > 0) {
      --start_index;
    } else {
      --end_index;

      int32_t top_value = values[0];

      values[0] = values[end_index];
      values[end_index] = top_value;
    }

    size_t node_index = start_index;

    while (node_index < end_index / 2) {
      size_t child_index = 2 * node_index + 1;

      if (child_index + 1 < end_index &&
          values[child_index] < values[child_index + 1]) {
        ++child_index;
      }

      node_index = child_index;
    }

    while (values[node_index] < values[start_index]) {
      node_index = (node_index - 1) / 2;
    }

    int32_t carried_value = values[node_index];

    values[node_index] = values[start_index];

    while (node_index > start_index) {
      node_index = (node_index - 1) / 2;

      int32_t saved_value = values[node_index];

      values[node_index] = carried_value;
      carried_value = saved_value;
    }
  }
}

/*
 * Keeps the smallest keep_count values in a max heap stored in smallest_values.
 * Returns the number of values kept, which is the smaller of count and
 * keep_count.
 */
size_t heap_select_smallest_values(const int32_t *input_values, size_t count,
                                   int32_t *smallest_values,
                                   size_t keep_count) {
  size_t kept_count = 0;

  for (size_t input_index = 0; input_index < count; ++input_index) {
    if (kept_count < keep_count) {
      smallest_values[kept_count] = input_values[input_index];
      ++kept_count;

      size_t child_index = kept_count - 1;

      while (child_index > 0) {
        size_t parent_index = (child_index - 1) / 2;

        if (smallest_values[parent_index] >= smallest_values[child_index]) {
          break;
        }

        int32_t saved_value = smallest_values[parent_index];

        smallest_values[parent_index] = smallest_values[child_index];
        smallest_values[child_index] = saved_value;
        child_index = parent_index;
      }
    } else if (keep_count > 0 &&
               input_values[input_index] < smallest_values[0]) {
      smallest_values[0] = input_values[input_index];

      size_t root_index = 0;

      while (2 * root_index + 1 < kept_count) {
        size_t child_index = 2 * root_index + 1;

        if (child_index + 1 < kept_count &&
            smallest_values[child_index] < smallest_values[child_index + 1]) {
          ++child_index;
        }

        if (smallest_values[root_index] >= smallest_values[child_index]) {
          break;
        }

        int32_t saved_value = smallest_values[root_index];

        smallest_values[root_index] = smallest_values[child_index];
        smallest_values[child_index] = saved_value;
        root_index = child_index;
      }
    }
  }

  return kept_count;
}

/*
 * Runs every heap sort variant on the same generated values.
 * Returns an exit code derived from the sorted values and the first argument
 * byte.
 */
int main(int argc, char **argv) {
  int32_t iterative_values[VALUE_COUNT];
  int32_t recursive_values[VALUE_COUNT];
  int32_t bottom_up_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t mixed_value =
        ((uint32_t)i * MIX_STRIDE + seed * MIX_SEED_MULTIPLIER) % MIX_MODULUS;
    int32_t value = (int32_t)mixed_value - VALUE_BIAS;

    iterative_values[i] = value;
    recursive_values[i] = value;
    bottom_up_values[i] = value;
  }

  heap_sort_iterative(iterative_values, VALUE_COUNT);
  heap_sort_recursive(recursive_values, VALUE_COUNT);
  heap_sort_bottom_up(bottom_up_values, VALUE_COUNT);

  uint32_t value_digest = 0;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)iterative_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)recursive_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)bottom_up_values[i];
  }

  int32_t smallest_values[SMALLEST_SELECTION_COUNT];
  size_t kept_count = heap_select_smallest_values(
      bottom_up_values, VALUE_COUNT, smallest_values, SMALLEST_SELECTION_COUNT);

  for (size_t i = 0; i < kept_count; ++i) {
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)smallest_values[i];
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
