// @esw loop signed array bits
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define MAX_SENTINEL_COUNT 64
#define PATTERN_LENGTH 3

/*
 * Finds the first index of the target by scanning forward.
 * Returns the index, or count if the target is absent.
 */
size_t find_first_index(const int32_t *values, size_t count, int32_t target) {
  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target) {
      return i;
    }
  }

  return count;
}

/*
 * Finds the last index of the target by scanning backward.
 * Returns the index, or count if the target is absent.
 */
size_t find_last_index(const int32_t *values, size_t count, int32_t target) {
  size_t i = count;

  while (i > 0) {
    --i;

    if (values[i] == target) {
      return i;
    }
  }

  return count;
}

/*
 * Finds the first index of the target by walking a pointer across the values.
 * Returns the index, or count if the target is absent.
 */
size_t find_pointer_walk(const int32_t *values, size_t count, int32_t target) {
  const int32_t *end_pointer = values + count;

  for (const int32_t *value_pointer = values; value_pointer != end_pointer;
       ++value_pointer) {
    if (*value_pointer == target) {
      return (size_t)(value_pointer - values);
    }
  }

  return count;
}

/*
 * Finds the first index of the target by copying the values and placing the
 * target as a sentinel. Returns the index, or count if the input is empty or
 * too large.
 */
size_t find_sentinel(const int32_t *values, size_t count, int32_t target) {
  if (count == 0 || count > MAX_SENTINEL_COUNT) {
    return count;
  }

  int32_t sentinel_values[MAX_SENTINEL_COUNT + 1];

  for (size_t i = 0; i < count; ++i) {
    sentinel_values[i] = values[i];
  }

  sentinel_values[count] = target;

  size_t i = 0;

  while (sentinel_values[i] != target) {
    ++i;
  }

  return i;
}

/*
 * Finds the first index of the target, checking four values per loop step.
 * Returns the index, or count if the target is absent.
 */
size_t find_unrolled4(const int32_t *values, size_t count, int32_t target) {
  size_t i = 0;

  for (; i + 4 <= count; i += 4) {
    if (values[i] == target) {
      return i;
    }

    if (values[i + 1] == target) {
      return i + 1;
    }

    if (values[i + 2] == target) {
      return i + 2;
    }

    if (values[i + 3] == target) {
      return i + 3;
    }
  }

  for (; i < count; ++i) {
    if (values[i] == target) {
      return i;
    }
  }

  return count;
}

/*
 * Finds the last index of the target without branches, using a bit mask select.
 * Returns the index, or count if the target is absent.
 */
size_t find_last_index_branchless(const int32_t *values, size_t count,
                                  int32_t target) {
  size_t found_index = count;

  for (size_t i = 0; i < count; ++i) {
    size_t mask = (size_t)0 - (size_t)(values[i] == target);

    found_index = (i & mask) | (found_index & ~mask);
  }

  return found_index;
}

/*
 * Counts the values equal to the target using a branch.
 * Returns the number of matches.
 */
uint32_t count_matches_branch(const int32_t *values, size_t count,
                              int32_t target) {
  uint32_t match_count = 0;

  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target) {
      ++match_count;
    }
  }

  return match_count;
}

/*
 * Counts the values equal to the target without a branch.
 * Returns the number of matches.
 */
uint32_t count_matches_branchless(const int32_t *values, size_t count,
                                  int32_t target) {
  uint32_t match_count = 0;

  for (size_t i = 0; i < count; ++i) {
    match_count += (uint32_t)(values[i] == target);
  }

  return match_count;
}

/*
 * Finds the index of the smallest value, keeping the first one on ties.
 * Returns the index, or 0 if the input is empty.
 */
size_t find_min_index(const int32_t *values, size_t count) {
  if (count == 0) {
    return 0;
  }

  size_t best_index = 0;
  int32_t best_value = values[0];

  for (size_t i = 1; i < count; ++i) {
    if (values[i] < best_value) {
      best_value = values[i];
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Counts the pairs of distinct positions whose values sum to the target.
 * Returns the number of pairs.
 */
uint32_t find_pair_sum_nested(const int32_t *values, size_t count,
                              int64_t target) {
  uint32_t pair_count = 0;

  for (size_t i = 0; i < count; ++i) {
    for (size_t j = i + 1; j < count; ++j) {
      if ((int64_t)values[i] + (int64_t)values[j] == target) {
        ++pair_count;
      }
    }
  }

  return pair_count;
}

/*
 * Finds the largest sum of any contiguous subarray.
 * Returns 0 for an empty input, otherwise the largest sum.
 */
int64_t find_subarray_max_sum(const int32_t *values, size_t count) {
  if (count == 0) {
    return 0;
  }

  int64_t best_sum = values[0];

  for (size_t i = 0; i < count; ++i) {
    int64_t running_sum = 0;

    for (size_t j = i; j < count; ++j) {
      running_sum += values[j];

      if (running_sum > best_sum) {
        best_sum = running_sum;
      }
    }
  }

  return best_sum;
}

/*
 * Finds the first occurrence of the pattern in the text by comparing at every
 * position. Returns the start index, or text_length if the pattern is absent.
 */
size_t find_pattern_naive(const int32_t *text, size_t text_length,
                          const int32_t *pattern, size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    size_t j = 0;

    while (j < pattern_length && text[i + j] == pattern[j]) {
      ++j;
    }

    if (j == pattern_length) {
      return i;
    }
  }

  return text_length;
}

/*
 * Finds the target in a row-major grid, packing the row and column into the
 * result. Returns (row << 8) | column, or 0xffff if the target is absent.
 */
uint32_t find_grid_target(const int32_t *grid, size_t row_count,
                          size_t column_count, int32_t target) {
  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    size_t row_start = row_index * column_count;

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      if (grid[row_start + column_index] == target) {
        return (uint32_t)((row_index << 8u) | (column_index & 0xffu));
      }
    }
  }

  return 0xffffu;
}

/*
 * Finds the smallest candidate in 0..upper_bound that is absent from values.
 * Returns that candidate, or upper_bound + 1 if every candidate is present.
 */
int64_t find_first_missing_value(const int32_t *values, size_t count,
                                 int32_t upper_bound) {
  for (int64_t candidate = 0; candidate <= upper_bound; ++candidate) {
    size_t index = 0;

    while (index < count && values[index] != candidate) {
      ++index;
    }

    if (index == count) {
      return candidate;
    }
  }

  return (int64_t)upper_bound + 1;
}

/*
 * Runs every search variant on the same generated values.
 * Returns an exit code derived from the search results.
 */
int main(int argc, char **argv) {
  int32_t values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value =
        (int32_t)((i * 7u + (size_t)(unsigned)argc * 3u) % 23u) - 11;

    values[i] = value;
  }

  int32_t pattern[PATTERN_LENGTH] = {values[19], values[20], values[21]};
  int32_t target = values[(size_t)(unsigned)argc & 0x1fu];
  uint32_t accumulator = 0;

  accumulator ^= (uint32_t)find_first_index(values, VALUE_COUNT, target);
  accumulator += (uint32_t)find_last_index(values, VALUE_COUNT, target) * 3u;
  accumulator ^= (uint32_t)find_pointer_walk(values, VALUE_COUNT, target) * 5u;
  accumulator += (uint32_t)find_sentinel(values, VALUE_COUNT, target) * 7u;
  accumulator ^= (uint32_t)find_unrolled4(values, VALUE_COUNT, target) * 11u;
  accumulator +=
      (uint32_t)find_last_index_branchless(values, VALUE_COUNT, target) * 13u;
  accumulator ^= count_matches_branch(values, VALUE_COUNT, target) * 17u;
  accumulator += count_matches_branchless(values, VALUE_COUNT, target) * 19u;
  accumulator ^= (uint32_t)find_min_index(values, VALUE_COUNT) * 23u;
  accumulator +=
      find_pair_sum_nested(values, VALUE_COUNT, (int64_t)target) * 29u;
  accumulator ^= (uint32_t)(uint64_t)find_subarray_max_sum(values, 32);
  accumulator += (uint32_t)find_pattern_naive(values, VALUE_COUNT, pattern,
                                              PATTERN_LENGTH) *
                 31u;
  accumulator ^= find_grid_target(values, 8, 8, target);

  int64_t first_missing_candidate =
      find_first_missing_value(values, VALUE_COUNT, 11);

  return (int)(((accumulator ^ (uint32_t)first_missing_candidate) +
                (uint32_t)(unsigned char)argv[0][0]) &
               0x7fu);
}
