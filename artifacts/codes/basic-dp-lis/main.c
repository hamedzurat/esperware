// @esw loop array signed char bits
#include <stddef.h>
#include <stdint.h>

#define MAX_VALUE_COUNT 64u
#define MAX_TREE_SIZE (MAX_VALUE_COUNT + 1u)
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define TEST_VALUE_COUNT 48u
#define TEST_VALUE_MASK 0x3fu
#define TEST_VALUE_BIAS 20
#define SEED_ARGC_MULTIPLIER 53u
#define EXIT_CODE_MASK 0x7fu

/*
 * Computes the longest increasing subsequence length by pulling from every
 * earlier index. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t longest_increasing_subsequence_pull_quadratic(const int32_t *values,
                                                       size_t value_count) {
  uint32_t longest_lengths[MAX_VALUE_COUNT];
  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t current_length = 1u;
    int32_t current_value = values[i];

    for (size_t j = 0; j < i; ++j) {
      if (values[j] < current_value &&
          longest_lengths[j] + 1u > current_length) {
        current_length = longest_lengths[j] + 1u;
      }
    }

    longest_lengths[i] = current_length;

    if (current_length > best_length) {
      best_length = current_length;
    }
  }

  return best_length;
}

/*
 * Computes the longest increasing subsequence length by pushing lengths forward
 * to later indices. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t longest_increasing_subsequence_push_quadratic(const int32_t *values,
                                                       size_t value_count) {
  uint32_t longest_lengths[MAX_VALUE_COUNT];

  for (size_t i = 0; i < value_count; ++i) {
    longest_lengths[i] = 1u;
  }

  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t next_length = longest_lengths[i] + 1u;
    int32_t current_value = values[i];

    if (longest_lengths[i] > best_length) {
      best_length = longest_lengths[i];
    }

    for (size_t j = i + 1u; j < value_count; ++j) {
      if (values[j] > current_value && next_length > longest_lengths[j]) {
        longest_lengths[j] = next_length;
      }
    }
  }

  return best_length;
}

/*
 * Computes the longest increasing subsequence length with a branchless
 * quadratic update. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t
longest_increasing_subsequence_branchless_quadratic(const int32_t *values,
                                                    size_t value_count) {
  uint32_t longest_lengths[MAX_VALUE_COUNT];
  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t current_length = 1u;
    int32_t current_value = values[i];

    for (size_t j = 0; j < i; ++j) {
      uint32_t candidate_length = longest_lengths[j] + 1u;
      uint32_t length_mask = 0u - (uint32_t)(values[j] < current_value &&
                                             candidate_length > current_length);
      current_length ^= (current_length ^ candidate_length) & length_mask;
    }

    longest_lengths[i] = current_length;
    uint32_t best_mask = 0u - (uint32_t)(current_length > best_length);
    best_length ^= (best_length ^ current_length) & best_mask;
  }

  return best_length;
}

/*
 * Computes the longest increasing subsequence length with pointer walks over
 * the values and lengths. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t longest_increasing_subsequence_pointer_quadratic(const int32_t *values,
                                                          size_t value_count) {
  uint32_t longest_lengths[MAX_VALUE_COUNT];
  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t current_length = 1u;
    int32_t current_value = values[i];
    const int32_t *value_pointer = values;
    const uint32_t *length_pointer = longest_lengths;
    const uint32_t *end_pointer = longest_lengths + i;

    while (length_pointer != end_pointer) {
      if (*value_pointer < current_value &&
          *length_pointer + 1u > current_length) {
        current_length = *length_pointer + 1u;
      }

      ++value_pointer;
      ++length_pointer;
    }

    longest_lengths[i] = current_length;

    if (current_length > best_length) {
      best_length = current_length;
    }
  }

  return best_length;
}

/*
 * Computes the longest increasing subsequence length with patience sorting and
 * binary search. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t
longest_increasing_subsequence_patience_binary_search(const int32_t *values,
                                                      size_t value_count) {
  int32_t tails[MAX_VALUE_COUNT];
  size_t tail_count = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    int32_t value = values[i];
    size_t search_low = 0u;
    size_t search_high = tail_count;

    while (search_low < search_high) {
      size_t search_middle = search_low + (search_high - search_low) / 2u;

      if (tails[search_middle] < value) {
        search_low = search_middle + 1u;
      } else {
        search_high = search_middle;
      }
    }

    tails[search_low] = value;

    if (search_low == tail_count) {
      ++tail_count;
    }
  }

  return (uint32_t)tail_count;
}

/*
 * Computes the longest increasing subsequence length with patience sorting and
 * a branchless binary search. Returns the length of the longest strictly
 * increasing subsequence.
 */
uint32_t longest_increasing_subsequence_patience_branchless_binary_search(
    const int32_t *values, size_t value_count) {
  int32_t tails[MAX_VALUE_COUNT];
  size_t tail_count = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    int32_t value = values[i];
    size_t base_index = 0u;
    size_t remaining_count = tail_count;

    while (remaining_count > 1u) {
      size_t half_count = remaining_count / 2u;
      base_index +=
          (size_t)(tails[base_index + half_count] < value) * half_count;
      remaining_count -= half_count;
    }

    size_t insert_position = base_index + (size_t)(remaining_count > 0u &&
                                                   tails[base_index] < value);
    tails[insert_position] = value;
    tail_count += (size_t)(insert_position == tail_count);
  }

  return (uint32_t)tail_count;
}

/*
 * Computes the longest non-decreasing subsequence length with patience sorting
 * and binary search. Returns the length of the longest non-decreasing
 * subsequence.
 */
uint32_t
longest_increasing_subsequence_patience_non_decreasing(const int32_t *values,
                                                       size_t value_count) {
  int32_t tails[MAX_VALUE_COUNT];
  size_t tail_count = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    int32_t value = values[i];
    size_t search_low = 0u;
    size_t search_high = tail_count;

    while (search_low < search_high) {
      size_t search_middle = search_low + (search_high - search_low) / 2u;

      if (tails[search_middle] <= value) {
        search_low = search_middle + 1u;
      } else {
        search_high = search_middle;
      }
    }

    tails[search_low] = value;

    if (search_low == tail_count) {
      ++tail_count;
    }
  }

  return (uint32_t)tail_count;
}

/*
 * Computes the longest increasing subsequence with patience sorting, then sums
 * the values along one such subsequence. Returns the subsequence length plus
 * the sum of its values.
 */
uint32_t
longest_increasing_subsequence_patience_reconstruct_sum(const int32_t *values,
                                                        size_t value_count) {
  size_t tail_indices[MAX_VALUE_COUNT];
  size_t previous_indices[MAX_VALUE_COUNT];
  size_t tail_count = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    int32_t value = values[i];
    size_t search_low = 0u;
    size_t search_high = tail_count;

    while (search_low < search_high) {
      size_t search_middle = search_low + (search_high - search_low) / 2u;

      if (values[tail_indices[search_middle]] < value) {
        search_low = search_middle + 1u;
      } else {
        search_high = search_middle;
      }
    }

    previous_indices[i] =
        search_low > 0u ? tail_indices[search_low - 1u] : value_count;
    tail_indices[search_low] = i;

    if (search_low == tail_count) {
      ++tail_count;
    }
  }

  uint32_t accumulated_sum = (uint32_t)tail_count;

  if (tail_count > 0u) {
    size_t current_index = tail_indices[tail_count - 1u];

    while (current_index < value_count) {
      accumulated_sum += (uint32_t)values[current_index];
      current_index = previous_indices[current_index];
    }
  }

  return accumulated_sum;
}

/*
 * Raises the stored maximum at every Fenwick tree node that covers the given
 * index. Does not return a value.
 */
static void fenwick_update_maximum(uint32_t *tree, size_t tree_size,
                                   size_t tree_index, uint32_t value) {
  while (tree_index <= tree_size) {
    if (value > tree[tree_index]) {
      tree[tree_index] = value;
    }

    tree_index += tree_index & (0u - tree_index);
  }
}

/*
 * Returns the maximum stored over the Fenwick tree prefix ending at the given
 * index. Returns 0 if the prefix is empty.
 */
static uint32_t fenwick_query_maximum(const uint32_t *tree, size_t tree_index) {
  uint32_t result = 0u;

  while (tree_index > 0u) {
    if (tree[tree_index] > result) {
      result = tree[tree_index];
    }

    tree_index -= tree_index & (0u - tree_index);
  }

  return result;
}

/*
 * Computes the longest increasing subsequence length with a Fenwick tree over
 * value ranks. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t
longest_increasing_subsequence_fenwick_prefix_maximum(const int32_t *values,
                                                      size_t value_count) {
  uint32_t binary_indexed_tree[MAX_TREE_SIZE];

  for (size_t i = 0; i <= value_count; ++i) {
    binary_indexed_tree[i] = 0u;
  }

  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    size_t value_rank = 1u;
    int32_t current_value = values[i];

    for (size_t j = 0; j < value_count; ++j) {
      if (values[j] < current_value) {
        ++value_rank;
      }
    }

    uint32_t current_length =
        fenwick_query_maximum(binary_indexed_tree, value_rank - 1u) + 1u;
    fenwick_update_maximum(binary_indexed_tree, value_count, value_rank,
                           current_length);

    if (current_length > best_length) {
      best_length = current_length;
    }
  }

  return best_length;
}

/*
 * Computes the longest increasing subsequence length by scanning from the last
 * index to the first. Returns the length of the longest strictly increasing
 * subsequence.
 */
uint32_t
longest_increasing_subsequence_right_to_left_scan(const int32_t *values,
                                                  size_t value_count) {
  uint32_t longest_lengths[MAX_VALUE_COUNT];
  uint32_t best_length = 0u;

  for (size_t i = value_count; i > 0u; --i) {
    size_t index = i - 1u;
    uint32_t current_length = 1u;
    int32_t current_value = values[index];

    for (size_t j = index + 1u; j < value_count; ++j) {
      if (values[j] < current_value &&
          longest_lengths[j] + 1u > current_length) {
        current_length = longest_lengths[j] + 1u;
      }
    }

    longest_lengths[index] = current_length;

    if (current_length > best_length) {
      best_length = current_length;
    }
  }

  return best_length;
}

/*
 * Computes the longest bitonic subsequence length, which rises to a peak and
 * then falls. Returns the length of the longest bitonic subsequence.
 */
uint32_t
longest_increasing_subsequence_bitonic_peak_length(const int32_t *values,
                                                   size_t value_count) {
  uint32_t increasing_lengths[MAX_VALUE_COUNT];
  uint32_t decreasing_lengths[MAX_VALUE_COUNT];

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t current_length = 1u;

    for (size_t j = 0; j < i; ++j) {
      if (values[j] < values[i] &&
          increasing_lengths[j] + 1u > current_length) {
        current_length = increasing_lengths[j] + 1u;
      }
    }

    increasing_lengths[i] = current_length;
  }

  for (size_t i = value_count; i > 0u; --i) {
    size_t index = i - 1u;
    uint32_t current_length = 1u;

    for (size_t j = index + 1u; j < value_count; ++j) {
      if (values[j] < values[index] &&
          decreasing_lengths[j] + 1u > current_length) {
        current_length = decreasing_lengths[j] + 1u;
      }
    }

    decreasing_lengths[index] = current_length;
  }

  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t bitonic_length =
        increasing_lengths[i] + decreasing_lengths[i] - 1u;

    if (bitonic_length > best_length) {
      best_length = bitonic_length;
    }
  }

  return best_length;
}

/*
 * Returns the longest increasing run starting at the given index, using memo
 * for earlier results. Returns the length of the longest increasing subsequence
 * that starts at index.
 */
static uint32_t longest_increasing_subsequence_memo_from(const int32_t *values,
                                                         size_t value_count,
                                                         size_t start_index,
                                                         uint32_t *memo) {
  if (memo[start_index] != 0u) {
    return memo[start_index];
  }

  uint32_t best_length = 1u;
  int32_t current_value = values[start_index];

  for (size_t j = start_index + 1u; j < value_count; ++j) {
    if (values[j] > current_value) {
      uint32_t candidate_length = longest_increasing_subsequence_memo_from(
                                      values, value_count, j, memo) +
                                  1u;

      if (candidate_length > best_length) {
        best_length = candidate_length;
      }
    }
  }

  memo[start_index] = best_length;

  return best_length;
}

/*
 * Computes the longest increasing subsequence length with recursion and a memo
 * table. Returns the length of the longest strictly increasing subsequence.
 */
uint32_t longest_increasing_subsequence_memo_recursive(const int32_t *values,
                                                       size_t value_count) {
  uint32_t memo[MAX_VALUE_COUNT];

  for (size_t i = 0; i < value_count; ++i) {
    memo[i] = 0u;
  }

  uint32_t best_length = 0u;

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t candidate_length =
        longest_increasing_subsequence_memo_from(values, value_count, i, memo);

    if (candidate_length > best_length) {
      best_length = candidate_length;
    }
  }

  return best_length;
}

/*
 * Finds the longest run of consecutive strictly increasing samples, such as a
 * steadily rising signal level. Returns the length of the longest contiguous
 * increasing run.
 */
uint32_t longest_increasing_run_length(const int32_t *samples,
                                       size_t sample_count) {
  if (sample_count == 0u) {
    return 0u;
  }

  uint32_t longest_run = 1u;
  uint32_t current_run = 1u;

  for (size_t index = 1u; index < sample_count; ++index) {
    if (samples[index] > samples[index - 1u]) {
      ++current_run;

      if (current_run > longest_run) {
        longest_run = current_run;
      }
    } else {
      current_run = 1u;
    }
  }

  return longest_run;
}

/*
 * Generates test values from the program arguments, runs every variant, and
 * sums the results. Returns an exit code derived from the sum of the results.
 */
int main(int argc, char **argv) {
  int32_t values[TEST_VALUE_COUNT];
  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEST_VALUE_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    values[i] = (int32_t)((seed >> 16u) & TEST_VALUE_MASK) - TEST_VALUE_BIAS;
  }

  uint32_t accumulated_sum = 0u;
  accumulated_sum +=
      longest_increasing_subsequence_pull_quadratic(values, TEST_VALUE_COUNT);
  accumulated_sum +=
      longest_increasing_subsequence_push_quadratic(values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_branchless_quadratic(
      values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_pointer_quadratic(
      values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_patience_binary_search(
      values, TEST_VALUE_COUNT);
  accumulated_sum +=
      longest_increasing_subsequence_patience_branchless_binary_search(
          values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_patience_non_decreasing(
      values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_patience_reconstruct_sum(
      values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_fenwick_prefix_maximum(
      values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_right_to_left_scan(
      values, TEST_VALUE_COUNT);
  accumulated_sum += longest_increasing_subsequence_bitonic_peak_length(
      values, TEST_VALUE_COUNT);
  accumulated_sum +=
      longest_increasing_subsequence_memo_recursive(values, TEST_VALUE_COUNT);
  uint32_t longest_rising_run =
      longest_increasing_run_length(values, TEST_VALUE_COUNT);

  return (int)(((accumulated_sum ^ longest_rising_run) +
                (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
