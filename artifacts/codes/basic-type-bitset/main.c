// @esw loop array char enum struct bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
  BITSET_WORDS = 4,
  BITS_PER_WORD = 64,
  BITSET_BITS = BITSET_WORDS * BITS_PER_WORD,
  PRIME_LIMIT = 32,
  OPERATION_COUNT = 64
};

#define EXIT_CODE_MASK 0x7fu

struct Bitset {
  uint64_t words[BITSET_WORDS];
};

/*
 * Sets the bit at index.
 */
void bitset_set_bit(struct Bitset *bitset, size_t index) {
  size_t word_index = index / BITS_PER_WORD;
  uint64_t bit_mask = UINT64_C(1) << (index % BITS_PER_WORD);

  bitset->words[word_index] |= bit_mask;
}

/*
 * Clears the bit at index.
 */
void bitset_clear_bit(struct Bitset *bitset, size_t index) {
  size_t word_index = index / BITS_PER_WORD;
  uint64_t bit_mask = UINT64_C(1) << (index % BITS_PER_WORD);

  bitset->words[word_index] &= ~bit_mask;
}

/*
 * Flips the bit at index.
 */
void bitset_toggle_bit(struct Bitset *bitset, size_t index) {
  size_t word_index = index / BITS_PER_WORD;
  uint64_t bit_mask = UINT64_C(1) << (index % BITS_PER_WORD);

  bitset->words[word_index] ^= bit_mask;
}

/*
 * Returns true if the bit at index is set.
 */
bool bitset_test_bit(const struct Bitset *bitset, size_t index) {
  uint64_t word_value = bitset->words[index / BITS_PER_WORD];

  return ((word_value >> (index % BITS_PER_WORD)) & 1u) != 0;
}

/*
 * Sets the bit at index to is_set, using a branch to choose the operation.
 */
void bitset_assign_bit_with_branch(struct Bitset *bitset, size_t index,
                                   bool is_set) {
  uint64_t bit_mask = UINT64_C(1) << (index % BITS_PER_WORD);

  if (is_set) {
    bitset->words[index / BITS_PER_WORD] |= bit_mask;
  } else {
    bitset->words[index / BITS_PER_WORD] &= ~bit_mask;
  }
}

/*
 * Sets the bit at index to is_set, using masks instead of a branch.
 */
void bitset_assign_bit_branchless(struct Bitset *bitset, size_t index,
                                  bool is_set) {
  uint64_t bit_mask = UINT64_C(1) << (index % BITS_PER_WORD);
  uint64_t fill_mask = UINT64_C(0) - (uint64_t)is_set;
  uint64_t *word_pointer = &bitset->words[index / BITS_PER_WORD];

  *word_pointer = (*word_pointer & ~bit_mask) | (fill_mask & bit_mask);
}

/*
 * Sets the bits from first_index up to, but not including, end_index, one bit
 * at a time.
 */
void bitset_set_range_per_bit(struct Bitset *bitset, size_t first_index,
                              size_t end_index) {
  for (size_t i = first_index; i < end_index; ++i) {
    bitset->words[i / BITS_PER_WORD] |= UINT64_C(1) << (i % BITS_PER_WORD);
  }
}

/*
 * Sets the bits from first_index up to, but not including, end_index, one word
 * at a time.
 */
void bitset_set_range_per_word(struct Bitset *bitset, size_t first_index,
                               size_t end_index) {
  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    size_t word_begin_bit = word_index * BITS_PER_WORD;
    size_t word_end_bit = word_begin_bit + BITS_PER_WORD;
    size_t overlap_begin_bit =
        first_index > word_begin_bit ? first_index : word_begin_bit;
    size_t overlap_end_bit =
        end_index < word_end_bit ? end_index : word_end_bit;

    if (overlap_begin_bit < overlap_end_bit) {
      uint64_t range_mask =
          ~UINT64_C(0) >>
          (BITS_PER_WORD - (overlap_end_bit - overlap_begin_bit));

      bitset->words[word_index] |= range_mask
                                   << (overlap_begin_bit - word_begin_bit);
    }
  }
}

/*
 * Adds every bit of source into target.
 */
void bitset_union_words(struct Bitset *target, const struct Bitset *source) {
  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    target->words[word_index] |= source->words[word_index];
  }
}

/*
 * Returns true if every bit set in subset is also set in superset. Stops at the
 * first word that fails.
 */
bool bitset_is_subset_with_early_exit(const struct Bitset *subset,
                                      const struct Bitset *superset) {
  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    if ((subset->words[word_index] & ~superset->words[word_index]) != 0) {
      return false;
    }
  }

  return true;
}

/*
 * Returns the number of set bits, counted by testing each bit position.
 */
uint32_t bitset_count_bits_with_bit_scan(const struct Bitset *bitset) {
  uint32_t count = 0;

  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    for (uint32_t bit_index = 0; bit_index < BITS_PER_WORD; ++bit_index) {
      count += (uint32_t)((bitset->words[word_index] >> bit_index) & 1u);
    }
  }

  return count;
}

/*
 * Returns the number of set bits, counted by clearing the lowest set bit each
 * step.
 */
uint32_t bitset_count_bits_with_clear_lowest(const struct Bitset *bitset) {
  uint32_t count = 0;

  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    uint64_t remaining_bits = bitset->words[word_index];

    while (remaining_bits != 0) {
      ++count;
      remaining_bits &= remaining_bits - 1;
    }
  }

  return count;
}

/*
 * Returns the number of set bits, counted with parallel sums over bit pairs,
 * nibbles and bytes.
 */
uint32_t bitset_count_bits_with_parallel_sum(const struct Bitset *bitset) {
  uint32_t count = 0;

  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    uint64_t sums = bitset->words[word_index];

    // The final multiply adds every byte count into the top byte.
    sums -= (sums >> 1) & UINT64_C(0x5555555555555555);
    sums = (sums & UINT64_C(0x3333333333333333)) +
           ((sums >> 2) & UINT64_C(0x3333333333333333));
    sums = (sums + (sums >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
    count += (uint32_t)((sums * UINT64_C(0x0101010101010101)) >> 56);
  }

  return count;
}

/*
 * Returns the index of the lowest set bit, or BITSET_BITS if no bit is set.
 */
size_t bitset_find_first_set_bit(const struct Bitset *bitset) {
  for (size_t word_index = 0; word_index < BITSET_WORDS; ++word_index) {
    uint64_t word_value = bitset->words[word_index];

    if (word_value != 0) {
      size_t bit_index = 0;

      while (((word_value >> bit_index) & 1u) == 0) {
        ++bit_index;
      }

      return word_index * BITS_PER_WORD + bit_index;
    }
  }

  return BITSET_BITS;
}

/*
 * Returns true if value is a prime below PRIME_LIMIT, using a constant bit mask
 * of the primes.
 */
bool is_prime_below_32_with_constant_mask(uint32_t value) {
  const uint32_t prime_bit_mask = UINT32_C(0xA08A28AC);

  return value < PRIME_LIMIT && ((prime_bit_mask >> value) & 1u) != 0;
}

/*
 * Runs every bit operation on two generated bitsets. Returns an exit code
 * derived from the results.
 */
int main(int argc, char **argv) {
  size_t seed = (size_t)argc + (unsigned char)argv[0][0];
  struct Bitset left_bitset = {{0}};
  struct Bitset right_bitset = {{0}};

  for (size_t i = 0; i < OPERATION_COUNT; ++i) {
    bitset_set_bit(&left_bitset, (i * 7 + seed) % BITSET_BITS);
    bitset_set_bit(&right_bitset, (i * 13 + seed) % BITSET_BITS);
  }

  bitset_clear_bit(&left_bitset, seed % BITSET_BITS);
  bitset_toggle_bit(&right_bitset, (seed * 3) % BITSET_BITS);
  bitset_assign_bit_with_branch(&left_bitset, (seed * 5) % BITSET_BITS,
                                (seed & 1u) != 0);
  bitset_assign_bit_branchless(&right_bitset, (seed * 11) % BITSET_BITS,
                               (seed & 2u) != 0);
  bitset_set_range_per_bit(&left_bitset, seed % BITS_PER_WORD,
                           100 + seed % 128);
  bitset_set_range_per_word(&right_bitset, seed % 96, 128 + seed % 96);

  uint32_t result =
      (uint32_t)bitset_is_subset_with_early_exit(&left_bitset, &right_bitset);

  bitset_union_words(&left_bitset, &right_bitset);
  result += (uint32_t)bitset_test_bit(&left_bitset, (seed * 17) % BITSET_BITS);
  result += bitset_count_bits_with_bit_scan(&left_bitset);
  result += bitset_count_bits_with_clear_lowest(&right_bitset);
  result += bitset_count_bits_with_parallel_sum(&left_bitset);
  result += (uint32_t)bitset_find_first_set_bit(&right_bitset);
  result +=
      (uint32_t)is_prime_below_32_with_constant_mask((uint32_t)(seed % 40));

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
