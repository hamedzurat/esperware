// @esw loop signed char bits
#include <stddef.h>
#include <stdint.h>

#define MAX_BINARY_SEARCH_ROOT 65535u
#define LOW_16_BIT_MASK 0xffffu
#define HASH_MULTIPLIER 2654435761u
#define WIDE_XOR_MASK 0x5a5a5a5au
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the integer square root of radicand by adding consecutive odd
 * numbers. Returns the largest root such that root * root is at most radicand.
 */
uint32_t compute_integer_square_root_u32_by_linear_odd_sum(uint32_t radicand) {
  uint32_t root = 0u;
  uint32_t odd_addend = 1u;
  uint32_t remainder = radicand;

  while (remainder >= odd_addend) {
    remainder -= odd_addend;
    odd_addend += 2u;
    ++root;
  }

  return root;
}

/*
 * Returns the integer square root of radicand by binary search over the root.
 * Returns the largest root such that root * root is at most radicand.
 */
uint32_t compute_integer_square_root_u32_by_binary_search(uint32_t radicand) {
  uint32_t low_bound = 0u;
  uint32_t high_bound = MAX_BINARY_SEARCH_ROOT;
  uint32_t answer = 0u;

  while (low_bound <= high_bound) {
    uint32_t middle = low_bound + ((high_bound - low_bound) >> 1u);
    uint32_t squared_middle = middle * middle;

    if (squared_middle <= radicand) {
      answer = middle;
      low_bound = middle + 1u;
    } else {
      if (middle == 0u) {
        break;
      }

      high_bound = middle - 1u;
    }
  }

  return answer;
}

/*
 * Returns the integer square root of radicand by binary search, testing with
 * division. Returns the largest root such that root * root is at most radicand.
 */
uint32_t compute_integer_square_root_u32_by_binary_division(uint32_t radicand) {
  if (radicand < 2u) {
    return radicand;
  }

  uint32_t low_bound = 1u;
  uint32_t high_bound = radicand >> 1u;
  uint32_t answer = 1u;

  while (low_bound <= high_bound) {
    uint32_t middle = low_bound + ((high_bound - low_bound) >> 1u);

    if (middle <= radicand / middle) {
      answer = middle;
      low_bound = middle + 1u;
    } else {
      high_bound = middle - 1u;
    }
  }

  return answer;
}

/*
 * Returns the integer square root of radicand by Newton iteration from radicand
 * / 2. Returns the largest root such that root * root is at most radicand.
 */
uint32_t
compute_integer_square_root_u32_by_newton_iteration(uint32_t radicand) {
  if (radicand < 2u) {
    return radicand;
  }

  uint32_t estimate = radicand >> 1u;

  while (1) {
    uint32_t next_estimate = (estimate + radicand / estimate) >> 1u;

    if (next_estimate >= estimate) {
      return estimate;
    }

    estimate = next_estimate;
  }
}

/*
 * Returns the integer square root of radicand by Newton iteration from a
 * power-of-two seed. Returns the largest root such that root * root is at most
 * radicand.
 */
uint32_t compute_integer_square_root_u32_by_newton_with_power_of_two_seed(
    uint32_t radicand) {
  if (radicand < 2u) {
    return radicand;
  }

  unsigned bit_count = 0u;
  uint32_t shifted_value = radicand;

  while (shifted_value != 0u) {
    shifted_value >>= 1u;
    ++bit_count;
  }

  uint32_t estimate = 1u << ((bit_count + 1u) >> 1u);

  while (1) {
    uint32_t next_estimate = (estimate + radicand / estimate) >> 1u;

    if (next_estimate >= estimate) {
      return estimate;
    }

    estimate = next_estimate;
  }
}

/*
 * Returns the integer square root of radicand one bit pair at a time, from the
 * top down. Returns the largest root such that root * root is at most radicand.
 */
uint32_t
compute_integer_square_root_u32_by_digit_recurrence(uint32_t radicand) {
  uint32_t result = 0u;
  uint32_t current_bit = 1u << 30u;

  while (current_bit > radicand) {
    current_bit >>= 2u;
  }

  while (current_bit != 0u) {
    if (radicand >= result + current_bit) {
      radicand -= result + current_bit;
      result = (result >> 1u) + current_bit;
    } else {
      result >>= 1u;
    }

    current_bit >>= 2u;
  }

  return result;
}

/*
 * Returns the integer square root of radicand one bit pair at a time, selecting
 * each step with a mask. Returns the largest root such that root * root is at
 * most radicand.
 */
uint32_t compute_integer_square_root_u32_by_branchless_digit_recurrence(
    uint32_t radicand) {
  uint32_t result = 0u;
  uint32_t current_bit = 1u << 30u;

  for (unsigned i = 0u; i < 16u; ++i) {
    uint32_t trial_value = result + current_bit;
    uint32_t take_bit = radicand >= trial_value ? 1u : 0u;
    uint32_t take_mask = 0u - take_bit;

    radicand -= trial_value & take_mask;
    result = (result >> 1u) + (current_bit & take_mask);
    current_bit >>= 2u;
  }

  return result;
}

/*
 * Returns the integer square root of radicand by non-restoring division of the
 * remainder. Returns the largest root such that root * root is at most
 * radicand.
 */
uint32_t
compute_integer_square_root_u32_by_nonrestoring_method(uint32_t radicand) {
  uint32_t remainder = 0u;
  uint32_t root = 0u;

  for (int i = 15; i >= 0; --i) {
    uint32_t digit_pair = (radicand >> (unsigned)(i * 2)) & 3u;
    uint32_t is_remainder_negative = remainder >> 31u;

    remainder = (remainder << 2u) | digit_pair;

    uint32_t trial_value =
        is_remainder_negative ? ((root << 2u) | 3u) : ((root << 2u) | 1u);

    remainder = is_remainder_negative ? (remainder + trial_value)
                                      : (remainder - trial_value);
    root = (root << 1u) | ((remainder >> 31u) ^ 1u);
  }

  return root;
}

/*
 * Returns the integer square root of radicand by the digit recurrence, four
 * steps per loop iteration. Returns the largest root such that root * root is
 * at most radicand.
 */
uint32_t compute_integer_square_root_u32_by_unrolled_digit_recurrence(
    uint32_t radicand) {
  uint32_t result = 0u;
  uint32_t current_bit = 1u << 30u;

  for (unsigned i = 0u; i < 4u; ++i) {
    uint32_t trial_0 = result + current_bit;
    uint32_t mask_0 = 0u - (uint32_t)(radicand >= trial_0);

    radicand -= trial_0 & mask_0;
    result = (result >> 1u) + (current_bit & mask_0);
    current_bit >>= 2u;

    uint32_t trial_1 = result + current_bit;
    uint32_t mask_1 = 0u - (uint32_t)(radicand >= trial_1);

    radicand -= trial_1 & mask_1;
    result = (result >> 1u) + (current_bit & mask_1);
    current_bit >>= 2u;

    uint32_t trial_2 = result + current_bit;
    uint32_t mask_2 = 0u - (uint32_t)(radicand >= trial_2);

    radicand -= trial_2 & mask_2;
    result = (result >> 1u) + (current_bit & mask_2);
    current_bit >>= 2u;

    uint32_t trial_3 = result + current_bit;
    uint32_t mask_3 = 0u - (uint32_t)(radicand >= trial_3);

    radicand -= trial_3 & mask_3;
    result = (result >> 1u) + (current_bit & mask_3);
    current_bit >>= 2u;
  }

  return result;
}

/*
 * Returns the integer square root of radicand, rounded up to the next whole
 * number when inexact. Returns the smallest root such that root * root is at
 * least radicand.
 */
uint32_t compute_integer_square_root_u32_rounded_up(uint32_t radicand) {
  uint32_t floor_root =
      compute_integer_square_root_u32_by_branchless_digit_recurrence(radicand);

  return (floor_root * floor_root < radicand) ? (floor_root + 1u) : floor_root;
}

/*
 * Returns the integer square root of radicand by the digit recurrence on 64-bit
 * values. Returns the largest root such that root * root is at most radicand.
 */
uint64_t
compute_integer_square_root_u64_by_digit_recurrence(uint64_t radicand) {
  uint64_t result = 0u;
  uint64_t current_bit = 1ull << 62u;

  while (current_bit > radicand) {
    current_bit >>= 2u;
  }

  while (current_bit != 0u) {
    if (radicand >= result + current_bit) {
      radicand -= result + current_bit;
      result = (result >> 1u) + current_bit;
    } else {
      result >>= 1u;
    }

    current_bit >>= 2u;
  }

  return result;
}

/*
 * Returns the integer square root of radicand by Newton iteration on 64-bit
 * values. Returns the largest root such that root * root is at most radicand.
 */
uint64_t
compute_integer_square_root_u64_by_newton_iteration(uint64_t radicand) {
  if (radicand < 2u) {
    return radicand;
  }

  unsigned bit_count = 0u;
  uint64_t shifted_value = radicand;

  while (shifted_value != 0u) {
    shifted_value >>= 1u;
    ++bit_count;
  }

  uint64_t estimate = 1ull << ((bit_count + 1u) >> 1u);

  while (1) {
    uint64_t next_estimate = (estimate + radicand / estimate) >> 1u;

    if (next_estimate >= estimate) {
      return estimate;
    }

    estimate = next_estimate;
  }
}

/*
 * Runs each integer square root routine on a generated radicand.
 * Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t radicand = (base * HASH_MULTIPLIER) ^ (base << 9u);
  uint32_t low_16_bits = radicand & LOW_16_BIT_MASK;
  uint64_t wide_radicand =
      ((uint64_t)radicand << 21u) | (uint64_t)(radicand ^ WIDE_XOR_MASK);
  uint32_t mixed_value =
      compute_integer_square_root_u32_by_linear_odd_sum(low_16_bits) ^
      compute_integer_square_root_u32_by_binary_search(radicand) ^
      compute_integer_square_root_u32_by_binary_division(radicand) ^
      compute_integer_square_root_u32_by_newton_iteration(radicand) ^
      compute_integer_square_root_u32_by_newton_with_power_of_two_seed(
          radicand) ^
      compute_integer_square_root_u32_by_digit_recurrence(radicand) ^
      compute_integer_square_root_u32_by_branchless_digit_recurrence(radicand) ^
      compute_integer_square_root_u32_by_nonrestoring_method(radicand) ^
      compute_integer_square_root_u32_by_unrolled_digit_recurrence(radicand) ^
      compute_integer_square_root_u32_rounded_up(radicand) ^
      (uint32_t)(compute_integer_square_root_u64_by_digit_recurrence(
                     wide_radicand) ^
                 compute_integer_square_root_u64_by_newton_iteration(
                     wide_radicand));

  return (int)(mixed_value & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
