// @esw loop signed array char enum
#include <stddef.h>
#include <stdint.h>

#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the integer square root of count, or 1 when that root is 0.
 */
size_t jump_block_size_square_root(size_t count) {
  size_t root = 0;

  while ((root + 1) * (root + 1) <= count) {
    ++root;
  }

  return root > 0 ? root : 1;
}

/*
 * Jumps through the sorted values by a fixed step, then scans the block that
 * may hold the target. Returns the index of the target, or count when it is
 * missing.
 */
size_t jump_search_fixed_step(const int32_t *sorted_values, size_t count,
                              size_t step_size, int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t stride = step_size > 0 ? step_size : 1;
  size_t previous_index = 0;
  size_t end_index = stride < count ? stride : count;

  while (sorted_values[end_index - 1] < target_value) {
    previous_index = end_index;

    if (previous_index >= count) {
      return count;
    }

    end_index =
        (previous_index + stride < count) ? (previous_index + stride) : count;
  }

  for (size_t i = previous_index; i < end_index; ++i) {
    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Jumps by the integer square root of count, then scans the block that may hold
 * the target. Returns the index of the target, or count when it is missing.
 */
size_t jump_search_square_root_step(const int32_t *sorted_values, size_t count,
                                    int32_t target_value) {
  size_t step_size = jump_block_size_square_root(count);

  return jump_search_fixed_step(sorted_values, count, step_size, target_value);
}

/*
 * Jumps by a power of two chosen from shift_amount, then scans the block that
 * may hold the target. Returns the index of the target, or count when it is
 * missing.
 */
size_t jump_search_power_of_two_step(const int32_t *sorted_values, size_t count,
                                     unsigned shift_amount,
                                     int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t step_size = (size_t)1 << (shift_amount & 0x5u);
  size_t previous_index = 0;
  size_t end_index = step_size < count ? step_size : count;

  while (sorted_values[end_index - 1] < target_value) {
    previous_index = end_index;

    if (previous_index >= count) {
      return count;
    }

    end_index = (previous_index + step_size < count)
                    ? (previous_index + step_size)
                    : count;
  }

  for (size_t i = previous_index; i < end_index; ++i) {
    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Jumps with pointer arithmetic by a fixed step, then scans the block that may
 * hold the target. Returns the index of the target, or count when it is
 * missing.
 */
size_t jump_search_pointer_walk(const int32_t *sorted_values, size_t count,
                                size_t step_size, int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t stride = step_size > 0 ? step_size : 1;
  const int32_t *limit_pointer = sorted_values + count;
  const int32_t *previous_pointer = sorted_values;
  size_t remaining_count = (size_t)(limit_pointer - sorted_values);
  const int32_t *end_pointer =
      remaining_count > stride ? sorted_values + stride : limit_pointer;

  while (end_pointer[-1] < target_value) {
    previous_pointer = end_pointer;

    if (previous_pointer == limit_pointer) {
      return count;
    }

    remaining_count = (size_t)(limit_pointer - previous_pointer);
    end_pointer =
        remaining_count > stride ? previous_pointer + stride : limit_pointer;
  }

  for (const int32_t *value_pointer = previous_pointer;
       value_pointer != end_pointer; ++value_pointer) {
    if (*value_pointer == target_value) {
      return (size_t)(value_pointer - sorted_values);
    }
  }

  return count;
}

/*
 * Jumps by a fixed step, then scans the block that may hold the target from its
 * end backwards. Returns the index of the target, or count when it is missing.
 */
size_t jump_search_reverse_block(const int32_t *sorted_values, size_t count,
                                 size_t step_size, int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t stride = step_size > 0 ? step_size : 1;
  size_t previous_index = 0;
  size_t end_index = stride < count ? stride : count;

  while (sorted_values[end_index - 1] < target_value) {
    previous_index = end_index;

    if (previous_index >= count) {
      return count;
    }

    end_index =
        (previous_index + stride < count) ? (previous_index + stride) : count;
  }

  size_t i = end_index;

  while (i > previous_index) {
    --i;

    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Jumps by a two-level step, first by the outer block and then by the inner
 * block, then scans the rest. Returns the index of the target, or count when it
 * is missing.
 */
size_t jump_search_two_level(const int32_t *sorted_values, size_t count,
                             size_t base_step, int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t inner_step = base_step > 0 ? base_step : 1;
  size_t outer_step = inner_step * inner_step;
  size_t previous_index = 0;
  size_t end_index = outer_step < count ? outer_step : count;

  while (sorted_values[end_index - 1] < target_value) {
    previous_index = end_index;

    if (previous_index >= count) {
      return count;
    }

    end_index = (previous_index + outer_step < count)
                    ? (previous_index + outer_step)
                    : count;
  }

  size_t sub_end_index = (previous_index + inner_step < end_index)
                             ? (previous_index + inner_step)
                             : end_index;

  while (sorted_values[sub_end_index - 1] < target_value) {
    previous_index = sub_end_index;

    if (previous_index >= end_index) {
      return count;
    }

    sub_end_index = (previous_index + inner_step < end_index)
                        ? (previous_index + inner_step)
                        : end_index;
  }

  for (size_t i = previous_index; i < sub_end_index; ++i) {
    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Finds the last block start below the target without branching on each
 * comparison, then scans that block. Returns the index of the target, or count
 * when it is missing.
 */
size_t jump_search_branchless_block(const int32_t *sorted_values, size_t count,
                                    size_t step_size, int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t stride = step_size > 0 ? step_size : 1;
  size_t previous_index = 0;

  for (size_t i = stride; i < count; i += stride) {
    previous_index = (sorted_values[i - 1] < target_value) ? i : previous_index;
  }

  size_t end_index =
      (previous_index + stride < count) ? (previous_index + stride) : count;

  for (size_t i = previous_index; i < end_index; ++i) {
    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Jumps by a fixed step using one recursive call per block, then scans the
 * final block. Returns the index of the target, or count when it is missing.
 */
size_t jump_search_recursive(const int32_t *sorted_values, size_t count,
                             size_t previous_index, size_t step_size,
                             int32_t target_value) {
  if (previous_index >= count) {
    return count;
  }

  size_t stride = step_size > 0 ? step_size : 1;
  size_t end_index =
      (previous_index + stride < count) ? (previous_index + stride) : count;

  if (sorted_values[end_index - 1] < target_value) {
    return jump_search_recursive(sorted_values, count, end_index, stride,
                                 target_value);
  }

  for (size_t i = previous_index; i < end_index; ++i) {
    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Jumps by a fixed step, then returns the first index whose value is not below
 * the target. Returns the index found, which is count when every value is below
 * the target.
 */
size_t jump_search_lower_bound(const int32_t *sorted_values, size_t count,
                               size_t step_size, int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  size_t stride = step_size > 0 ? step_size : 1;
  size_t previous_index = 0;
  size_t end_index = stride < count ? stride : count;

  while (sorted_values[end_index - 1] < target_value) {
    previous_index = end_index;

    if (previous_index >= count) {
      return count;
    }

    end_index =
        (previous_index + stride < count) ? (previous_index + stride) : count;
  }

  while (previous_index < end_index &&
         sorted_values[previous_index] < target_value) {
    ++previous_index;
  }

  return previous_index;
}

/*
 * Doubles the bound until it passes the target, then scans the last range.
 * Returns the index of the target, or count when it is missing.
 */
size_t jump_search_gallop_step(const int32_t *sorted_values, size_t count,
                               int32_t target_value) {
  if (count == 0) {
    return 0;
  }

  if (sorted_values[0] >= target_value) {
    return (sorted_values[0] == target_value) ? 0 : count;
  }

  size_t previous_index = 0;
  size_t bound = 1;

  while (bound < count && sorted_values[bound] < target_value) {
    previous_index = bound;
    bound *= 2;
  }

  size_t end_index = bound < count ? bound + 1 : count;

  for (size_t i = previous_index; i < end_index; ++i) {
    if (sorted_values[i] == target_value) {
      return i;
    }
  }

  return count;
}

/*
 * Runs every search variant on the same sorted values.
 * Returns an exit code derived from the summed results.
 */
int main(int argc, char **argv) {
  enum { VALUE_COUNT = 64 };

  int32_t sorted_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  int32_t current_value = (int32_t)(seed & 0x7u);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    current_value += (int32_t)((i + seed) % 3u) + 1;
    sorted_values[i] = current_value;
  }

  int32_t target_value = sorted_values[(seed * 5u + 9u) & (VALUE_COUNT - 1u)];
  int32_t off_by_one_target =
      sorted_values[(seed * 3u + 4u) & (VALUE_COUNT - 1u)] + 1;
  size_t step_size = (seed & 0x3u) + 4u;

  uint64_t total_work = 0;

  total_work += jump_block_size_square_root(VALUE_COUNT);
  total_work += jump_search_fixed_step(sorted_values, VALUE_COUNT, step_size,
                                       target_value);
  total_work +=
      jump_search_square_root_step(sorted_values, VALUE_COUNT, target_value);
  total_work += jump_search_power_of_two_step(
      sorted_values, VALUE_COUNT, (unsigned)(seed & 0x3u), target_value);
  total_work += jump_search_pointer_walk(sorted_values, VALUE_COUNT, step_size,
                                         target_value);
  total_work += jump_search_reverse_block(sorted_values, VALUE_COUNT, step_size,
                                          target_value);
  total_work +=
      jump_search_two_level(sorted_values, VALUE_COUNT, 3u, target_value);
  total_work += jump_search_branchless_block(sorted_values, VALUE_COUNT,
                                             step_size, target_value);
  total_work += jump_search_recursive(sorted_values, VALUE_COUNT, 0, step_size,
                                      target_value);
  total_work += jump_search_lower_bound(sorted_values, VALUE_COUNT, step_size,
                                        off_by_one_target);
  total_work +=
      jump_search_gallop_step(sorted_values, VALUE_COUNT, target_value);

  return (int)(total_work & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
