// @esw loop array char
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TEXT_LENGTH 64
#define PATTERN_LENGTH 4
#define PATTERN_COUNT 3
#define MAX_PATTERN_COUNT 16

/*
 * Hashes the bytes modulo a prime. Returns the polynomial hash of the bytes.
 */
uint64_t rabin_karp_hash_mod_prime(const uint8_t *bytes, size_t length,
                                   uint64_t base, uint64_t modulus) {
  uint64_t hash = 0;

  for (size_t i = 0; i < length; ++i) {
    hash = (hash * base + bytes[i]) % modulus;
  }

  return hash;
}

/*
 * Hashes the bytes with 64-bit wrapping arithmetic. Returns the polynomial hash
 * of the bytes.
 */
uint64_t rabin_karp_hash_wrapping_u64(const uint8_t *bytes, size_t length,
                                      uint64_t base) {
  uint64_t hash = 0;

  for (size_t i = 0; i < length; ++i) {
    hash = hash * base + bytes[i];
  }

  return hash;
}

/*
 * Reduces a 64-bit value modulo the Mersenne prime 2^31 - 1. Returns a value in
 * [0, 2^31 - 2].
 */
uint32_t rabin_karp_mersenne31_fold(uint64_t value) {
  const uint32_t modulus = 0x7fffffffu;
  uint64_t folded = (value & modulus) + (value >> 31);

  folded = (folded & modulus) + (folded >> 31);

  return (folded == modulus) ? 0u : (uint32_t)folded;
}

/*
 * Hashes the bytes modulo the Mersenne prime 2^31 - 1. Returns the polynomial
 * hash of the bytes.
 */
uint32_t rabin_karp_hash_mersenne31(const uint8_t *bytes, size_t length,
                                    uint32_t base) {
  uint32_t hash = 0;

  for (size_t i = 0; i < length; ++i) {
    hash = rabin_karp_mersenne31_fold((uint64_t)hash * base + bytes[i]);
  }

  return hash;
}

/*
 * Finds the first match using a rolling hash modulo a prime, checking each hash
 * hit byte by byte. Returns the first match index, or text_length if there is
 * no match.
 */
size_t rabin_karp_find_first_mod(const uint8_t *text, size_t text_length,
                                 const uint8_t *pattern,
                                 size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  const uint64_t base = 257u;
  const uint64_t modulus = 1000000007u;
  uint64_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power = (base_power * base) % modulus;
  }

  uint64_t pattern_hash =
      rabin_karp_hash_mod_prime(pattern, pattern_length, base, modulus);
  uint64_t window_hash =
      rabin_karp_hash_mod_prime(text, pattern_length, base, modulus);

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (window_hash == pattern_hash) {
      size_t j = 0;

      while (j < pattern_length && text[i + j] == pattern[j]) {
        ++j;
      }

      if (j == pattern_length) {
        return i;
      }
    }

    if (i < text_length - pattern_length) {
      uint64_t leading_term = ((uint64_t)text[i] * base_power) % modulus;

      window_hash = (window_hash + modulus - leading_term) % modulus;
      window_hash = (window_hash * base + text[i + pattern_length]) % modulus;
    }
  }

  return text_length;
}

/*
 * Finds the first match using a rolling hash with 64-bit wrapping arithmetic.
 * Returns the first match index, or text_length if there is no match.
 */
size_t rabin_karp_find_first_wrap(const uint8_t *text, size_t text_length,
                                  const uint8_t *pattern,
                                  size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  const uint64_t base = 1315423911u;
  uint64_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power *= base;
  }

  uint64_t pattern_hash =
      rabin_karp_hash_wrapping_u64(pattern, pattern_length, base);
  uint64_t window_hash =
      rabin_karp_hash_wrapping_u64(text, pattern_length, base);

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (window_hash == pattern_hash) {
      size_t j = 0;

      while (j < pattern_length && text[i + j] == pattern[j]) {
        ++j;
      }

      if (j == pattern_length) {
        return i;
      }
    }

    if (i < text_length - pattern_length) {
      window_hash = (window_hash - (uint64_t)text[i] * base_power) * base +
                    text[i + pattern_length];
    }
  }

  return text_length;
}

/*
 * Finds the first match using a rolling hash modulo the Mersenne prime 2^31
 * - 1. Returns the first match index, or text_length if there is no match.
 */
size_t rabin_karp_find_first_mersenne(const uint8_t *text, size_t text_length,
                                      const uint8_t *pattern,
                                      size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  const uint32_t base = 257u;
  const uint32_t modulus = 0x7fffffffu;
  uint32_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power = rabin_karp_mersenne31_fold((uint64_t)base_power * base);
  }

  uint32_t pattern_hash =
      rabin_karp_hash_mersenne31(pattern, pattern_length, base);
  uint32_t window_hash = rabin_karp_hash_mersenne31(text, pattern_length, base);

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (window_hash == pattern_hash) {
      size_t j = 0;

      while (j < pattern_length && text[i + j] == pattern[j]) {
        ++j;
      }

      if (j == pattern_length) {
        return i;
      }
    }

    if (i < text_length - pattern_length) {
      uint32_t leading_term =
          rabin_karp_mersenne31_fold((uint64_t)text[i] * base_power);
      uint32_t remainder = (window_hash >= leading_term)
                               ? (window_hash - leading_term)
                               : (window_hash + modulus - leading_term);

      window_hash = rabin_karp_mersenne31_fold((uint64_t)remainder * base +
                                               text[i + pattern_length]);
    }
  }

  return text_length;
}

/*
 * Finds the first match using a rolling XOR of the window bytes as a cheap
 * filter. Returns the first match index, or text_length if there is no match.
 */
size_t rabin_karp_find_first_xor(const uint8_t *text, size_t text_length,
                                 const uint8_t *pattern,
                                 size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  uint8_t pattern_xor = 0;
  uint8_t window_xor = 0;

  for (size_t i = 0; i < pattern_length; ++i) {
    pattern_xor ^= pattern[i];
    window_xor ^= text[i];
  }

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (window_xor == pattern_xor) {
      size_t j = 0;

      while (j < pattern_length && text[i + j] == pattern[j]) {
        ++j;
      }

      if (j == pattern_length) {
        return i;
      }
    }

    if (i < text_length - pattern_length) {
      window_xor ^= (uint8_t)(text[i] ^ text[i + pattern_length]);
    }
  }

  return text_length;
}

/*
 * Counts every match, including overlapping ones, using a modular rolling hash.
 * Returns the match count.
 */
size_t rabin_karp_count_matches_mod(const uint8_t *text, size_t text_length,
                                    const uint8_t *pattern,
                                    size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  const uint64_t base = 257u;
  const uint64_t modulus = 1000000007u;
  uint64_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power = (base_power * base) % modulus;
  }

  uint64_t pattern_hash =
      rabin_karp_hash_mod_prime(pattern, pattern_length, base, modulus);
  uint64_t window_hash =
      rabin_karp_hash_mod_prime(text, pattern_length, base, modulus);
  size_t match_count = 0;

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (window_hash == pattern_hash) {
      size_t j = 0;

      while (j < pattern_length && text[i + j] == pattern[j]) {
        ++j;
      }

      if (j == pattern_length) {
        ++match_count;
      }
    }

    if (i < text_length - pattern_length) {
      uint64_t leading_term = ((uint64_t)text[i] * base_power) % modulus;

      window_hash = (window_hash + modulus - leading_term) % modulus;
      window_hash = (window_hash * base + text[i + pattern_length]) % modulus;
    }
  }

  return match_count;
}

/*
 * Counts matches that do not overlap, re-hashing the window after each match.
 * Returns the match count.
 */
size_t rabin_karp_count_nonoverlap_mod(const uint8_t *text, size_t text_length,
                                       const uint8_t *pattern,
                                       size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  const uint64_t base = 257u;
  const uint64_t modulus = 1000000007u;
  uint64_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power = (base_power * base) % modulus;
  }

  uint64_t pattern_hash =
      rabin_karp_hash_mod_prime(pattern, pattern_length, base, modulus);
  uint64_t window_hash =
      rabin_karp_hash_mod_prime(text, pattern_length, base, modulus);
  size_t match_count = 0;
  size_t i = 0;

  while (i <= text_length - pattern_length) {
    bool is_match = false;

    if (window_hash == pattern_hash) {
      size_t j = 0;

      while (j < pattern_length && text[i + j] == pattern[j]) {
        ++j;
      }

      is_match = (j == pattern_length);
    }

    if (is_match) {
      ++match_count;
      i += pattern_length;

      if (i <= text_length - pattern_length) {
        window_hash =
            rabin_karp_hash_mod_prime(text + i, pattern_length, base, modulus);
      }
    } else if (i < text_length - pattern_length) {
      uint64_t leading_term = ((uint64_t)text[i] * base_power) % modulus;

      window_hash = (window_hash + modulus - leading_term) % modulus;
      window_hash = (window_hash * base + text[i + pattern_length]) % modulus;
      ++i;
    } else {
      break;
    }
  }

  return match_count;
}

/*
 * Counts matches using two independent modular hashes, so a match needs both to
 * agree. Returns the match count.
 */
size_t rabin_karp_count_double_hash(const uint8_t *text, size_t text_length,
                                    const uint8_t *pattern,
                                    size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > text_length) {
    return 0;
  }

  const uint64_t first_base = 257u;
  const uint64_t first_modulus = 1000000007u;
  const uint64_t second_base = 313u;
  const uint64_t second_modulus = 1000000009u;
  uint64_t first_base_power = 1;
  uint64_t second_base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    first_base_power = (first_base_power * first_base) % first_modulus;
    second_base_power = (second_base_power * second_base) % second_modulus;
  }

  uint64_t first_pattern_hash = rabin_karp_hash_mod_prime(
      pattern, pattern_length, first_base, first_modulus);
  uint64_t second_pattern_hash = rabin_karp_hash_mod_prime(
      pattern, pattern_length, second_base, second_modulus);
  uint64_t first_window_hash = rabin_karp_hash_mod_prime(
      text, pattern_length, first_base, first_modulus);
  uint64_t second_window_hash = rabin_karp_hash_mod_prime(
      text, pattern_length, second_base, second_modulus);
  size_t match_count = 0;

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (first_window_hash == first_pattern_hash &&
        second_window_hash == second_pattern_hash) {
      ++match_count;
    }

    if (i < text_length - pattern_length) {
      uint64_t first_leading_term =
          ((uint64_t)text[i] * first_base_power) % first_modulus;
      uint64_t second_leading_term =
          ((uint64_t)text[i] * second_base_power) % second_modulus;

      first_window_hash =
          ((first_window_hash + first_modulus - first_leading_term) *
               first_base +
           text[i + pattern_length]) %
          first_modulus;
      second_window_hash =
          ((second_window_hash + second_modulus - second_leading_term) *
               second_base +
           text[i + pattern_length]) %
          second_modulus;
    }
  }

  return match_count;
}

/*
 * Counts matches against several patterns of the same length in one scan.
 * Returns the total match count.
 */
size_t rabin_karp_count_multi_equal_length(const uint8_t *text,
                                           size_t text_length,
                                           const uint8_t *patterns,
                                           size_t pattern_count,
                                           size_t pattern_length) {
  if (pattern_length == 0 || pattern_length > text_length ||
      pattern_count == 0 || pattern_count > MAX_PATTERN_COUNT) {
    return 0;
  }

  const uint64_t base = 257u;
  const uint64_t modulus = 1000000007u;
  uint64_t pattern_hashes[MAX_PATTERN_COUNT];

  for (size_t k = 0; k < pattern_count; ++k) {
    pattern_hashes[k] = rabin_karp_hash_mod_prime(
        patterns + k * pattern_length, pattern_length, base, modulus);
  }

  uint64_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power = (base_power * base) % modulus;
  }

  uint64_t window_hash =
      rabin_karp_hash_mod_prime(text, pattern_length, base, modulus);
  size_t match_count = 0;

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    for (size_t k = 0; k < pattern_count; ++k) {
      if (window_hash == pattern_hashes[k]) {
        const uint8_t *pattern = patterns + k * pattern_length;
        size_t j = 0;

        while (j < pattern_length && text[i + j] == pattern[j]) {
          ++j;
        }

        if (j == pattern_length) {
          ++match_count;
        }
      }
    }

    if (i < text_length - pattern_length) {
      uint64_t leading_term = ((uint64_t)text[i] * base_power) % modulus;

      window_hash = (window_hash + modulus - leading_term) % modulus;
      window_hash = (window_hash * base + text[i + pattern_length]) % modulus;
    }
  }

  return match_count;
}

/*
 * Finds the first match ignoring ASCII letter case, using a rolling hash over
 * lowercased bytes. Returns the first match index, or text_length if there is
 * no match.
 */
size_t rabin_karp_find_case_folded(const uint8_t *text, size_t text_length,
                                   const uint8_t *pattern,
                                   size_t pattern_length) {
  if (pattern_length == 0) {
    return 0;
  }

  if (pattern_length > text_length) {
    return text_length;
  }

  const uint64_t base = 131u;
  uint64_t base_power = 1;

  for (size_t i = 1; i < pattern_length; ++i) {
    base_power *= base;
  }

  uint64_t pattern_hash = 0;
  uint64_t window_hash = 0;

  for (size_t i = 0; i < pattern_length; ++i) {
    uint8_t pattern_character = pattern[i];
    uint8_t text_character = text[i];

    if (pattern_character >= 'A' && pattern_character <= 'Z') {
      pattern_character = (uint8_t)(pattern_character + ('a' - 'A'));
    }

    if (text_character >= 'A' && text_character <= 'Z') {
      text_character = (uint8_t)(text_character + ('a' - 'A'));
    }

    pattern_hash = pattern_hash * base + pattern_character;
    window_hash = window_hash * base + text_character;
  }

  for (size_t i = 0; i <= text_length - pattern_length; ++i) {
    if (window_hash == pattern_hash) {
      size_t j = 0;

      while (j < pattern_length) {
        uint8_t text_character = text[i + j];
        uint8_t pattern_character = pattern[j];

        if (text_character >= 'A' && text_character <= 'Z') {
          text_character = (uint8_t)(text_character + ('a' - 'A'));
        }

        if (pattern_character >= 'A' && pattern_character <= 'Z') {
          pattern_character = (uint8_t)(pattern_character + ('a' - 'A'));
        }

        if (text_character != pattern_character) {
          break;
        }

        ++j;
      }

      if (j == pattern_length) {
        return i;
      }
    }

    if (i < text_length - pattern_length) {
      uint8_t outgoing_character = text[i];
      uint8_t incoming_character = text[i + pattern_length];

      if (outgoing_character >= 'A' && outgoing_character <= 'Z') {
        outgoing_character = (uint8_t)(outgoing_character + ('a' - 'A'));
      }

      if (incoming_character >= 'A' && incoming_character <= 'Z') {
        incoming_character = (uint8_t)(incoming_character + ('a' - 'A'));
      }

      window_hash =
          (window_hash - (uint64_t)outgoing_character * base_power) * base +
          incoming_character;
    }
  }

  return text_length;
}

/*
 * Runs every Rabin-Karp variant on the same generated text. Returns an exit
 * code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t text[TEXT_LENGTH];
  uint8_t pattern[PATTERN_LENGTH];
  uint8_t patterns[PATTERN_COUNT * PATTERN_LENGTH];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    uint8_t character = (uint8_t)('a' + ((i * 5u + seed) & 0x7u));

    if ((i & 0x7u) == 0u) {
      character = (uint8_t)(character - ('a' - 'A'));
    }

    text[i] = character;
  }

  for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
    pattern[i] = (uint8_t)('a' + ((i + seed) & 0x7u));
  }

  text[24] = pattern[0];
  text[25] = pattern[1];
  text[26] = pattern[2];
  text[27] = pattern[3];

  for (size_t k = 0; k < PATTERN_COUNT; ++k) {
    for (size_t i = 0; i < PATTERN_LENGTH; ++i) {
      patterns[k * PATTERN_LENGTH + i] =
          (uint8_t)('a' + ((k * 2u + i + seed) & 0x7u));
    }
  }

  size_t total = 0;

  total +=
      rabin_karp_find_first_mod(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  total +=
      rabin_karp_find_first_wrap(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  total += rabin_karp_find_first_mersenne(text, TEXT_LENGTH, pattern,
                                          PATTERN_LENGTH);
  total +=
      rabin_karp_find_first_xor(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  total +=
      rabin_karp_count_matches_mod(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  total += rabin_karp_count_nonoverlap_mod(text, TEXT_LENGTH, pattern,
                                           PATTERN_LENGTH);
  total +=
      rabin_karp_count_double_hash(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);
  total += rabin_karp_count_multi_equal_length(text, TEXT_LENGTH, patterns,
                                               PATTERN_COUNT, PATTERN_LENGTH);
  total +=
      rabin_karp_find_case_folded(text, TEXT_LENGTH, pattern, PATTERN_LENGTH);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
