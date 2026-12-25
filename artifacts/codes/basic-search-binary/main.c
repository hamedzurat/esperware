// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STEP 3u
#define MISSING_VALUE_OFFSET 5
#define HYBRID_LINEAR_TAIL_LENGTH 8u

/*
 * Binary searches a sorted array using a closed interval [low_index,
 * high_index]. Returns the index of target, or count if it is absent.
 */
size_t search_closed_interval(const int32_t *values, size_t count,
                              int32_t target) {
  if (count == 0) {
    return count;
  }

  size_t low_index = 0;
  size_t high_index = count - 1u;

  while (low_index <= high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);
    int32_t value = values[middle_index];

    if (value == target) {
      return middle_index;
    }

    if (value < target) {
      low_index = middle_index + 1u;
    } else {
      if (middle_index == 0) {
        return count;
      }

      high_index = middle_index - 1u;
    }
  }

  return count;
}

/*
 * Binary searches a sorted array for the first value not less than target.
 * Returns that index, or count if every value is less than target.
 */
size_t search_half_open_lower_bound(const int32_t *values, size_t count,
                                    int32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] < target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  return low_index;
}

/*
 * Binary searches a sorted array for the first value greater than target.
 * Returns that index, or count if no value is greater than target.
 */
size_t search_half_open_upper_bound(const int32_t *values, size_t count,
                                    int32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] <= target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  return low_index;
}

/*
 * Binary searches a sorted array with pointers and returns the index of target,
 * or count if absent.
 */
size_t search_pointer_interval(const int32_t *values, size_t count,
                               int32_t target) {
  const int32_t *low_pointer = values;
  const int32_t *high_pointer = values + count;

  while (low_pointer < high_pointer) {
    const int32_t *middle_pointer =
        low_pointer + ((size_t)(high_pointer - low_pointer) >> 1);

    if (*middle_pointer < target) {
      low_pointer = middle_pointer + 1;
    } else {
      high_pointer = middle_pointer;
    }
  }

  if (low_pointer != values + count && *low_pointer == target) {
    return (size_t)(low_pointer - values);
  }

  return count;
}

/*
 * Finds the first value not less than target and checks its equality after the
 * search. Returns the index of target, or count if it is absent.
 */
size_t search_deferred_equality(const int32_t *values, size_t count,
                                int32_t target) {
  if (count == 0) {
    return count;
  }

  size_t low_index = 0;
  size_t high_index = count - 1u;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] < target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  return values[low_index] == target ? low_index : count;
}

/*
 * Binary searches with a branchless index update.
 * Returns the index of target, or count if it is absent.
 */
size_t search_branchless_index(const int32_t *values, size_t count,
                               int32_t target) {
  size_t base_index = 0;
  size_t length = count;

  while (length > 1u) {
    size_t half_length = length >> 1;
    size_t probe_index = base_index + half_length;

    base_index = values[probe_index] < target ? probe_index : base_index;
    length -= half_length;
  }

  if (count > 0 && values[base_index] < target && base_index + 1u < count) {
    base_index += 1u;
  }

  return (count > 0 && values[base_index] == target) ? base_index : count;
}

/*
 * Binary searches with a branchless pointer update.
 * Returns the index of target, or count if it is absent.
 */
size_t search_branchless_pointer(const int32_t *values, size_t count,
                                 int32_t target) {
  if (count == 0) {
    return count;
  }

  const int32_t *base_pointer = values;
  size_t length = count;

  while (length > 1u) {
    size_t half_length = length >> 1;

    base_pointer += base_pointer[half_length] < target ? half_length : 0u;
    length -= half_length;
  }

  if (*base_pointer < target && (size_t)(base_pointer - values) + 1u < count) {
    ++base_pointer;
  }

  return *base_pointer == target ? (size_t)(base_pointer - values) : count;
}

/*
 * Recursively binary searches the half-open range [low_index, high_index).
 * Returns the index of target, or not_found_index if it is absent.
 */
size_t search_recursive_range(const int32_t *values, size_t low_index,
                              size_t high_index, int32_t target,
                              size_t not_found_index) {
  if (low_index >= high_index) {
    return not_found_index;
  }

  size_t middle_index = low_index + ((high_index - low_index) >> 1);
  int32_t value = values[middle_index];

  if (value == target) {
    return middle_index;
  }

  if (value < target) {
    return search_recursive_range(values, middle_index + 1u, high_index, target,
                                  not_found_index);
  }

  return search_recursive_range(values, low_index, middle_index, target,
                                not_found_index);
}

/*
 * Binary searches until few values remain, then scans them linearly.
 * Returns the index of target, or count if it is absent.
 */
size_t search_hybrid_linear_tail(const int32_t *values, size_t count,
                                 int32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  while (high_index - low_index > HYBRID_LINEAR_TAIL_LENGTH) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] < target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  for (size_t i = low_index; i < high_index; ++i) {
    if (values[i] == target) {
      return i;
    }
  }

  return count;
}

/*
 * Binary searches a descending sorted array for target.
 * Returns the index of target, or count if it is absent.
 */
size_t search_descending_order(const int32_t *values, size_t count,
                               int32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] > target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  if (low_index < count && values[low_index] == target) {
    return low_index;
  }

  return count;
}

/*
 * Binary searches a sorted array of unsigned values for target.
 * Returns the index of target, or count if it is absent.
 */
size_t search_unsigned_keys(const uint32_t *values, size_t count,
                            uint32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] < target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  if (low_index < count && values[low_index] == target) {
    return low_index;
  }

  return count;
}

/*
 * Counts how many values in a sorted array equal target, using two binary
 * searches. Returns the number of matching values.
 */
size_t search_equal_range_count(const int32_t *values, size_t count,
                                int32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] < target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  size_t first_index = low_index;

  high_index = count;

  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] <= target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  return low_index - first_index;
}

/*
 * Binary searches a sorted array for the value closest to target.
 * Returns the index of that value, preferring the lower index on a tie, or
 * count if the array is empty.
 */
size_t search_nearest_value_index(const int32_t *values, size_t count,
                                  int32_t target) {
  size_t low_index = 0;
  size_t high_index = count;

  if (count == 0) {
    return count;
  }
  while (low_index < high_index) {
    size_t middle_index = low_index + ((high_index - low_index) >> 1);

    if (values[middle_index] < target) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }
  if (low_index == count) {
    return count - 1u;
  }
  if (low_index == 0) {
    return 0;
  }

  int64_t distance_above = (int64_t)values[low_index] - (int64_t)target;
  int64_t distance_below = (int64_t)target - (int64_t)values[low_index - 1u];

  return distance_below <= distance_above ? low_index - 1u : low_index;
}

/*
 * Runs every binary search variant on the same generated values.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int32_t ascending_values[VALUE_COUNT];
  int32_t descending_values[VALUE_COUNT];
  uint32_t unsigned_ascending_values[VALUE_COUNT];
  int32_t value_base = (int32_t)((unsigned)argc & 0x0fu);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value = value_base + (int32_t)((i >> 1) * VALUE_STEP);

    ascending_values[i] = value;
    descending_values[VALUE_COUNT - 1u - i] = value;
    unsigned_ascending_values[i] = (uint32_t)value;
  }

  int32_t target = ascending_values[(size_t)argc % VALUE_COUNT];
  int32_t missing_target =
      ascending_values[VALUE_COUNT - 1u] + MISSING_VALUE_OFFSET;
  uint32_t unsigned_target =
      unsigned_ascending_values[((size_t)argc + 7u) % VALUE_COUNT];
  size_t accumulator = 0;

  accumulator += search_closed_interval(ascending_values, VALUE_COUNT, target);
  accumulator +=
      search_half_open_lower_bound(ascending_values, VALUE_COUNT, target);
  accumulator +=
      search_half_open_upper_bound(ascending_values, VALUE_COUNT, target);
  accumulator += search_pointer_interval(ascending_values, VALUE_COUNT, target);
  accumulator +=
      search_deferred_equality(ascending_values, VALUE_COUNT, missing_target);
  accumulator += search_branchless_index(ascending_values, VALUE_COUNT, target);
  accumulator +=
      search_branchless_pointer(ascending_values, VALUE_COUNT, target);
  accumulator += search_recursive_range(ascending_values, 0, VALUE_COUNT,
                                        target, VALUE_COUNT);
  accumulator +=
      search_hybrid_linear_tail(ascending_values, VALUE_COUNT, target);
  accumulator +=
      search_descending_order(descending_values, VALUE_COUNT, target);
  accumulator += search_unsigned_keys(unsigned_ascending_values, VALUE_COUNT,
                                      unsigned_target);
  accumulator +=
      search_equal_range_count(ascending_values, VALUE_COUNT, target);

  accumulator += search_nearest_value_index(ascending_values, VALUE_COUNT,
                                            value_base + (int32_t)argc);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
