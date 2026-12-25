// @esw loop signed array char enum
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu
#define DELTA_TABLE_CAPACITY 64u

/*
 * Searches with a delta table built on the fly, one table entry per halving.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_delta_table(const int32_t *values, size_t count,
                                  int32_t target_value) {
  if (count == 0) {
    return count;
  }

  size_t delta[DELTA_TABLE_CAPACITY];
  size_t delta_count = 0;
  size_t current_delta = (count + 1u) >> 1;

  while (current_delta > 0 && delta_count < DELTA_TABLE_CAPACITY) {
    delta[delta_count] = current_delta;
    ++delta_count;

    if (current_delta == 1u) {
      break;
    }

    current_delta = (current_delta + 1u) >> 1;
  }

  if (delta_count == 0) {
    return count;
  }

  size_t index = delta[0] - 1u;

  for (size_t k = 1u; k < delta_count; ++k) {
    int32_t current_value = values[index];

    if (current_value == target_value) {
      return index;
    }

    size_t delta_value = delta[k];

    if (current_value < target_value) {
      index =
          delta_value <= count - 1u - index ? index + delta_value : count - 1u;
    } else {
      index = delta_value <= index ? index - delta_value : 0u;
    }
  }

  return values[index] == target_value ? index : count;
}

/*
 * Halves the step on each probe, computing the next step inside the loop.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_halving_step(const int32_t *values, size_t count,
                                   int32_t target_value) {
  if (count == 0) {
    return count;
  }

  size_t step = (count + 1u) >> 1;
  size_t index = step - 1u;

  while (step > 0) {
    int32_t current_value = values[index];

    if (current_value == target_value) {
      return index;
    }

    if (step == 1u) {
      break;
    }

    step = (step + 1u) >> 1;

    if (current_value < target_value) {
      index = step <= count - 1u - index ? index + step : count - 1u;
    } else {
      index = step <= index ? index - step : 0u;
    }
  }

  return count;
}

/*
 * Searches with a delta table the caller precomputed.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_precomputed_table(const int32_t *values, size_t count,
                                        const size_t *delta, size_t delta_count,
                                        int32_t target_value) {
  if (count == 0 || delta_count == 0) {
    return count;
  }

  size_t index = delta[0] - 1u;

  if (index >= count) {
    index = count - 1u;
  }

  for (size_t k = 1u; k < delta_count; ++k) {
    int32_t current_value = values[index];

    if (current_value == target_value) {
      return index;
    }

    size_t delta_value = delta[k];

    if (current_value < target_value) {
      index =
          delta_value <= count - 1u - index ? index + delta_value : count - 1u;
    } else {
      index = delta_value <= index ? index - delta_value : 0u;
    }
  }

  return values[index] == target_value ? index : count;
}

/*
 * Searches with a precomputed delta table, choosing the next index without
 * branching. Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_branchless_delta(const int32_t *values, size_t count,
                                       const size_t *delta, size_t delta_count,
                                       int32_t target_value) {
  if (count == 0 || delta_count == 0) {
    return count;
  }

  size_t index = delta[0] - 1u;

  if (index >= count) {
    index = count - 1u;
  }

  for (size_t k = 1u; k < delta_count; ++k) {
    size_t delta_value = delta[k];
    int32_t current_value = values[index];
    size_t up_index =
        delta_value <= count - 1u - index ? index + delta_value : count - 1u;
    size_t down_index = delta_value <= index ? index - delta_value : 0u;

    index = current_value < target_value ? up_index : down_index;
  }

  return values[index] == target_value ? index : count;
}

/*
 * Finds the target with a power-of-two step that is halved on each probe.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_branchless_halving(const int32_t *values, size_t count,
                                         int32_t target_value) {
  if (count == 0) {
    return count;
  }

  size_t step = 1u;

  while (step < count) {
    step <<= 1;
  }

  size_t index = 0;

  while (step > 0) {
    size_t probe_index = index + step;

    if (probe_index < count && values[probe_index] < target_value) {
      index = probe_index;
    }

    step >>= 1;
  }

  if (values[index] < target_value && index + 1u < count) {
    ++index;
  }

  return values[index] == target_value ? index : count;
}

/*
 * Searches with a power-of-two step that always starts at the middle index.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_power_of_two(const int32_t *values, size_t count,
                                   int32_t target_value) {
  // Assumes count == 2^k - 1 so steps stay inside [0, count - 1].
  if (count == 0) {
    return count;
  }

  size_t index = count >> 1;
  size_t step = (count + 1u) >> 2;

  while (step > 0) {
    int32_t current_value = values[index];

    if (current_value == target_value) {
      return index;
    }

    index = current_value < target_value ? index + step : index - step;
    step >>= 1;
  }

  return values[index] == target_value ? index : count;
}

/*
 * Searches with a power-of-two step, clamping the index into range before each
 * probe. Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_clamped_index(const int32_t *values, size_t count,
                                    int32_t target_value) {
  if (count == 0) {
    return count;
  }

  size_t step = 1u;

  while (step <= count) {
    step <<= 1;
  }

  size_t index = (step >> 1) - 1u;
  size_t delta_value = step >> 2;

  while (delta_value > 0) {
    size_t probe_index = index < count ? index : count - 1u;
    int32_t current_value = values[probe_index];

    if (current_value == target_value) {
      return probe_index;
    }

    index = current_value < target_value
                ? index + delta_value
                : (delta_value <= index ? index - delta_value : 0u);
    delta_value >>= 1;
  }

  size_t final_index = index < count ? index : count - 1u;

  return values[final_index] == target_value ? final_index : count;
}

/*
 * Searches with a precomputed delta table using pointer arithmetic.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_pointer_delta(const int32_t *values, size_t count,
                                    const size_t *delta, size_t delta_count,
                                    int32_t target_value) {
  if (count == 0 || delta_count == 0) {
    return count;
  }

  const int32_t *last_pointer = values + (count - 1u);
  const int32_t *current_pointer = values + (delta[0] - 1u);

  if (current_pointer > last_pointer) {
    current_pointer = last_pointer;
  }

  for (size_t k = 1u; k < delta_count; ++k) {
    int32_t current_value = *current_pointer;

    if (current_value == target_value) {
      return (size_t)(current_pointer - values);
    }

    size_t delta_value = delta[k];

    if (current_value < target_value) {
      size_t remaining_count = (size_t)(last_pointer - current_pointer);

      current_pointer = delta_value <= remaining_count
                            ? current_pointer + delta_value
                            : last_pointer;
    } else {
      size_t current_index = (size_t)(current_pointer - values);

      current_pointer =
          delta_value <= current_index ? current_pointer - delta_value : values;
    }
  }

  return *current_pointer == target_value ? (size_t)(current_pointer - values)
                                          : count;
}

/*
 * Finds the first index whose value is not below the target with a power-of-two
 * step. Returns that index, which is count when every value is below the
 * target.
 */
size_t uniform_search_lower_bound(const int32_t *values, size_t count,
                                  int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t step = 1u;

  while (step < count) {
    step <<= 1;
  }

  size_t position = 0;

  while (step > 0) {
    size_t next_position = position + step;

    if (next_position <= count && values[next_position - 1u] < target_value) {
      position = next_position;
    }

    step >>= 1;
  }

  return position;
}

/*
 * Finds the first index whose value is above the target with a power-of-two
 * step. Returns that index, which is count when no value is above the target.
 */
size_t uniform_search_upper_bound(const int32_t *values, size_t count,
                                  int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t step = 1u;

  while (step < count) {
    step <<= 1;
  }

  size_t position = 0;

  while (step > 0) {
    size_t next_position = position + step;

    if (next_position <= count && values[next_position - 1u] <= target_value) {
      position = next_position;
    }

    step >>= 1;
  }

  return position;
}

/*
 * Searches a descending array with a precomputed delta table.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_descending(const int32_t *values, size_t count,
                                 const size_t *delta, size_t delta_count,
                                 int32_t target_value) {
  if (count == 0 || delta_count == 0) {
    return count;
  }

  size_t index = delta[0] - 1u;

  if (index >= count) {
    index = count - 1u;
  }

  for (size_t k = 1u; k < delta_count; ++k) {
    int32_t current_value = values[index];

    if (current_value == target_value) {
      return index;
    }

    size_t delta_value = delta[k];

    if (current_value > target_value) {
      index =
          delta_value <= count - 1u - index ? index + delta_value : count - 1u;
    } else {
      index = delta_value <= index ? index - delta_value : 0u;
    }
  }

  return values[index] == target_value ? index : count;
}

/*
 * Searches an array of unsigned keys with a precomputed delta table.
 * Returns the index of the target, or count when it is missing.
 */
size_t uniform_search_unsigned_keys(const uint32_t *values, size_t count,
                                    const size_t *delta, size_t delta_count,
                                    uint32_t target_value) {
  if (count == 0 || delta_count == 0) {
    return count;
  }

  size_t index = delta[0] - 1u;

  if (index >= count) {
    index = count - 1u;
  }

  for (size_t k = 1u; k < delta_count; ++k) {
    uint32_t current_value = values[index];

    if (current_value == target_value) {
      return index;
    }

    size_t delta_value = delta[k];

    if (current_value < target_value) {
      index =
          delta_value <= count - 1u - index ? index + delta_value : count - 1u;
    } else {
      index = delta_value <= index ? index - delta_value : 0u;
    }
  }

  return values[index] == target_value ? index : count;
}

/*
 * Runs every uniform search variant on generated values.
 * Returns an exit code derived from the summed results.
 */
int main(int argc, char **argv) {
  enum { VALUE_COUNT = 63, MAIN_DELTA_CAPACITY = 8 };

  int32_t ascending_values[VALUE_COUNT];
  int32_t descending_values[VALUE_COUNT];
  uint32_t unsigned_values[VALUE_COUNT];
  size_t delta[MAIN_DELTA_CAPACITY];
  size_t delta_count = 0;
  size_t current_delta = (VALUE_COUNT + 1u) >> 1;

  while (current_delta > 0 && delta_count < MAIN_DELTA_CAPACITY) {
    delta[delta_count] = current_delta;
    ++delta_count;

    if (current_delta == 1u) {
      break;
    }

    current_delta = (current_delta + 1u) >> 1;
  }

  int32_t base_value = (int32_t)((unsigned)argc & 0x1fu);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t current_value = base_value + (int32_t)(i * 2u);

    ascending_values[i] = current_value;
    descending_values[VALUE_COUNT - 1u - i] = current_value;
    unsigned_values[i] = (uint32_t)current_value;
  }

  int32_t target_value = ascending_values[(size_t)argc % VALUE_COUNT];
  uint32_t unsigned_target = unsigned_values[((size_t)argc + 5u) % VALUE_COUNT];
  size_t total_work = 0;

  total_work +=
      uniform_search_delta_table(ascending_values, VALUE_COUNT, target_value);
  total_work +=
      uniform_search_halving_step(ascending_values, VALUE_COUNT, target_value);
  total_work += uniform_search_precomputed_table(
      ascending_values, VALUE_COUNT, delta, delta_count, target_value);
  total_work += uniform_search_branchless_delta(
      ascending_values, VALUE_COUNT, delta, delta_count, target_value);
  total_work += uniform_search_branchless_halving(ascending_values, VALUE_COUNT,
                                                  target_value);
  total_work +=
      uniform_search_power_of_two(ascending_values, VALUE_COUNT, target_value);
  total_work +=
      uniform_search_clamped_index(ascending_values, VALUE_COUNT, target_value);
  total_work += uniform_search_pointer_delta(ascending_values, VALUE_COUNT,
                                             delta, delta_count, target_value);
  total_work +=
      uniform_search_lower_bound(ascending_values, VALUE_COUNT, target_value);
  total_work +=
      uniform_search_upper_bound(ascending_values, VALUE_COUNT, target_value);
  total_work += uniform_search_descending(descending_values, VALUE_COUNT, delta,
                                          delta_count, target_value);
  total_work += uniform_search_unsigned_keys(
      unsigned_values, VALUE_COUNT, delta, delta_count, unsigned_target);

  return (int)(total_work & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
