// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define MAX_ITEM_COUNT 64
#define SAMPLE_ITEM_COUNT 48
#define PARTIAL_SHUFFLE_COUNT 12
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u

typedef struct {
  uint32_t key;
  uint32_t value;
} ShuffleItem;

/*
 * Advances a 32-bit xorshift random state.
 * Returns the new state, which is also stored in state.
 */
static uint32_t xorshift32(uint32_t *state) {
  uint32_t value = *state;

  value ^= value << 13u;
  value ^= value >> 17u;
  value ^= value << 5u;
  *state = value;

  return value;
}

/*
 * Advances a 32-bit linear congruential random state.
 * Returns the new state, which is also stored in state.
 */
static uint32_t lcg32(uint32_t *state) {
  *state = *state * LCG_MULTIPLIER + LCG_INCREMENT;

  return *state;
}

/*
 * Hashes an array of 32-bit values with FNV-1a.
 * Returns the 32-bit hash.
 */
static uint32_t hash_u32_array(const uint32_t *values, size_t value_count) {
  uint32_t hash = FNV_OFFSET_BASIS;

  for (size_t i = 0; i < value_count; ++i) {
    hash = (hash ^ values[i]) * FNV_PRIME;
  }

  return hash;
}

/*
 * Shuffles a copy of the source backward with xorshift and returns the hash of
 * the shuffled copy. Returns 0 if the item count is too large.
 */
uint32_t fisher_yates_backward_xorshift(const uint32_t *source,
                                        size_t item_count, uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&random_state) % (uint32_t)i);
    uint32_t swapped_value = values[i - 1];

    values[i - 1] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Shuffles a copy of the source forward with xorshift and returns the hash of
 * the shuffled copy. Returns 0 if the item count is too large.
 */
uint32_t fisher_yates_forward_xorshift(const uint32_t *source,
                                       size_t item_count, uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = 0; i + 1 < item_count; ++i) {
    size_t span = item_count - i;
    size_t j = i + (size_t)(xorshift32(&random_state) % (uint32_t)span);
    uint32_t swapped_value = values[i];

    values[i] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Shuffles by writing each source item into a random slot of the destination,
 * inside out. Returns the hash of the destination, or 0 if the item count is
 * out of range.
 */
uint32_t fisher_yates_inside_out(const uint32_t *source, size_t item_count,
                                 uint32_t seed) {
  uint32_t destination[MAX_ITEM_COUNT] = {0};

  if (item_count == 0 || item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  uint32_t random_state = seed | 1u;

  destination[0] = source[0];

  for (size_t i = 1; i < item_count; ++i) {
    size_t j = (size_t)(xorshift32(&random_state) % (uint32_t)(i + 1));

    if (j != i) {
      destination[i] = destination[j];
    }

    destination[j] = source[i];
  }

  return hash_u32_array(destination, item_count);
}

/*
 * Draws a random number in the range [0, range) with Lemire's
 * multiply-and-reject method. Returns the bounded random number.
 */
static uint32_t bounded_lemire(uint32_t *random_state, uint32_t range) {
  uint32_t value = xorshift32(random_state);
  uint64_t product = (uint64_t)value * (uint64_t)range;
  uint32_t low_part = (uint32_t)product;

  if (low_part < range) {
    uint32_t threshold = (0u - range) % range;

    while (low_part < threshold) {
      value = xorshift32(random_state);
      product = (uint64_t)value * (uint64_t)range;
      low_part = (uint32_t)product;
    }
  }

  return (uint32_t)(product >> 32u);
}

/*
 * Shuffles a copy of the source backward, drawing indices with Lemire's bounded
 * method. Returns the hash of the shuffled copy, or 0 if the item count is too
 * large.
 */
uint32_t fisher_yates_lemire_range(const uint32_t *source, size_t item_count,
                                   uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)bounded_lemire(&random_state, (uint32_t)i);
    uint32_t swapped_value = values[i - 1];

    values[i - 1] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Draws a random number in the range [0, range) by masking and rejecting values
 * out of range. Returns the bounded random number.
 */
static uint32_t bounded_mask(uint32_t *random_state, uint32_t range) {
  uint32_t mask = 1u;

  while (mask < range) {
    mask = (mask << 1u) | 1u;
  }

  uint32_t value;

  do {
    value = xorshift32(random_state) & mask;
  } while (value >= range);

  return value;
}

/*
 * Shuffles a copy of the source backward, drawing indices with masked rejection
 * sampling. Returns the hash of the shuffled copy, or 0 if the item count is
 * too large.
 */
uint32_t fisher_yates_rejection_mask(const uint32_t *source, size_t item_count,
                                     uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)bounded_mask(&random_state, (uint32_t)i);
    uint32_t swapped_value = values[i - 1];

    values[i - 1] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Runs only the first shuffle_count steps of a forward Fisher-Yates shuffle.
 * Returns the hash of the first shuffle_count values, or 0 if the counts are
 * out of range.
 */
uint32_t fisher_yates_partial_shuffle(const uint32_t *source, size_t item_count,
                                      size_t shuffle_count, uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT || shuffle_count > item_count) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = 0; i < shuffle_count; ++i) {
    size_t j =
        i + (size_t)(xorshift32(&random_state) % (uint32_t)(item_count - i));
    uint32_t swapped_value = values[i];

    values[i] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(values, shuffle_count);
}

/*
 * Shuffles a copy of the source backward, walking a pointer from the end toward
 * the start. Returns the hash of the shuffled copy, or 0 if the item count is
 * out of range.
 */
uint32_t fisher_yates_pointer_walk(const uint32_t *source, size_t item_count,
                                   uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count == 0 || item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;
  uint32_t *end_pointer = values + item_count;

  while (end_pointer > values + 1) {
    --end_pointer;

    uint32_t span = (uint32_t)(end_pointer - values) + 1u;
    uint32_t *pick_pointer = values + (xorshift32(&random_state) % span);
    uint32_t swapped_value = *end_pointer;

    *end_pointer = *pick_pointer;
    *pick_pointer = swapped_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Shuffles a copy of the source backward with an LCG, skipping swaps where the
 * indices match. Returns the hash of the shuffled copy, or 0 if the item count
 * is too large.
 */
uint32_t fisher_yates_lcg_swap_if_different(const uint32_t *source,
                                            size_t item_count, uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)(lcg32(&random_state) % (uint32_t)i);

    if (j != i - 1) {
      uint32_t swapped_value = values[i - 1];

      values[i - 1] = values[j];
      values[j] = swapped_value;
    }
  }

  return hash_u32_array(values, item_count);
}

/*
 * Shuffles a copy of the source backward with an LCG, swapping on every step.
 * Returns the hash of the shuffled copy, or 0 if the item count is too large.
 */
uint32_t fisher_yates_unconditional_swap(const uint32_t *source,
                                         size_t item_count, uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)(lcg32(&random_state) % (uint32_t)i);
    uint32_t first_value = values[i - 1];
    uint32_t second_value = values[j];

    values[i - 1] = second_value;
    values[j] = first_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Shuffles a copy of the source into a single cycle with Sattolo's algorithm.
 * Returns the hash of the shuffled copy, or 0 if the item count is too large.
 */
uint32_t fisher_yates_sattolo_cycle(const uint32_t *source, size_t item_count,
                                    uint32_t seed) {
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    values[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&random_state) % (uint32_t)(i - 1));
    uint32_t swapped_value = values[i - 1];

    values[i - 1] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(values, item_count);
}

/*
 * Shuffles paired key and value arrays with the same random swaps.
 * Returns the XOR of the key hash and the value hash, or 0 if the item count is
 * too large.
 */
uint32_t fisher_yates_struct_of_arrays(const uint32_t *source_keys,
                                       const uint32_t *source_values,
                                       size_t item_count, uint32_t seed) {
  uint32_t keys[MAX_ITEM_COUNT] = {0};
  uint32_t values[MAX_ITEM_COUNT] = {0};

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    keys[i] = source_keys[i];
    values[i] = source_values[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&random_state) % (uint32_t)i);
    uint32_t swapped_key = keys[i - 1];

    keys[i - 1] = keys[j];
    keys[j] = swapped_key;

    uint32_t swapped_value = values[i - 1];

    values[i - 1] = values[j];
    values[j] = swapped_value;
  }

  return hash_u32_array(keys, item_count) ^ hash_u32_array(values, item_count);
}

/*
 * Shuffles an array of key and value structs and hashes every key and value in
 * order. Returns the hash of the shuffled items, or 0 if the item count is too
 * large.
 */
uint32_t fisher_yates_array_of_structs(const ShuffleItem *source,
                                       size_t item_count, uint32_t seed) {
  ShuffleItem items[MAX_ITEM_COUNT];

  if (item_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    items[i] = source[i];
  }

  uint32_t random_state = seed | 1u;

  for (size_t i = item_count; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&random_state) % (uint32_t)i);
    ShuffleItem swapped_item = items[i - 1];

    items[i - 1] = items[j];
    items[j] = swapped_item;
  }

  uint32_t hash = FNV_OFFSET_BASIS;

  for (size_t i = 0; i < item_count; ++i) {
    hash = (hash ^ items[i].key) * FNV_PRIME;
    hash = (hash ^ items[i].value) * FNV_PRIME;
  }

  return hash;
}

/*
 * Runs every Fisher-Yates variant on generated keys and values.
 * Returns an exit code derived from all the hashes.
 */
int main(int argc, char **argv) {
  uint32_t keys[SAMPLE_ITEM_COUNT];
  uint32_t values[SAMPLE_ITEM_COUNT];
  ShuffleItem items[SAMPLE_ITEM_COUNT];

  for (size_t i = 0; i < SAMPLE_ITEM_COUNT; ++i) {
    keys[i] = (uint32_t)i * 3u + (uint32_t)(unsigned)argc;
    values[i] = (uint32_t)(i ^ (size_t)(unsigned)argc) * 5u + 1u;
    items[i].key = keys[i];
    items[i].value = values[i];
  }

  uint32_t seed = 0x9e3779b9u ^ ((uint32_t)(unsigned)argc * 2654435761u);
  uint32_t combined_hash = 0;

  combined_hash ^=
      fisher_yates_backward_xorshift(keys, SAMPLE_ITEM_COUNT, seed);
  combined_hash +=
      fisher_yates_forward_xorshift(keys, SAMPLE_ITEM_COUNT, seed + 1u);
  combined_hash ^= fisher_yates_inside_out(keys, SAMPLE_ITEM_COUNT, seed + 2u);
  combined_hash +=
      fisher_yates_lemire_range(keys, SAMPLE_ITEM_COUNT, seed + 3u);
  combined_hash ^=
      fisher_yates_rejection_mask(keys, SAMPLE_ITEM_COUNT, seed + 4u);
  combined_hash += fisher_yates_partial_shuffle(
      keys, SAMPLE_ITEM_COUNT, PARTIAL_SHUFFLE_COUNT, seed + 5u);
  combined_hash ^=
      fisher_yates_pointer_walk(keys, SAMPLE_ITEM_COUNT, seed + 6u);
  combined_hash +=
      fisher_yates_lcg_swap_if_different(keys, SAMPLE_ITEM_COUNT, seed + 7u);
  combined_hash ^=
      fisher_yates_unconditional_swap(keys, SAMPLE_ITEM_COUNT, seed + 8u);
  combined_hash +=
      fisher_yates_sattolo_cycle(keys, SAMPLE_ITEM_COUNT, seed + 9u);
  combined_hash ^= fisher_yates_struct_of_arrays(keys, values,
                                                 SAMPLE_ITEM_COUNT, seed + 10u);
  combined_hash +=
      fisher_yates_array_of_structs(items, SAMPLE_ITEM_COUNT, seed + 11u);

  return (int)((combined_hash + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
