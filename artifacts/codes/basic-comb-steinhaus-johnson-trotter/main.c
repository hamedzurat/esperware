// @esw loop signed struct array
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_ELEMENT_COUNT 8u
#define BASE_ELEMENT_COUNT 5u
#define BASE_STEP_LIMIT 20u
#define HASH_MULTIPLIER 19u
#define SWAP_HASH_MULTIPLIER 13u
#define STEP_HASH_MULTIPLIER 31u
#define RANK_MULTIPLIER 17u
#define RANK_OFFSET 5u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t permutation[MAX_ELEMENT_COUNT];
  int32_t direction[MAX_ELEMENT_COUNT];
  uint32_t element_count;
} SteinhausJohnsonTrotterState;

/*
 * Hashes the permutation values with a polynomial rolling hash.
 * Returns the hash value.
 */
static uint32_t hash_permutation(const uint32_t *permutation,
                                 uint32_t element_count) {
  uint32_t hash_value = 0u;

  for (uint32_t i = 0; i < element_count; ++i) {
    hash_value = hash_value * HASH_MULTIPLIER + permutation[i];
  }

  return hash_value;
}

static void swap_uint32(uint32_t *first, uint32_t *second) {
  uint32_t swapped_value = *first;

  *first = *second;
  *second = swapped_value;
}

static void swap_int32(int32_t *first, int32_t *second) {
  int32_t swapped_value = *first;

  *first = *second;
  *second = swapped_value;
}

/*
 * Generates the permutations by scanning for the largest mobile element on
 * every step. Returns the XOR of the hashes of every permutation visited.
 */
uint32_t steinhaus_johnson_trotter_scan_largest_mobile(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t permutation[MAX_ELEMENT_COUNT];
  int32_t direction[MAX_ELEMENT_COUNT];

  for (uint32_t i = 0; i < element_count; ++i) {
    permutation[i] = i + 1u;
    direction[i] = -1;
  }

  uint32_t combined_hash = hash_permutation(permutation, element_count);

  while (true) {
    uint32_t best_value = 0u;
    uint32_t best_index = element_count;

    for (uint32_t i = 0; i < element_count; ++i) {
      bool is_left_mobile =
          direction[i] < 0 && i > 0u && permutation[i] > permutation[i - 1u];
      bool is_right_mobile = direction[i] > 0 && i + 1u < element_count &&
                             permutation[i] > permutation[i + 1u];

      if ((is_left_mobile || is_right_mobile) && permutation[i] > best_value) {
        best_value = permutation[i];
        best_index = i;
      }
    }

    if (best_index == element_count) {
      break;
    }

    uint32_t neighbor_index =
        direction[best_index] < 0 ? best_index - 1u : best_index + 1u;

    swap_uint32(&permutation[best_index], &permutation[neighbor_index]);
    swap_int32(&direction[best_index], &direction[neighbor_index]);

    for (uint32_t i = 0; i < element_count; ++i) {
      if (permutation[i] > best_value) {
        direction[i] = -direction[i];
      }
    }

    combined_hash ^= hash_permutation(permutation, element_count);
  }

  return combined_hash;
}

/*
 * Generates the permutations by picking the mobile element with branch-free
 * selection. Returns the sum of the hashes of every permutation visited.
 */
uint32_t steinhaus_johnson_trotter_branchless_mobile(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t permutation[MAX_ELEMENT_COUNT];
  uint32_t direction[MAX_ELEMENT_COUNT];

  for (uint32_t i = 0; i < element_count; ++i) {
    permutation[i] = i + 1u;
    direction[i] = 0u;
  }

  uint32_t combined_hash = hash_permutation(permutation, element_count);

  while (true) {
    uint32_t best_value = 0u;
    uint32_t best_index = element_count;

    for (uint32_t i = 0; i < element_count; ++i) {
      uint32_t left_index = i - (uint32_t)(i > 0u);
      uint32_t right_index = i + (uint32_t)(i + 1u < element_count);
      uint32_t can_left = (uint32_t)(direction[i] == 0u && i > 0u &&
                                     permutation[i] > permutation[left_index]);
      uint32_t can_right =
          (uint32_t)(direction[i] == 1u && i + 1u < element_count &&
                     permutation[i] > permutation[right_index]);
      uint32_t is_candidate =
          (can_left | can_right) & (uint32_t)(permutation[i] > best_value);
      uint32_t candidate_mask = 0u - is_candidate;

      best_value =
          (permutation[i] & candidate_mask) | (best_value & ~candidate_mask);
      best_index = (i & candidate_mask) | (best_index & ~candidate_mask);
    }

    if (best_index == element_count) {
      break;
    }

    uint32_t neighbor_index =
        direction[best_index] == 0u ? best_index - 1u : best_index + 1u;

    swap_uint32(&permutation[best_index], &permutation[neighbor_index]);
    swap_uint32(&direction[best_index], &direction[neighbor_index]);

    for (uint32_t i = 0; i < element_count; ++i) {
      direction[i] ^= (uint32_t)(permutation[i] > best_value);
    }

    combined_hash += hash_permutation(permutation, element_count);
  }

  return combined_hash;
}

/*
 * Generates the permutations with a value-to-position table instead of scanning
 * for the mobile element. Returns the XOR of the hashes of every permutation
 * visited.
 */
uint32_t
steinhaus_johnson_trotter_inverse_position_table(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t permutation[MAX_ELEMENT_COUNT];
  uint32_t position[MAX_ELEMENT_COUNT + 1u];
  int32_t direction[MAX_ELEMENT_COUNT + 1u];

  for (uint32_t i = 0; i < element_count; ++i) {
    uint32_t value = i + 1u;

    permutation[i] = value;
    position[value] = i;
    direction[value] = -1;
  }

  uint32_t combined_hash = hash_permutation(permutation, element_count);

  while (true) {
    uint32_t value = element_count;
    bool has_moved = false;

    while (value >= 1u) {
      uint32_t index = position[value];

      if ((direction[value] < 0 && index > 0u &&
           permutation[index - 1u] < value) ||
          (direction[value] > 0 && index + 1u < element_count &&
           permutation[index + 1u] < value)) {
        uint32_t neighbor_index =
            direction[value] < 0 ? index - 1u : index + 1u;
        uint32_t other_value = permutation[neighbor_index];

        permutation[index] = other_value;
        permutation[neighbor_index] = value;
        position[value] = neighbor_index;
        position[other_value] = index;

        for (uint32_t j = value + 1u; j <= element_count; ++j) {
          direction[j] = -direction[j];
        }

        has_moved = true;
        break;
      }

      --value;
    }

    if (!has_moved) {
      break;
    }

    combined_hash ^= hash_permutation(permutation, element_count);
  }

  return combined_hash;
}

/*
 * Generates the permutations with each direction bit packed into its value.
 * Returns the sum of the hashes of the packed values visited.
 */
uint32_t steinhaus_johnson_trotter_packed_direction(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t packed_entries[MAX_ELEMENT_COUNT];

  for (uint32_t i = 0; i < element_count; ++i) {
    packed_entries[i] = (i + 1u) << 1u;
  }

  uint32_t combined_hash = 0;

  while (true) {
    uint32_t best_value = 0u;
    uint32_t best_index = element_count;

    for (uint32_t i = 0; i < element_count; ++i) {
      uint32_t value = packed_entries[i] >> 1u;
      uint32_t moves_right = packed_entries[i] & 1u;
      bool is_left_mobile =
          !moves_right && i > 0u && value > (packed_entries[i - 1u] >> 1u);
      bool is_right_mobile = moves_right && i + 1u < element_count &&
                             value > (packed_entries[i + 1u] >> 1u);

      if ((is_left_mobile || is_right_mobile) && value > best_value) {
        best_value = value;
        best_index = i;
      }
    }

    if (best_index == element_count) {
      break;
    }

    uint32_t neighbor_index =
        (packed_entries[best_index] & 1u) ? best_index + 1u : best_index - 1u;

    swap_uint32(&packed_entries[best_index], &packed_entries[neighbor_index]);

    for (uint32_t i = 0; i < element_count; ++i) {
      if ((packed_entries[i] >> 1u) > best_value) {
        packed_entries[i] ^= 1u;
      }
    }

    uint32_t entry_hash = 0;

    for (uint32_t i = 0; i < element_count; ++i) {
      entry_hash = entry_hash * HASH_MULTIPLIER + (packed_entries[i] >> 1u);
    }

    combined_hash += entry_hash;
  }

  return combined_hash;
}

/*
 * Generates the permutations, resetting a direction to zero when the element
 * reaches an end. Returns the XOR of the hashes of every permutation visited.
 */
uint32_t steinhaus_johnson_trotter_even_odd_step(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t permutation[MAX_ELEMENT_COUNT];
  int32_t direction[MAX_ELEMENT_COUNT];

  for (uint32_t i = 0; i < element_count; ++i) {
    permutation[i] = i + 1u;
    direction[i] = (i == 0u) ? 0 : -1;
  }

  uint32_t combined_hash = hash_permutation(permutation, element_count);

  while (true) {
    uint32_t best_value = 0u;
    uint32_t best_index = element_count;

    for (uint32_t i = 0; i < element_count; ++i) {
      if (direction[i] != 0 && permutation[i] > best_value) {
        best_value = permutation[i];
        best_index = i;
      }
    }

    if (best_index == element_count) {
      break;
    }

    int32_t moving_direction = direction[best_index];
    uint32_t neighbor_index =
        moving_direction < 0 ? best_index - 1u : best_index + 1u;

    swap_uint32(&permutation[best_index], &permutation[neighbor_index]);
    swap_int32(&direction[best_index], &direction[neighbor_index]);

    if (neighbor_index == 0u || neighbor_index + 1u == element_count ||
        permutation[moving_direction < 0 ? neighbor_index - 1u
                                         : neighbor_index + 1u] > best_value) {
      direction[neighbor_index] = 0;
    }

    for (uint32_t i = 0; i < element_count; ++i) {
      if (permutation[i] > best_value) {
        direction[i] = (i < neighbor_index) ? 1 : -1;
      }
    }

    combined_hash ^= hash_permutation(permutation, element_count);
  }

  return combined_hash;
}

/*
 * Advances the state by one Steinhaus-Johnson-Trotter move.
 * Returns 1 if a move was made, or 0 if no element can move.
 */
static uint32_t
steinhaus_johnson_trotter_step(SteinhausJohnsonTrotterState *state) {
  uint32_t element_count = state->element_count;
  uint32_t best_value = 0u;
  uint32_t best_index = element_count;

  for (uint32_t i = 0; i < element_count; ++i) {
    uint32_t value = state->permutation[i];
    bool is_left_mobile =
        state->direction[i] < 0 && i > 0u && value > state->permutation[i - 1u];
    bool is_right_mobile = state->direction[i] > 0 && i + 1u < element_count &&
                           value > state->permutation[i + 1u];

    if ((is_left_mobile || is_right_mobile) && value > best_value) {
      best_value = value;
      best_index = i;
    }
  }

  if (best_index == element_count) {
    return 0u;
  }

  uint32_t neighbor_index =
      state->direction[best_index] < 0 ? best_index - 1u : best_index + 1u;

  swap_uint32(&state->permutation[best_index],
              &state->permutation[neighbor_index]);
  swap_int32(&state->direction[best_index], &state->direction[neighbor_index]);

  for (uint32_t i = 0; i < element_count; ++i) {
    if (state->permutation[i] > best_value) {
      state->direction[i] = -state->direction[i];
    }
  }

  return 1u;
}

/*
 * Generates the permutations by advancing a state struct one step per call.
 * Returns the sum of the hashes of every permutation visited.
 */
uint32_t steinhaus_johnson_trotter_stepper_struct(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  SteinhausJohnsonTrotterState state = {{0}, {0}, element_count};

  for (uint32_t i = 0; i < element_count; ++i) {
    state.permutation[i] = i + 1u;
    state.direction[i] = -1;
  }

  uint32_t combined_hash = hash_permutation(state.permutation, element_count);

  while (steinhaus_johnson_trotter_step(&state)) {
    combined_hash += hash_permutation(state.permutation, element_count);
  }

  return combined_hash;
}

/*
 * Generates the permutations and folds the left index of every swap into a
 * hash. Returns the swap hash.
 */
uint32_t steinhaus_johnson_trotter_track_swap_position(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t permutation[MAX_ELEMENT_COUNT];
  int32_t direction[MAX_ELEMENT_COUNT];

  for (uint32_t i = 0; i < element_count; ++i) {
    permutation[i] = i + 1u;
    direction[i] = -1;
  }

  uint32_t combined_hash = 0;

  while (true) {
    uint32_t best_value = 0u;
    uint32_t best_index = element_count;

    for (uint32_t i = 0; i < element_count; ++i) {
      bool is_left_mobile =
          direction[i] < 0 && i > 0u && permutation[i] > permutation[i - 1u];
      bool is_right_mobile = direction[i] > 0 && i + 1u < element_count &&
                             permutation[i] > permutation[i + 1u];

      if ((is_left_mobile || is_right_mobile) && permutation[i] > best_value) {
        best_value = permutation[i];
        best_index = i;
      }
    }

    if (best_index == element_count) {
      break;
    }

    uint32_t neighbor_index =
        direction[best_index] < 0 ? best_index - 1u : best_index + 1u;
    uint32_t left_index =
        best_index < neighbor_index ? best_index : neighbor_index;

    combined_hash = combined_hash * SWAP_HASH_MULTIPLIER + left_index + 1u;

    swap_uint32(&permutation[best_index], &permutation[neighbor_index]);
    swap_int32(&direction[best_index], &direction[neighbor_index]);

    for (uint32_t i = 0; i < element_count; ++i) {
      if (permutation[i] > best_value) {
        direction[i] = -direction[i];
      }
    }
  }

  return combined_hash;
}

/*
 * Generates the permutations, adding or subtracting each hash depending on the
 * parity of the step. Returns the signed combination of the hashes.
 */
uint32_t steinhaus_johnson_trotter_alternating_sign(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  SteinhausJohnsonTrotterState state = {{0}, {0}, element_count};

  for (uint32_t i = 0; i < element_count; ++i) {
    state.permutation[i] = i + 1u;
    state.direction[i] = -1;
  }

  uint32_t sign_bit = 0u;
  uint32_t combined_hash = hash_permutation(state.permutation, element_count);

  while (steinhaus_johnson_trotter_step(&state)) {
    sign_bit ^= 1u;

    uint32_t permutation_hash =
        hash_permutation(state.permutation, element_count);

    combined_hash = sign_bit ? combined_hash - permutation_hash
                             : combined_hash + permutation_hash;
  }

  return combined_hash;
}

/*
 * Generates at most step_limit permutations and folds their hashes together.
 * Returns the combined hash, or 0 if the arguments are out of range.
 */
uint32_t steinhaus_johnson_trotter_hash_limited_steps(uint32_t element_count,
                                                      uint32_t step_limit) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT ||
      step_limit == 0u) {
    return 0u;
  }

  SteinhausJohnsonTrotterState state = {{0}, {0}, element_count};

  for (uint32_t i = 0; i < element_count; ++i) {
    state.permutation[i] = i + 1u;
    state.direction[i] = -1;
  }

  uint32_t combined_hash = hash_permutation(state.permutation, element_count);

  for (uint32_t step = 1u; step < step_limit; ++step) {
    if (!steinhaus_johnson_trotter_step(&state)) {
      break;
    }

    combined_hash = combined_hash * STEP_HASH_MULTIPLIER +
                    hash_permutation(state.permutation, element_count);
  }

  return combined_hash;
}

/*
 * Generates the permutations and counts how many of them have at least one
 * fixed point. Returns that count.
 */
uint32_t steinhaus_johnson_trotter_count_permutations_with_fixed_point(
    uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  SteinhausJohnsonTrotterState state = {{0}, {0}, element_count};

  for (uint32_t i = 0; i < element_count; ++i) {
    state.permutation[i] = i + 1u;
    state.direction[i] = -1;
  }

  uint32_t fixed_point_count = 0;

  while (true) {
    uint32_t has_fixed_point = 0u;

    for (uint32_t i = 0; i < element_count; ++i) {
      if (state.permutation[i] == i + 1u) {
        has_fixed_point = 1u;
        break;
      }
    }

    fixed_point_count += has_fixed_point;

    if (!steinhaus_johnson_trotter_step(&state)) {
      break;
    }
  }

  return fixed_point_count;
}

/*
 * Inserts value_to_insert into every slot of the previous permutation,
 * recursing until all values are placed. Returns the XOR of the hashes of the
 * completed permutations.
 */
static uint32_t steinhaus_johnson_trotter_recursive_insert_hash(
    const uint32_t *previous_permutation, uint32_t value_to_insert,
    uint32_t element_count, uint32_t *direction) {
  if (value_to_insert > element_count) {
    return hash_permutation(previous_permutation, element_count);
  }

  if (value_to_insert > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t combined_hash = 0;
  uint32_t existing_count = value_to_insert - 1u;
  uint32_t next_permutation[MAX_ELEMENT_COUNT] = {0};

  for (uint32_t slot = 0; slot < value_to_insert; ++slot) {
    uint32_t insert_index =
        direction[value_to_insert] ? slot : existing_count - slot;

    for (uint32_t i = 0; i < insert_index; ++i) {
      next_permutation[i] = previous_permutation[i];
    }

    next_permutation[insert_index] = value_to_insert;

    for (uint32_t i = insert_index; i < existing_count; ++i) {
      next_permutation[i + 1u] = previous_permutation[i];
    }

    uint32_t next_hash = steinhaus_johnson_trotter_recursive_insert_hash(
        next_permutation, value_to_insert + 1u, element_count, direction);

    combined_hash ^= next_hash;
  }

  direction[value_to_insert] ^= 1u;
  return combined_hash;
}

/*
 * Generates the permutations by recursively inserting each value into the
 * previous permutation. Returns the XOR of the hashes of every permutation
 * generated.
 */
uint32_t steinhaus_johnson_trotter_recursive_embed(uint32_t element_count) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t initial_permutation[MAX_ELEMENT_COUNT] = {1u, 0};
  uint32_t direction[MAX_ELEMENT_COUNT + 1u] = {0};

  return steinhaus_johnson_trotter_recursive_insert_hash(
      initial_permutation, 2u, element_count, direction);
}

/*
 * Builds the permutation at the given rank using its factoradic digits.
 * Returns the hash of that permutation.
 */
uint32_t steinhaus_johnson_trotter_unrank_factoradic(uint32_t element_count,
                                                     uint32_t rank) {
  if (element_count == 0u || element_count > MAX_ELEMENT_COUNT) {
    return 0u;
  }

  uint32_t permutation[MAX_ELEMENT_COUNT] = {0};
  uint32_t factorial[MAX_ELEMENT_COUNT + 1u];

  factorial[0] = 1u;

  for (uint32_t i = 1u; i <= element_count; ++i) {
    factorial[i] = factorial[i - 1u] * i;
  }

  uint32_t remaining_rank = rank % factorial[element_count];
  uint32_t digits[MAX_ELEMENT_COUNT + 1u] = {0};

  for (uint32_t i = element_count; i >= 1u; --i) {
    uint32_t quotient = remaining_rank / i;
    uint32_t remainder = remaining_rank % i;

    digits[i] = (quotient & 1u) ? remainder : (i - 1u - remainder);
    remaining_rank = quotient;
  }

  for (uint32_t value = element_count; value >= 1u; --value) {
    uint32_t empty_slot_count = 0;

    for (uint32_t i = 0; i < element_count; ++i) {
      if (permutation[i] == 0u) {
        if (empty_slot_count == digits[value]) {
          permutation[i] = value;
          break;
        }

        ++empty_slot_count;
      }
    }
  }

  return hash_permutation(permutation, element_count);
}

/*
 * Runs every Steinhaus-Johnson-Trotter variant and folds the results into an
 * exit code. Returns a value from 0 to EXIT_CODE_MASK.
 */
int main(int argc, char **argv) {
  uint32_t argument_count = (uint32_t)(unsigned)argc;
  uint32_t element_count = BASE_ELEMENT_COUNT + (argument_count & 1u);
  uint32_t result_hash = 0;

  result_hash ^= steinhaus_johnson_trotter_scan_largest_mobile(element_count);
  result_hash += steinhaus_johnson_trotter_branchless_mobile(element_count);
  result_hash ^=
      steinhaus_johnson_trotter_inverse_position_table(element_count);
  result_hash += steinhaus_johnson_trotter_packed_direction(element_count);
  result_hash ^= steinhaus_johnson_trotter_even_odd_step(element_count);
  result_hash += steinhaus_johnson_trotter_stepper_struct(element_count);
  result_hash ^= steinhaus_johnson_trotter_track_swap_position(element_count);
  result_hash += steinhaus_johnson_trotter_alternating_sign(element_count);
  result_hash ^= steinhaus_johnson_trotter_hash_limited_steps(
      element_count, BASE_STEP_LIMIT + (argument_count & 7u));
  result_hash += steinhaus_johnson_trotter_count_permutations_with_fixed_point(
      element_count);
  result_hash ^= steinhaus_johnson_trotter_recursive_embed(element_count);
  result_hash += steinhaus_johnson_trotter_unrank_factoradic(
      element_count, argument_count * RANK_MULTIPLIER + RANK_OFFSET);

  return (int)((result_hash + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
