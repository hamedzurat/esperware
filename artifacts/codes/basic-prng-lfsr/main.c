// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

/*
 * Shifts the 16-bit Fibonacci LFSR right and inserts the tap feedback bit at
 * the top. Returns the next state.
 */
uint16_t lfsr_fibonacci_16_bit_taps(uint16_t state) {
  uint32_t widened_state = state;
  uint32_t feedback_bit = ((widened_state >> 0u) ^ (widened_state >> 2u) ^
                           (widened_state >> 3u) ^ (widened_state >> 5u)) &
                          0x1u;

  return (uint16_t)((widened_state >> 1u) | (feedback_bit << 15u));
}

/*
 * Shifts the 16-bit Fibonacci LFSR left and inserts the tap feedback bit at the
 * bottom. Returns the next state.
 */
uint16_t lfsr_fibonacci_16_bit_shift_in(uint16_t state) {
  uint16_t feedback_bit = (uint16_t)(((state >> 15u) ^ (state >> 13u) ^
                                      (state >> 12u) ^ (state >> 10u)) &
                                     0x1u);

  return (uint16_t)((uint16_t)(state << 1u) | feedback_bit);
}

/*
 * Advances the 16-bit Galois LFSR, using a branch to apply the polynomial.
 * Returns the next state.
 */
uint16_t lfsr_galois_16_bit_with_branch(uint16_t state, uint16_t polynomial) {
  uint16_t least_significant_bit = state & 0x1u;

  state >>= 1u;

  if (least_significant_bit != 0u) {
    state ^= polynomial;
  }

  return state;
}

/*
 * Advances the 16-bit Galois LFSR, using a mask instead of a branch to apply
 * the polynomial. Returns the next state.
 */
uint16_t lfsr_galois_16_bit_branchless(uint16_t state, uint16_t polynomial) {
  uint16_t feedback_mask = (uint16_t)(0u - (state & 0x1u));

  state >>= 1u;

  return (uint16_t)(state ^ (polynomial & feedback_mask));
}

/*
 * Advances the 32-bit Galois LFSR by one step.
 * Returns the next state.
 */
uint32_t lfsr_galois_32_bit_step(uint32_t state, uint32_t polynomial) {
  uint32_t feedback_mask = 0u - (state & 0x1u);

  state >>= 1u;

  return state ^ (polynomial & feedback_mask);
}

/*
 * Advances the 16-bit Galois LFSR eight times and packs the output bits into a
 * byte. Returns the packed byte.
 */
uint8_t lfsr_galois_16_bit_byte(uint16_t *state, uint16_t polynomial) {
  uint8_t output_byte = 0u;

  for (uint32_t bit_index = 0u; bit_index < 8u; ++bit_index) {
    output_byte =
        (uint8_t)((output_byte >> 1u) | (uint8_t)((*state & 0x1u) << 7u));
    *state = lfsr_galois_16_bit_branchless(*state, polynomial);
  }

  return output_byte;
}

/*
 * Reduces a 32-bit word to the parity of its set bits by folding it.
 * Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t lfsr_reduce_to_parity(uint32_t word) {
  word ^= word >> 16u;
  word ^= word >> 8u;
  word ^= word >> 4u;
  word ^= word >> 2u;
  word ^= word >> 1u;

  return word & 0x1u;
}

/*
 * Counts the steps until the 16-bit Galois LFSR returns to its starting state,
 * up to limit. Returns the period, or limit if the state did not return within
 * limit steps.
 */
uint32_t lfsr_measure_period(uint16_t seed, uint16_t polynomial,
                             uint32_t limit) {
  uint16_t current_state = seed == 0u ? 1u : seed;
  uint16_t start_state = current_state;

  for (uint32_t step_index = 1u; step_index <= limit; ++step_index) {
    current_state = lfsr_galois_16_bit_branchless(current_state, polynomial);

    if (current_state == start_state) {
      return step_index;
    }
  }

  return limit;
}

/*
 * XORs the input bytes with a keystream generated from the seed.
 * Writes the result to the output bytes and returns nothing.
 */
void lfsr_xor_with_keystream(const uint8_t *input_bytes, uint8_t *output_bytes,
                             size_t byte_size, uint16_t seed,
                             uint16_t polynomial) {
  uint16_t keystream_state = seed == 0u ? 1u : seed;

  for (size_t byte_index = 0; byte_index < byte_size; ++byte_index) {
    output_bytes[byte_index] =
        (uint8_t)(input_bytes[byte_index] ^
                  lfsr_galois_16_bit_byte(&keystream_state, polynomial));
  }
}

/*
 * Advances two LFSRs in the Gold code style and returns the XOR of their output
 * bits. Updates both registers in place.
 */
uint32_t lfsr_gold_code_step(uint16_t *first_register,
                             uint16_t *second_register) {
  uint32_t first_state = *first_register;
  uint32_t second_state = *second_register;
  uint32_t first_bit = first_state & 0x1u;
  uint32_t second_bit = second_state & 0x1u;
  uint32_t first_feedback_bit =
      ((first_state >> 0u) ^ (first_state >> 7u)) & 0x1u;
  uint32_t second_feedback_bit =
      ((second_state >> 0u) ^ (second_state >> 1u) ^ (second_state >> 2u) ^
       (second_state >> 4u) ^ (second_state >> 7u) ^ (second_state >> 8u)) &
      0x1u;

  *first_register =
      (uint16_t)((first_state >> 1u) | (first_feedback_bit << 9u));
  *second_register =
      (uint16_t)((second_state >> 1u) | (second_feedback_bit << 9u));

  return first_bit ^ second_bit;
}

/*
 * Reverses the order of the bits in a 16-bit value.
 * Returns the reversed value.
 */
uint16_t lfsr_reverse_16_bits(uint16_t value) {
  uint16_t reversed_value = 0u;

  for (uint32_t bit_index = 0u; bit_index < 16u; ++bit_index) {
    reversed_value =
        (uint16_t)(((uint32_t)reversed_value << 1u) | (uint32_t)(value & 0x1u));
    value >>= 1u;
  }

  return reversed_value;
}

/*
 * Computes a CRC-16 with polynomial 0x1021 by shifting one input bit at a time
 * through a 16-bit shift register, starting from initial_register.
 * Returns the CRC of the input bytes.
 */
uint16_t compute_crc16_ccitt_bit_serial(const uint8_t *input_bytes,
                                        size_t byte_size,
                                        uint16_t initial_register) {
  uint16_t shift_register = initial_register;

  for (size_t byte_index = 0; byte_index < byte_size; ++byte_index) {
    for (uint32_t bit_index = 0u; bit_index < 8u; ++bit_index) {
      uint16_t input_bit =
          (uint16_t)((input_bytes[byte_index] >> (7u - bit_index)) & 0x1u);
      uint16_t feedback_bit =
          (uint16_t)(((shift_register >> 15u) ^ input_bit) & 0x1u);

      shift_register = (uint16_t)(shift_register << 1u);

      if (feedback_bit != 0u) {
        shift_register = (uint16_t)(shift_register ^ 0x1021u);
      }
    }
  }

  return shift_register;
}

/*
 * Runs every LFSR variant on values derived from the arguments and folds the
 * results into an exit code. Returns the checksum masked to 7 bits.
 */
int main(int argc, char **argv) {
  uint8_t source_bytes[32];
  uint8_t destination_bytes[32];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t byte_index = 0; byte_index < 32u; ++byte_index) {
    source_bytes[byte_index] =
        (uint8_t)((seed + (uint32_t)byte_index * 9u) & 0xffu);
  }

  uint16_t initial_state = (uint16_t)((seed & 0xfffeu) | 0x1u);
  uint16_t polynomial_16_bit = 0xb400u;
  uint32_t polynomial_32_bit = 0x80200003u;

  uint16_t fibonacci_taps_state = lfsr_fibonacci_16_bit_taps(initial_state);
  uint16_t fibonacci_shift_state =
      lfsr_fibonacci_16_bit_shift_in(initial_state);
  uint16_t galois_branch_state =
      lfsr_galois_16_bit_with_branch(initial_state, polynomial_16_bit);
  uint16_t galois_branchless_state =
      lfsr_galois_16_bit_branchless(initial_state, polynomial_16_bit);
  uint32_t galois_32_bit_state =
      lfsr_galois_32_bit_step(seed | 0x1u, polynomial_32_bit);

  uint16_t keystream_state = initial_state;
  uint8_t keystream_byte =
      lfsr_galois_16_bit_byte(&keystream_state, polynomial_16_bit);

  uint32_t parity_bit = lfsr_reduce_to_parity(galois_32_bit_state & 0xb400u);
  uint32_t measured_period =
      lfsr_measure_period(initial_state, polynomial_16_bit, 1024u);

  lfsr_xor_with_keystream(source_bytes, destination_bytes, 32u, initial_state,
                          polynomial_16_bit);

  uint16_t first_register = 0x3ffu;
  uint16_t second_register = (uint16_t)((seed & 0x3feu) | 0x1u);
  uint32_t gold_code_bits = 0u;

  for (uint32_t bit_index = 0u; bit_index < 16u; ++bit_index) {
    gold_code_bits = (gold_code_bits << 1u) |
                     lfsr_gold_code_step(&first_register, &second_register);
  }

  uint16_t reversed_state = lfsr_reverse_16_bits(galois_branchless_state);
  uint32_t checksum = (uint32_t)(fibonacci_taps_state ^ fibonacci_shift_state ^
                                 galois_branch_state ^ galois_branchless_state ^
                                 reversed_state) ^
                      galois_32_bit_state ^ keystream_byte ^ parity_bit ^
                      measured_period ^ gold_code_bits ^ destination_bytes[31] ^
                      (uint32_t)(argv[0][0] == 0);

  uint16_t crc_value =
      compute_crc16_ccitt_bit_serial(source_bytes, 32u, initial_state);

  checksum ^= crc_value;

  return (int)(checksum & 0x7fu);
}
