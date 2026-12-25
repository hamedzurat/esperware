// @esw loop array bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_ITEM_COUNT 12u
#define STACK_CAPACITY 16u
#define SUBMASK_HASH_MULTIPLIER 31u
#define ITERATIVE_HASH_MULTIPLIER 13u
#define BRANCH_LEAF_MULTIPLIER 3u
#define BRANCH_LEAF_OFFSET 1u
#define BRANCH_INCLUDE_MULTIPLIER 5u
#define K_RECURSIVE_LEAF_MULTIPLIER 7u
#define K_RECURSIVE_LEAF_OFFSET 3u
#define ITEM_INDEX_MULTIPLIER 5u
#define ARGUMENT_MULTIPLIER 3u
#define ITEM_VALUE_MODULUS 17u
#define BASE_ELEMENT_COUNT 8u
#define ELEMENT_COUNT_SPREAD 3u
#define BASE_SUBSET_SIZE 3u
#define SUBSET_SIZE_SPREAD 2u
#define SUBMASK_PATTERN 0x15bu
#define BASE_TARGET_SUM 20u
#define BASE_SUM_LIMIT 25u
#define ARGUMENT_OFFSET_MASK 7u
#define EXIT_CODE_MASK 0x7fu

/*
 * Sums the items selected by every mask from 0 up to 2^element_count - 1.
 * Returns the XOR of each subset sum combined with its mask.
 */
uint32_t subsets_bitmask_loop(const uint32_t *items, uint32_t element_count) {
  uint32_t mask_limit = 1u << element_count;
  uint32_t combined_result = 0;

  for (uint32_t mask = 0; mask < mask_limit; ++mask) {
    uint32_t subset_sum = 0;

    for (uint32_t i = 0; i < element_count; ++i) {
      if ((mask & (1u << i)) != 0u) {
        subset_sum += items[i];
      }
    }

    combined_result ^= subset_sum + mask;
  }

  return combined_result;
}

/*
 * Sums the items selected by every mask, finding each set bit by its lowest set
 * bit. Returns the sum of each subset sum XORed with its mask.
 */
uint32_t subsets_bitmask_lowest_set_bit(const uint32_t *items,
                                        uint32_t element_count) {
  uint32_t mask_limit = 1u << element_count;
  uint32_t combined_result = 0;

  for (uint32_t mask = 0; mask < mask_limit; ++mask) {
    uint32_t remaining_bits = mask;
    uint32_t subset_sum = 0;

    while (remaining_bits != 0u) {
      uint32_t lowest_bit = remaining_bits & (0u - remaining_bits);
      uint32_t index = 0;
      uint32_t shifted_bit = lowest_bit;

      while ((shifted_bit & 1u) == 0u) {
        shifted_bit >>= 1u;
        ++index;
      }

      subset_sum += items[index];
      remaining_bits ^= lowest_bit;
    }

    combined_result += subset_sum ^ mask;
  }

  return combined_result;
}

/*
 * Walks every include or exclude choice for the items from index onward.
 * Returns a hash of every leaf reached.
 */
static uint32_t subsets_branch_include_exclude(const uint32_t *items,
                                               uint32_t element_count,
                                               uint32_t index,
                                               uint32_t current_sum) {
  if (index == element_count) {
    return current_sum * BRANCH_LEAF_MULTIPLIER + BRANCH_LEAF_OFFSET;
  }

  uint32_t excluded_result = subsets_branch_include_exclude(
      items, element_count, index + 1u, current_sum);
  uint32_t included_result = subsets_branch_include_exclude(
      items, element_count, index + 1u, current_sum + items[index]);

  return excluded_result ^ (included_result * BRANCH_INCLUDE_MULTIPLIER);
}

/*
 * Runs the include or exclude walk over all items.
 * Returns the hash of every leaf reached.
 */
uint32_t subsets_recursive_branch(const uint32_t *items,
                                  uint32_t element_count) {
  return subsets_branch_include_exclude(items, element_count, 0u, 0u);
}

/*
 * Adds every subset sum reachable by choosing a later index at each step.
 * Returns the sum of the current sum and all sums below it.
 */
static uint32_t subsets_index_recursive(const uint32_t *items,
                                        uint32_t element_count,
                                        uint32_t start_index,
                                        uint32_t current_sum) {
  uint32_t combined_result = current_sum;

  for (uint32_t i = start_index; i < element_count; ++i) {
    combined_result += subsets_index_recursive(items, element_count, i + 1u,
                                               current_sum + items[i]);
  }

  return combined_result;
}

/*
 * Starts the index-based recursive enumeration over all items.
 * Returns the sum of every subset sum visited.
 */
uint32_t subsets_recursive_index(const uint32_t *items,
                                 uint32_t element_count) {
  return subsets_index_recursive(items, element_count, 0u, 0u);
}

/*
 * Visits the subsets in Gray code order, adding or removing one item per step.
 * Returns the XOR of the running sum combined with each Gray code.
 */
uint32_t subsets_gray_order(const uint32_t *items, uint32_t element_count) {
  uint32_t mask_limit = 1u << element_count;
  uint32_t previous_gray_code = 0u;
  uint32_t running_sum = 0u;
  uint32_t combined_result = 0u;

  for (uint32_t i = 1u; i < mask_limit; ++i) {
    uint32_t gray_code = i ^ (i >> 1u);
    uint32_t changed_bits = gray_code ^ previous_gray_code;
    uint32_t changed_index = 0u;
    uint32_t shifted_bits = changed_bits;

    while ((shifted_bits & 1u) == 0u) {
      shifted_bits >>= 1u;
      ++changed_index;
    }

    if ((gray_code & changed_bits) != 0u) {
      running_sum += items[changed_index];
    } else {
      running_sum -= items[changed_index];
    }

    combined_result ^= running_sum + gray_code;
    previous_gray_code = gray_code;
  }

  return combined_result;
}

/*
 * Visits every submask of mask, from mask down to 0, and sums the items each
 * one selects. Returns the polynomial hash of those sums.
 */
uint32_t subsets_submasks(const uint32_t *items, uint32_t mask) {
  uint32_t submask = mask;
  uint32_t combined_hash = 0;

  while (true) {
    uint32_t remaining_bits = submask;
    uint32_t index = 0;
    uint32_t subset_sum = 0;

    while (remaining_bits != 0u) {
      if ((remaining_bits & 1u) != 0u) {
        subset_sum += items[index];
      }

      remaining_bits >>= 1u;
      ++index;
    }

    combined_hash = combined_hash * SUBMASK_HASH_MULTIPLIER + subset_sum;

    if (submask == 0u) {
      break;
    }

    submask = (submask - 1u) & mask;
  }

  return combined_hash;
}

/*
 * Visits every mask with subset_size bits set, using Gosper's hack to step
 * between them. Returns the XOR of each subset sum combined with its mask, or 0
 * if subset_size is out of range.
 */
uint32_t subsets_k_gosper(const uint32_t *items, uint32_t element_count,
                          uint32_t subset_size) {
  if (subset_size == 0u || subset_size > element_count) {
    return 0u;
  }

  uint32_t mask_limit = 1u << element_count;
  uint32_t mask = (1u << subset_size) - 1u;
  uint32_t combined_result = 0;

  while (mask < mask_limit) {
    uint32_t subset_sum = 0;

    for (uint32_t i = 0; i < element_count; ++i) {
      if ((mask & (1u << i)) != 0u) {
        subset_sum += items[i];
      }
    }

    combined_result += subset_sum ^ mask;

    uint32_t lowest_bit = mask & (0u - mask);
    uint32_t ripple_mask = mask + lowest_bit;

    mask = (((ripple_mask ^ mask) >> 2u) / lowest_bit) | ripple_mask;
  }

  return combined_result;
}

/*
 * Chooses remaining_count more items from start_index onward, recursing for
 * each choice. Returns the XOR of the leaf values reached.
 */
static uint32_t subsets_k_recursive_choose(const uint32_t *items,
                                           uint32_t element_count,
                                           uint32_t start_index,
                                           uint32_t remaining_count,
                                           uint32_t current_sum) {
  if (remaining_count == 0u) {
    return current_sum * K_RECURSIVE_LEAF_MULTIPLIER + K_RECURSIVE_LEAF_OFFSET;
  }

  uint32_t combined_result = 0;

  for (uint32_t i = start_index; i + remaining_count <= element_count; ++i) {
    combined_result ^= subsets_k_recursive_choose(items, element_count, i + 1u,
                                                  remaining_count - 1u,
                                                  current_sum + items[i]);
  }

  return combined_result;
}

/*
 * Chooses every subset_size-item subset recursively.
 * Returns the XOR of the leaf values reached, or 0 if subset_size is greater
 * than element_count.
 */
uint32_t subsets_k_recursive(const uint32_t *items, uint32_t element_count,
                             uint32_t subset_size) {
  if (subset_size > element_count) {
    return 0u;
  }

  return subsets_k_recursive_choose(items, element_count, 0u, subset_size, 0u);
}

/*
 * Enumerates every subset_size-index combination in lexicographic order and
 * hashes each subset sum. Returns the hash, or 0 if subset_size is out of
 * range.
 */
uint32_t subsets_k_iterative(const uint32_t *items, uint32_t element_count,
                             uint32_t subset_size) {
  if (subset_size == 0u || subset_size > element_count ||
      subset_size > MAX_ITEM_COUNT) {
    return 0u;
  }

  uint32_t chosen_indices[MAX_ITEM_COUNT];

  for (uint32_t i = 0; i < subset_size; ++i) {
    chosen_indices[i] = i;
  }

  uint32_t combined_hash = 0;

  while (true) {
    uint32_t subset_sum = 0;

    for (uint32_t i = 0; i < subset_size; ++i) {
      subset_sum += items[chosen_indices[i]];
    }

    combined_hash = combined_hash * ITERATIVE_HASH_MULTIPLIER + subset_sum;

    uint32_t position = subset_size;

    while (position > 0u) {
      --position;

      if (chosen_indices[position] != position + element_count - subset_size) {
        break;
      }
    }

    if (chosen_indices[position] == position + element_count - subset_size) {
      break;
    }

    ++chosen_indices[position];

    for (uint32_t j = position + 1u; j < subset_size; ++j) {
      chosen_indices[j] = chosen_indices[j - 1u] + 1u;
    }
  }

  return combined_hash;
}

/*
 * Enumerates every subset with an explicit stack instead of recursion.
 * Returns the sum of each leaf's sum and its shifted value, or 0 if
 * element_count is too large.
 */
uint32_t subsets_explicit_stack(const uint32_t *items, uint32_t element_count) {
  if (element_count > MAX_ITEM_COUNT) {
    return 0u;
  }

  uint32_t stack_index[STACK_CAPACITY];
  uint32_t stack_sum[STACK_CAPACITY];
  uint32_t stack_size = 0;
  uint32_t combined_result = 0;

  stack_index[0] = 0u;
  stack_sum[0] = 0u;
  ++stack_size;

  while (stack_size > 0u) {
    --stack_size;

    uint32_t index = stack_index[stack_size];
    uint32_t current_sum = stack_sum[stack_size];

    if (index == element_count) {
      combined_result += current_sum ^ (current_sum >> 2u);
      continue;
    }

    stack_index[stack_size] = index + 1u;
    stack_sum[stack_size] = current_sum;
    ++stack_size;

    stack_index[stack_size] = index + 1u;
    stack_sum[stack_size] = current_sum + items[index];
    ++stack_size;
  }

  return combined_result;
}

/*
 * Counts the subsets whose item sum equals target_sum.
 * Returns that count.
 */
uint32_t subsets_count_sum_equal_target(const uint32_t *items,
                                        uint32_t element_count,
                                        uint32_t target_sum) {
  uint32_t mask_limit = 1u << element_count;
  uint32_t hit_count = 0;

  for (uint32_t mask = 0; mask < mask_limit; ++mask) {
    uint32_t subset_sum = 0;

    for (uint32_t i = 0; i < element_count; ++i) {
      uint32_t selection_mask = 0u - ((mask >> i) & 1u);

      subset_sum += items[i] & selection_mask;
    }

    hit_count += (uint32_t)(subset_sum == target_sum);
  }

  return hit_count;
}

/*
 * Recursively finds the largest subset sum that does not exceed sum_limit.
 * Returns that sum, or 0 once the running sum goes over sum_limit.
 */
static uint32_t subsets_bounded_sum_recursive(const uint32_t *items,
                                              uint32_t element_count,
                                              uint32_t index,
                                              uint32_t current_sum,
                                              uint32_t sum_limit) {
  if (current_sum > sum_limit) {
    return 0u;
  }

  if (index == element_count) {
    return current_sum;
  }

  uint32_t best_without_item = subsets_bounded_sum_recursive(
      items, element_count, index + 1u, current_sum, sum_limit);
  uint32_t best_with_item = subsets_bounded_sum_recursive(
      items, element_count, index + 1u, current_sum + items[index], sum_limit);

  return best_without_item > best_with_item ? best_without_item
                                            : best_with_item;
}

/*
 * Finds the largest subset sum that does not exceed sum_limit.
 * Returns that sum.
 */
uint32_t subsets_max_bounded_sum(const uint32_t *items, uint32_t element_count,
                                 uint32_t sum_limit) {
  return subsets_bounded_sum_recursive(items, element_count, 0u, 0u, sum_limit);
}

/*
 * Runs every subset enumeration variant on the same generated items.
 * Returns an exit code derived from the results and the first byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t argument_count = (uint32_t)(unsigned)argc;
  uint32_t items[MAX_ITEM_COUNT];

  for (uint32_t i = 0; i < MAX_ITEM_COUNT; ++i) {
    uint32_t mixed_value =
        i * ITEM_INDEX_MULTIPLIER + argument_count * ARGUMENT_MULTIPLIER;

    items[i] = (mixed_value % ITEM_VALUE_MODULUS) + 1u;
  }

  uint32_t element_count =
      BASE_ELEMENT_COUNT + (argument_count % ELEMENT_COUNT_SPREAD);
  uint32_t subset_size =
      BASE_SUBSET_SIZE + (argument_count % SUBSET_SIZE_SPREAD);
  uint32_t submask = SUBMASK_PATTERN & ((1u << element_count) - 1u);
  uint32_t result_hash = 0;

  result_hash ^= subsets_bitmask_loop(items, element_count);
  result_hash += subsets_bitmask_lowest_set_bit(items, element_count);
  result_hash ^= subsets_recursive_branch(items, element_count);
  result_hash += subsets_recursive_index(items, element_count);
  result_hash ^= subsets_gray_order(items, element_count);
  result_hash += subsets_submasks(items, submask);
  result_hash ^= subsets_k_gosper(items, element_count, subset_size);
  result_hash += subsets_k_recursive(items, element_count, subset_size);
  result_hash ^= subsets_k_iterative(items, element_count, subset_size);
  result_hash += subsets_explicit_stack(items, element_count);
  result_hash ^= subsets_count_sum_equal_target(
      items, element_count,
      BASE_TARGET_SUM + (argument_count & ARGUMENT_OFFSET_MASK));
  result_hash += subsets_max_bounded_sum(
      items, element_count,
      BASE_SUM_LIMIT + (argument_count & ARGUMENT_OFFSET_MASK));

  return (int)((result_hash + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
