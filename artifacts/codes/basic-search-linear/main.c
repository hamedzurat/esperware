// @esw loop signed array char enum struct bits
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu

struct KeyValuePair {
  int32_t key;
  int32_t value;
};

/*
 * Scans forward from the first value and returns the index of the first match.
 * Returns count when no value matches.
 */
size_t linear_find_first_index(const int32_t *values, size_t count,
                               int32_t target_value) {
  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Scans backward from the last value and returns the index of the last match.
 * Returns count when no value matches.
 */
size_t linear_find_last_reverse(const int32_t *values, size_t count,
                                int32_t target_value) {
  size_t i = count;

  while (i > 0) {
    --i;

    if (values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Scans forward with a pointer from the first value to the end of the array.
 * Returns the index of the first match, or count when no value matches.
 */
size_t linear_find_pointer_walk(const int32_t *values, size_t count,
                                int32_t target_value) {
  const int32_t *end_pointer = values + count;

  for (const int32_t *value_pointer = values; value_pointer != end_pointer;
       ++value_pointer) {
    if (*value_pointer == target_value) {
      return (size_t)(value_pointer - values);
    }
  }

  return count;
}

/*
 * Writes target_value into values[count] as a sentinel, then scans until it
 * matches. The caller must reserve values[count]. Returns the index of the
 * first match, which is count when only the sentinel matches.
 */
size_t linear_find_sentinel(int32_t *values, size_t count,
                            int32_t target_value) {
  values[count] = target_value;

  size_t i = 0;

  while (values[i] != target_value) {
    ++i;
  }

  return i;
}

/*
 * Scans forward four values per iteration, then finishes the remaining values
 * one by one. Returns the index of the first match, or count when no value
 * matches.
 */
size_t linear_find_unrolled_by_four(const int32_t *values, size_t count,
                                    int32_t target_value) {
  size_t i = 0;

  while (i + 4 <= count) {
    if (values[i] == target_value) {
      return i;
    }

    if (values[i + 1] == target_value) {
      return i + 1;
    }

    if (values[i + 2] == target_value) {
      return i + 2;
    }

    if (values[i + 3] == target_value) {
      return i + 3;
    }

    i += 4;
  }

  while (i < count) {
    if (values[i] == target_value) {
      return i;
    }

    ++i;
  }

  return count;
}

/*
 * Scans every value without branching and keeps the index of the last match.
 * Returns the index of the last match, or count when no value matches.
 */
size_t linear_find_branchless_last(const int32_t *values, size_t count,
                                   int32_t target_value) {
  size_t index = count;

  for (size_t i = 0; i < count; ++i) {
    index = (values[i] == target_value) ? i : index;
  }

  return index;
}

/*
 * Scans every value without branching and keeps the index of the first match.
 * Returns the index of the first match, or count when no value matches.
 */
size_t linear_find_branchless_first(const int32_t *values, size_t count,
                                    int32_t target_value) {
  size_t index = count;
  uint32_t has_found = 0;

  for (size_t i = 0; i < count; ++i) {
    uint32_t is_hit = (values[i] == target_value) ? 1u : 0u;
    uint32_t should_take = is_hit & (has_found ^ 1u);

    index = should_take ? i : index;
    has_found |= is_hit;
  }

  return index;
}

/*
 * Scans from both ends toward the middle and returns the first match found.
 * Returns 0 for an empty array, or count when no value matches.
 */
size_t linear_find_two_sided(const int32_t *values, size_t count,
                             int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index) {
    if (values[low_index] == target_value) {
      return low_index;
    }

    if (values[high_index] == target_value) {
      return high_index;
    }

    if (high_index == 0) {
      break;
    }

    ++low_index;
    --high_index;
  }

  return count;
}

/*
 * Scans a sorted array forward and stops as soon as a value passes the target.
 * Returns the index of the match, or count when no value matches.
 */
size_t linear_find_early_stop_sorted(const int32_t *values, size_t count,
                                     int32_t target_value) {
  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target_value) {
      return i;
    }

    if (values[i] > target_value) {
      break;
    }
  }

  return count;
}

/*
 * Counts the values equal to the target.
 * Returns the number of matching values.
 */
size_t linear_count_matches(const int32_t *values, size_t count,
                            int32_t target_value) {
  size_t match_count = 0;

  for (size_t i = 0; i < count; ++i) {
    match_count += (values[i] == target_value) ? 1u : 0u;
  }

  return match_count;
}

/*
 * Finds the key in an array of structs and returns its value.
 * Returns fallback_value when no key matches.
 */
int32_t linear_find_in_struct_array(const struct KeyValuePair *pairs,
                                    size_t count, int32_t target_key,
                                    int32_t fallback_value) {
  for (size_t i = 0; i < count; ++i) {
    if (pairs[i].key == target_key) {
      return pairs[i].value;
    }
  }

  return fallback_value;
}

/*
 * Finds the key in parallel key and value arrays and returns the matching
 * value. Returns fallback_value when no key matches.
 */
int32_t linear_find_in_parallel_arrays(const int32_t *keys,
                                       const int32_t *values, size_t count,
                                       int32_t target_key,
                                       int32_t fallback_value) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == target_key) {
      return values[i];
    }
  }

  return fallback_value;
}

/*
 * Finds the longest run of consecutive values equal to the target.
 * Returns the length of that run, or 0 when no value matches.
 */
size_t linear_find_longest_run_length(const int32_t *values, size_t count,
                                      int32_t target_value) {
  size_t longest_run_length = 0;
  size_t current_run_length = 0;

  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target_value) {
      ++current_run_length;

      if (current_run_length > longest_run_length) {
        longest_run_length = current_run_length;
      }
    } else {
      current_run_length = 0;
    }
  }

  return longest_run_length;
}

/*
 * Runs every search variant on generated values.
 * Returns an exit code derived from the summed results.
 */
int main(int argc, char **argv) {
  enum { VALUE_COUNT = 64 };

  int32_t data[VALUE_COUNT + 1];
  int32_t sorted[VALUE_COUNT];
  int32_t keys[VALUE_COUNT];
  int32_t values[VALUE_COUNT];
  struct KeyValuePair pairs[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t hash_value = (uint32_t)(i * 7u) ^ seed;

    data[i] = (int32_t)(hash_value & 0x1fu);
    sorted[i] = (int32_t)(i * 2u) + (int32_t)(seed & 0x3u);
    keys[i] = (int32_t)(i * 3u) + (int32_t)(seed & 0x1u);
    values[i] = (int32_t)((i * 5u + seed) & 0x3fu);
    pairs[i].key = keys[i];
    pairs[i].value = values[i];
  }

  int32_t target_value = (int32_t)((seed * 3u + 5u) & 0x1fu);
  int32_t sorted_target =
      (int32_t)(((seed + 11u) & 0x1fu) * 2u + (seed & 0x3u));
  int32_t kv_target = (int32_t)(((seed + 7u) & 0x1fu) * 3u + (seed & 0x1u));

  uint64_t total_work = 0;

  total_work += linear_find_first_index(data, VALUE_COUNT, target_value);
  total_work += linear_find_last_reverse(data, VALUE_COUNT, target_value);
  total_work += linear_find_pointer_walk(data, VALUE_COUNT, target_value);
  total_work += linear_find_sentinel(data, VALUE_COUNT, target_value);
  total_work += linear_find_unrolled_by_four(data, VALUE_COUNT, target_value);
  total_work += linear_find_branchless_last(data, VALUE_COUNT, target_value);
  total_work += linear_find_branchless_first(data, VALUE_COUNT, target_value);
  total_work += linear_find_two_sided(data, VALUE_COUNT, target_value);
  total_work +=
      linear_find_early_stop_sorted(sorted, VALUE_COUNT, sorted_target);
  total_work += linear_count_matches(data, VALUE_COUNT, target_value);
  total_work +=
      (uint32_t)linear_find_in_struct_array(pairs, VALUE_COUNT, kv_target, -1);
  total_work += (uint32_t)linear_find_in_parallel_arrays(
      keys, values, VALUE_COUNT, kv_target, -1);
  total_work += linear_find_longest_run_length(data, VALUE_COUNT, target_value);

  return (int)(total_work & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
