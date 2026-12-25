// @esw loop array
#include <stddef.h>
#include <stdint.h>

#define WEIGHT_COUNT 14
#define MAX_TARGET_TABLE_SIZE 65
#define MAX_TABLE_ROWS 15
#define MAX_BACKTRACK_DEPTH 21
#define BITSET_WORD_COUNT 2
#define WORD_BIT_COUNT 64u
#define MAX_SINGLE_WORD_VALUE 63u
#define HASH_TABLE_SIZE 512
#define HASH_SLOT_MASK 0x1ffu
#define HASH_SHIFT 23
#define KNUTH_HASH_MULTIPLIER 2654435761u
#define COUNT_MODULUS 1000000007u
#define WEIGHT_BASE 2u
#define WEIGHT_STRIDE 5u
#define WEIGHT_MODULUS 11u
#define TARGET_BASE 28u
#define TARGET_MASK 0x1fu
#define EXIT_CODE_MASK 0x7fu

/*
 * Checks whether the target sum is reachable, using a two-dimensional
 * reachability table. Returns 1 if the target is reachable, otherwise 0.
 */
uint8_t check_subset_sum_with_two_dimensional_table(
    const uint32_t *weights, size_t weight_count, uint32_t target_sum,
    uint8_t *reachability_table) {
  size_t row_stride = (size_t)target_sum + 1u;

  for (size_t current_sum = 0; current_sum < row_stride; ++current_sum) {
    reachability_table[current_sum] = 0;
  }

  reachability_table[0] = 1;

  for (size_t i = 1; i <= weight_count; ++i) {
    uint32_t weight = weights[i - 1];

    for (size_t current_sum = 0; current_sum < row_stride; ++current_sum) {
      uint8_t is_reachable =
          reachability_table[(i - 1) * row_stride + current_sum];

      if (!is_reachable && weight <= current_sum) {
        is_reachable =
            reachability_table[(i - 1) * row_stride + (current_sum - weight)];
      }

      reachability_table[i * row_stride + current_sum] = is_reachable;
    }
  }

  return reachability_table[weight_count * row_stride + target_sum];
}

/*
 * Checks whether the target sum is reachable, using a one-dimensional table
 * filled from the target down. Returns 1 if the target is reachable, otherwise
 * 0.
 */
uint8_t check_subset_sum_with_backward_one_dimensional_table(
    const uint32_t *weights, size_t weight_count, uint32_t target_sum,
    uint8_t *reachability_row) {
  for (uint32_t current_sum = 0; current_sum <= target_sum; ++current_sum) {
    reachability_row[current_sum] = 0;
  }

  reachability_row[0] = 1;

  for (size_t i = 0; i < weight_count; ++i) {
    uint32_t weight = weights[i];

    if (weight > target_sum) {
      continue;
    }

    for (uint32_t current_sum = target_sum; current_sum >= weight;
         --current_sum) {
      if (reachability_row[current_sum - weight]) {
        reachability_row[current_sum] = 1;
      }

      if (current_sum == weight) {
        break;
      }
    }
  }

  return reachability_row[target_sum];
}

/*
 * Checks whether the target sum is reachable, shifting the table with a moving
 * pointer. Returns 1 if the target is reachable, otherwise 0.
 */
uint8_t check_subset_sum_with_pointer_one_dimensional_table(
    const uint32_t *weights, size_t weight_count, uint32_t target_sum,
    uint8_t *reachability_row) {
  for (uint32_t current_sum = 0; current_sum <= target_sum; ++current_sum) {
    reachability_row[current_sum] = 0;
  }

  reachability_row[0] = 1;

  for (size_t i = 0; i < weight_count; ++i) {
    uint32_t weight = weights[i];

    if (weight > target_sum) {
      continue;
    }

    uint8_t *destination = reachability_row + target_sum;
    uint8_t *source = reachability_row + (target_sum - weight);

    for (uint32_t k = target_sum - weight + 1u; k > 0; --k) {
      *destination = (uint8_t)(*destination | *source);
      --destination;
      --source;
    }
  }

  return reachability_row[target_sum];
}

/*
 * Checks whether the target sum is reachable, combining cells with a bitwise
 * OR. Returns 1 if the target is reachable, otherwise 0.
 */
uint8_t check_subset_sum_with_branchless_or(const uint32_t *weights,
                                            size_t weight_count,
                                            uint32_t target_sum,
                                            uint8_t *reachability_row) {
  for (uint32_t current_sum = 0; current_sum <= target_sum; ++current_sum) {
    reachability_row[current_sum] = 0;
  }

  reachability_row[0] = 1;

  for (size_t i = 0; i < weight_count; ++i) {
    uint32_t weight = weights[i];

    if (weight > target_sum) {
      continue;
    }

    for (uint32_t current_sum = target_sum; current_sum >= weight;
         --current_sum) {
      reachability_row[current_sum] =
          (uint8_t)(reachability_row[current_sum] |
                    reachability_row[current_sum - weight]);

      if (current_sum == weight) {
        break;
      }
    }
  }

  return reachability_row[target_sum];
}

/*
 * Checks whether the target sum is reachable, using one 64-bit word as a
 * bitset. Returns 1 if the target is reachable, otherwise 0.
 */
uint8_t check_subset_sum_with_u64_bitset(const uint32_t *weights,
                                         size_t weight_count,
                                         uint32_t target_sum) {
  uint64_t reachable_bits = 1ULL;

  for (size_t i = 0; i < weight_count; ++i) {
    if (weights[i] <= MAX_SINGLE_WORD_VALUE) {
      reachable_bits |= reachable_bits << weights[i];
    }
  }

  return target_sum <= MAX_SINGLE_WORD_VALUE
             ? (uint8_t)((reachable_bits >> target_sum) & 1ULL)
             : 0;
}

/*
 * Checks whether the target sum is reachable, using an array of 64-bit words as
 * a bitset. Returns 1 if the target is reachable, otherwise 0.
 */
uint8_t check_subset_sum_with_multiword_bitset(const uint32_t *weights,
                                               size_t weight_count,
                                               uint32_t target_sum,
                                               uint64_t *bitset_words,
                                               size_t word_count) {
  for (size_t k = 0; k < word_count; ++k) {
    bitset_words[k] = 0;
  }

  bitset_words[0] = 1ULL;

  for (size_t i = 0; i < weight_count; ++i) {
    size_t word_offset = weights[i] / WORD_BIT_COUNT;
    uint32_t bit_offset = weights[i] % WORD_BIT_COUNT;

    if (word_offset >= word_count) {
      continue;
    }

    for (size_t j = word_count; j > word_offset; --j) {
      size_t destination_word = j - 1u;
      size_t source_word = destination_word - word_offset;
      uint64_t shifted = bitset_words[source_word] << bit_offset;

      if (bit_offset != 0 && source_word > 0) {
        shifted |=
            bitset_words[source_word - 1u] >> (WORD_BIT_COUNT - bit_offset);
      }

      bitset_words[destination_word] |= shifted;
    }
  }

  size_t target_word = target_sum / WORD_BIT_COUNT;

  return target_word < word_count ? (uint8_t)((bitset_words[target_word] >>
                                               (target_sum % WORD_BIT_COUNT)) &
                                              1ULL)
                                  : 0;
}

/*
 * Counts the subsets whose weights add up to the target sum, modulo a prime.
 * Returns the count modulo 1000000007.
 */
uint32_t count_subset_sum_solutions_modulo(const uint32_t *weights,
                                           size_t weight_count,
                                           uint32_t target_sum,
                                           uint32_t *count_row) {
  const uint32_t modulus = COUNT_MODULUS;

  for (uint32_t current_sum = 0; current_sum <= target_sum; ++current_sum) {
    count_row[current_sum] = 0;
  }

  count_row[0] = 1u;

  for (size_t i = 0; i < weight_count; ++i) {
    uint32_t weight = weights[i];

    if (weight > target_sum) {
      continue;
    }

    for (uint32_t current_sum = target_sum; current_sum >= weight;
         --current_sum) {
      uint32_t combined_count =
          count_row[current_sum] + count_row[current_sum - weight];

      count_row[current_sum] =
          combined_count >= modulus ? combined_count - modulus : combined_count;

      if (current_sum == weight) {
        break;
      }
    }
  }

  return count_row[target_sum];
}

/*
 * Counts the subsets of the first weight_index weights that add up to
 * remaining_sum, with memoization. Returns the count modulo 1000000007.
 */
uint32_t count_subset_sum_solutions_with_memo_recursion(const uint32_t *weights,
                                                        size_t weight_index,
                                                        uint32_t remaining_sum,
                                                        int32_t *memo_table,
                                                        size_t row_stride) {
  const uint32_t modulus = COUNT_MODULUS;

  if (remaining_sum == 0) {
    return 1u;
  }

  if (weight_index == 0) {
    return 0u;
  }

  size_t memo_index = weight_index * row_stride + remaining_sum;

  if (memo_table[memo_index] >= 0) {
    return (uint32_t)memo_table[memo_index];
  }

  uint32_t total_count = count_subset_sum_solutions_with_memo_recursion(
      weights, weight_index - 1u, remaining_sum, memo_table, row_stride);

  if (weights[weight_index - 1u] <= remaining_sum) {
    total_count += count_subset_sum_solutions_with_memo_recursion(
        weights, weight_index - 1u, remaining_sum - weights[weight_index - 1u],
        memo_table, row_stride);

    if (total_count >= modulus) {
      total_count -= modulus;
    }
  }

  memo_table[memo_index] = (int32_t)total_count;

  return total_count;
}

/*
 * Counts the subsets that add up to the target sum, using backtracking pruned
 * by suffix sums. Returns the number of matching subsets.
 */
uint32_t count_subset_sum_solutions_with_pruned_backtracking(
    const uint32_t *weights, size_t weight_count, uint32_t target_sum) {
  uint32_t suffix_sums[MAX_BACKTRACK_DEPTH];

  suffix_sums[weight_count] = 0;

  for (size_t i = weight_count; i > 0; --i) {
    suffix_sums[i - 1] = suffix_sums[i] + weights[i - 1];
  }

  size_t index_stack[MAX_BACKTRACK_DEPTH];
  uint32_t sum_stack[MAX_BACKTRACK_DEPTH];
  size_t stack_pointer = 0;
  uint32_t hit_count = 0;

  index_stack[stack_pointer] = 0;
  sum_stack[stack_pointer] = 0;
  ++stack_pointer;

  while (stack_pointer > 0) {
    --stack_pointer;

    size_t weight_index = index_stack[stack_pointer];
    uint32_t current_sum = sum_stack[stack_pointer];

    if (current_sum == target_sum) {
      ++hit_count;
      continue;
    }

    if (weight_index == weight_count || current_sum > target_sum ||
        current_sum + suffix_sums[weight_index] < target_sum) {
      continue;
    }

    index_stack[stack_pointer] = weight_index + 1u;
    sum_stack[stack_pointer] = current_sum;
    ++stack_pointer;

    index_stack[stack_pointer] = weight_index + 1u;
    sum_stack[stack_pointer] = current_sum + weights[weight_index];
    ++stack_pointer;
  }

  return hit_count;
}

/*
 * Checks whether the target sum is reachable, splitting the weights in two and
 * matching sums in a hash table. Returns 1 if the target is reachable,
 * otherwise 0.
 */
uint8_t check_subset_sum_with_meet_in_middle_hash(const uint32_t *weights,
                                                  size_t weight_count,
                                                  uint32_t target_sum) {
  uint32_t hash_keys[HASH_TABLE_SIZE];
  uint8_t hash_used[HASH_TABLE_SIZE] = {0};
  size_t half_count = weight_count / 2;
  uint32_t left_subset_count = 1u << half_count;

  for (uint32_t subset_mask = 0; subset_mask < left_subset_count;
       ++subset_mask) {
    uint32_t left_sum = 0;

    for (size_t i = 0; i < half_count; ++i) {
      left_sum += ((subset_mask >> i) & 1u) ? weights[i] : 0u;
    }

    size_t hash_slot =
        (size_t)((left_sum * KNUTH_HASH_MULTIPLIER) >> HASH_SHIFT) &
        HASH_SLOT_MASK;

    while (hash_used[hash_slot] && hash_keys[hash_slot] != left_sum) {
      hash_slot = (hash_slot + 1u) & HASH_SLOT_MASK;
    }

    hash_used[hash_slot] = 1;
    hash_keys[hash_slot] = left_sum;
  }

  size_t right_count = weight_count - half_count;
  uint32_t right_subset_count = 1u << right_count;

  for (uint32_t subset_mask = 0; subset_mask < right_subset_count;
       ++subset_mask) {
    uint32_t right_sum = 0;

    for (size_t i = 0; i < right_count; ++i) {
      right_sum += ((subset_mask >> i) & 1u) ? weights[half_count + i] : 0u;
    }

    if (right_sum > target_sum) {
      continue;
    }

    uint32_t needed_sum = target_sum - right_sum;
    size_t hash_slot =
        (size_t)((needed_sum * KNUTH_HASH_MULTIPLIER) >> HASH_SHIFT) &
        HASH_SLOT_MASK;

    for (; hash_used[hash_slot];
         hash_slot = (hash_slot + 1u) & HASH_SLOT_MASK) {
      if (hash_keys[hash_slot] == needed_sum) {
        return 1;
      }
    }
  }

  return 0;
}

/*
 * Finds the largest reachable sum that does not exceed the limit.
 * Returns that sum, or 0 if only the empty sum is reachable.
 */
uint32_t find_closest_subset_sum_not_above_limit(const uint32_t *weights,
                                                 size_t weight_count,
                                                 uint32_t limit,
                                                 uint8_t *reachability_row) {
  check_subset_sum_with_backward_one_dimensional_table(weights, weight_count,
                                                       limit, reachability_row);

  for (uint32_t current_sum = limit; current_sum > 0; --current_sum) {
    if (reachability_row[current_sum]) {
      return current_sum;
    }
  }

  return 0;
}

/*
 * Reconstructs one subset that adds up to the target sum, as a bit mask over
 * the weights. Returns the mask, or 0 if the target is not reachable.
 */
uint32_t reconstruct_subset_sum_mask(const uint32_t *weights,
                                     size_t weight_count, uint32_t target_sum,
                                     const uint8_t *reachability_table) {
  size_t row_stride = (size_t)target_sum + 1u;
  uint32_t remaining_sum = target_sum;
  uint32_t selected_mask = 0;

  if (!reachability_table[weight_count * row_stride + target_sum]) {
    return 0;
  }

  for (size_t i = weight_count; i > 0; --i) {
    if (!reachability_table[(i - 1) * row_stride + remaining_sum] &&
        weights[i - 1] <= remaining_sum) {
      selected_mask |= 1u << (i - 1u);
      remaining_sum -= weights[i - 1];
    }
  }

  return selected_mask;
}

int main(int argc, char **argv) {
  uint32_t weights[WEIGHT_COUNT];
  uint8_t reachability_row[MAX_TARGET_TABLE_SIZE];
  uint8_t reachability_table[MAX_TABLE_ROWS * MAX_TARGET_TABLE_SIZE];
  uint32_t count_row[MAX_TARGET_TABLE_SIZE];
  int32_t memo_table[MAX_TABLE_ROWS * MAX_TARGET_TABLE_SIZE];
  uint64_t bitset_words[BITSET_WORD_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < WEIGHT_COUNT; ++i) {
    weights[i] =
        WEIGHT_BASE + ((seed + (uint32_t)i * WEIGHT_STRIDE) % WEIGHT_MODULUS);
  }

  uint32_t target_sum = TARGET_BASE + (seed & TARGET_MASK);

  for (size_t k = 0; k < MAX_TABLE_ROWS * MAX_TARGET_TABLE_SIZE; ++k) {
    memo_table[k] = -1;
  }

  uint32_t total = check_subset_sum_with_two_dimensional_table(
      weights, WEIGHT_COUNT, target_sum, reachability_table);
  uint32_t selected_mask = reconstruct_subset_sum_mask(
      weights, WEIGHT_COUNT, target_sum, reachability_table);

  total += check_subset_sum_with_backward_one_dimensional_table(
      weights, WEIGHT_COUNT, target_sum, reachability_row);
  total += check_subset_sum_with_pointer_one_dimensional_table(
      weights, WEIGHT_COUNT, target_sum, reachability_row);
  total += check_subset_sum_with_branchless_or(weights, WEIGHT_COUNT,
                                               target_sum, reachability_row);
  total += check_subset_sum_with_u64_bitset(weights, WEIGHT_COUNT, target_sum);
  total += check_subset_sum_with_multiword_bitset(weights, WEIGHT_COUNT,
                                                  target_sum, bitset_words, 2);
  total += count_subset_sum_solutions_modulo(weights, WEIGHT_COUNT, target_sum,
                                             count_row) &
           0xffu;
  total += count_subset_sum_solutions_with_memo_recursion(
               weights, WEIGHT_COUNT, target_sum, memo_table,
               (size_t)target_sum + 1u) &
           0xffu;
  total += count_subset_sum_solutions_with_pruned_backtracking(
               weights, WEIGHT_COUNT, target_sum) &
           0xffu;
  total += check_subset_sum_with_meet_in_middle_hash(weights, WEIGHT_COUNT,
                                                     target_sum);
  total += find_closest_subset_sum_not_above_limit(
      weights, WEIGHT_COUNT, target_sum, reachability_row);
  total ^= selected_mask;

  return (int)((total + (uint32_t)(unsigned char)argv[0][0]) & EXIT_CODE_MASK);
}
