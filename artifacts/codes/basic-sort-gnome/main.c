// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define TELEPORT_WEIGHT 3u
#define POINTER_WALK_WEIGHT 5u
#define RECURSIVE_WEIGHT 7u
#define BRANCHLESS_WEIGHT 11u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts the values with gnome sort, stepping the position one index at a time.
 * Returns the number of steps taken.
 */
size_t gnome_sort_index_step(int32_t *values, size_t count) {
  size_t position = 0;
  size_t step_count = 0;

  while (position < count) {
    if (position == 0 || values[position - 1] <= values[position]) {
      ++position;
    } else {
      int32_t saved_value = values[position];

      values[position] = values[position - 1];
      values[position - 1] = saved_value;
      --position;
    }

    ++step_count;
  }

  return step_count;
}

/*
 * Sorts the values with gnome sort, jumping forward to the next unvisited
 * position after each step back. Returns the number of jumps taken.
 */
size_t gnome_sort_teleport(int32_t *values, size_t count) {
  size_t position = 1;
  size_t next_position = 2;
  size_t jump_count = 0;

  while (position < count) {
    if (values[position - 1] <= values[position]) {
      position = next_position;
      ++next_position;
      ++jump_count;
    } else {
      int32_t saved_value = values[position];

      values[position] = values[position - 1];
      values[position - 1] = saved_value;
      --position;

      if (position == 0) {
        position = next_position;
        ++next_position;
      }
    }
  }

  return jump_count;
}

/*
 * Sorts the values with gnome sort, walking a pointer through the values.
 * Returns the number of swaps made.
 */
size_t gnome_sort_pointer_walk(int32_t *values, size_t count) {
  int32_t *cursor = values;
  int32_t *end_pointer = values + count;
  size_t swap_count = 0;

  while (cursor != end_pointer) {
    if (cursor == values || cursor[-1] <= *cursor) {
      ++cursor;
    } else {
      int32_t saved_value = *cursor;

      *cursor = cursor[-1];
      cursor[-1] = saved_value;
      --cursor;
      ++swap_count;
    }
  }

  return swap_count;
}

/*
 * Sorts the values with gnome sort, using one recursive call per step.
 * Returns retreat_count plus the number of steps back.
 */
size_t gnome_sort_tail_recursive(int32_t *values, size_t count, size_t position,
                                 size_t retreat_count) {
  if (position >= count) {
    return retreat_count;
  }

  if (position == 0 || values[position - 1] <= values[position]) {
    return gnome_sort_tail_recursive(values, count, position + 1,
                                     retreat_count);
  }

  int32_t saved_value = values[position];

  values[position] = values[position - 1];
  values[position - 1] = saved_value;

  return gnome_sort_tail_recursive(values, count, position - 1,
                                   retreat_count + 1);
}

/*
 * Sorts the values with gnome sort, writing each pair back with branchless
 * selects. Returns the number of comparisons made.
 */
size_t gnome_sort_branchless_step(int32_t *values, size_t count) {
  size_t position = 1;
  size_t comparison_count = 0;

  while (position < count) {
    int32_t left_value = values[position - 1];
    int32_t right_value = values[position];
    int is_out_of_order = left_value > right_value;

    values[position - 1] = is_out_of_order ? right_value : left_value;
    values[position] = is_out_of_order ? left_value : right_value;
    position =
        is_out_of_order ? position - (size_t)(position > 1) : position + 1;
    ++comparison_count;
  }

  return comparison_count;
}

/*
 * Runs every gnome sort variant on the same generated values.
 * Returns an exit code derived from the work counts and the sorted values.
 */
int main(int argc, char **argv) {
  int32_t indexed_values[VALUE_COUNT];
  int32_t teleported_values[VALUE_COUNT];
  int32_t walked_values[VALUE_COUNT];
  int32_t recursed_values[VALUE_COUNT];
  int32_t branchless_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    int32_t value =
        (int32_t)(((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS) -
        VALUE_BIAS;

    indexed_values[i] = value;
    teleported_values[i] = value;
    walked_values[i] = value;
    recursed_values[i] = value;
    branchless_values[i] = value;
  }

  size_t total_work = gnome_sort_index_step(indexed_values, VALUE_COUNT);

  total_work +=
      gnome_sort_teleport(teleported_values, VALUE_COUNT) * TELEPORT_WEIGHT;
  total_work +=
      gnome_sort_pointer_walk(walked_values, VALUE_COUNT) * POINTER_WALK_WEIGHT;
  total_work += gnome_sort_tail_recursive(recursed_values, VALUE_COUNT, 0, 0) *
                RECURSIVE_WEIGHT;
  total_work += gnome_sort_branchless_step(branchless_values, VALUE_COUNT) *
                BRANCHLESS_WEIGHT;

  uint32_t value_digest = (uint32_t)total_work;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)indexed_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)teleported_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)walked_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)recursed_values[i];
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)branchless_values[i];
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
