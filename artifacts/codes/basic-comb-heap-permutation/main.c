// @esw loop array struct bits
#include <stddef.h>
#include <stdint.h>

#define MAX_ELEMENT_COUNT 8

typedef struct {
  uint32_t permutation[MAX_ELEMENT_COUNT];
  uint32_t control_counters[MAX_ELEMENT_COUNT];
  uint32_t element_count;
  uint32_t current_index;
  uint32_t has_started;
} HeapPermState;

/*
 * Hashes the first element_count values in order.
 * Returns the 32-bit hash.
 */
static uint32_t hash_permutation(const uint32_t *values,
                                 uint32_t element_count) {
  uint32_t hash = 0;

  for (uint32_t i = 0; i < element_count; ++i) {
    hash = hash * 17u + values[i];
  }

  return hash;
}

/*
 * Swaps the two values that the pointers refer to.
 * Returns nothing.
 */
static void swap_u32(uint32_t *first, uint32_t *second) {
  uint32_t swapped_value = *first;

  *first = *second;
  *second = swapped_value;
}

/*
 * Generates the permutations of the first prefix_count values recursively and
 * XORs their hashes. Returns the combined hash.
 */
static uint32_t heap_recursive_xor_hash(uint32_t *values,
                                        uint32_t element_count,
                                        uint32_t prefix_count) {
  if (prefix_count == 1u) {
    return hash_permutation(values, element_count);
  }

  uint32_t combined_hash = 0;

  for (uint32_t i = 0; i < prefix_count; ++i) {
    combined_hash ^=
        heap_recursive_xor_hash(values, element_count, prefix_count - 1u);

    if ((prefix_count & 1u) != 0u) {
      swap_u32(&values[0], &values[prefix_count - 1u]);
    } else {
      swap_u32(&values[i], &values[prefix_count - 1u]);
    }
  }

  return combined_hash;
}

/*
 * Generates every permutation of the source recursively and XORs their hashes.
 * Returns the combined hash, or 0 if the element count is out of range.
 */
uint32_t heap_permutation_recursive(const uint32_t *source,
                                    uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  return heap_recursive_xor_hash(values, element_count, element_count);
}

/*
 * Generates the permutations of the first prefix_count values recursively with
 * a branchless swap index. Returns the sum of their hashes. Returns the
 * combined hash.
 */
static uint32_t heap_recursive_branchless_sum(uint32_t *values,
                                              uint32_t element_count,
                                              uint32_t prefix_count) {
  if (prefix_count == 1u) {
    return hash_permutation(values, element_count);
  }

  uint32_t combined_hash = 0;
  uint32_t index_mask = (prefix_count & 1u) - 1u;

  for (uint32_t i = 0; i < prefix_count; ++i) {
    combined_hash +=
        heap_recursive_branchless_sum(values, element_count, prefix_count - 1u);

    uint32_t swap_position = i & index_mask;

    swap_u32(&values[swap_position], &values[prefix_count - 1u]);
  }

  return combined_hash;
}

/*
 * Generates every permutation of the source recursively with a branchless swap
 * index and sums their hashes. Returns the combined hash, or 0 if the element
 * count is out of range.
 */
uint32_t heap_permutation_recursive_branchless_index(const uint32_t *source,
                                                     uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  return heap_recursive_branchless_sum(values, element_count, element_count);
}

/*
 * Generates every permutation of the source iteratively and XORs their hashes.
 * Returns the combined hash, or 0 if the element count is out of range.
 */
uint32_t heap_permutation_iterative(const uint32_t *source,
                                    uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};
  uint32_t control_counters[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  uint32_t combined_hash = hash_permutation(values, element_count);
  uint32_t i = 0;

  while (i < element_count) {
    if (control_counters[i] < i) {
      if ((i & 1u) == 0u) {
        swap_u32(&values[0], &values[i]);
      } else {
        swap_u32(&values[control_counters[i]], &values[i]);
      }

      combined_hash ^= hash_permutation(values, element_count);
      ++control_counters[i];
      i = 0u;
    } else {
      control_counters[i] = 0u;
      ++i;
    }
  }

  return combined_hash;
}

/*
 * Generates every permutation of the source iteratively, folding their hashes
 * with alternating signs. Returns the combined hash, or 0 if the element count
 * is out of range.
 */
uint32_t heap_permutation_iterative_parity_fold(const uint32_t *source,
                                                uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};
  uint32_t control_counters[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  uint32_t parity = 0u;
  uint32_t combined_hash = hash_permutation(values, element_count);
  uint32_t i = 0;

  while (i < element_count) {
    if (control_counters[i] < i) {
      uint32_t swap_position = (i & 1u) == 0u ? 0u : control_counters[i];

      swap_u32(&values[swap_position], &values[i]);
      parity ^= 1u;

      uint32_t candidate_hash = hash_permutation(values, element_count);

      combined_hash = parity ? combined_hash - candidate_hash
                             : combined_hash + candidate_hash;
      ++control_counters[i];
      i = 0u;
    } else {
      control_counters[i] = 0u;
      ++i;
    }
  }

  return combined_hash;
}

/*
 * Generates the permutations of the first prefix_count values recursively, with
 * the 3-value case unrolled. Returns the combined hash.
 */
static uint32_t heap_unrolled_base3_recursive(uint32_t *values,
                                              uint32_t element_count,
                                              uint32_t prefix_count) {
  if (prefix_count == 3u) {
    uint32_t combined_hash = hash_permutation(values, element_count);

    swap_u32(&values[0], &values[1]);
    combined_hash ^= hash_permutation(values, element_count);
    swap_u32(&values[0], &values[2]);
    combined_hash ^= hash_permutation(values, element_count);
    swap_u32(&values[0], &values[1]);
    combined_hash ^= hash_permutation(values, element_count);
    swap_u32(&values[0], &values[2]);
    combined_hash ^= hash_permutation(values, element_count);
    swap_u32(&values[0], &values[1]);
    combined_hash ^= hash_permutation(values, element_count);

    return combined_hash;
  }

  if (prefix_count < 3u) {
    return heap_recursive_xor_hash(values, element_count, prefix_count);
  }

  uint32_t combined_hash = 0;

  for (uint32_t i = 0; i < prefix_count; ++i) {
    combined_hash ^=
        heap_unrolled_base3_recursive(values, element_count, prefix_count - 1u);

    if ((prefix_count & 1u) != 0u) {
      swap_u32(&values[0], &values[prefix_count - 1u]);
    } else {
      swap_u32(&values[i], &values[prefix_count - 1u]);
    }
  }

  return combined_hash;
}

/*
 * Generates every permutation of the source recursively, with the 3-value base
 * case unrolled. Returns the combined hash, or 0 if the element count is out of
 * range.
 */
uint32_t heap_permutation_unrolled_base3(const uint32_t *source,
                                         uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  return heap_unrolled_base3_recursive(values, element_count, element_count);
}

/*
 * Generates the permutations of the first prefix_count values recursively, with
 * the 2-value case unrolled. Returns the combined hash.
 */
static uint32_t heap_unrolled_base2_recursive(uint32_t *values,
                                              uint32_t element_count,
                                              uint32_t prefix_count) {
  if (prefix_count == 2u) {
    uint32_t combined_hash = hash_permutation(values, element_count);

    swap_u32(&values[0], &values[1]);
    combined_hash += hash_permutation(values, element_count);

    return combined_hash;
  }

  if (prefix_count == 1u) {
    return hash_permutation(values, element_count);
  }

  uint32_t combined_hash = 0;

  for (uint32_t i = 0; i < prefix_count; ++i) {
    combined_hash +=
        heap_unrolled_base2_recursive(values, element_count, prefix_count - 1u);
    swap_u32(&values[(prefix_count & 1u) ? 0u : i], &values[prefix_count - 1u]);
  }

  return combined_hash;
}

/*
 * Generates every permutation of the source recursively, with the 2-value base
 * case unrolled. Returns the combined hash, or 0 if the element count is out of
 * range.
 */
uint32_t heap_permutation_base2_fast(const uint32_t *source,
                                     uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  return heap_unrolled_base2_recursive(values, element_count, element_count);
}

/*
 * Generates permutations iteratively until permutation_limit have been hashed,
 * folding each hash with a multiplier. Returns the folded hash, or 0 if the
 * element count or limit is out of range.
 */
uint32_t heap_permutation_first_limit_iterative(const uint32_t *source,
                                                uint32_t element_count,
                                                uint32_t permutation_limit) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};
  uint32_t control_counters[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT ||
      permutation_limit == 0u) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  uint32_t combined_hash = hash_permutation(values, element_count);
  uint32_t emitted_count = 1u;
  uint32_t i = 0u;

  while (i < element_count && emitted_count < permutation_limit) {
    if (control_counters[i] < i) {
      swap_u32(&values[(i & 1u) == 0u ? 0u : control_counters[i]], &values[i]);
      combined_hash =
          combined_hash * 31u + hash_permutation(values, element_count);
      ++emitted_count;
      ++control_counters[i];
      i = 0u;
    } else {
      control_counters[i] = 0u;
      ++i;
    }
  }

  return combined_hash;
}

/*
 * Finds the largest weighted sum over the permutations of the first
 * prefix_count values. Returns the largest dot product with the weights.
 */
static uint32_t heap_recursive_max_weighted_sum(uint32_t *values,
                                                const uint32_t *weights,
                                                uint32_t element_count,
                                                uint32_t prefix_count) {
  if (prefix_count == 1u) {
    uint32_t dot_product = 0;

    for (uint32_t i = 0; i < element_count; ++i) {
      dot_product += values[i] * weights[i];
    }

    return dot_product;
  }

  uint32_t best_sum = 0;

  for (uint32_t i = 0; i < prefix_count; ++i) {
    uint32_t candidate_sum = heap_recursive_max_weighted_sum(
        values, weights, element_count, prefix_count - 1u);

    if (candidate_sum > best_sum) {
      best_sum = candidate_sum;
    }

    swap_u32(&values[(prefix_count & 1u) ? 0u : i], &values[prefix_count - 1u]);
  }

  return best_sum;
}

/*
 * Finds the largest dot product between the weights and any permutation of the
 * source. Returns the largest dot product, or 0 if the element count is out of
 * range.
 */
uint32_t heap_permutation_max_weighted_sum(const uint32_t *source,
                                           const uint32_t *weights,
                                           uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  return heap_recursive_max_weighted_sum(values, weights, element_count,
                                         element_count);
}

/*
 * Generates the permutations of the source after a fixed prefix, recursively,
 * and XORs their hashes. Returns the combined hash, or 0 if the fixed prefix or
 * element count is out of range.
 */
uint32_t heap_permutation_fixed_prefix(const uint32_t *source,
                                       uint32_t element_count,
                                       uint32_t fixed_prefix_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT ||
      fixed_prefix_count >= element_count) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  uint32_t free_count = element_count - fixed_prefix_count;

  return heap_recursive_xor_hash(values + fixed_prefix_count, free_count,
                                 free_count);
}

/*
 * Advances the iterative permutation state and swaps the next pair of values
 * into place. Returns 1 if a new permutation is ready, or 0 when every
 * permutation has been produced.
 */
static uint32_t heap_state_next(HeapPermState *state) {
  if (!state->has_started) {
    state->has_started = 1u;
    return 1u;
  }

  while (state->current_index < state->element_count) {
    uint32_t i = state->current_index;

    if (state->control_counters[i] < i) {
      uint32_t swap_position = (i & 1u) == 0u ? 0u : state->control_counters[i];

      swap_u32(&state->permutation[swap_position], &state->permutation[i]);
      ++state->control_counters[i];
      state->current_index = 0u;

      return 1u;
    }

    state->control_counters[i] = 0u;
    ++state->current_index;
  }

  return 0u;
}

/*
 * Generates every permutation of the source using a state struct and sums their
 * hashes. Returns the combined hash, or 0 if the element count is out of range.
 */
uint32_t heap_permutation_struct_state(const uint32_t *source,
                                       uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  HeapPermState state = {{0}, {0}, element_count, 0u, 0u};

  for (uint32_t i = 0; i < element_count; ++i) {
    state.permutation[i] = source[i];
  }

  uint32_t combined_hash = 0;

  while (heap_state_next(&state)) {
    combined_hash += hash_permutation(state.permutation, element_count);
  }

  return combined_hash;
}

/*
 * Counts the permutations of 0 to element_count - 1 that have no fixed point.
 * Returns the derangement count, or 0 if the element count is out of range.
 */
uint32_t heap_permutation_derangement_count(uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};
  uint32_t control_counters[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = i;
  }

  uint32_t derangement_count = 0;
  uint32_t i = 0;

  while (i < element_count) {
    if (control_counters[i] < i) {
      swap_u32(&values[(i & 1u) == 0u ? 0u : control_counters[i]], &values[i]);

      uint32_t is_derangement = 1u;

      for (uint32_t k = 0; k < element_count; ++k) {
        if (values[k] == k) {
          is_derangement = 0u;
          break;
        }
      }

      derangement_count += is_derangement;
      ++control_counters[i];
      i = 0u;
    } else {
      control_counters[i] = 0u;
      ++i;
    }
  }

  return derangement_count;
}

/*
 * Generates the permutations of the range from base_pointer to end_pointer
 * recursively using pointers. Returns the combined hash.
 */
static uint32_t heap_pointer_recursive_xor(uint32_t *base_pointer,
                                           uint32_t element_count,
                                           uint32_t *end_pointer) {
  uint32_t prefix_count = (uint32_t)(end_pointer - base_pointer);

  if (prefix_count == 1u) {
    return hash_permutation(base_pointer, element_count);
  }

  uint32_t combined_hash = 0;
  uint32_t *last_pointer = end_pointer - 1;

  for (uint32_t *element_pointer = base_pointer; element_pointer != end_pointer;
       ++element_pointer) {
    combined_hash ^=
        heap_pointer_recursive_xor(base_pointer, element_count, last_pointer);

    if ((prefix_count & 1u) != 0u) {
      swap_u32(base_pointer, last_pointer);
    } else {
      swap_u32(element_pointer, last_pointer);
    }
  }

  return combined_hash;
}

/*
 * Generates every permutation of the source recursively with pointer ranges and
 * XORs their hashes. Returns the combined hash, or 0 if the element count is
 * out of range.
 */
uint32_t heap_permutation_pointer_swap(const uint32_t *source,
                                       uint32_t element_count) {
  uint32_t values[MAX_ELEMENT_COUNT] = {0};

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    values[i] = source[i];
  }

  return heap_pointer_recursive_xor(values, element_count,
                                    values + element_count);
}

/*
 * Builds the hop_index-th permutation of 0 to element_count - 1 directly, in
 * lexicographic order. Writes the order into hop_order and returns 1, or
 * returns 0 if the inputs are out of range.
 */
uint32_t heap_permutation_unrank_channel_hop(uint32_t hop_index,
                                             uint32_t element_count,
                                             uint32_t *hop_order) {
  uint32_t remaining_channels[MAX_ELEMENT_COUNT] = {0};
  uint32_t factorial_value = 1u;

  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  for (uint32_t i = 2u; i <= element_count; ++i) {
    factorial_value *= i;
  }

  if (hop_index >= factorial_value) {
    return 0u;
  }

  for (uint32_t i = 0; i < element_count; ++i) {
    remaining_channels[i] = i;
  }

  uint32_t block_size = factorial_value / element_count;
  uint32_t index_left = hop_index;

  for (uint32_t position = 0; position < element_count; ++position) {
    uint32_t remaining_count = element_count - position;
    uint32_t chosen_slot = index_left / block_size;

    index_left %= block_size;
    hop_order[position] = remaining_channels[chosen_slot];

    for (uint32_t slot = chosen_slot; slot + 1u < remaining_count; ++slot) {
      remaining_channels[slot] = remaining_channels[slot + 1u];
    }

    if (remaining_count > 1u) {
      block_size /= remaining_count - 1u;
    }
  }

  return 1u;
}

/*
 * Runs every heap permutation variant on generated values and weights.
 * Returns an exit code derived from all the results.
 */

int main(int argc, char **argv) {
  uint32_t source[MAX_ELEMENT_COUNT];
  uint32_t weights[MAX_ELEMENT_COUNT];

  for (uint32_t i = 0; i < MAX_ELEMENT_COUNT; ++i) {
    source[i] = (i + (uint32_t)(unsigned)argc) % 13u + 1u;
    weights[i] = (i * 3u + (uint32_t)(unsigned)argc) % 11u + 1u;
  }

  uint32_t element_count = 5u + ((uint32_t)(unsigned)argc & 1u);
  uint32_t combined_result = 0;

  combined_result ^= heap_permutation_recursive(source, element_count);
  combined_result +=
      heap_permutation_recursive_branchless_index(source, element_count);
  combined_result ^= heap_permutation_iterative(source, element_count);
  combined_result +=
      heap_permutation_iterative_parity_fold(source, element_count);
  combined_result ^= heap_permutation_unrolled_base3(source, element_count);
  combined_result += heap_permutation_base2_fast(source, element_count);
  uint32_t permutation_limit = 25u + ((uint32_t)(unsigned)argc & 7u);

  combined_result ^= heap_permutation_first_limit_iterative(
      source, element_count, permutation_limit);
  combined_result +=
      heap_permutation_max_weighted_sum(source, weights, element_count);
  combined_result ^= heap_permutation_fixed_prefix(source, element_count, 1u);
  combined_result += heap_permutation_struct_state(source, element_count);
  combined_result ^= heap_permutation_derangement_count(element_count);
  combined_result += heap_permutation_pointer_swap(source, element_count);

  uint32_t hop_index = ((uint32_t)(unsigned)argc * 37u + 11u) % 120u;
  uint32_t hop_order[MAX_ELEMENT_COUNT] = {0};
  uint32_t hop_unrank_status =
      heap_permutation_unrank_channel_hop(hop_index, element_count, hop_order);
  uint32_t hop_order_hash = hash_permutation(hop_order, element_count);

  return (int)(((combined_result ^ hop_order_hash) + hop_unrank_status +
                (uint32_t)(unsigned char)argv[0][0]) &
               0x7fu);
}
