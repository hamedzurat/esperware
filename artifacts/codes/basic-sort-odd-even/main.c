// @esw loop signed array char
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define NETWORK_VALUE_COUNT 8
#define VALUE_STRIDE 37u
#define VALUE_MODULUS 101u
#define VALUE_BIAS 50
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Runs odd-even transposition rounds until a round makes no swap.
 * Returns the number of rounds made.
 */
size_t odd_even_sort_early_exit(int32_t *values, size_t value_count) {
  size_t round_count = 0;
  bool is_swapped;

  do {
    is_swapped = false;

    for (size_t start_index = 0; start_index < 2; ++start_index) {
      for (size_t i = start_index; i + 1 < value_count; i += 2) {
        if (values[i] > values[i + 1]) {
          int32_t swapped_value = values[i];
          values[i] = values[i + 1];
          values[i + 1] = swapped_value;
          is_swapped = true;
        }
      }
    }

    ++round_count;
  } while (is_swapped);

  return round_count;
}

/*
 * Sorts the values with fixed odd-even phases using branchless
 * compare-exchange. Returns the value at index value_count / 2, or 0 when the
 * count is zero.
 */
uint32_t odd_even_sort_branchless(uint32_t *values, size_t value_count) {
  for (size_t phase = 0; phase < value_count; ++phase) {
    for (size_t i = phase & 1u; i + 1 < value_count; i += 2) {
      uint32_t left_value = values[i];
      uint32_t right_value = values[i + 1];
      values[i] = left_value < right_value ? left_value : right_value;
      values[i + 1] = left_value < right_value ? right_value : left_value;
    }
  }

  return value_count > 0 ? values[value_count / 2] : 0u;
}

/*
 * Sorts eight input values with a fixed odd-even network and digests the sorted
 * values. Returns the digest of the sorted values.
 */
uint32_t odd_even_network_fixed_eight(const uint32_t *input) {
  uint32_t values[NETWORK_VALUE_COUNT];

  for (size_t i = 0; i < NETWORK_VALUE_COUNT; ++i) {
    values[i] = input[i];
  }

  for (size_t phase = 0; phase < NETWORK_VALUE_COUNT; ++phase) {
    for (size_t i = phase & 1u; i + 1 < NETWORK_VALUE_COUNT; i += 2) {
      uint32_t left_value = values[i];
      uint32_t right_value = values[i + 1];
      values[i] = left_value < right_value ? left_value : right_value;
      values[i + 1] = left_value < right_value ? right_value : left_value;
    }
  }

  uint32_t value_digest = 0;
  for (size_t i = 0; i < NETWORK_VALUE_COUNT; ++i) {
    value_digest = value_digest * DIGEST_MULTIPLIER + values[i];
  }

  return value_digest;
}

/*
 * Runs every odd-even sort variant on generated values and combines their
 * results. Returns an exit code derived from the combined result.
 */
int main(int argc, char **argv) {
  int32_t signed_values[VALUE_COUNT];
  uint32_t unsigned_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t mixed_value = ((uint32_t)i * VALUE_STRIDE + seed) % VALUE_MODULUS;
    signed_values[i] = (int32_t)mixed_value - VALUE_BIAS;
    unsigned_values[i] = mixed_value;
  }

  uint32_t network_digest = odd_even_network_fixed_eight(unsigned_values);
  size_t round_count = odd_even_sort_early_exit(signed_values, VALUE_COUNT);
  uint32_t middle_value =
      odd_even_sort_branchless(unsigned_values, VALUE_COUNT);
  size_t probe_index = (size_t)argc % VALUE_COUNT;
  uint32_t combined_result =
      network_digest + (uint32_t)round_count + middle_value +
      (uint32_t)signed_values[probe_index] + unsigned_values[probe_index];
  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
