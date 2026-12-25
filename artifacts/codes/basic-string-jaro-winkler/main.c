// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_TEXT_LENGTH 64
#define TEXT_LENGTH 16
#define CANDIDATE_COUNT 4
#define CANDIDATE_STRIDE 16
#define PERMILLE_SCALE 1000u
#define MAX_PREFIX_LENGTH 4
#define MAX_PREFIX_WEIGHT_PERMILLE 250u
#define DEFAULT_PREFIX_WEIGHT_PERMILLE 100u

static const uint32_t JARO_WINKLER_SCALE = 1000000u;

typedef struct {
  size_t matches;
  size_t transpositions;
} JaroWinklerCounts;

/*
 * Returns the largest distance at which two characters can still match.
 */
size_t jaro_winkler_match_window(size_t first_length, size_t second_length) {
  size_t max_length =
      (first_length > second_length) ? first_length : second_length;

  return (max_length >= 2) ? (max_length / 2 - 1) : 0u;
}

/*
 * Counts matching characters and transpositions using one flag array per
 * string. Returns the match and transposition counts.
 */
JaroWinklerCounts jaro_winkler_count_matches_flags(const uint8_t *first_string,
                                                   size_t first_length,
                                                   const uint8_t *second_string,
                                                   size_t second_length,
                                                   uint8_t *first_matched,
                                                   uint8_t *second_matched) {
  JaroWinklerCounts counts = {0, 0};

  for (size_t i = 0; i < first_length; ++i) {
    first_matched[i] = 0;
  }

  for (size_t j = 0; j < second_length; ++j) {
    second_matched[j] = 0;
  }

  size_t window = jaro_winkler_match_window(first_length, second_length);

  for (size_t i = 0; i < first_length; ++i) {
    size_t start = (i > window) ? (i - window) : 0u;
    size_t end =
        (i + window + 1 < second_length) ? (i + window + 1) : second_length;

    for (size_t j = start; j < end; ++j) {
      if (!second_matched[j] && first_string[i] == second_string[j]) {
        first_matched[i] = 1;
        second_matched[j] = 1;
        ++counts.matches;
        break;
      }
    }
  }

  size_t k = 0;

  for (size_t i = 0; i < first_length; ++i) {
    if (!first_matched[i]) {
      continue;
    }

    while (k < second_length && !second_matched[k]) {
      ++k;
    }

    if (k < second_length && first_string[i] != second_string[k]) {
      ++counts.transpositions;
    }

    ++k;
  }

  counts.transpositions /= 2;

  return counts;
}

/*
 * Converts match and transposition counts into a Jaro score scaled by
 * JARO_WINKLER_SCALE. Returns 0 if there are no matches.
 */
uint32_t jaro_winkler_score_from_counts(JaroWinklerCounts counts,
                                        size_t first_length,
                                        size_t second_length) {
  if (counts.matches == 0) {
    return 0;
  }

  uint64_t match_count = counts.matches;
  uint64_t first_ratio = (match_count * JARO_WINKLER_SCALE) / first_length;
  uint64_t second_ratio = (match_count * JARO_WINKLER_SCALE) / second_length;
  uint64_t transposition_ratio =
      ((match_count - counts.transpositions) * JARO_WINKLER_SCALE) /
      match_count;

  return (uint32_t)((first_ratio + second_ratio + transposition_ratio) / 3u);
}

/*
 * Computes the Jaro score using flag arrays supplied by the caller. Returns the
 * score scaled by JARO_WINKLER_SCALE.
 */
uint32_t
jaro_winkler_jaro_flat_flags(const uint8_t *first_string, size_t first_length,
                             const uint8_t *second_string, size_t second_length,
                             uint8_t *first_matched, uint8_t *second_matched) {
  if (first_length == 0 && second_length == 0) {
    return JARO_WINKLER_SCALE;
  }

  if (first_length == 0 || second_length == 0) {
    return 0;
  }

  JaroWinklerCounts counts = jaro_winkler_count_matches_flags(
      first_string, first_length, second_string, second_length, first_matched,
      second_matched);

  return jaro_winkler_score_from_counts(counts, first_length, second_length);
}

/*
 * Computes the Jaro score using bitmasks for up to 64 characters. Returns the
 * score scaled by JARO_WINKLER_SCALE.
 */
uint32_t jaro_winkler_jaro_bitset(const uint8_t *first_string,
                                  size_t first_length,
                                  const uint8_t *second_string,
                                  size_t second_length) {
  if (first_length == 0 && second_length == 0) {
    return JARO_WINKLER_SCALE;
  }

  if (first_length == 0 || second_length == 0 ||
      first_length > MAX_TEXT_LENGTH || second_length > MAX_TEXT_LENGTH) {
    return 0;
  }

  uint64_t first_matched_mask = 0;
  uint64_t second_matched_mask = 0;
  size_t match_count = 0;
  size_t window = jaro_winkler_match_window(first_length, second_length);

  for (size_t i = 0; i < first_length; ++i) {
    size_t start = (i > window) ? (i - window) : 0u;
    size_t end =
        (i + window + 1 < second_length) ? (i + window + 1) : second_length;

    for (size_t j = start; j < end; ++j) {
      if ((second_matched_mask & (1ULL << j)) == 0 &&
          first_string[i] == second_string[j]) {
        first_matched_mask |= (1ULL << i);
        second_matched_mask |= (1ULL << j);
        ++match_count;
        break;
      }
    }
  }

  if (match_count == 0) {
    return 0;
  }

  size_t transposition_count = 0;
  size_t k = 0;

  for (size_t i = 0; i < first_length; ++i) {
    if ((first_matched_mask & (1ULL << i)) == 0) {
      continue;
    }

    while (k < second_length && (second_matched_mask & (1ULL << k)) == 0) {
      ++k;
    }

    if (k < second_length && first_string[i] != second_string[k]) {
      ++transposition_count;
    }

    ++k;
  }

  JaroWinklerCounts counts = {match_count, transposition_count / 2};

  return jaro_winkler_score_from_counts(counts, first_length, second_length);
}

/*
 * Returns the length of the common prefix, capped at max_prefix_length.
 */
size_t jaro_winkler_common_prefix(const uint8_t *first_string,
                                  size_t first_length,
                                  const uint8_t *second_string,
                                  size_t second_length,
                                  size_t max_prefix_length) {
  size_t limit = (first_length < second_length) ? first_length : second_length;

  if (limit > max_prefix_length) {
    limit = max_prefix_length;
  }

  size_t prefix_length = 0;

  while (prefix_length < limit &&
         first_string[prefix_length] == second_string[prefix_length]) {
    ++prefix_length;
  }

  return prefix_length;
}

/*
 * Computes the Jaro-Winkler score with a prefix boost weight in permille,
 * capped at MAX_PREFIX_WEIGHT_PERMILLE. Returns the score scaled by
 * JARO_WINKLER_SCALE.
 */
uint32_t jaro_winkler_scaled(const uint8_t *first_string, size_t first_length,
                             const uint8_t *second_string, size_t second_length,
                             uint32_t prefix_weight_permille) {
  uint32_t jaro = jaro_winkler_jaro_bitset(first_string, first_length,
                                           second_string, second_length);
  size_t prefix_length =
      jaro_winkler_common_prefix(first_string, first_length, second_string,
                                 second_length, MAX_PREFIX_LENGTH);

  if (prefix_weight_permille > MAX_PREFIX_WEIGHT_PERMILLE) {
    prefix_weight_permille = MAX_PREFIX_WEIGHT_PERMILLE;
  }

  uint64_t boost = ((uint64_t)prefix_length * prefix_weight_permille *
                    (JARO_WINKLER_SCALE - jaro)) /
                   PERMILLE_SCALE;
  uint64_t boosted_score = (uint64_t)jaro + boost;

  return (boosted_score > JARO_WINKLER_SCALE) ? JARO_WINKLER_SCALE
                                              : (uint32_t)boosted_score;
}

/*
 * Computes the Jaro-Winkler score, but returns the plain Jaro score when it is
 * below threshold. Returns the score scaled by JARO_WINKLER_SCALE.
 */
uint32_t jaro_winkler_threshold(const uint8_t *first_string,
                                size_t first_length,
                                const uint8_t *second_string,
                                size_t second_length, uint32_t threshold) {
  uint32_t jaro = jaro_winkler_jaro_bitset(first_string, first_length,
                                           second_string, second_length);

  if (jaro < threshold) {
    return jaro;
  }

  size_t prefix_length =
      jaro_winkler_common_prefix(first_string, first_length, second_string,
                                 second_length, MAX_PREFIX_LENGTH);
  uint64_t boost = ((uint64_t)prefix_length * DEFAULT_PREFIX_WEIGHT_PERMILLE *
                    (JARO_WINKLER_SCALE - jaro)) /
                   PERMILLE_SCALE;

  return (uint32_t)((uint64_t)jaro + boost);
}

/*
 * Lowercases both strings ASCII-wise, then computes the default Jaro-Winkler
 * score. Returns the score scaled by JARO_WINKLER_SCALE, or 0 if either string
 * is too long.
 */
uint32_t jaro_winkler_case_folded(const uint8_t *first_string,
                                  size_t first_length,
                                  const uint8_t *second_string,
                                  size_t second_length) {
  uint8_t first_folded[MAX_TEXT_LENGTH];
  uint8_t second_folded[MAX_TEXT_LENGTH];

  if (first_length > MAX_TEXT_LENGTH || second_length > MAX_TEXT_LENGTH) {
    return 0;
  }

  for (size_t i = 0; i < first_length; ++i) {
    uint8_t character = first_string[i];

    if (character >= 'A' && character <= 'Z') {
      character = (uint8_t)(character + ('a' - 'A'));
    }

    first_folded[i] = character;
  }

  for (size_t i = 0; i < second_length; ++i) {
    uint8_t character = second_string[i];

    if (character >= 'A' && character <= 'Z') {
      character = (uint8_t)(character + ('a' - 'A'));
    }

    second_folded[i] = character;
  }

  return jaro_winkler_scaled(first_folded, first_length, second_folded,
                             second_length, DEFAULT_PREFIX_WEIGHT_PERMILLE);
}

/*
 * Returns the Jaro distance, which is the complement of the Jaro score, scaled
 * by JARO_WINKLER_SCALE.
 */
uint32_t jaro_winkler_jaro_distance(const uint8_t *first_string,
                                    size_t first_length,
                                    const uint8_t *second_string,
                                    size_t second_length) {
  return JARO_WINKLER_SCALE -
         jaro_winkler_jaro_bitset(first_string, first_length, second_string,
                                  second_length);
}

/*
 * Returns the index of the candidate with the highest Jaro-Winkler score
 * against the query. Ties keep the earliest.
 */
size_t jaro_winkler_best_candidate(const uint8_t *query_string,
                                   size_t query_length,
                                   const uint8_t *candidates,
                                   size_t candidate_count,
                                   size_t candidate_stride) {
  size_t best_index = 0;
  uint32_t best_score = 0;

  for (size_t i = 0; i < candidate_count; ++i) {
    uint32_t score = jaro_winkler_scaled(
        query_string, query_length, candidates + i * candidate_stride,
        candidate_stride, DEFAULT_PREFIX_WEIGHT_PERMILLE);

    if (score > best_score) {
      best_score = score;
      best_index = i;
    }
  }

  return best_index;
}

/*
 * Runs every Jaro-Winkler variant on the same generated strings. Returns an
 * exit code derived from the results.
 */
int main(int argc, char **argv) {
  uint8_t first_string[TEXT_LENGTH];
  uint8_t second_string[TEXT_LENGTH];
  uint8_t first_matched[TEXT_LENGTH];
  uint8_t second_matched[TEXT_LENGTH];
  uint8_t candidates[CANDIDATE_COUNT * CANDIDATE_STRIDE];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];

  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    first_string[i] = (uint8_t)('a' + ((i * 3u + seed) & 0x7u));
    second_string[i] =
        (i < 4) ? first_string[i] : (uint8_t)('a' + ((i * 5u + seed) & 0x7u));

    if (i == 0) {
      second_string[i] = (uint8_t)(second_string[i] - ('a' - 'A'));
    }
  }

  for (size_t k = 0; k < CANDIDATE_COUNT; ++k) {
    for (size_t i = 0; i < CANDIDATE_STRIDE; ++i) {
      candidates[k * CANDIDATE_STRIDE + i] =
          (uint8_t)('a' + ((i + k * 2u + seed) & 0x7u));
    }
  }

  uint64_t total = 0;

  total += jaro_winkler_match_window(TEXT_LENGTH, TEXT_LENGTH);
  total +=
      jaro_winkler_jaro_flat_flags(first_string, TEXT_LENGTH, second_string,
                                   TEXT_LENGTH, first_matched, second_matched);
  total += jaro_winkler_jaro_bitset(first_string, TEXT_LENGTH, second_string,
                                    TEXT_LENGTH);
  total += jaro_winkler_common_prefix(first_string, TEXT_LENGTH, second_string,
                                      TEXT_LENGTH, 4);
  total += jaro_winkler_scaled(first_string, TEXT_LENGTH, second_string,
                               TEXT_LENGTH, DEFAULT_PREFIX_WEIGHT_PERMILLE);
  total += jaro_winkler_threshold(first_string, TEXT_LENGTH, second_string,
                                  TEXT_LENGTH, 700000u);
  total += jaro_winkler_case_folded(first_string, TEXT_LENGTH, second_string,
                                    TEXT_LENGTH);
  total += jaro_winkler_jaro_distance(first_string, TEXT_LENGTH, second_string,
                                      TEXT_LENGTH);
  total += jaro_winkler_best_candidate(first_string, TEXT_LENGTH, candidates,
                                       CANDIDATE_COUNT, CANDIDATE_STRIDE);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
