// @esw loop array char struct bits
#include <stddef.h>
#include <stdint.h>

#define MINTERM_COUNT 16u
#define MINTERM_STRIDE 5u
#define MINTERM_MODULUS 3u
#define PRIME_CAPACITY 32u
#define MAX_PRIME_COUNT 24u
#define IMPLICANT_CAPACITY 64u
#define GROUP_CAPACITY 64u
#define MAX_GROUP_COUNT 6
#define MASK_BIT_COUNT 32u
#define EXIT_CODE_MASK 0x7fu

struct Implicant {
  uint8_t bits;
  uint8_t dash;
};

/*
 * Counts the set bits by clearing the lowest set bit on each step.
 * Returns the number of set bits.
 */
uint8_t qm_count_set_bits_kernighan(uint8_t value) {
  uint8_t count = 0;

  while (value != 0u) {
    value = (uint8_t)(value & (uint8_t)(value - 1u));
    ++count;
  }

  return count;
}

/*
 * Counts the set bits among the low variable_count bits by testing each bit in
 * turn. Returns the number of set bits.
 */
uint8_t qm_count_set_bits_shift(uint8_t value, size_t variable_count) {
  uint8_t count = 0;

  for (size_t i = 0; i < variable_count; ++i) {
    count = (uint8_t)(count + (uint8_t)(((uint32_t)value >> i) & 1u));
  }

  return count;
}

/*
 * Tests whether two implicants differ in exactly one non-dash bit, using XOR
 * and a power-of-two check. Returns 1 if they can combine, or 0 otherwise.
 */
uint8_t qm_can_combine_xor(struct Implicant first, struct Implicant second) {
  if (first.dash != second.dash) {
    return 0u;
  }

  uint8_t differing_bits =
      (uint8_t)((first.bits ^ second.bits) & (uint8_t)(~first.dash));

  return (uint8_t)(differing_bits != 0u &&
                   (differing_bits & (uint8_t)(differing_bits - 1u)) == 0u);
}

/*
 * Tests whether two implicants differ in exactly one non-dash bit, by scanning
 * every variable. Returns 1 if they can combine, or 0 otherwise.
 */
uint8_t qm_can_combine_scan(struct Implicant first, struct Implicant second,
                            size_t variable_count) {
  if (first.dash != second.dash) {
    return 0u;
  }

  uint8_t differing_count = 0;

  for (size_t i = 0; i < variable_count; ++i) {
    if ((((uint32_t)first.dash >> i) & 1u) != 0u) {
      continue;
    }

    if ((((uint32_t)(first.bits ^ second.bits) >> i) & 1u) != 0u) {
      ++differing_count;
    }
  }

  return (uint8_t)(differing_count == 1u);
}

/*
 * Tests whether the implicant covers the minterm, ignoring dashed variables.
 * Returns 1 if it covers the minterm, or 0 otherwise.
 */
uint8_t qm_implicant_covers(struct Implicant implicant, uint8_t minterm) {
  return (uint8_t)(((minterm ^ implicant.bits) & (uint8_t)(~implicant.dash)) ==
                   0u);
}

/*
 * Builds a bit mask of the minterms, from 0 up to 2^variable_count, that the
 * implicant covers. Returns the coverage mask.
 */
uint32_t qm_build_coverage_mask(struct Implicant implicant,
                                size_t variable_count) {
  size_t total = (size_t)1u << variable_count;
  uint32_t mask = 0;

  for (size_t m = 0; m < total; ++m) {
    if (qm_implicant_covers(implicant, (uint8_t)m) != 0u) {
      mask |= 1u << m;
    }
  }

  return mask;
}

/*
 * Appends the item unless an equal one is already present or the output is
 * full. Returns the new output count.
 */
static size_t qm_push_unique(struct Implicant *output, size_t output_count,
                             size_t output_capacity, struct Implicant item) {
  for (size_t i = 0; i < output_count; ++i) {
    if (output[i].bits == item.bits && output[i].dash == item.dash) {
      return output_count;
    }
  }

  if (output_count < output_capacity) {
    output[output_count] = item;
    ++output_count;
  }

  return output_count;
}

/*
 * Combines every pair of implicants that can combine, marking the inputs that
 * were merged. Returns the number of unique merged implicants written to the
 * output.
 */
size_t qm_combine_pass_all(const struct Implicant *input, size_t input_count,
                           uint8_t *is_used, struct Implicant *output,
                           size_t output_capacity) {
  for (size_t i = 0; i < input_count; ++i) {
    is_used[i] = 0;
  }

  size_t output_count = 0;

  for (size_t i = 0; i < input_count; ++i) {
    for (size_t j = i + 1u; j < input_count; ++j) {
      if (qm_can_combine_xor(input[i], input[j]) != 0u) {
        is_used[i] = 1u;
        is_used[j] = 1u;

        struct Implicant merged;

        merged.bits = (uint8_t)(input[i].bits & input[j].bits);
        merged.dash =
            (uint8_t)(input[i].dash | (input[i].bits ^ input[j].bits));
        output_count =
            qm_push_unique(output, output_count, output_capacity, merged);
      }
    }
  }

  return output_count;
}

/*
 * Combines implicants only between neighboring groups, where each group holds
 * one more set bit. Returns the number of unique merged implicants written to
 * the output.
 */
size_t qm_combine_pass_grouped(const struct Implicant *input,
                               size_t input_count, size_t variable_count,
                               struct Implicant *output,
                               size_t output_capacity) {
  uint8_t groups[MAX_GROUP_COUNT][GROUP_CAPACITY];
  size_t group_sizes[MAX_GROUP_COUNT];

  for (size_t group = 0; group <= variable_count; ++group) {
    group_sizes[group] = 0;
  }

  for (size_t i = 0; i < input_count; ++i) {
    uint8_t ones = qm_count_set_bits_kernighan(input[i].bits);

    if (ones <= (uint8_t)variable_count && group_sizes[ones] < GROUP_CAPACITY) {
      groups[ones][group_sizes[ones]] = (uint8_t)i;
      ++group_sizes[ones];
    }
  }

  size_t output_count = 0;

  for (size_t group = 0; group < variable_count; ++group) {
    for (size_t i = 0; i < group_sizes[group]; ++i) {
      struct Implicant first_implicant = input[groups[group][i]];

      for (size_t j = 0; j < group_sizes[group + 1u]; ++j) {
        struct Implicant second_implicant = input[groups[group + 1u][j]];

        if (qm_can_combine_scan(first_implicant, second_implicant,
                                variable_count) != 0u) {
          struct Implicant merged;

          merged.bits = (uint8_t)(first_implicant.bits & second_implicant.bits);
          merged.dash =
              (uint8_t)(first_implicant.dash |
                        (first_implicant.bits ^ second_implicant.bits));
          output_count =
              qm_push_unique(output, output_count, output_capacity, merged);
        }
      }
    }
  }

  return output_count;
}

/*
 * Finds the prime implicants of the minterm mask by repeatedly combining
 * implicants. Returns the number of primes written to the primes array.
 */
size_t qm_find_primes(uint32_t minterm_mask, size_t variable_count,
                      struct Implicant *primes, size_t prime_capacity) {
  struct Implicant current_implicants[IMPLICANT_CAPACITY];
  struct Implicant next_implicants[IMPLICANT_CAPACITY];
  uint8_t is_used[IMPLICANT_CAPACITY];
  size_t current_count = 0;
  size_t prime_count = 0;
  size_t total = (size_t)1u << variable_count;

  for (size_t m = 0; m < total; ++m) {
    if (((minterm_mask >> m) & 1u) != 0u) {
      current_implicants[current_count] = (struct Implicant){(uint8_t)m, 0u};
      ++current_count;
    }
  }

  while (current_count > 0) {
    size_t next_count =
        qm_combine_pass_all(current_implicants, current_count, is_used,
                            next_implicants, IMPLICANT_CAPACITY);

    for (size_t i = 0; i < current_count; ++i) {
      if (is_used[i] == 0u) {
        prime_count = qm_push_unique(primes, prime_count, prime_capacity,
                                     current_implicants[i]);
      }
    }

    for (size_t i = 0; i < next_count; ++i) {
      current_implicants[i] = next_implicants[i];
    }

    current_count = next_count;
  }

  return prime_count;
}

/*
 * Selects the essential primes, which are the only prime covering some required
 * minterm. Returns the mask of essential prime indices, and writes the minterms
 * they cover to covered_out.
 */
uint32_t qm_find_essential(const uint32_t *prime_coverage, size_t prime_count,
                           uint32_t required_mask, uint32_t *covered_out) {
  uint32_t essential = 0;
  uint32_t covered = 0;

  for (size_t m = 0; m < MASK_BIT_COUNT; ++m) {
    if (((required_mask >> m) & 1u) == 0u) {
      continue;
    }

    size_t covering_prime_count = 0;
    size_t covering_prime_index = 0;

    for (size_t p = 0; p < prime_count; ++p) {
      if (((prime_coverage[p] >> m) & 1u) != 0u) {
        ++covering_prime_count;
        covering_prime_index = p;
      }
    }

    if (covering_prime_count == 1u) {
      essential |= 1u << (covering_prime_index & 0x1fu);
      covered |= prime_coverage[covering_prime_index];
    }
  }

  *covered_out = covered;
  return essential;
}

/*
 * Removes primes whose uncovered minterms are dominated by another prime's.
 * Returns the mask of primes that are still alive.
 */
uint32_t qm_compute_row_dominance_mask(const uint32_t *prime_coverage,
                                       size_t prime_count, uint32_t uncovered) {
  uint32_t alive_mask = (1u << prime_count) - 1u;

  for (size_t i = 0; i < prime_count; ++i) {
    if (((alive_mask >> i) & 1u) == 0u) {
      continue;
    }

    uint32_t coverage_i = prime_coverage[i] & uncovered;

    for (size_t j = 0; j < prime_count; ++j) {
      if (i == j || ((alive_mask >> j) & 1u) == 0u) {
        continue;
      }

      uint32_t coverage_j = prime_coverage[j] & uncovered;

      if ((coverage_i & coverage_j) == coverage_i &&
          (coverage_i != coverage_j || i > j)) {
        alive_mask &= ~(1u << i);
        break;
      }
    }
  }

  return alive_mask;
}

/*
 * Removes uncovered minterms whose set of covering primes includes another
 * minterm's set. Returns the mask of minterms that are still kept.
 */
uint32_t qm_compute_column_dominance_mask(const uint32_t *prime_coverage,
                                          size_t prime_count,
                                          uint32_t uncovered) {
  uint32_t kept_mask = uncovered;

  for (size_t column_a = 0; column_a < MINTERM_COUNT; ++column_a) {
    if (((kept_mask >> column_a) & 1u) == 0u) {
      continue;
    }

    uint32_t primes_covering_a = 0;

    for (size_t p = 0; p < prime_count; ++p) {
      primes_covering_a |=
          (((prime_coverage[p] >> column_a) & 1u) << (p & 0x1fu));
    }

    for (size_t column_b = 0; column_b < MINTERM_COUNT; ++column_b) {
      if (column_a == column_b || ((kept_mask >> column_b) & 1u) == 0u) {
        continue;
      }

      uint32_t primes_covering_b = 0;

      for (size_t p = 0; p < prime_count; ++p) {
        primes_covering_b |=
            (((prime_coverage[p] >> column_b) & 1u) << (p & 0x1fu));
      }

      if ((primes_covering_a & primes_covering_b) == primes_covering_b &&
          (primes_covering_a != primes_covering_b || column_a > column_b)) {
        kept_mask &= ~(1u << column_a);
        break;
      }
    }
  }

  return kept_mask;
}

/*
 * Covers the remaining minterms greedily, always taking the prime that covers
 * the most of them. Returns the number of primes selected, and writes the
 * selected prime mask to selected_out.
 */
size_t qm_greedy_cover(const uint32_t *prime_coverage, size_t prime_count,
                       uint32_t uncovered, uint32_t *selected_out) {
  uint32_t selected_mask = 0;
  size_t selected_count = 0;

  while (uncovered != 0u) {
    size_t best_prime_index = prime_count;
    size_t best_gain = 0;

    for (size_t p = 0; p < prime_count; ++p) {
      uint32_t gain_mask = prime_coverage[p] & uncovered;
      size_t gain = 0;

      while (gain_mask != 0u) {
        gain_mask &= gain_mask - 1u;
        ++gain;
      }

      if (gain > best_gain) {
        best_gain = gain;
        best_prime_index = p;
      }
    }

    if (best_prime_index == prime_count) {
      break;
    }

    selected_mask |= 1u << (best_prime_index & 0x1fu);
    uncovered &= ~prime_coverage[best_prime_index];
    ++selected_count;
  }

  *selected_out = selected_mask;
  return selected_count;
}

/*
 * Counts the bits that differ between two 32-bit codewords with bit-parallel
 * sums. Returns the Hamming distance, from 0 to 32.
 */
uint32_t compute_hamming_distance_parallel(uint32_t first, uint32_t second) {
  uint32_t difference = first ^ second;

  difference = difference - ((difference >> 1u) & 0x55555555u);
  difference = (difference & 0x33333333u) + ((difference >> 2u) & 0x33333333u);
  difference = (difference + (difference >> 4u)) & 0x0f0f0f0fu;

  return (difference * 0x01010101u) >> 24u;
}

/*
 * Runs every minimization pass on a minterm set derived from the seed and
 * combines the results. Returns an exit code derived from the combined
 * checksum.
 */
int main(int argc, char **argv) {
  const size_t variable_count = 4;
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];
  uint32_t minterm_mask = 0;

  for (size_t m = 0; m < MINTERM_COUNT; ++m) {
    if (((seed + m * MINTERM_STRIDE + (m >> 1)) % MINTERM_MODULUS) != 0u) {
      minterm_mask |= 1u << m;
    }
  }

  struct Implicant primes[PRIME_CAPACITY];
  size_t prime_count =
      qm_find_primes(minterm_mask, variable_count, primes, PRIME_CAPACITY);

  if (prime_count > MAX_PRIME_COUNT) {
    prime_count = MAX_PRIME_COUNT;
  }

  struct Implicant grouped_input[MINTERM_COUNT];
  size_t grouped_input_count = 0;

  for (size_t m = 0; m < MINTERM_COUNT; ++m) {
    if (((minterm_mask >> m) & 1u) != 0u) {
      grouped_input[grouped_input_count] = (struct Implicant){(uint8_t)m, 0u};
      ++grouped_input_count;
    }
  }

  struct Implicant grouped_output[IMPLICANT_CAPACITY];
  size_t grouped_output_count = qm_combine_pass_grouped(
      grouped_input, grouped_input_count, variable_count, grouped_output,
      IMPLICANT_CAPACITY);

  uint32_t prime_coverage[PRIME_CAPACITY];

  for (size_t p = 0; p < prime_count; ++p) {
    prime_coverage[p] = qm_build_coverage_mask(primes[p], variable_count);
  }

  uint32_t covered = 0;
  uint32_t essential =
      qm_find_essential(prime_coverage, prime_count, minterm_mask, &covered);
  uint32_t uncovered = minterm_mask & ~covered;
  uint32_t row_alive_mask =
      qm_compute_row_dominance_mask(prime_coverage, prime_count, uncovered);
  uint32_t column_kept_mask =
      qm_compute_column_dominance_mask(prime_coverage, prime_count, uncovered);
  uint32_t greedy_selected_mask = 0;
  size_t greedy_selected_count = qm_greedy_cover(
      prime_coverage, prime_count, uncovered, &greedy_selected_mask);

  uint32_t checksum =
      (uint32_t)(prime_count + grouped_output_count + greedy_selected_count);

  checksum ^= qm_count_set_bits_shift((uint8_t)(seed & 0x0fu), variable_count);
  checksum += essential;
  checksum ^= row_alive_mask;
  checksum += column_kept_mask;
  checksum ^= greedy_selected_mask;
  checksum += compute_hamming_distance_parallel(seed, minterm_mask);

  for (size_t p = 0; p < prime_count; ++p) {
    checksum += (uint32_t)(primes[p].bits ^ (primes[p].dash << 4u));
  }

  return (int)((checksum + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
