// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define ELEMENT_COUNT 64
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define VALUE_MASK 0xffffu
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the sum of the values, summed by indexing the array.
 */
uint64_t sum_with_index_loop(const uint32_t *values, size_t count) {
  uint64_t sum = 0;

  for (size_t i = 0; i < count; ++i) {
    sum += values[i];
  }

  return sum;
}

/*
 * Returns the sum of the values, summed by walking a pointer from the first
 * element to the end.
 */
uint64_t sum_with_pointer_walk(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  const uint32_t *end_pointer = values + count;

  for (const uint32_t *element_pointer = values; element_pointer != end_pointer;
       ++element_pointer) {
    sum += *element_pointer;
  }

  return sum;
}

/*
 * Returns the sum of the values, summed by one recursive call per element.
 */
uint64_t sum_with_recursion(const uint32_t *values, size_t count) {
  if (count == 0) {
    return 0;
  }

  return values[0] + sum_with_recursion(values + 1, count - 1);
}

/*
 * Returns the largest value, found with a branch for each comparison.
 */
uint32_t max_with_branch(const uint32_t *values, size_t count) {
  uint32_t maximum_value = 0;

  for (size_t i = 0; i < count; ++i) {
    if (values[i] > maximum_value) {
      maximum_value = values[i];
    }
  }

  return maximum_value;
}

/*
 * Returns the largest value, selected with a bit mask instead of a branch.
 */
uint32_t max_with_branchless(const uint32_t *values, size_t count) {
  uint32_t maximum_value = 0;

  for (size_t i = 0; i < count; ++i) {
    uint32_t select_mask = (uint32_t)0 - (uint32_t)(values[i] > maximum_value);

    maximum_value = (values[i] & select_mask) | (maximum_value & ~select_mask);
  }

  return maximum_value;
}

/*
 * Fills an array with pseudo-random values, runs every reduction on it, and
 * returns an exit code from the results.
 */
int main(int argc, char **argv) {
  uint32_t values[ELEMENT_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < ELEMENT_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    values[i] = (seed >> 8) & VALUE_MASK;
  }

  uint64_t index_loop_sum = sum_with_index_loop(values, ELEMENT_COUNT);
  uint64_t pointer_walk_sum = sum_with_pointer_walk(values, ELEMENT_COUNT);
  uint64_t recursive_sum = sum_with_recursion(values, ELEMENT_COUNT);
  uint64_t branch_maximum = max_with_branch(values, ELEMENT_COUNT);
  uint64_t branchless_maximum = max_with_branchless(values, ELEMENT_COUNT);
  uint64_t checksum = index_loop_sum + pointer_walk_sum + recursive_sum +
                      branch_maximum + branchless_maximum;

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
