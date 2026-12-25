// @esw loop array char struct bits
#include <stddef.h>
#include <stdint.h>

#define XORSHIFT32_FALLBACK_SEED 0x6d2b79f5u
#define XORSHIFT64STAR_MULTIPLIER 0x2545f4914f6cdd1dull
#define SPLITMIX64_INCREMENT 0x9e3779b97f4a7c15ull
#define SPLITMIX64_MULTIPLIER_1 0xbf58476d1ce4e5b9ull
#define SPLITMIX64_MULTIPLIER_2 0x94d049bb133111ebull

typedef struct {
  uint32_t x;
  uint32_t y;
  uint32_t z;
  uint32_t w;
} Xorshift128State;

typedef struct {
  uint64_t first_word;
  uint64_t second_word;
} Xorshift128PlusState;

/*
 * Replaces a zero seed with a fixed nonzero seed, since xorshift cannot leave
 * zero. Returns a nonzero seed.
 */
uint32_t xorshift32_make_nonzero_seed(uint32_t seed) {
  return seed == 0u ? XORSHIFT32_FALLBACK_SEED : seed;
}

/*
 * Advances the 32-bit xorshift state with shifts 13, 17 and 5.
 * Returns the next state.
 */
uint32_t xorshift32_next(uint32_t *state) {
  uint32_t value = *state;

  value ^= value << 13u;
  value ^= value >> 17u;
  value ^= value << 5u;
  *state = value;

  return value;
}

/*
 * Advances the 64-bit xorshift state with shifts 13, 7 and 17.
 * Returns the next state.
 */
uint64_t xorshift64_next(uint64_t *state) {
  uint64_t value = *state;

  value ^= value << 13u;
  value ^= value >> 7u;
  value ^= value << 17u;
  *state = value;

  return value;
}

/*
 * Advances the 64-bit xorshift state and scrambles the output with a
 * multiplier. Returns the scrambled output.
 */
uint64_t xorshift64star_next(uint64_t *state) {
  uint64_t value = *state;

  value ^= value >> 12u;
  value ^= value << 25u;
  value ^= value >> 27u;
  *state = value;

  return value * XORSHIFT64STAR_MULTIPLIER;
}

/*
 * Advances the 128-bit xorshift state by rotating its words and mixing them.
 * Returns the new x word.
 */
uint32_t xorshift128_next(Xorshift128State *state) {
  uint32_t t = state->w;
  uint32_t u = state->x;

  state->w = state->z;
  state->z = state->y;
  state->y = u;

  t ^= t << 11u;
  t ^= t >> 8u;

  state->x = t ^ u ^ (u >> 19u);

  return state->x;
}

/*
 * Advances the 128-bit xorshift+ state and returns the sum of the old words.
 * Returns the sum of the two previous state words.
 */
uint64_t xorshift128plus_next(Xorshift128PlusState *state) {
  uint64_t previous_first_word = state->first_word;
  uint64_t previous_second_word = state->second_word;
  uint64_t result = previous_second_word + previous_first_word;

  state->first_word = previous_second_word;
  previous_first_word ^= previous_first_word << 23u;
  state->second_word = previous_first_word ^ previous_second_word ^
                       (previous_first_word >> 18u) ^
                       (previous_second_word >> 5u);

  return result;
}

/*
 * Derives the four 32-bit xorshift128 words from a 64-bit seed using
 * SplitMix64. Returns the seeded state.
 */
Xorshift128State xorshift128_seed_with_splitmix(uint64_t seed) {
  Xorshift128State seeded_state;
  uint64_t generated_words[2];

  for (size_t word_index = 0; word_index < 2u; ++word_index) {
    seed += SPLITMIX64_INCREMENT;

    uint64_t mixed_value = seed;

    mixed_value =
        (mixed_value ^ (mixed_value >> 30u)) * SPLITMIX64_MULTIPLIER_1;
    mixed_value =
        (mixed_value ^ (mixed_value >> 27u)) * SPLITMIX64_MULTIPLIER_2;
    generated_words[word_index] = mixed_value ^ (mixed_value >> 31u);
  }

  seeded_state.x = (uint32_t)generated_words[0];
  seeded_state.y = (uint32_t)(generated_words[0] >> 32u);
  seeded_state.z = (uint32_t)generated_words[1];
  seeded_state.w = (uint32_t)(generated_words[1] >> 32u);

  return seeded_state;
}

/*
 * Fills the output values with consecutive xorshift32 outputs from the seed.
 * Writes the values to the output buffer and returns nothing.
 */
void xorshift32_fill_stream(uint32_t seed, uint32_t *output_values,
                            size_t output_count) {
  uint32_t state = xorshift32_make_nonzero_seed(seed);

  for (size_t value_index = 0; value_index < output_count; ++value_index) {
    output_values[value_index] = xorshift32_next(&state);
  }
}

/*
 * Counts the set bits across all input words using the SWAR method.
 * Returns the total number of set bits.
 */
uint32_t xorshift32_bit_count(const uint32_t *input_words, size_t word_count) {
  uint32_t total_bit_count = 0u;

  for (size_t word_index = 0; word_index < word_count; ++word_index) {
    uint32_t word = input_words[word_index];

    word = word - ((word >> 1u) & 0x55555555u);
    word = (word & 0x33333333u) + ((word >> 2u) & 0x33333333u);
    word = (word + (word >> 4u)) & 0x0f0f0f0fu;
    total_bit_count += (word * 0x01010101u) >> 24u;
  }

  return total_bit_count;
}

/*
 * Jumps the 64-bit xorshift state ahead using two 64-bit jump masks.
 * Returns the accumulated state.
 */
uint64_t xorshift64_jump_with_polynomial(uint64_t state, uint64_t low_jump_mask,
                                         uint64_t high_jump_mask) {
  uint64_t accumulated_state = 0ull;

  for (uint32_t bit_index = 0u; bit_index < 64u; ++bit_index) {
    if (((low_jump_mask >> bit_index) & 0x1ull) != 0ull) {
      accumulated_state ^= state;
    }

    (void)xorshift64_next(&state);
  }

  for (uint32_t bit_index = 0u; bit_index < 64u; ++bit_index) {
    if (((high_jump_mask >> bit_index) & 0x1ull) != 0ull) {
      accumulated_state ^= state;
    }

    (void)xorshift64_next(&state);
  }

  return accumulated_state;
}

/*
 * Advances the 32-bit xorshift state for the given number of steps and XORs the
 * outputs. Returns the XOR of all outputs.
 */
uint32_t xorshift32_xor_of_outputs(uint32_t seed, size_t steps) {
  uint32_t state = xorshift32_make_nonzero_seed(seed);
  uint32_t accumulated_output = 0u;

  for (size_t step_index = 0; step_index < steps; ++step_index) {
    accumulated_output ^= xorshift32_next(&state);
  }

  return accumulated_output;
}

/*
 * Runs every xorshift variant on values derived from the arguments and folds
 * the results into an exit code. Returns the checksum masked to 7 bits.
 */
int main(int argc, char **argv) {
  uint32_t stream_values[32];
  uint32_t seed_32_bit = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t state_32_bit = xorshift32_make_nonzero_seed(seed_32_bit);
  uint32_t xorshift32_output = xorshift32_next(&state_32_bit);
  uint64_t state_64_bit =
      ((uint64_t)state_32_bit << 32u) |
      (uint64_t)xorshift32_make_nonzero_seed(seed_32_bit + 1u);
  uint64_t xorshift64_output = xorshift64_next(&state_64_bit);
  uint64_t xorshift64star_output = xorshift64star_next(&state_64_bit);
  Xorshift128State state_128_bit = xorshift128_seed_with_splitmix(state_64_bit);
  uint32_t xorshift128_output = xorshift128_next(&state_128_bit);
  Xorshift128PlusState plus_state = {xorshift64_output | 0x1ull,
                                     xorshift64star_output | 0x1ull};
  uint64_t xorshift128plus_output = xorshift128plus_next(&plus_state);

  xorshift32_fill_stream(seed_32_bit, stream_values, 32u);

  uint32_t bit_population_count = xorshift32_bit_count(stream_values, 32u);
  uint64_t jump_output = xorshift64_jump_with_polynomial(
      state_64_bit | 0x1ull, 0x13579bdfull, 0x2468ace0ull);
  uint32_t serial_xor_output = xorshift32_xor_of_outputs(seed_32_bit, 32u);
  uint32_t checksum =
      xorshift32_output ^
      (uint32_t)(xorshift64_output ^ (xorshift64_output >> 32u)) ^
      (uint32_t)(xorshift64star_output ^ (xorshift64star_output >> 32u)) ^
      xorshift128_output ^
      (uint32_t)(xorshift128plus_output ^ (xorshift128plus_output >> 32u)) ^
      bit_population_count ^ (uint32_t)(jump_output ^ (jump_output >> 32u)) ^
      serial_xor_output ^ (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & 0x7fu);
}
