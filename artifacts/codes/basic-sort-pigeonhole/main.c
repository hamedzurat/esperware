// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define VALUE_BASE 20u
#define VALUE_RANGE 24u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define BUCKET_COUNT 16
#define BUCKET_MASK 0xfu
#define OFFSET_RANGE_LIMIT 32u
#define SORTED_FLAG_WEIGHT 1000u
#define EXIT_CODE_MASK 0x7fu

/*
 * Counts each value into a low-nibble bucket and returns a weighted checksum of
 * the bucket counts. Returns the checksum.
 */
uint32_t pigeonhole_counts_direct(const uint8_t *values, size_t value_count) {
  uint32_t hole_counts[BUCKET_COUNT] = {0};

  for (size_t i = 0; i < value_count; ++i) {
    hole_counts[values[i] & BUCKET_MASK]++;
  }

  uint32_t checksum = 0;
  for (uint32_t k = 0; k < BUCKET_COUNT; ++k) {
    checksum += hole_counts[k] * (k + 1u);
  }

  return checksum;
}

/*
 * Counting-sorts the values by their offset from the minimum, if their range
 * fits in 32 slots. Returns the number of values written, or 0 when the range
 * is too wide.
 */
uint32_t pigeonhole_sort_offset(const uint8_t *values, size_t value_count,
                                uint8_t *sorted_values) {
  uint8_t min_value = values[0];
  uint8_t max_value = values[0];
  for (size_t i = 1; i < value_count; ++i) {
    if (values[i] < min_value) {
      min_value = values[i];
    }

    if (values[i] > max_value) {
      max_value = values[i];
    }
  }

  uint32_t hole_counts[OFFSET_RANGE_LIMIT] = {0};
  uint32_t value_range = (uint32_t)max_value - (uint32_t)min_value + 1u;
  if (value_range > OFFSET_RANGE_LIMIT) {
    return 0;
  }

  for (size_t i = 0; i < value_count; ++i) {
    hole_counts[(uint32_t)values[i] - (uint32_t)min_value]++;
  }

  size_t output_index = 0;
  for (uint32_t k = 0; k < value_range; ++k) {
    for (uint32_t remaining_count = hole_counts[k]; remaining_count > 0;
         --remaining_count) {
      sorted_values[output_index++] = (uint8_t)(min_value + k);
    }
  }

  return (uint32_t)output_index;
}

/*
 * Counting-sorts the values by low-nibble bucket using prefix start positions.
 * Returns the running total, which equals value_count.
 */
uint32_t pigeonhole_sort_prefix(const uint8_t *values, size_t value_count,
                                uint8_t *sorted_values) {
  uint32_t start_positions[BUCKET_COUNT] = {0};
  for (size_t i = 0; i < value_count; ++i) {
    start_positions[values[i] & BUCKET_MASK]++;
  }

  uint32_t running_total = 0;
  for (size_t k = 0; k < BUCKET_COUNT; ++k) {
    uint32_t bucket_count = start_positions[k];
    start_positions[k] = running_total;
    running_total += bucket_count;
  }

  for (size_t i = 0; i < value_count; ++i) {
    uint8_t bucket_value = (uint8_t)(values[i] & BUCKET_MASK);
    sorted_values[start_positions[bucket_value]++] = bucket_value;
  }

  return running_total;
}

/*
 * Checks whether the values are non-decreasing and computes a position-weighted
 * sum of them. Returns SORTED_FLAG_WEIGHT when sorted, plus the low byte of the
 * weighted sum.
 */
uint32_t is_sorted_weighted(const uint8_t *values, size_t value_count) {
  uint32_t is_sorted = 1;
  uint32_t weighted_sum = 0;
  for (size_t i = 0; i < value_count; ++i) {
    if (i > 0 && values[i - 1] > values[i]) {
      is_sorted = 0;
    }

    weighted_sum += (uint32_t)values[i] * (uint32_t)(i + 1u);
  }

  return is_sorted * SORTED_FLAG_WEIGHT + (weighted_sum & 0xffu);
}

/*
 * Generates values, sorts them with two pigeonhole variants, and checks both
 * results. Returns an exit code derived from the counts and the checks.
 */
int main(int argc, char **argv) {
  uint8_t values[VALUE_COUNT];
  uint8_t sorted_offset[VALUE_COUNT];
  uint8_t sorted_prefix[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    values[i] = (uint8_t)(VALUE_BASE + ((seed >> 16) % VALUE_RANGE));
  }

  uint32_t direct_checksum = pigeonhole_counts_direct(values, VALUE_COUNT);
  uint32_t offset_count =
      pigeonhole_sort_offset(values, VALUE_COUNT, sorted_offset);
  uint32_t prefix_count =
      pigeonhole_sort_prefix(values, VALUE_COUNT, sorted_prefix);
  uint32_t check_offset = is_sorted_weighted(sorted_offset, offset_count);
  uint32_t check_prefix = is_sorted_weighted(sorted_prefix, prefix_count);

  uint32_t combined_result = direct_checksum + offset_count + prefix_count +
                             check_offset + check_prefix;
  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
