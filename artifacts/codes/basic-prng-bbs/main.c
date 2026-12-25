// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define BITS_PER_BYTE 8u
#define JUMP_TARGET_INDEX 12u
#define SEED_OFFSET 17u

/*
 * Multiplies two values modulo modulus using a 64-bit intermediate product.
 * Returns the product modulo modulus.
 */
uint32_t bbs_modular_multiply_u64(uint32_t left_value, uint32_t right_value,
                                  uint32_t modulus) {
  return (uint32_t)(((uint64_t)left_value * (uint64_t)right_value) %
                    (uint64_t)modulus);
}

/*
 * Raises base to the power exponent modulo modulus by repeated squaring.
 * Returns the result modulo modulus.
 */
uint32_t bbs_modular_power(uint32_t base, uint32_t exponent, uint32_t modulus) {
  uint32_t result = 1u % modulus;

  base %= modulus;

  while (exponent > 0u) {
    if ((exponent & 0x1u) != 0u) {
      result = bbs_modular_multiply_u64(result, base, modulus);
    }

    exponent >>= 1u;

    if (exponent > 0u) {
      base = bbs_modular_multiply_u64(base, base, modulus);
    }
  }

  return result;
}

/*
 * Advances the state by squaring it modulo modulus.
 * Returns the next state.
 */
uint32_t bbs_step_with_direct_squaring(uint32_t state, uint32_t modulus) {
  return bbs_modular_multiply_u64(state, state, modulus);
}

/*
 * Advances the state and returns its least significant bit.
 */
uint32_t bbs_step_with_least_significant_bit(uint32_t *state,
                                             uint32_t modulus) {
  *state = bbs_step_with_direct_squaring(*state, modulus);

  return *state & 0x1u;
}

/*
 * Advances the state and returns the parity of all of its bits.
 */
uint32_t bbs_step_with_all_bit_parity(uint32_t *state, uint32_t modulus) {
  uint32_t folded_state;

  *state = bbs_step_with_direct_squaring(*state, modulus);
  folded_state = *state;

  folded_state ^= folded_state >> 16u;
  folded_state ^= folded_state >> 8u;
  folded_state ^= folded_state >> 4u;
  folded_state ^= folded_state >> 2u;
  folded_state ^= folded_state >> 1u;

  return folded_state & 0x1u;
}

/*
 * Advances the state eight times and packs the least significant bits into a
 * byte. Returns the packed byte.
 */
uint8_t bbs_generate_byte_from_least_significant_bits(uint32_t *state,
                                                      uint32_t modulus) {
  uint8_t output_byte = 0u;

  for (uint32_t bit_index = 0u; bit_index < BITS_PER_BYTE; ++bit_index) {
    output_byte =
        (uint8_t)((output_byte << 1u) |
                  (uint8_t)bbs_step_with_least_significant_bit(state, modulus));
  }

  return output_byte;
}

/*
 * Advances the state eight times and packs the parity bits into a byte.
 * Returns the packed byte.
 */
uint8_t bbs_generate_byte_from_parity_bits(uint32_t *state, uint32_t modulus) {
  uint8_t output_byte = 0u;

  for (uint32_t bit_index = 0u; bit_index < BITS_PER_BYTE; ++bit_index) {
    output_byte =
        (uint8_t)((output_byte << 1u) |
                  (uint8_t)bbs_step_with_all_bit_parity(state, modulus));
  }

  return output_byte;
}

/*
 * Computes the state at target_index directly from the initial state.
 * Returns the state at that index.
 */
uint32_t bbs_jump_to_index(uint32_t initial_state, uint32_t target_index,
                           uint32_t first_prime, uint32_t second_prime) {
  uint32_t modulus = first_prime * second_prime;
  uint32_t exponent_modulus = (first_prime - 1u) * (second_prime - 1u) / 2u;
  uint32_t index_exponent =
      bbs_modular_power(2u, target_index, exponent_modulus);

  return bbs_modular_power(initial_state, index_exponent, modulus);
}

/*
 * Advances the state by squaring it and reducing with Barrett reduction.
 * Returns the next state.
 */
uint32_t bbs_step_with_barrett_reduction(uint32_t state, uint32_t modulus,
                                         uint32_t barrett_multiplier) {
  uint64_t squared_state = (uint64_t)state * (uint64_t)state;
  uint64_t quotient_estimate =
      (squared_state * (uint64_t)barrett_multiplier) >> 32u;
  uint64_t remainder = squared_state - quotient_estimate * (uint64_t)modulus;

  while (remainder >= (uint64_t)modulus) {
    remainder -= (uint64_t)modulus;
  }

  return (uint32_t)remainder;
}

/*
 * Computes the greatest common divisor of two values using Euclid's algorithm.
 * Returns the greatest common divisor.
 */
uint32_t bbs_greatest_common_divisor_u32(uint32_t first_value,
                                         uint32_t second_value) {
  while (second_value != 0u) {
    uint32_t next_remainder = first_value % second_value;

    first_value = second_value;
    second_value = next_remainder;
  }

  return first_value;
}

/*
 * Checks whether a number is a Blum prime, meaning a prime congruent to 3
 * modulo 4. Returns 1 if it is a Blum prime, otherwise 0.
 */
uint32_t bbs_is_blum_prime(uint32_t candidate) {
  if (candidate < 3u || (candidate & 0x3u) != 0x3u) {
    return 0u;
  }

  for (uint32_t divisor = 3u; divisor * divisor <= candidate; divisor += 2u) {
    if (candidate % divisor == 0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Runs every generator on the same seed and folds the results into an exit
 * code. Returns the checksum masked to 7 bits.
 */
int main(int argc, char **argv) {
  const uint32_t first_prime = 383u;
  const uint32_t second_prime = 503u;
  const uint32_t modulus = first_prime * second_prime;
  const uint32_t barrett_multiplier =
      (uint32_t)(4294967296ull / (uint64_t)modulus);
  uint32_t seed =
      ((uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0]) + SEED_OFFSET;

  while (bbs_greatest_common_divisor_u32(seed, modulus) != 1u) {
    seed++;
  }

  uint32_t initial_state = bbs_step_with_direct_squaring(seed, modulus);
  uint32_t least_significant_state = initial_state;
  uint32_t parity_state = initial_state;

  uint8_t least_significant_byte =
      bbs_generate_byte_from_least_significant_bits(&least_significant_state,
                                                    modulus);
  uint8_t parity_byte =
      bbs_generate_byte_from_parity_bits(&parity_state, modulus);

  uint32_t jump_state = bbs_jump_to_index(initial_state, JUMP_TARGET_INDEX,
                                          first_prime, second_prime);
  uint32_t barrett_state = bbs_step_with_barrett_reduction(
      initial_state, modulus, barrett_multiplier);

  uint32_t both_blum_primes =
      bbs_is_blum_prime(first_prime) & bbs_is_blum_prime(second_prime);

  uint32_t checksum = initial_state ^ least_significant_state ^ parity_state ^
                      (uint32_t)least_significant_byte ^ (uint32_t)parity_byte ^
                      jump_state ^ barrett_state ^ both_blum_primes ^
                      (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & 0x7fu);
}
