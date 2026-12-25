// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define SEED_STRIDE 13u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define EXIT_CODE_MASK 0x7fu

/*
 * Sorts values with gaps that halve from half the count down to one.
 * Returns the number of element moves made.
 */
uint32_t shell_sort_halving_gaps(int32_t *values, size_t value_count) {
  uint32_t move_count = 0;
  for (size_t gap = value_count / 2; gap > 0; gap /= 2) {
    for (size_t i = gap; i < value_count; ++i) {
      int32_t key_value = values[i];
      size_t j = i;
      while (j >= gap && values[j - gap] > key_value) {
        values[j] = values[j - gap];
        j -= gap;
        ++move_count;
      }

      values[j] = key_value;
    }
  }

  return move_count;
}

/*
 * Sorts values with Knuth's gap sequence, where each gap is three times the
 * previous plus one. Returns the number of element moves made.
 */
uint32_t shell_sort_knuth_gaps(int32_t *values, size_t value_count) {
  uint32_t move_count = 0;
  size_t gap = 1;
  while (gap < value_count / 3) {
    gap = gap * 3 + 1;
  }

  for (; gap > 0; gap /= 3) {
    for (size_t i = gap; i < value_count; ++i) {
      int32_t key_value = values[i];
      size_t j = i;
      while (j >= gap && values[j - gap] > key_value) {
        values[j] = values[j - gap];
        j -= gap;
        ++move_count;
      }

      values[j] = key_value;
    }
  }

  return move_count;
}

/*
 * Sorts values with a fixed table of Ciura gaps, largest first.
 * Returns the number of element moves made.
 */
uint32_t shell_sort_ciura_table(int32_t *values, size_t value_count) {
  const size_t ciura_gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};
  uint32_t move_count = 0;
  for (size_t gap_index = 0;
       gap_index < sizeof ciura_gaps / sizeof ciura_gaps[0]; ++gap_index) {
    size_t gap = ciura_gaps[gap_index];
    for (size_t i = gap; i < value_count; ++i) {
      int32_t key_value = values[i];
      size_t j = i;
      while (j >= gap && values[j - gap] > key_value) {
        values[j] = values[j - gap];
        j -= gap;
        ++move_count;
      }

      values[j] = key_value;
    }
  }

  return move_count;
}

/*
 * Runs every shell sort variant on generated values and digests the results.
 * Returns an exit code derived from the digest.
 */
int main(int argc, char **argv) {
  int32_t halving_values[VALUE_COUNT];
  int32_t knuth_values[VALUE_COUNT];
  int32_t ciura_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t mixed_value =
        ((uint32_t)i * VALUE_STRIDE + seed * SEED_STRIDE) % VALUE_MODULUS;
    halving_values[i] = (int32_t)mixed_value - VALUE_BIAS;
    knuth_values[i] = halving_values[i];
    ciura_values[i] = halving_values[i];
  }

  uint32_t value_digest = shell_sort_halving_gaps(halving_values, VALUE_COUNT);
  value_digest += shell_sort_knuth_gaps(knuth_values, VALUE_COUNT);
  value_digest += shell_sort_ciura_table(ciura_values, VALUE_COUNT);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t position_weight = (uint32_t)i + 1u;
    value_digest +=
        (uint32_t)(halving_values[i] + VALUE_BIAS) * position_weight;
    value_digest ^= (uint32_t)(knuth_values[i] + VALUE_BIAS) * position_weight;
    value_digest += (uint32_t)(ciura_values[i] + VALUE_BIAS) * position_weight;
  }

  return (int)(value_digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
