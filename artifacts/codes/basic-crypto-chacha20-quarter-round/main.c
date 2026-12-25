// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define CHACHA_STATE_WORD_COUNT 16u
#define CHACHA_KEY_WORD_COUNT 8u
#define CHACHA_BLOCK_BYTE_COUNT 64u
#define CHACHA_DOUBLE_ROUND_COUNT 10u
#define CHACHA_CONSTANT_0 0x61707865u
#define CHACHA_CONSTANT_1 0x3320646eu
#define CHACHA_CONSTANT_2 0x79622d32u
#define CHACHA_CONSTANT_3 0x6b206574u

typedef struct {
  uint32_t first_word;
  uint32_t second_word;
  uint32_t third_word;
  uint32_t fourth_word;
} ChachaQuarterRoundState;

/*
 * Rotates a 32-bit word left by the given number of bits.
 * Returns the rotated word.
 */
uint32_t chacha_rotate_left_32(uint32_t word, uint32_t bit_count) {
  return (word << bit_count) | (word >> (32u - bit_count));
}

/*
 * Runs one ChaCha quarter round on four words passed by pointer.
 */
void chacha_quarter_round_with_pointers(uint32_t *first_word,
                                        uint32_t *second_word,
                                        uint32_t *third_word,
                                        uint32_t *fourth_word) {
  *first_word += *second_word;
  *fourth_word ^= *first_word;
  *fourth_word = chacha_rotate_left_32(*fourth_word, 16u);
  *third_word += *fourth_word;
  *second_word ^= *third_word;
  *second_word = chacha_rotate_left_32(*second_word, 12u);
  *first_word += *second_word;
  *fourth_word ^= *first_word;
  *fourth_word = chacha_rotate_left_32(*fourth_word, 8u);
  *third_word += *fourth_word;
  *second_word ^= *third_word;
  *second_word = chacha_rotate_left_32(*second_word, 7u);
}

/*
 * Runs one ChaCha quarter round on four state words selected by index.
 */
void chacha_quarter_round_with_indices(uint32_t state[CHACHA_STATE_WORD_COUNT],
                                       size_t first_index, size_t second_index,
                                       size_t third_index,
                                       size_t fourth_index) {
  state[first_index] += state[second_index];
  state[fourth_index] =
      chacha_rotate_left_32(state[fourth_index] ^ state[first_index], 16u);
  state[third_index] += state[fourth_index];
  state[second_index] =
      chacha_rotate_left_32(state[second_index] ^ state[third_index], 12u);
  state[first_index] += state[second_index];
  state[fourth_index] =
      chacha_rotate_left_32(state[fourth_index] ^ state[first_index], 8u);
  state[third_index] += state[fourth_index];
  state[second_index] =
      chacha_rotate_left_32(state[second_index] ^ state[third_index], 7u);
}

/*
 * Runs one ChaCha quarter round on a copy of the state and returns the updated
 * copy.
 */
ChachaQuarterRoundState
chacha_quarter_round_with_values(ChachaQuarterRoundState quad) {
  quad.first_word += quad.second_word;
  quad.fourth_word =
      chacha_rotate_left_32(quad.fourth_word ^ quad.first_word, 16u);
  quad.third_word += quad.fourth_word;
  quad.second_word =
      chacha_rotate_left_32(quad.second_word ^ quad.third_word, 12u);
  quad.first_word += quad.second_word;
  quad.fourth_word =
      chacha_rotate_left_32(quad.fourth_word ^ quad.first_word, 8u);
  quad.third_word += quad.fourth_word;
  quad.second_word =
      chacha_rotate_left_32(quad.second_word ^ quad.third_word, 7u);
  return quad;
}

/*
 * Runs the four column quarter rounds in place.
 */
void chacha_column_round(uint32_t working_state[CHACHA_STATE_WORD_COUNT]) {
  chacha_quarter_round_with_indices(working_state, 0u, 4u, 8u, 12u);
  chacha_quarter_round_with_indices(working_state, 1u, 5u, 9u, 13u);
  chacha_quarter_round_with_indices(working_state, 2u, 6u, 10u, 14u);
  chacha_quarter_round_with_indices(working_state, 3u, 7u, 11u, 15u);
}

/*
 * Runs the four diagonal quarter rounds in place.
 */
void chacha_diagonal_round(uint32_t working_state[CHACHA_STATE_WORD_COUNT]) {
  chacha_quarter_round_with_indices(working_state, 0u, 5u, 10u, 15u);
  chacha_quarter_round_with_indices(working_state, 1u, 6u, 11u, 12u);
  chacha_quarter_round_with_indices(working_state, 2u, 7u, 8u, 13u);
  chacha_quarter_round_with_indices(working_state, 3u, 4u, 9u, 14u);
}

/*
 * Runs one column round followed by one diagonal round in place.
 */
void chacha_double_round(uint32_t working_state[CHACHA_STATE_WORD_COUNT]) {
  chacha_column_round(working_state);
  chacha_diagonal_round(working_state);
}

/*
 * Fills the ChaCha20 state from the constants, key, block counter and nonce.
 */
void chacha_init_state(uint32_t state[CHACHA_STATE_WORD_COUNT],
                       const uint32_t key[CHACHA_KEY_WORD_COUNT],
                       uint32_t block_counter, const uint32_t nonce[3]) {
  state[0] = CHACHA_CONSTANT_0;
  state[1] = CHACHA_CONSTANT_1;
  state[2] = CHACHA_CONSTANT_2;
  state[3] = CHACHA_CONSTANT_3;

  for (size_t i = 0; i < CHACHA_KEY_WORD_COUNT; ++i) {
    state[4u + i] = key[i];
  }

  state[12] = block_counter;
  state[13] = nonce[0];
  state[14] = nonce[1];
  state[15] = nonce[2];
}

/*
 * Computes one ChaCha20 block by running the double rounds and adding the input
 * back.
 */
void chacha_block_20(const uint32_t input_block[CHACHA_STATE_WORD_COUNT],
                     uint32_t output_block[CHACHA_STATE_WORD_COUNT]) {
  uint32_t working_state[CHACHA_STATE_WORD_COUNT];

  for (size_t i = 0; i < CHACHA_STATE_WORD_COUNT; ++i) {
    working_state[i] = input_block[i];
  }

  for (uint32_t round_index = 0u; round_index < CHACHA_DOUBLE_ROUND_COUNT;
       ++round_index) {
    chacha_double_round(working_state);
  }

  for (size_t i = 0; i < CHACHA_STATE_WORD_COUNT; ++i) {
    output_block[i] = working_state[i] + input_block[i];
  }
}

/*
 * Derives a 256-bit subkey from a key and a 128-bit nonce, as in HChaCha20.
 */
void chacha_hchacha20_subkey(const uint32_t key[CHACHA_KEY_WORD_COUNT],
                             const uint32_t nonce[4], uint32_t subkey[8]) {
  uint32_t working_state[CHACHA_STATE_WORD_COUNT];

  working_state[0] = CHACHA_CONSTANT_0;
  working_state[1] = CHACHA_CONSTANT_1;
  working_state[2] = CHACHA_CONSTANT_2;
  working_state[3] = CHACHA_CONSTANT_3;

  for (size_t i = 0; i < CHACHA_KEY_WORD_COUNT; ++i) {
    working_state[4u + i] = key[i];
  }

  for (size_t i = 0; i < 4u; ++i) {
    working_state[12u + i] = nonce[i];
  }

  for (uint32_t round_index = 0u; round_index < CHACHA_DOUBLE_ROUND_COUNT;
       ++round_index) {
    chacha_double_round(working_state);
  }

  for (size_t i = 0; i < 4u; ++i) {
    subkey[i] = working_state[i];
    subkey[4u + i] = working_state[12u + i];
  }
}

/*
 * Writes the 16 block words to bytes in little-endian order.
 */
void chacha_serialize_little_endian(
    const uint32_t block_words[CHACHA_STATE_WORD_COUNT],
    uint8_t bytes[CHACHA_BLOCK_BYTE_COUNT]) {
  for (size_t i = 0; i < CHACHA_STATE_WORD_COUNT; ++i) {
    uint32_t word = block_words[i];

    bytes[i * 4u] = (uint8_t)(word & 0xffu);
    bytes[i * 4u + 1u] = (uint8_t)((word >> 8u) & 0xffu);
    bytes[i * 4u + 2u] = (uint8_t)((word >> 16u) & 0xffu);
    bytes[i * 4u + 3u] = (uint8_t)((word >> 24u) & 0xffu);
  }
}

/*
 * XORs up to one block of input with the keystream into output.
 */
void chacha_xor_block(const uint8_t keystream[CHACHA_BLOCK_BYTE_COUNT],
                      const uint8_t *input, uint8_t *output,
                      size_t input_size) {
  for (size_t i = 0; i < input_size && i < CHACHA_BLOCK_BYTE_COUNT; ++i) {
    output[i] = (uint8_t)(input[i] ^ keystream[i]);
  }
}

/*
 * Runs every ChaCha helper on generated inputs and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t key[CHACHA_KEY_WORD_COUNT];

  for (size_t i = 0; i < CHACHA_KEY_WORD_COUNT; ++i) {
    key[i] = 0x03020100u + (uint32_t)i * 0x04040404u + seed;
  }

  uint32_t three_word_nonce[3] = {0x09000000u ^ seed, 0x4a000000u,
                                  0x00000000u + seed};
  uint32_t four_word_nonce[4] = {
      three_word_nonce[0],
      three_word_nonce[1],
      three_word_nonce[2],
      0x55aa55aau ^ seed,
  };
  uint32_t state[CHACHA_STATE_WORD_COUNT];
  uint32_t block_words[CHACHA_STATE_WORD_COUNT];
  uint32_t subkey[8];
  uint8_t keystream[CHACHA_BLOCK_BYTE_COUNT];
  uint8_t plain_text[CHACHA_BLOCK_BYTE_COUNT];
  uint8_t cipher_text[CHACHA_BLOCK_BYTE_COUNT];

  for (size_t i = 0; i < CHACHA_BLOCK_BYTE_COUNT; ++i) {
    plain_text[i] = (uint8_t)((seed + (uint32_t)i * 3u) & 0xffu);
  }

  chacha_init_state(state, key, 1u, three_word_nonce);

  uint32_t pointer_first_word = state[0];
  uint32_t pointer_second_word = state[4];
  uint32_t pointer_third_word = state[8];
  uint32_t pointer_fourth_word = state[12];

  chacha_quarter_round_with_pointers(&pointer_first_word, &pointer_second_word,
                                     &pointer_third_word, &pointer_fourth_word);

  ChachaQuarterRoundState input_quad = {state[1], state[5], state[9],
                                        state[13]};
  ChachaQuarterRoundState quad_result =
      chacha_quarter_round_with_values(input_quad);

  chacha_block_20(state, block_words);
  chacha_hchacha20_subkey(key, four_word_nonce, subkey);
  chacha_serialize_little_endian(block_words, keystream);
  chacha_xor_block(keystream, plain_text, cipher_text, CHACHA_BLOCK_BYTE_COUNT);

  uint32_t checksum =
      pointer_first_word ^ pointer_second_word ^ pointer_third_word ^
      pointer_fourth_word ^ quad_result.first_word ^ quad_result.fourth_word ^
      block_words[0] ^ block_words[15] ^ subkey[0] ^ subkey[7] ^
      cipher_text[0] ^ cipher_text[63] ^ (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & 0x7fu);
}
