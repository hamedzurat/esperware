// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 48
#define ROW_COUNT 12
#define COLUMN_COUNT 4
#define FIBONACCI_TABLE_SIZE 64
#define UNROLLED_STEP_COUNT 2

/*
 * Searches a sorted array by splitting it at Fibonacci offsets, using a loop.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_iterative(const int32_t *values, size_t count,
                                  int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;

    if (values[probe_index] < target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else if (values[probe_index] > target) {
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    } else {
      return probe_index;
    }
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] == target) {
    return base_index;
  }

  return count;
}

/*
 * Searches a sorted array by recursing on Fibonacci offsets.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_recursive(const int32_t *values, size_t base_index,
                                  size_t count, size_t fibonacci_two_back,
                                  size_t fibonacci_one_back, int32_t target) {
  size_t fibonacci_current = fibonacci_one_back + fibonacci_two_back;

  if (base_index >= count) {
    return count;
  }

  if (fibonacci_current <= 1) {
    return (fibonacci_one_back != 0 && values[base_index] == target)
               ? base_index
               : count;
  }

  size_t remaining_count = count - base_index;
  size_t span_length = remaining_count < fibonacci_two_back
                           ? remaining_count
                           : fibonacci_two_back;
  size_t probe_index = base_index + span_length - 1;

  if (values[probe_index] < target) {
    return fibonacci_search_recursive(values, probe_index + 1, count,
                                      fibonacci_one_back - fibonacci_two_back,
                                      fibonacci_two_back, target);
  }

  if (values[probe_index] > target) {
    return fibonacci_search_recursive(
        values, base_index, count,
        fibonacci_two_back - (fibonacci_one_back - fibonacci_two_back),
        fibonacci_one_back - fibonacci_two_back, target);
  }

  return probe_index;
}

/*
 * Searches a sorted array with pointers that walk toward the probe.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_pointer_walk(const int32_t *values, size_t count,
                                     int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  const int32_t *cursor_pointer = values;
  const int32_t *end_pointer = values + count;

  while (fibonacci_current > 1 && cursor_pointer < end_pointer) {
    size_t remaining_count = (size_t)(end_pointer - cursor_pointer);
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    const int32_t *probe_pointer = cursor_pointer + span_length - 1;

    if (*probe_pointer < target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      cursor_pointer = probe_pointer + 1;
    } else if (*probe_pointer > target) {
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    } else {
      return (size_t)(probe_pointer - values);
    }
  }

  if (fibonacci_one_back != 0 && cursor_pointer < end_pointer &&
      *cursor_pointer == target) {
    return (size_t)(cursor_pointer - values);
  }

  return count;
}

/*
 * Searches a sorted array, choosing the next Fibonacci step without a branch.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_branchless_step(const int32_t *values, size_t count,
                                        int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;
    int32_t value = values[probe_index];

    if (value == target) {
      return probe_index;
    }

    size_t go_right = (size_t)(value < target);
    size_t next_fibonacci_current =
        go_right ? fibonacci_one_back : fibonacci_two_back;
    size_t next_fibonacci_one_back =
        go_right ? fibonacci_two_back
                 : (fibonacci_one_back - fibonacci_two_back);

    base_index = go_right ? (probe_index + 1) : base_index;
    fibonacci_current = next_fibonacci_current;
    fibonacci_one_back = next_fibonacci_one_back;
    fibonacci_two_back = fibonacci_current - fibonacci_one_back;
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] == target) {
    return base_index;
  }

  return count;
}

/*
 * Searches an array sorted in descending order by splitting at Fibonacci
 * offsets. Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_descending(const int32_t *values, size_t count,
                                   int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;

    if (values[probe_index] > target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else if (values[probe_index] < target) {
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    } else {
      return probe_index;
    }
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] == target) {
    return base_index;
  }

  return count;
}

/*
 * Finds the first value not less than target with Fibonacci splits.
 * Returns that index, or count if every value is less than target.
 */
size_t fibonacci_search_lower_bound(const int32_t *values, size_t count,
                                    int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;
  size_t best_index = count;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;

    if (values[probe_index] < target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else {
      best_index = probe_index;
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    }
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] >= target) {
    best_index = base_index;
  }

  return best_index;
}

/*
 * Finds the first value greater than target with Fibonacci splits.
 * Returns that index, or count if no value is greater than target.
 */
size_t fibonacci_search_upper_bound(const int32_t *values, size_t count,
                                    int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;
  size_t best_index = count;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;

    if (values[probe_index] <= target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else {
      best_index = probe_index;
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    }
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] > target) {
    best_index = base_index;
  }

  return best_index;
}

/*
 * Searches a sorted array using a precomputed table of Fibonacci numbers.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_prefix_table(const int32_t *values, size_t count,
                                     int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_table[FIBONACCI_TABLE_SIZE];

  fibonacci_table[0] = 0;
  fibonacci_table[1] = 1;

  size_t table_index = 1;

  while (table_index + 1 < FIBONACCI_TABLE_SIZE &&
         fibonacci_table[table_index] < count) {
    fibonacci_table[table_index + 1] =
        fibonacci_table[table_index] + fibonacci_table[table_index - 1];
    ++table_index;
  }

  size_t base_index = 0;

  while (table_index >= 2 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t table_span = fibonacci_table[table_index - 2];
    size_t span_length =
        remaining_count < table_span ? remaining_count : table_span;
    size_t probe_index = base_index + span_length - 1;

    if (values[probe_index] < target) {
      base_index = probe_index + 1;
      table_index -= 1;
    } else if (values[probe_index] > target) {
      table_index -= 2;
    } else {
      return probe_index;
    }
  }

  if (table_index == 1 && base_index < count && values[base_index] == target) {
    return base_index;
  }

  return count;
}

/*
 * Searches a sorted array with two Fibonacci steps per loop iteration.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_unrolled_step(const int32_t *values, size_t count,
                                      int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;

  while (fibonacci_current > 2 && base_index < count) {
    for (int step_index = 0; step_index < UNROLLED_STEP_COUNT &&
                             fibonacci_current > 1 && base_index < count;
         ++step_index) {
      size_t remaining_count = count - base_index;
      size_t span_length = remaining_count < fibonacci_two_back
                               ? remaining_count
                               : fibonacci_two_back;
      size_t probe_index = base_index + span_length - 1;

      if (values[probe_index] < target) {
        fibonacci_current = fibonacci_one_back;
        fibonacci_one_back = fibonacci_two_back;
        fibonacci_two_back = fibonacci_current - fibonacci_one_back;
        base_index = probe_index + 1;
      } else if (values[probe_index] > target) {
        fibonacci_current = fibonacci_two_back;
        fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
        fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      } else {
        return probe_index;
      }
    }
  }

  if (fibonacci_current > 1 && base_index < count &&
      values[base_index] == target) {
    return base_index;
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] == target) {
    return base_index;
  }

  return count;
}

/*
 * Searches a sorted array of unsigned 64-bit values with Fibonacci splits.
 * Returns the index of target, or count if it is absent.
 */
size_t fibonacci_search_uint64_keys(const uint64_t *values, size_t count,
                                    uint64_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;
    uint64_t value = values[probe_index];

    if (value < target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else if (value > target) {
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    } else {
      return probe_index;
    }
  }

  if (fibonacci_one_back != 0 && base_index < count &&
      values[base_index] == target) {
    return base_index;
  }

  return count;
}

/*
 * Searches one column of a row-major matrix, stored with a stride of
 * column_count. Returns the row index of target, or row_count if it is absent.
 */
size_t fibonacci_search_strided_column(const int32_t *matrix, size_t row_count,
                                       size_t column_count, size_t column_index,
                                       int32_t target) {
  if (row_count == 0 || column_index >= column_count) {
    return row_count;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < row_count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;

  while (fibonacci_current > 1 && base_index < row_count) {
    size_t remaining_count = row_count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;
    int32_t value = matrix[probe_index * column_count + column_index];

    if (value < target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else if (value > target) {
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    } else {
      return probe_index;
    }
  }

  if (fibonacci_one_back != 0 && base_index < row_count &&
      matrix[base_index * column_count + column_index] == target) {
    return base_index;
  }

  return row_count;
}

/*
 * Searches a sorted array with Fibonacci splits and counts the comparisons
 * made. Returns the number of probes.
 */
size_t fibonacci_search_count_probes(const int32_t *values, size_t count,
                                     int32_t target) {
  if (count == 0) {
    return 0;
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < count) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t base_index = 0;
  size_t probe_count = 0;

  while (fibonacci_current > 1 && base_index < count) {
    size_t remaining_count = count - base_index;
    size_t span_length = remaining_count < fibonacci_two_back
                             ? remaining_count
                             : fibonacci_two_back;
    size_t probe_index = base_index + span_length - 1;

    ++probe_count;

    if (values[probe_index] < target) {
      fibonacci_current = fibonacci_one_back;
      fibonacci_one_back = fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
      base_index = probe_index + 1;
    } else if (values[probe_index] > target) {
      fibonacci_current = fibonacci_two_back;
      fibonacci_one_back = fibonacci_one_back - fibonacci_two_back;
      fibonacci_two_back = fibonacci_current - fibonacci_one_back;
    } else {
      return probe_count;
    }
  }

  if (fibonacci_one_back != 0 && base_index < count) {
    ++probe_count;
  }

  return probe_count;
}

/*
 * Runs every Fibonacci search variant on the same generated values.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int32_t ascending_values[VALUE_COUNT];
  int32_t descending_values[VALUE_COUNT];
  uint64_t uint64_values[VALUE_COUNT];
  int32_t matrix[ROW_COUNT * COLUMN_COUNT];
  int32_t seed = (int32_t)((unsigned)argc & 0xffu);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value = seed + (int32_t)(i * 3) + (int32_t)(i / 4);

    ascending_values[i] = value;
    descending_values[VALUE_COUNT - 1 - i] = value;
    uint64_values[i] = (uint64_t)(uint32_t)value * 17u + (uint64_t)i;
  }

  for (size_t row_index = 0; row_index < ROW_COUNT; ++row_index) {
    for (size_t column_index = 0; column_index < COLUMN_COUNT; ++column_index) {
      matrix[row_index * COLUMN_COUNT + column_index] =
          seed + (int32_t)(row_index * 5 + column_index);
    }
  }

  size_t fibonacci_two_back = 0;
  size_t fibonacci_one_back = 1;
  size_t fibonacci_current = 1;

  while (fibonacci_current < VALUE_COUNT) {
    fibonacci_two_back = fibonacci_one_back;
    fibonacci_one_back = fibonacci_current;
    fibonacci_current = fibonacci_one_back + fibonacci_two_back;
  }

  size_t pick =
      ((size_t)(unsigned)argc * 7u + (size_t)(unsigned char)argv[0][0]) %
      VALUE_COUNT;
  int32_t target = ascending_values[pick];
  uint64_t uint64_target = uint64_values[pick];
  int32_t matrix_target = matrix[((pick % ROW_COUNT) * COLUMN_COUNT) + 2];
  size_t accumulator = 0;

  accumulator +=
      fibonacci_search_iterative(ascending_values, VALUE_COUNT, target);
  accumulator += fibonacci_search_recursive(ascending_values, 0, VALUE_COUNT,
                                            fibonacci_two_back,
                                            fibonacci_one_back, target);
  accumulator +=
      fibonacci_search_pointer_walk(ascending_values, VALUE_COUNT, target);
  accumulator +=
      fibonacci_search_branchless_step(ascending_values, VALUE_COUNT, target);
  accumulator +=
      fibonacci_search_descending(descending_values, VALUE_COUNT, target);
  accumulator +=
      fibonacci_search_lower_bound(ascending_values, VALUE_COUNT, target + 1);
  accumulator +=
      fibonacci_search_upper_bound(ascending_values, VALUE_COUNT, target);
  accumulator +=
      fibonacci_search_prefix_table(ascending_values, VALUE_COUNT, target);
  accumulator +=
      fibonacci_search_unrolled_step(ascending_values, VALUE_COUNT, target);
  accumulator +=
      fibonacci_search_uint64_keys(uint64_values, VALUE_COUNT, uint64_target);
  accumulator += fibonacci_search_strided_column(
      matrix, ROW_COUNT, COLUMN_COUNT, 2, matrix_target);
  accumulator +=
      fibonacci_search_count_probes(ascending_values, VALUE_COUNT, target + 2);

  return (int)(accumulator & 0x7fu) + (argv[0][0] == 0);
}
