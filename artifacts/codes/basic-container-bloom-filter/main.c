// @esw loop signed array float struct bits
#include <stddef.h>
#include <stdint.h>

#define WORD_COUNT 8u
#define BIT_COUNT 512u
#define PRIME_BIT_COUNT 509u
#define PROBE_COUNT 4u
#define KEY_COUNT 64u
#define INSERT_COUNT 32u
#define OTHER_KEY_OFFSET 16u
#define REMOVE_COUNT 8u
#define HASH_FIRST_MULTIPLIER 0x7feb352du
#define HASH_SECOND_MULTIPLIER 0x846ca68bu
#define GOLDEN_RATIO_MULTIPLIER 2654435761u

typedef struct {
  uint64_t words[WORD_COUNT];
} BitFilter;

typedef struct {
  uint8_t bytes[BIT_COUNT];
} ByteFilter;

typedef struct {
  uint8_t counters[BIT_COUNT];
} CountingFilter;

/*
 * Mixes the bits of a key into a well-distributed 32-bit hash.
 * Returns the mixed hash.
 */
uint32_t compute_mixed_hash(uint32_t key) {
  key ^= key >> 16;
  key *= HASH_FIRST_MULTIPLIER;
  key ^= key >> 15;
  key *= HASH_SECOND_MULTIPLIER;

  return key ^ (key >> 16);
}

/*
 * Sets PROBE_COUNT bits for the key, with indexes reduced by masking to the bit
 * count.
 */
void insert_with_masked_index(BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) & (BIT_COUNT - 1u);

    filter->words[bit >> 6] |= UINT64_C(1) << (bit & 0x3fu);
  }
}

/*
 * Checks the key's probe bits and stops at the first unset bit.
 * Returns 1 if all probe bits are set, otherwise 0.
 */
uint32_t query_with_early_exit(const BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) & (BIT_COUNT - 1u);

    if ((filter->words[bit >> 6] & (UINT64_C(1) << (bit & 0x3fu))) == 0) {
      return 0;
    }
  }

  return 1;
}

/*
 * Checks every probe bit without branching, combining the results with AND.
 * Returns 1 if all probe bits are set, otherwise 0.
 */
uint32_t query_with_branchless_and(const BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;
  uint64_t found = 1;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) & (BIT_COUNT - 1u);

    found &= filter->words[bit >> 6] >> (bit & 0x3fu);
  }

  return (uint32_t)found;
}

/*
 * Sets PROBE_COUNT bits for the key, with indexes reduced modulo a prime bit
 * count.
 */
void insert_with_modulo_prime(BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) % PRIME_BIT_COUNT;

    filter->words[bit >> 6] |= UINT64_C(1) << (bit & 0x3fu);
  }
}

/*
 * Checks the key's probe bits, with indexes reduced modulo a prime bit count.
 * Returns 1 if all probe bits are set, otherwise 0.
 */
uint32_t query_with_modulo_prime(const BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) % PRIME_BIT_COUNT;

    if (((filter->words[bit >> 6] >> (bit & 0x3fu)) & 1u) == 0) {
      return 0;
    }
  }

  return 1;
}

/*
 * Builds a 64-bit mask with four bits taken from different fields of the hash.
 * Returns the mask.
 */
uint64_t make_block_mask(uint32_t hash) {
  return (UINT64_C(1) << ((hash >> 3) & 0x3fu)) |
         (UINT64_C(1) << ((hash >> 9) & 0x3fu)) |
         (UINT64_C(1) << ((hash >> 15) & 0x3fu)) |
         (UINT64_C(1) << ((hash >> 21) & 0x3fu));
}

/*
 * Ors the key's block mask into the single word the key hashes to.
 */
void insert_into_single_word_block(BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);

  filter->words[hash & (WORD_COUNT - 1u)] |= make_block_mask(hash);
}

/*
 * Checks whether every bit of the key's block mask is set in its word.
 * Returns 1 if all bits are set, otherwise 0.
 */
uint32_t query_single_word_block(const BitFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint64_t mask = make_block_mask(hash);

  return (filter->words[hash & (WORD_COUNT - 1u)] & mask) == mask;
}

/*
 * Marks the key's probe cells in a byte array.
 */
void insert_into_byte_cells(ByteFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    filter->bytes[(hash + i * step) & (BIT_COUNT - 1u)] = 1;
  }
}

/*
 * Checks the key's probe cells in a byte array.
 * Returns 1 if all probe cells are set, otherwise 0.
 */
uint32_t query_byte_cells(const ByteFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;
  uint32_t found = 1;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    found &= filter->bytes[(hash + i * step) & (BIT_COUNT - 1u)];
  }

  return found;
}

/*
 * Increments the key's probe counters, stopping each counter at UINT8_MAX.
 */
void insert_into_saturating_counters(CountingFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t index = (hash + i * step) & (BIT_COUNT - 1u);

    if (filter->counters[index] != UINT8_MAX) {
      filter->counters[index] = (uint8_t)(filter->counters[index] + 1u);
    }
  }
}

/*
 * Checks whether every probe counter for the key is above zero.
 * Returns 1 if all counters are above zero, otherwise 0.
 */
uint32_t query_saturating_counters(const CountingFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    if (filter->counters[(hash + i * step) & (BIT_COUNT - 1u)] == 0) {
      return 0;
    }
  }

  return 1;
}

/*
 * Decrements the key's probe counters, leaving saturated counters unchanged.
 * Only previously inserted keys may be removed, or false negatives can appear.
 */
void remove_from_saturating_counters(CountingFilter *filter, uint32_t key) {
  uint32_t hash = compute_mixed_hash(key);
  uint32_t step = (hash >> 16) | 1u;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t index = (hash + i * step) & (BIT_COUNT - 1u);

    if (filter->counters[index] != 0 && filter->counters[index] != UINT8_MAX) {
      filter->counters[index] = (uint8_t)(filter->counters[index] - 1u);
    }
  }
}

/*
 * Ors every word of the source filter into the target filter.
 */
void union_filter_words(BitFilter *target, const BitFilter *source) {
  for (size_t i = 0; i < WORD_COUNT; ++i) {
    target->words[i] |= source->words[i];
  }
}

/*
 * Counts the set bits across all words, clearing the lowest set bit each step.
 * Returns the number of set bits.
 */
uint32_t count_set_bits(const BitFilter *filter) {
  uint32_t set_bit_count = 0;

  for (size_t i = 0; i < WORD_COUNT; ++i) {
    for (uint64_t word = filter->words[i]; word != 0; word &= word - 1u) {
      ++set_bit_count;
    }
  }

  return set_bit_count;
}

/*
 * Estimates the false positive rate as the fraction of set bits raised to the
 * probe count. Returns the estimated rate between 0.0 and 1.0.
 */
double estimate_false_positive_rate_from_fill(const BitFilter *filter) {
  double fill_ratio = (double)count_set_bits(filter) / (double)BIT_COUNT;
  double estimated_rate = 1.0;

  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    estimated_rate *= fill_ratio;
  }

  return estimated_rate;
}

/*
 * Builds every filter variant from generated keys and queries them.
 * Returns an exit code derived from the query results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t keys[KEY_COUNT];

  for (uint32_t i = 0; i < KEY_COUNT; ++i) {
    keys[i] = seed + i * GOLDEN_RATIO_MULTIPLIER;
  }

  BitFilter masked_filter = {{0}};
  BitFilter other_filter = {{0}};
  BitFilter prime_filter = {{0}};
  BitFilter blocked_filter = {{0}};
  ByteFilter byte_filter = {{0}};
  CountingFilter counting_filter = {{0}};

  for (size_t i = 0; i < INSERT_COUNT; ++i) {
    insert_with_masked_index(&masked_filter, keys[i]);
    insert_with_masked_index(&other_filter, keys[i + OTHER_KEY_OFFSET]);
    insert_with_modulo_prime(&prime_filter, keys[i]);
    insert_into_single_word_block(&blocked_filter, keys[i]);
    insert_into_byte_cells(&byte_filter, keys[i]);
    insert_into_saturating_counters(&counting_filter, keys[i]);
  }

  for (size_t i = 0; i < REMOVE_COUNT; ++i) {
    remove_from_saturating_counters(&counting_filter, keys[i]);
  }

  union_filter_words(&masked_filter, &other_filter);

  uint32_t result = count_set_bits(&masked_filter);
  double masked_false_positive_estimate =
      estimate_false_positive_rate_from_fill(&masked_filter);

  for (size_t i = 0; i < KEY_COUNT; ++i) {
    result += query_with_early_exit(&masked_filter, keys[i]);
    result += 3u * query_with_branchless_and(&other_filter, keys[i]);
    result += 5u * query_with_modulo_prime(&prime_filter, keys[i]);
    result += 7u * query_single_word_block(&blocked_filter, keys[i]);
    result += 11u * query_byte_cells(&byte_filter, keys[i]);
    result += 13u * query_saturating_counters(&counting_filter, keys[i]);
  }

  return (int)((result ^ (uint32_t)(masked_false_positive_estimate * 1000.0)) &
               0x7fu) +
         (argv[0][0] == 0);
}
