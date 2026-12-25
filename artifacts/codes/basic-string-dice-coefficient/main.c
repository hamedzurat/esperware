// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define SAMPLE_LENGTH 24
#define MAX_TEXT_LENGTH 64
#define MAX_GRAM_COUNT 64
#define HASH_TABLE_CAPACITY 128
#define BITSET_WORD_COUNT 4
#define KNUTH_HASH_MULTIPLIER 2654435761u
#define SMALL_HASH_MULTIPLIER 40503u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define QUERY_LENGTH 16
#define CANDIDATE_COUNT 4
#define CANDIDATE_STRIDE 16

static const uint32_t DICE_SCALE = 1000000u;

/*
 * Sorts 16-bit values in place with insertion sort.
 */
void dice_sort_uint16(uint16_t *values, size_t value_count) {
  for (size_t i = 1; i < value_count; ++i) {
    uint16_t key = values[i];
    size_t j = i;

    while (j > 0 && values[j - 1] > key) {
      values[j] = values[j - 1];
      --j;
    }

    values[j] = key;
  }
}

/*
 * Sorts 32-bit values in place with insertion sort.
 */
void dice_sort_uint32(uint32_t *values, size_t value_count) {
  for (size_t i = 1; i < value_count; ++i) {
    uint32_t key = values[i];
    size_t j = i;

    while (j > 0 && values[j - 1] > key) {
      values[j] = values[j - 1];
      --j;
    }

    values[j] = key;
  }
}

/*
 * Counts shared bigrams by naive search, matching each bigram of the second
 * text at most once. Returns the Dice score scaled by DICE_SCALE.
 */
uint32_t dice_bigram_naive(const uint8_t *first_text, size_t first_length,
                           const uint8_t *second_text, size_t second_length) {
  if (first_length < 2 || second_length < 2) {
    return (first_length == second_length) ? DICE_SCALE : 0u;
  }

  uint8_t is_matched[MAX_GRAM_COUNT];
  size_t first_count = first_length - 1;
  size_t second_count = second_length - 1;

  if (second_count > MAX_GRAM_COUNT) {
    return 0;
  }

  for (size_t j = 0; j < second_count; ++j) {
    is_matched[j] = 0;
  }

  size_t common_count = 0;

  for (size_t i = 0; i < first_count; ++i) {
    for (size_t j = 0; j < second_count; ++j) {
      if (!is_matched[j] && first_text[i] == second_text[j] &&
          first_text[i + 1] == second_text[j + 1]) {
        is_matched[j] = 1;
        ++common_count;
        break;
      }
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    (first_count + second_count));
}

/*
 * Counts shared bigrams by sorting both lists and merging them. Returns the
 * Dice score scaled by DICE_SCALE.
 */
uint32_t dice_bigram_sort_merge(const uint8_t *first_text, size_t first_length,
                                const uint8_t *second_text,
                                size_t second_length) {
  if (first_length < 2 || second_length < 2) {
    return (first_length == second_length) ? DICE_SCALE : 0u;
  }

  size_t first_count = first_length - 1;
  size_t second_count = second_length - 1;

  if (first_count > MAX_GRAM_COUNT || second_count > MAX_GRAM_COUNT) {
    return 0;
  }

  uint16_t first_bigrams[MAX_GRAM_COUNT];
  uint16_t second_bigrams[MAX_GRAM_COUNT];

  for (size_t i = 0; i < first_count; ++i) {
    first_bigrams[i] =
        (uint16_t)(((uint16_t)first_text[i] << 8) | first_text[i + 1]);
  }

  for (size_t j = 0; j < second_count; ++j) {
    second_bigrams[j] =
        (uint16_t)(((uint16_t)second_text[j] << 8) | second_text[j + 1]);
  }

  dice_sort_uint16(first_bigrams, first_count);
  dice_sort_uint16(second_bigrams, second_count);

  size_t i = 0;
  size_t j = 0;
  size_t common_count = 0;

  while (i < first_count && j < second_count) {
    if (first_bigrams[i] == second_bigrams[j]) {
      ++common_count;
      ++i;
      ++j;
    } else if (first_bigrams[i] < second_bigrams[j]) {
      ++i;
    } else {
      ++j;
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    (first_count + second_count));
}

/*
 * Counts shared bigrams with a hash table of counts, so repeated bigrams match
 * at most as often as they occur. Returns the Dice score scaled by DICE_SCALE.
 */
uint32_t dice_bigram_hash_bag(const uint8_t *first_text, size_t first_length,
                              const uint8_t *second_text,
                              size_t second_length) {
  if (first_length < 2 || second_length < 2) {
    return (first_length == second_length) ? DICE_SCALE : 0u;
  }

  const size_t table_capacity = HASH_TABLE_CAPACITY;
  uint32_t bigram_keys[HASH_TABLE_CAPACITY];
  uint16_t occurrence_counts[HASH_TABLE_CAPACITY];

  for (size_t i = 0; i < table_capacity; ++i) {
    bigram_keys[i] = UINT32_MAX;
    occurrence_counts[i] = 0;
  }

  for (size_t i = 0; i + 1 < first_length; ++i) {
    uint32_t bigram_code = ((uint32_t)first_text[i] << 8) | first_text[i + 1];
    size_t slot_index =
        (bigram_code * KNUTH_HASH_MULTIPLIER) & (table_capacity - 1);

    while (bigram_keys[slot_index] != UINT32_MAX &&
           bigram_keys[slot_index] != bigram_code) {
      slot_index = (slot_index + 1) & (table_capacity - 1);
    }

    bigram_keys[slot_index] = bigram_code;
    occurrence_counts[slot_index] =
        (uint16_t)(occurrence_counts[slot_index] + 1u);
  }

  size_t common_count = 0;

  for (size_t j = 0; j + 1 < second_length; ++j) {
    uint32_t bigram_code = ((uint32_t)second_text[j] << 8) | second_text[j + 1];
    size_t slot_index =
        (bigram_code * KNUTH_HASH_MULTIPLIER) & (table_capacity - 1);

    while (bigram_keys[slot_index] != UINT32_MAX &&
           bigram_keys[slot_index] != bigram_code) {
      slot_index = (slot_index + 1) & (table_capacity - 1);
    }

    if (bigram_keys[slot_index] == bigram_code &&
        occurrence_counts[slot_index] > 0) {
      occurrence_counts[slot_index] =
          (uint16_t)(occurrence_counts[slot_index] - 1u);
      ++common_count;
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    ((first_length - 1) + (second_length - 1)));
}

/*
 * Counts shared unique bigrams with two hash sets. Returns the Dice score
 * scaled by DICE_SCALE.
 */
uint32_t dice_bigram_hash_set(const uint8_t *first_text, size_t first_length,
                              const uint8_t *second_text,
                              size_t second_length) {
  if (first_length < 2 || second_length < 2) {
    return (first_length == second_length) ? DICE_SCALE : 0u;
  }

  const size_t table_capacity = HASH_TABLE_CAPACITY;
  uint32_t first_keys[HASH_TABLE_CAPACITY];
  uint32_t second_keys[HASH_TABLE_CAPACITY];

  for (size_t i = 0; i < table_capacity; ++i) {
    first_keys[i] = UINT32_MAX;
    second_keys[i] = UINT32_MAX;
  }

  size_t first_unique_count = 0;
  size_t second_unique_count = 0;
  size_t common_count = 0;

  for (size_t i = 0; i + 1 < first_length; ++i) {
    uint32_t bigram_code = ((uint32_t)first_text[i] << 8) | first_text[i + 1];
    size_t slot_index =
        (bigram_code * SMALL_HASH_MULTIPLIER) & (table_capacity - 1);

    while (first_keys[slot_index] != UINT32_MAX &&
           first_keys[slot_index] != bigram_code) {
      slot_index = (slot_index + 1) & (table_capacity - 1);
    }

    if (first_keys[slot_index] == UINT32_MAX) {
      first_keys[slot_index] = bigram_code;
      ++first_unique_count;
    }
  }

  for (size_t j = 0; j + 1 < second_length; ++j) {
    uint32_t bigram_code = ((uint32_t)second_text[j] << 8) | second_text[j + 1];
    size_t slot_index =
        (bigram_code * SMALL_HASH_MULTIPLIER) & (table_capacity - 1);

    while (second_keys[slot_index] != UINT32_MAX &&
           second_keys[slot_index] != bigram_code) {
      slot_index = (slot_index + 1) & (table_capacity - 1);
    }

    if (second_keys[slot_index] == UINT32_MAX) {
      second_keys[slot_index] = bigram_code;
      ++second_unique_count;

      size_t lookup_slot_index =
          (bigram_code * SMALL_HASH_MULTIPLIER) & (table_capacity - 1);

      while (first_keys[lookup_slot_index] != UINT32_MAX &&
             first_keys[lookup_slot_index] != bigram_code) {
        lookup_slot_index = (lookup_slot_index + 1) & (table_capacity - 1);
      }

      if (first_keys[lookup_slot_index] == bigram_code) {
        ++common_count;
      }
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    (first_unique_count + second_unique_count));
}

/*
 * Counts shared unique bigrams with bitsets over lowercase letter codes.
 * Returns the Dice score scaled by DICE_SCALE.
 */
uint32_t dice_bigram_bitset16(const uint8_t *first_text, size_t first_length,
                              const uint8_t *second_text,
                              size_t second_length) {
  if (first_length < 2 || second_length < 2) {
    return (first_length == second_length) ? DICE_SCALE : 0u;
  }

  uint64_t first_bitset[BITSET_WORD_COUNT] = {0};
  uint64_t second_bitset[BITSET_WORD_COUNT] = {0};

  for (size_t i = 0; i + 1 < first_length; ++i) {
    unsigned bigram_code = (((unsigned)(first_text[i] - 'a') & 0xfu) << 4) |
                           ((unsigned)(first_text[i + 1] - 'a') & 0xfu);

    first_bitset[bigram_code >> 6] |= (1ULL << (bigram_code & 0x3fu));
  }

  for (size_t j = 0; j + 1 < second_length; ++j) {
    unsigned bigram_code = (((unsigned)(second_text[j] - 'a') & 0xfu) << 4) |
                           ((unsigned)(second_text[j + 1] - 'a') & 0xfu);

    second_bitset[bigram_code >> 6] |= (1ULL << (bigram_code & 0x3fu));
  }

  size_t first_unique_count = 0;
  size_t second_unique_count = 0;
  size_t common_count = 0;

  for (size_t word_index = 0; word_index < BITSET_WORD_COUNT; ++word_index) {
    uint64_t first_word = first_bitset[word_index];
    uint64_t second_word = second_bitset[word_index];
    uint64_t common_word = first_word & second_word;

    while (first_word != 0) {
      first_word &= first_word - 1;
      ++first_unique_count;
    }

    while (second_word != 0) {
      second_word &= second_word - 1;
      ++second_unique_count;
    }

    while (common_word != 0) {
      common_word &= common_word - 1;
      ++common_count;
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    (first_unique_count + second_unique_count));
}

/*
 * Counts shared trigrams by sorting both lists and merging them. Returns the
 * Dice score scaled by DICE_SCALE.
 */
uint32_t dice_trigram_sort_merge(const uint8_t *first_text, size_t first_length,
                                 const uint8_t *second_text,
                                 size_t second_length) {
  if (first_length < 3 || second_length < 3) {
    return (first_length == second_length) ? DICE_SCALE : 0u;
  }

  size_t first_count = first_length - 2;
  size_t second_count = second_length - 2;

  if (first_count > MAX_GRAM_COUNT || second_count > MAX_GRAM_COUNT) {
    return 0;
  }

  uint32_t first_trigrams[MAX_GRAM_COUNT];
  uint32_t second_trigrams[MAX_GRAM_COUNT];

  for (size_t i = 0; i < first_count; ++i) {
    first_trigrams[i] = ((uint32_t)first_text[i] << 16) |
                        ((uint32_t)first_text[i + 1] << 8) | first_text[i + 2];
  }

  for (size_t j = 0; j < second_count; ++j) {
    second_trigrams[j] = ((uint32_t)second_text[j] << 16) |
                         ((uint32_t)second_text[j + 1] << 8) |
                         second_text[j + 2];
  }

  dice_sort_uint32(first_trigrams, first_count);
  dice_sort_uint32(second_trigrams, second_count);

  size_t i = 0;
  size_t j = 0;
  size_t common_count = 0;

  while (i < first_count && j < second_count) {
    if (first_trigrams[i] == second_trigrams[j]) {
      ++common_count;
      ++i;
      ++j;
    } else if (first_trigrams[i] < second_trigrams[j]) {
      ++i;
    } else {
      ++j;
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    (first_count + second_count));
}

/*
 * Counts shared n-grams by FNV-1a hashing each window, then sorting and merging
 * the hashes. Returns the Dice score scaled by DICE_SCALE.
 */
uint32_t dice_ngram_fnv(const uint8_t *first_text, size_t first_length,
                        const uint8_t *second_text, size_t second_length,
                        size_t gram_length) {
  if (gram_length == 0 || first_length < gram_length ||
      second_length < gram_length) {
    return 0;
  }

  size_t first_count = first_length - gram_length + 1;
  size_t second_count = second_length - gram_length + 1;

  if (first_count > MAX_GRAM_COUNT || second_count > MAX_GRAM_COUNT) {
    return 0;
  }

  uint32_t first_hashes[MAX_GRAM_COUNT];
  uint32_t second_hashes[MAX_GRAM_COUNT];

  for (size_t i = 0; i < first_count; ++i) {
    uint32_t hash = FNV_OFFSET_BASIS;

    for (size_t k = 0; k < gram_length; ++k) {
      hash = (hash ^ first_text[i + k]) * FNV_PRIME;
    }

    first_hashes[i] = hash;
  }

  for (size_t j = 0; j < second_count; ++j) {
    uint32_t hash = FNV_OFFSET_BASIS;

    for (size_t k = 0; k < gram_length; ++k) {
      hash = (hash ^ second_text[j + k]) * FNV_PRIME;
    }

    second_hashes[j] = hash;
  }

  dice_sort_uint32(first_hashes, first_count);
  dice_sort_uint32(second_hashes, second_count);

  size_t i = 0;
  size_t j = 0;
  size_t common_count = 0;

  while (i < first_count && j < second_count) {
    if (first_hashes[i] == second_hashes[j]) {
      ++common_count;
      ++i;
      ++j;
    } else if (first_hashes[i] < second_hashes[j]) {
      ++i;
    } else {
      ++j;
    }
  }

  return (uint32_t)((2u * common_count * (uint64_t)DICE_SCALE) /
                    (first_count + second_count));
}

/*
 * Lowercases both texts ASCII-wise, then counts shared bigrams. Returns the
 * Dice score scaled by DICE_SCALE.
 */
uint32_t dice_bigram_case_folded(const uint8_t *first_text, size_t first_length,
                                 const uint8_t *second_text,
                                 size_t second_length) {
  uint8_t first_folded[MAX_TEXT_LENGTH];
  uint8_t second_folded[MAX_TEXT_LENGTH];

  if (first_length > MAX_TEXT_LENGTH || second_length > MAX_TEXT_LENGTH) {
    return 0;
  }

  for (size_t i = 0; i < first_length; ++i) {
    uint8_t character = first_text[i];

    if (character >= 'A' && character <= 'Z') {
      character = (uint8_t)(character + ('a' - 'A'));
    }

    first_folded[i] = character;
  }

  for (size_t j = 0; j < second_length; ++j) {
    uint8_t character = second_text[j];

    if (character >= 'A' && character <= 'Z') {
      character = (uint8_t)(character + ('a' - 'A'));
    }

    second_folded[j] = character;
  }

  return dice_bigram_sort_merge(first_folded, first_length, second_folded,
                                second_length);
}

/*
 * Removes spaces from both texts, then counts shared bigrams. Returns the Dice
 * score scaled by DICE_SCALE.
 */
uint32_t dice_bigram_skip_space(const uint8_t *first_text, size_t first_length,
                                const uint8_t *second_text,
                                size_t second_length) {
  uint8_t first_without_spaces[MAX_TEXT_LENGTH];
  uint8_t second_without_spaces[MAX_TEXT_LENGTH];
  size_t first_kept_length = 0;
  size_t second_kept_length = 0;

  for (size_t i = 0; i < first_length && first_kept_length < MAX_TEXT_LENGTH;
       ++i) {
    if (first_text[i] != ' ') {
      first_without_spaces[first_kept_length] = first_text[i];
      ++first_kept_length;
    }
  }

  for (size_t j = 0; j < second_length && second_kept_length < MAX_TEXT_LENGTH;
       ++j) {
    if (second_text[j] != ' ') {
      second_without_spaces[second_kept_length] = second_text[j];
      ++second_kept_length;
    }
  }

  return dice_bigram_sort_merge(first_without_spaces, first_kept_length,
                                second_without_spaces, second_kept_length);
}

/*
 * Converts a scaled Dice score to a scaled Jaccard score. Returns 0 if the
 * denominator is zero.
 */
uint32_t dice_to_jaccard(uint32_t dice_score) {
  uint64_t denominator = 2u * (uint64_t)DICE_SCALE - dice_score;

  if (denominator == 0) {
    return 0;
  }

  return (uint32_t)(((uint64_t)dice_score * DICE_SCALE) / denominator);
}

/*
 * Returns the index of the candidate with the highest bigram Dice score against
 * the query. Ties keep the earliest.
 */
size_t dice_best_candidate(const uint8_t *query_text, size_t query_length,
                           const uint8_t *candidates, size_t candidate_count,
                           size_t candidate_stride) {
  size_t best_index = 0;
  uint32_t best_score = 0;

  for (size_t i = 0; i < candidate_count; ++i) {
    uint32_t score = dice_bigram_sort_merge(query_text, query_length,
                                            candidates + i * candidate_stride,
                                            candidate_stride);

    if (score > best_score) {
      best_score = score;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Runs every Dice coefficient variant on the same generated texts. Returns an
 * exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t first_text[SAMPLE_LENGTH];
  uint8_t second_text[SAMPLE_LENGTH];
  uint8_t candidates[CANDIDATE_COUNT * CANDIDATE_STRIDE];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SAMPLE_LENGTH; ++i) {
    first_text[i] = (uint8_t)('a' + ((i * 3u + seed) & 0x7u));
    second_text[i] = (uint8_t)('a' + ((i * 5u + seed) & 0x7u));

    if (i == 7) {
      second_text[i] = ' ';
    }

    if (i == 10) {
      second_text[i] = (uint8_t)(second_text[i] - ('a' - 'A'));
    }
  }

  for (size_t k = 0; k < CANDIDATE_COUNT; ++k) {
    for (size_t i = 0; i < CANDIDATE_STRIDE; ++i) {
      candidates[k * CANDIDATE_STRIDE + i] =
          (uint8_t)('a' + ((i + k + seed) & 0x7u));
    }
  }

  uint32_t dice_score = dice_bigram_sort_merge(first_text, SAMPLE_LENGTH,
                                               second_text, SAMPLE_LENGTH);
  uint64_t total = dice_score;

  total +=
      dice_bigram_naive(first_text, SAMPLE_LENGTH, second_text, SAMPLE_LENGTH);
  total += dice_bigram_hash_bag(first_text, SAMPLE_LENGTH, second_text,
                                SAMPLE_LENGTH);
  total += dice_bigram_hash_set(first_text, SAMPLE_LENGTH, second_text,
                                SAMPLE_LENGTH);
  total += dice_bigram_bitset16(first_text, SAMPLE_LENGTH, second_text,
                                SAMPLE_LENGTH);
  total += dice_trigram_sort_merge(first_text, SAMPLE_LENGTH, second_text,
                                   SAMPLE_LENGTH);
  total +=
      dice_ngram_fnv(first_text, SAMPLE_LENGTH, second_text, SAMPLE_LENGTH, 4);
  total += dice_bigram_case_folded(first_text, SAMPLE_LENGTH, second_text,
                                   SAMPLE_LENGTH);
  total += dice_bigram_skip_space(first_text, SAMPLE_LENGTH, second_text,
                                  SAMPLE_LENGTH);
  total += dice_to_jaccard(dice_score);
  total += dice_best_candidate(first_text, QUERY_LENGTH, candidates,
                               CANDIDATE_COUNT, CANDIDATE_STRIDE);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
