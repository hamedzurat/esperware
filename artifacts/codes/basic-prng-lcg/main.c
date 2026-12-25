// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u

/*
 * Advances the state with the linear congruential step, wrapping at 2^32.
 * Returns the next state.
 */
uint32_t lcg_step_with_power_of_two_modulus(uint32_t state) {
  return state * LCG_MULTIPLIER + LCG_INCREMENT;
}

/*
 * Advances the state with the Park-Miller multiplier modulo the prime 2^31 - 1.
 * Returns the next state.
 */
uint32_t lcg_step_with_prime_modulus(uint32_t state) {
  uint64_t product = (uint64_t)state * 48271ull;

  return (uint32_t)(product % 2147483647ull);
}

/*
 * Advances the state with Schrage's method, which avoids overflow in the
 * modular product. Returns the next state.
 */
uint32_t lcg_step_with_schrage_method(uint32_t state) {
  const uint32_t multiplier = 48271u;
  const uint32_t modulus = 2147483647u;
  const uint32_t quotient = 44488u;
  const uint32_t remainder = 3399u;
  uint32_t high_part = state / quotient;
  uint32_t low_part = state - high_part * quotient;
  int32_t candidate_state =
      (int32_t)(multiplier * low_part) - (int32_t)(remainder * high_part);

  return candidate_state > 0 ? (uint32_t)candidate_state
                             : (uint32_t)candidate_state + modulus;
}

/*
 * Advances the state with the Park-Miller multiplier and reduces it modulo 2^31
 * - 1 by folding. Returns the next state.
 */
uint32_t lcg_step_with_mersenne_fold(uint32_t state) {
  const uint32_t mersenne_modulus = 0x7fffffffu;
  uint64_t product = (uint64_t)state * 48271ull;
  uint32_t folded_sum =
      (uint32_t)(product & mersenne_modulus) + (uint32_t)(product >> 31u);

  if (folded_sum >= mersenne_modulus) {
    folded_sum -= mersenne_modulus;
  }

  return folded_sum;
}

/*
 * Advances the state by the given number of steps, one step at a time.
 * Returns the state after the steps.
 */
uint32_t lcg_jump_with_linear_steps(uint32_t state, uint32_t steps) {
  for (uint32_t step_index = 0; step_index < steps; ++step_index) {
    state = state * LCG_MULTIPLIER + LCG_INCREMENT;
  }

  return state;
}

/*
 * Advances the state by the given number of steps using exponentiation by
 * squaring. Returns the state after the steps.
 */
uint32_t lcg_jump_ahead_with_exponentiation(uint32_t state, uint32_t steps) {
  uint32_t accumulated_multiplier = 1u;
  uint32_t accumulated_increment = 0u;
  uint32_t current_multiplier = LCG_MULTIPLIER;
  uint32_t current_increment = LCG_INCREMENT;

  while (steps > 0u) {
    if ((steps & 0x1u) != 0u) {
      accumulated_multiplier *= current_multiplier;
      accumulated_increment =
          accumulated_increment * current_multiplier + current_increment;
    }

    current_increment = (current_multiplier + 1u) * current_increment;
    current_multiplier *= current_multiplier;
    steps >>= 1u;
  }

  return accumulated_multiplier * state + accumulated_increment;
}

/*
 * Advances the state and returns its upper 16 bits.
 * Returns the high 16 bits of the new state.
 */
uint32_t lcg_advance_and_get_high_bits(uint32_t *state) {
  *state = *state * LCG_MULTIPLIER + LCG_INCREMENT;

  return *state >> 16u;
}

/*
 * Advances the state and returns it reduced modulo the bound.
 * Returns a value in the range [0, bound).
 */
uint32_t lcg_advance_and_get_bounded_modulo(uint32_t *state, uint32_t bound) {
  *state = *state * LCG_MULTIPLIER + LCG_INCREMENT;

  return *state % bound;
}

/*
 * Advances the state and maps it into the bound with Lemire's multiplication
 * method. Returns a value in the range [0, bound).
 */
uint32_t lcg_advance_and_get_bounded_lemire(uint32_t *state, uint32_t bound) {
  *state = *state * LCG_MULTIPLIER + LCG_INCREMENT;

  uint64_t wide_product = (uint64_t)(*state) * (uint64_t)bound;

  return (uint32_t)(wide_product >> 32u);
}

/*
 * Fills the output with successive states, unrolling the loop four steps at a
 * time. Stores the final state back through state.
 */
void lcg_fill_with_four_way_unroll(uint32_t *state, uint32_t *output_values,
                                   size_t output_count) {
  uint32_t running_state = *state;
  size_t value_index = 0;

  for (; value_index + 4u <= output_count; value_index += 4u) {
    running_state = running_state * LCG_MULTIPLIER + LCG_INCREMENT;
    output_values[value_index] = running_state;

    running_state = running_state * LCG_MULTIPLIER + LCG_INCREMENT;
    output_values[value_index + 1u] = running_state;

    running_state = running_state * LCG_MULTIPLIER + LCG_INCREMENT;
    output_values[value_index + 2u] = running_state;

    running_state = running_state * LCG_MULTIPLIER + LCG_INCREMENT;
    output_values[value_index + 3u] = running_state;
  }

  for (; value_index < output_count; ++value_index) {
    running_state = running_state * LCG_MULTIPLIER + LCG_INCREMENT;
    output_values[value_index] = running_state;
  }

  *state = running_state;
}

/*
 * Counts how many times the lowest bit changes over the given number of steps.
 * Returns the number of bit changes.
 */
uint32_t lcg_count_lowbit_changes(uint32_t state, size_t steps) {
  uint32_t previous_bit = state & 0x1u;
  uint32_t bit_flip_count = 0u;

  for (size_t step_index = 0; step_index < steps; ++step_index) {
    state = lcg_step_with_power_of_two_modulus(state);

    uint32_t current_bit = state & 0x1u;

    bit_flip_count += current_bit ^ previous_bit;
    previous_bit = current_bit;
  }

  return bit_flip_count;
}

/*
 * Runs every generator on the same seed and folds the results into an exit
 * code. Returns the checksum masked to 7 bits.
 */
int main(int argc, char **argv) {
  uint32_t filled_values[32];
  uint32_t seed = ((uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0]) | 0x1u;
  uint32_t wraparound_next = lcg_step_with_power_of_two_modulus(seed);
  uint32_t prime_next = lcg_step_with_prime_modulus(seed);
  uint32_t schrage_next = lcg_step_with_schrage_method(seed);
  uint32_t mersenne_next = lcg_step_with_mersenne_fold(seed);

  uint32_t linear_jump_state = lcg_jump_with_linear_steps(seed, 25u);
  uint32_t exponentiation_jump_state =
      lcg_jump_ahead_with_exponentiation(seed, 25u);

  uint32_t generator_state = seed;
  uint32_t high_bits = lcg_advance_and_get_high_bits(&generator_state);
  uint32_t bounded_modulo_value =
      lcg_advance_and_get_bounded_modulo(&generator_state, 100u);
  uint32_t bounded_lemire_value =
      lcg_advance_and_get_bounded_lemire(&generator_state, 100u);

  lcg_fill_with_four_way_unroll(&generator_state, filled_values, 32u);

  uint32_t lowbit_change_count = lcg_count_lowbit_changes(seed, 32u);

  uint32_t checksum =
      wraparound_next ^ prime_next ^ schrage_next ^ mersenne_next ^
      linear_jump_state ^ exponentiation_jump_state ^ high_bits ^
      bounded_modulo_value ^ bounded_lemire_value ^ lowbit_change_count ^
      filled_values[31] ^ (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & 0x7fu);
}
