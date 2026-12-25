// @esw loop array static_local char bits
#include <stddef.h>
#include <stdint.h>

#define TEXT_LENGTH 64
#define PATTERN_LENGTH 8
#define EARLY_EXIT_LIMIT 12
#define PERMILLE_SCALE 1000u

/*
 * Counts differing bytes with a branch per byte. Returns the Hamming distance.
 */
size_t hamming_bytes_branch(const uint8_t *first_bytes,
                            const uint8_t *second_bytes, size_t length) {
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    if (first_bytes[i] != second_bytes[i]) {
      ++distance;
    }
  }

  return distance;
}

/*
 * Counts differing bytes by adding a comparison result per byte. Returns the
 * Hamming distance.
 */
size_t hamming_bytes_branchless(const uint8_t *first_bytes,
                                const uint8_t *second_bytes, size_t length) {
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    distance += (size_t)(first_bytes[i] != second_bytes[i]);
  }

  return distance;
}

/*
 * Counts differing bytes by walking both buffers with pointers. Returns the
 * Hamming distance.
 */
size_t hamming_bytes_pointer(const uint8_t *first_bytes,
                             const uint8_t *second_bytes, size_t length) {
  size_t distance = 0;
  const uint8_t *end = first_bytes + length;

  while (first_bytes != end) {
    distance += (size_t)(*first_bytes != *second_bytes);
    ++first_bytes;
    ++second_bytes;
  }

  return distance;
}

/*
 * Counts differing bytes four at a time, then handles the remaining bytes.
 * Returns the Hamming distance.
 */
size_t hamming_bytes_unrolled_by_four(const uint8_t *first_bytes,
                                      const uint8_t *second_bytes,
                                      size_t length) {
  size_t distance = 0;
  size_t i = 0;

  for (; i + 4 <= length; i += 4) {
    distance += (size_t)(first_bytes[i] != second_bytes[i]);
    distance += (size_t)(first_bytes[i + 1] != second_bytes[i + 1]);
    distance += (size_t)(first_bytes[i + 2] != second_bytes[i + 2]);
    distance += (size_t)(first_bytes[i + 3] != second_bytes[i + 3]);
  }

  for (; i < length; ++i) {
    distance += (size_t)(first_bytes[i] != second_bytes[i]);
  }

  return distance;
}

/*
 * Counts differing bytes and stops once the count exceeds max_distance.
 * Returns the Hamming distance, or max_distance + 1 if it was exceeded.
 */
size_t hamming_bytes_early_exit(const uint8_t *first_bytes,
                                const uint8_t *second_bytes, size_t length,
                                size_t max_distance) {
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    if (first_bytes[i] != second_bytes[i]) {
      ++distance;

      if (distance > max_distance) {
        return max_distance + 1;
      }
    }
  }

  return distance;
}

/*
 * Sums the weight of each differing byte. Returns the weighted total.
 */
uint32_t hamming_bytes_weighted(const uint8_t *first_bytes,
                                const uint8_t *second_bytes,
                                const uint8_t *weights, size_t length) {
  uint32_t total = 0;

  for (size_t i = 0; i < length; ++i) {
    if (first_bytes[i] != second_bytes[i]) {
      total += weights[i];
    }
  }

  return total;
}

/*
 * Counts differing bytes with ASCII letters compared without case. Returns the
 * Hamming distance.
 */
size_t hamming_bytes_case_folded(const uint8_t *first_bytes,
                                 const uint8_t *second_bytes, size_t length) {
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    uint8_t first_character = first_bytes[i];
    uint8_t second_character = second_bytes[i];

    if (first_character >= 'A' && first_character <= 'Z') {
      first_character = (uint8_t)(first_character + ('a' - 'A'));
    }

    if (second_character >= 'A' && second_character <= 'Z') {
      second_character = (uint8_t)(second_character + ('a' - 'A'));
    }

    distance += (size_t)(first_character != second_character);
  }

  return distance;
}

/*
 * Counts differing bits by clearing the lowest set bit of each XOR result.
 * Returns the Hamming distance.
 */
size_t hamming_bits_kernighan(const uint8_t *first_bytes,
                              const uint8_t *second_bytes, size_t length) {
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    uint8_t difference = (uint8_t)(first_bytes[i] ^ second_bytes[i]);

    while (difference != 0) {
      difference = (uint8_t)(difference & (uint8_t)(difference - 1u));
      ++distance;
    }
  }

  return distance;
}

/*
 * Counts differing bits with a SWAR popcount on each XOR result. Returns the
 * Hamming distance.
 */
size_t hamming_bits_swar(const uint8_t *first_bytes,
                         const uint8_t *second_bytes, size_t length) {
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    uint32_t difference = (uint32_t)(first_bytes[i] ^ second_bytes[i]);

    difference = difference - ((difference >> 1) & 0x55u);
    difference = (difference & 0x33u) + ((difference >> 2) & 0x33u);
    difference = (difference + (difference >> 4)) & 0x0fu;
    distance += difference;
  }

  return distance;
}

/*
 * Counts differing bits by looking up the popcount of each nibble. Returns the
 * Hamming distance.
 */
size_t hamming_bits_nibble_lookup_table(const uint8_t *first_bytes,
                                        const uint8_t *second_bytes,
                                        size_t length) {
  static const uint8_t nibble_popcount_table[16] = {0, 1, 1, 2, 1, 2, 2, 3,
                                                    1, 2, 2, 3, 2, 3, 3, 4};
  size_t distance = 0;

  for (size_t i = 0; i < length; ++i) {
    uint8_t difference = (uint8_t)(first_bytes[i] ^ second_bytes[i]);

    distance += nibble_popcount_table[difference & 0x0fu] +
                nibble_popcount_table[difference >> 4];
  }

  return distance;
}

/*
 * Slides the pattern over the text and returns the smallest Hamming distance at
 * any position. Returns pattern_length if the pattern is longer than the text.
 */
size_t hamming_min_shift(const uint8_t *text, size_t text_length,
                         const uint8_t *pattern, size_t pattern_length) {
  if (pattern_length > text_length) {
    return pattern_length;
  }

  size_t best_distance = pattern_length;

  for (size_t window_start = 0; window_start <= text_length - pattern_length;
       ++window_start) {
    size_t distance = 0;

    for (size_t i = 0; i < pattern_length; ++i) {
      distance += (size_t)(text[window_start + i] != pattern[i]);
    }

    if (distance < best_distance) {
      best_distance = distance;
    }
  }

  return best_distance;
}

/*
 * Returns the similarity as a count of matching bytes per thousand. Returns
 * PERMILLE_SCALE for empty input.
 */
uint32_t hamming_similarity_permille(const uint8_t *first_bytes,
                                     const uint8_t *second_bytes,
                                     size_t length) {
  if (length == 0) {
    return PERMILLE_SCALE;
  }

  size_t distance = hamming_bytes_branchless(first_bytes, second_bytes, length);

  return (uint32_t)(((length - distance) * PERMILLE_SCALE) / length);
}

/*
 * Finds the codeword closest to the received word by bit distance, stopping
 * each count early once it cannot beat the best so far. Ties keep the earliest
 * codeword. Returns the index of that codeword, or 0 if there are no codewords.
 */
size_t hamming_nearest_codeword_index(const uint8_t *received_word,
                                      const uint8_t *codewords,
                                      size_t codeword_count, size_t word_size) {
  size_t best_index = 0;
  size_t best_distance = SIZE_MAX;

  for (size_t codeword_index = 0; codeword_index < codeword_count;
       ++codeword_index) {
    const uint8_t *codeword = codewords + codeword_index * word_size;
    size_t distance = 0;

    for (size_t byte_index = 0;
         byte_index < word_size && distance < best_distance; ++byte_index) {
      uint8_t difference =
          (uint8_t)(received_word[byte_index] ^ codeword[byte_index]);

      while (difference != 0) {
        difference = (uint8_t)(difference & (uint8_t)(difference - 1u));
        ++distance;
      }
    }

    if (distance < best_distance) {
      best_distance = distance;
      best_index = codeword_index;
    }
  }

  return best_index;
}

/*
 * Runs every Hamming distance variant on the same generated bytes. Returns an
 * exit code derived from the results.
 */

int main(int argc, char **argv) {
  uint8_t first_bytes[TEXT_LENGTH];
  uint8_t second_bytes[TEXT_LENGTH];
  uint8_t weights[TEXT_LENGTH];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    first_bytes[i] = (uint8_t)('a' + ((i * 5u + seed) & 0xfu));
    second_bytes[i] = (uint8_t)('a' + ((i * 3u + seed) & 0xfu));

    if ((i & 0x7u) == 0u) {
      second_bytes[i] = (uint8_t)(second_bytes[i] - ('a' - 'A'));
    }

    weights[i] = (uint8_t)(1u + (i & 0x3u));
  }

  size_t total = 0;

  total += hamming_bytes_branch(first_bytes, second_bytes, TEXT_LENGTH);
  total += hamming_bytes_branchless(first_bytes, second_bytes, TEXT_LENGTH);
  total += hamming_bytes_pointer(first_bytes, second_bytes, TEXT_LENGTH);
  total +=
      hamming_bytes_unrolled_by_four(first_bytes, second_bytes, TEXT_LENGTH);
  total += hamming_bytes_early_exit(first_bytes, second_bytes, TEXT_LENGTH,
                                    EARLY_EXIT_LIMIT);
  total +=
      hamming_bytes_weighted(first_bytes, second_bytes, weights, TEXT_LENGTH);
  total += hamming_bytes_case_folded(first_bytes, second_bytes, TEXT_LENGTH);
  total += hamming_bits_kernighan(first_bytes, second_bytes, TEXT_LENGTH);
  total += hamming_bits_swar(first_bytes, second_bytes, TEXT_LENGTH);
  total +=
      hamming_bits_nibble_lookup_table(first_bytes, second_bytes, TEXT_LENGTH);
  total +=
      hamming_min_shift(first_bytes, TEXT_LENGTH, second_bytes, PATTERN_LENGTH);
  total += hamming_similarity_permille(first_bytes, second_bytes, TEXT_LENGTH);
  total += hamming_nearest_codeword_index(
      first_bytes, second_bytes, TEXT_LENGTH / PATTERN_LENGTH, PATTERN_LENGTH);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
