// @esw loop signed array float char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define LINEAR_FALLBACK_THRESHOLD 6u

/*
 * Interpolation searches a sorted array, computing each probe in 64-bit integer
 * arithmetic. Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_uint64_probe(const int32_t *values, size_t count,
                                         int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    size_t probe_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return count;
}

/*
 * Interpolation searches a sorted array, computing each probe with Q16
 * fixed-point fractions. Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_fixed_point_q16(const int32_t *values, size_t count,
                                            int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    uint64_t fraction_q16 = (numerator << 16) / denominator;
    size_t probe_index =
        low_index +
        (size_t)(((uint64_t)(high_index - low_index) * fraction_q16) >> 16);

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return count;
}

/*
 * Interpolation searches a sorted array, moving each probe toward the middle of
 * the range. Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_clamped_mid(const int32_t *values, size_t count,
                                        int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    size_t estimate_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);
    size_t middle_index = low_index + (high_index - low_index) / 2;
    size_t probe_index = (estimate_index * 3 + middle_index) / 4;

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return count;
}

/*
 * Interpolation searches while the range is wider than linear_threshold, then
 * scans linearly. Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_linear_fallback(const int32_t *values, size_t count,
                                            int32_t target,
                                            size_t linear_threshold) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index &&
         (high_index - low_index) > linear_threshold &&
         target >= values[low_index] && target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    size_t probe_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      return count;
    }
  }

  for (size_t i = low_index; i <= high_index; ++i) {
    if (values[i] == target) {
      return i;
    }
  }

  return count;
}

/*
 * Alternates between interpolation probes and midpoint probes.
 * Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_binary_fallback(const int32_t *values, size_t count,
                                            int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;
  unsigned iteration_count = 0;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    size_t probe_index = low_index + (high_index - low_index) / 2;

    if ((iteration_count & 1u) == 0u) {
      uint64_t numerator =
          (uint64_t)((int64_t)target - (int64_t)values[low_index]);
      uint64_t denominator =
          (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);

      probe_index = low_index +
                    (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);
    }

    ++iteration_count;

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return count;
}

/*
 * Recursively interpolation searches the inclusive range [low_index,
 * high_index]. Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_recursive(const int32_t *values, size_t count,
                                      size_t low_index, size_t high_index,
                                      int32_t target) {
  if (count == 0 || low_index > high_index || target < values[low_index] ||
      target > values[high_index]) {
    return count;
  }

  if (values[low_index] == values[high_index]) {
    return (values[low_index] == target) ? low_index : count;
  }

  uint64_t numerator = (uint64_t)((int64_t)target - (int64_t)values[low_index]);
  uint64_t denominator =
      (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
  size_t probe_index =
      low_index +
      (size_t)((numerator * (uint64_t)(high_index - low_index)) / denominator);

  if (values[probe_index] == target) {
    return probe_index;
  }

  if (values[probe_index] < target) {
    return interpolation_search_recursive(values, count, probe_index + 1,
                                          high_index, target);
  }

  if (probe_index > low_index) {
    return interpolation_search_recursive(values, count, low_index,
                                          probe_index - 1, target);
  }

  return count;
}

/*
 * Interpolation searches for the first value not less than target.
 * Returns that index, or count if every value is less than target.
 */
size_t interpolation_search_lower_bound(const int32_t *values, size_t count,
                                        int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index < high_index && target > values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return low_index;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    size_t probe_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index < high_index) {
      high_index = probe_index;
    } else if (values[high_index - 1] < target) {
      return high_index;
    } else {
      --high_index;
    }
  }

  return (target <= values[low_index]) ? low_index : count;
}

/*
 * Interpolation searches one of two segments chosen by the midpoint value.
 * Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_two_segment(const int32_t *values, size_t count,
                                        int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    size_t middle_index = low_index + (high_index - low_index) / 2;
    size_t segment_low_index =
        (target > values[middle_index]) ? middle_index : low_index;
    size_t segment_high_index =
        (target > values[middle_index]) ? high_index : middle_index;

    if (values[segment_low_index] == values[segment_high_index]) {
      return (values[segment_low_index] == target) ? segment_low_index : count;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[segment_low_index]);
    uint64_t denominator = (uint64_t)((int64_t)values[segment_high_index] -
                                      (int64_t)values[segment_low_index]);
    size_t probe_index = segment_low_index +
                         (size_t)((numerator * (uint64_t)(segment_high_index -
                                                          segment_low_index)) /
                                  denominator);

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return count;
}

/*
 * Interpolation searches a sorted array of unsigned 32-bit values.
 * Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_unsigned_keys(const uint32_t *values, size_t count,
                                          uint32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    uint64_t numerator = (uint64_t)(target - values[low_index]);
    uint64_t denominator = (uint64_t)(values[high_index] - values[low_index]);
    size_t probe_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);

    if (values[probe_index] == target) {
      return probe_index;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return count;
}

/*
 * Interpolation searches, moving the bounds with branchless selects.
 * Returns the index of target, or count if it is absent.
 */
size_t interpolation_search_branchless_update(const int32_t *values,
                                              size_t count, int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    if (values[low_index] == values[high_index]) {
      return (values[low_index] == target) ? low_index : count;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    size_t probe_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);

    if (values[probe_index] == target) {
      return probe_index;
    }

    int32_t should_go_right = values[probe_index] < target;

    if (!should_go_right && probe_index == low_index) {
      break;
    }

    low_index = should_go_right ? (probe_index + 1) : low_index;
    high_index = should_go_right ? high_index : (probe_index - 1);
  }

  return count;
}

/*
 * Interpolation searches and counts the probes made before the search ends.
 * Returns the number of steps taken.
 */
unsigned interpolation_search_step_count(const int32_t *values, size_t count,
                                         int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t low_index = 0;
  size_t high_index = count - 1;
  unsigned step_count = 0;

  while (low_index <= high_index && target >= values[low_index] &&
         target <= values[high_index]) {
    ++step_count;

    if (values[low_index] == values[high_index]) {
      break;
    }

    uint64_t numerator =
        (uint64_t)((int64_t)target - (int64_t)values[low_index]);
    uint64_t denominator =
        (uint64_t)((int64_t)values[high_index] - (int64_t)values[low_index]);
    size_t probe_index =
        low_index + (size_t)((numerator * (uint64_t)(high_index - low_index)) /
                             denominator);

    if (values[probe_index] == target) {
      return step_count;
    }

    if (values[probe_index] < target) {
      low_index = probe_index + 1;
    } else if (probe_index > low_index) {
      high_index = probe_index - 1;
    } else {
      break;
    }
  }

  return step_count;
}

/*
 * Linearly interpolates the value for key on the piecewise-linear table formed
 * by keys and values. Returns the interpolated value, or the nearest end value
 * when key lies outside the keys.
 */
int32_t interpolate_value_at_key(const int32_t *keys, const int32_t *values,
                                 size_t count, int32_t key) {
  size_t low_index = 0;
  size_t high_index;
  double key_span;
  double fraction;
  double value_span;

  if (count == 0) {
    return 0;
  }
  if (key <= keys[0]) {
    return values[0];
  }
  if (key >= keys[count - 1u]) {
    return values[count - 1u];
  }

  high_index = count - 1u;
  // Keeps keys[low_index] <= key < keys[high_index] until the bounds are
  // adjacent.
  while (high_index - low_index > 1u) {
    size_t middle_index = low_index + (high_index - low_index) / 2u;

    if (keys[middle_index] <= key) {
      low_index = middle_index;
    } else {
      high_index = middle_index;
    }
  }

  key_span = (double)keys[high_index] - (double)keys[low_index];
  fraction = ((double)key - (double)keys[low_index]) / key_span;
  value_span = (double)values[high_index] - (double)values[low_index];

  return (int32_t)((double)values[low_index] + fraction * value_span);
}

/*
 * Runs every interpolation search variant on the same generated values.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int32_t sorted_values[VALUE_COUNT];
  uint32_t unsigned_sorted_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t current_value = (int32_t)(seed & 0x0fu);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    current_value += (int32_t)((i + seed) % 3u) + 2;
    sorted_values[i] = current_value;
    unsigned_sorted_values[i] = (uint32_t)(current_value + 100);
  }

  int32_t target = sorted_values[(seed * 7u + 13u) & (VALUE_COUNT - 1u)];
  int32_t missing_target =
      sorted_values[(seed * 5u + 3u) & (VALUE_COUNT - 1u)] + 1;
  uint32_t unsigned_target =
      unsigned_sorted_values[(seed * 7u + 13u) & (VALUE_COUNT - 1u)];
  uint64_t accumulator = 0;

  accumulator +=
      interpolation_search_uint64_probe(sorted_values, VALUE_COUNT, target);
  accumulator +=
      interpolation_search_fixed_point_q16(sorted_values, VALUE_COUNT, target);
  accumulator +=
      interpolation_search_clamped_mid(sorted_values, VALUE_COUNT, target);
  accumulator += interpolation_search_linear_fallback(
      sorted_values, VALUE_COUNT, target, LINEAR_FALLBACK_THRESHOLD);
  accumulator +=
      interpolation_search_binary_fallback(sorted_values, VALUE_COUNT, target);
  accumulator += interpolation_search_recursive(sorted_values, VALUE_COUNT, 0,
                                                VALUE_COUNT - 1, target);
  accumulator += interpolation_search_lower_bound(sorted_values, VALUE_COUNT,
                                                  missing_target);
  accumulator +=
      interpolation_search_two_segment(sorted_values, VALUE_COUNT, target);
  accumulator += interpolation_search_unsigned_keys(
      unsigned_sorted_values, VALUE_COUNT, unsigned_target);
  accumulator += interpolation_search_branchless_update(sorted_values,
                                                        VALUE_COUNT, target);
  accumulator +=
      interpolation_search_step_count(sorted_values, VALUE_COUNT, target);

  int32_t reversed_values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    reversed_values[i] = sorted_values[VALUE_COUNT - 1u - i];
  }
  accumulator += (uint64_t)(uint32_t)interpolate_value_at_key(
      sorted_values, reversed_values, VALUE_COUNT, missing_target);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
