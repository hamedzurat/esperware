// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define RC4_STATE_SIZE 256u
#define NIBBLE_VALUE_COUNT 16u
#define KEY_BYTE_COUNT 16u
#define MESSAGE_BYTE_COUNT 32u

typedef struct {
  uint8_t s_box[RC4_STATE_SIZE];
  uint8_t first_index;
  uint8_t second_index;
} Rc4State;

/*
 * Initializes the S-box with the key using modulo to pick key bytes.
 */
void rc4_ksa_with_modulo(Rc4State *state, const uint8_t *key, size_t key_size) {
  for (size_t i = 0; i < RC4_STATE_SIZE; ++i) {
    state->s_box[i] = (uint8_t)i;
  }

  uint8_t mixing_index = 0u;

  for (size_t i = 0; i < RC4_STATE_SIZE; ++i) {
    mixing_index =
        (uint8_t)(mixing_index + state->s_box[i] + key[i % key_size]);

    uint8_t swap_value = state->s_box[i];

    state->s_box[i] = state->s_box[mixing_index];
    state->s_box[mixing_index] = swap_value;
  }

  state->first_index = 0u;
  state->second_index = 0u;
}

/*
 * Initializes the S-box with the key using a power-of-two mask to pick key
 * bytes.
 */
void rc4_ksa_with_power_of_two_mask(Rc4State *state, const uint8_t *key,
                                    size_t key_mask) {
  for (size_t i = 0; i < RC4_STATE_SIZE; ++i) {
    state->s_box[i] = (uint8_t)i;
  }

  uint8_t mixing_index = 0u;

  for (size_t i = 0; i < RC4_STATE_SIZE; ++i) {
    mixing_index =
        (uint8_t)(mixing_index + state->s_box[i] + key[i & key_mask]);

    uint8_t swap_value = state->s_box[i];

    state->s_box[i] = state->s_box[mixing_index];
    state->s_box[mixing_index] = swap_value;
  }

  state->first_index = 0u;
  state->second_index = 0u;
}

/*
 * Advances the generator by one step and returns the next keystream byte.
 */
uint8_t rc4_prga_byte(Rc4State *state) {
  state->first_index = (uint8_t)(state->first_index + 1u);
  state->second_index =
      (uint8_t)(state->second_index + state->s_box[state->first_index]);

  uint8_t first_value = state->s_box[state->first_index];
  uint8_t second_value = state->s_box[state->second_index];

  state->s_box[state->first_index] = second_value;
  state->s_box[state->second_index] = first_value;

  return state->s_box[(uint8_t)(first_value + second_value)];
}

/*
 * Discards the given number of keystream bytes.
 */
void rc4_drop_prefix(Rc4State *state, size_t drop_count) {
  for (size_t k = 0; k < drop_count; ++k) {
    (void)rc4_prga_byte(state);
  }
}

/*
 * XORs the input with the keystream one byte at a time.
 */
void rc4_xor_stream(Rc4State *state, const uint8_t *input, uint8_t *output,
                    size_t input_size) {
  for (size_t k = 0; k < input_size; ++k) {
    output[k] = (uint8_t)(input[k] ^ rc4_prga_byte(state));
  }
}

/*
 * XORs the input with the keystream, processing two bytes per loop iteration.
 */
void rc4_xor_stream_unrolled_by_two(Rc4State *state, const uint8_t *input,
                                    uint8_t *output, size_t input_size) {
  size_t k = 0;

  for (; k + 2u <= input_size; k += 2u) {
    output[k] = (uint8_t)(input[k] ^ rc4_prga_byte(state));
    output[k + 1u] = (uint8_t)(input[k + 1u] ^ rc4_prga_byte(state));
  }

  if (k < input_size) {
    output[k] = (uint8_t)(input[k] ^ rc4_prga_byte(state));
  }
}

/*
 * XORs the buffer with the keystream in place.
 */
void rc4_xor_in_place(Rc4State *state, uint8_t *buffer, size_t buffer_size) {
  for (size_t k = 0; k < buffer_size; ++k) {
    buffer[k] = (uint8_t)(buffer[k] ^ rc4_prga_byte(state));
  }
}

/*
 * Advances two states together with the RC4A dual S-box update.
 * Returns the two output bytes packed into a 16-bit value, first byte in the
 * high half.
 */
uint16_t rc4a_step_pair(Rc4State *first_state, Rc4State *second_state) {
  uint8_t next_first_index = (uint8_t)(first_state->first_index + 1u);
  uint8_t first_next_second_index =
      (uint8_t)(first_state->second_index +
                first_state->s_box[next_first_index]);

  uint8_t swap_value = first_state->s_box[next_first_index];

  first_state->s_box[next_first_index] =
      first_state->s_box[first_next_second_index];
  first_state->s_box[first_next_second_index] = swap_value;

  uint8_t first_sum_index =
      (uint8_t)(first_state->s_box[next_first_index] +
                first_state->s_box[first_next_second_index]);
  uint8_t first_output_byte = second_state->s_box[first_sum_index];

  uint8_t second_next_second_index =
      (uint8_t)(second_state->second_index +
                second_state->s_box[next_first_index]);

  swap_value = second_state->s_box[next_first_index];
  second_state->s_box[next_first_index] =
      second_state->s_box[second_next_second_index];
  second_state->s_box[second_next_second_index] = swap_value;

  uint8_t second_sum_index =
      (uint8_t)(second_state->s_box[next_first_index] +
                second_state->s_box[second_next_second_index]);
  uint8_t second_output_byte = first_state->s_box[second_sum_index];

  first_state->first_index = next_first_index;
  second_state->first_index = next_first_index;
  first_state->second_index = first_next_second_index;
  second_state->second_index = second_next_second_index;

  return (uint16_t)(((uint16_t)first_output_byte << 8u) |
                    (uint16_t)second_output_byte);
}

/*
 * Advances the Spritz state, updates the K register, and returns one output
 * byte.
 */
uint8_t rc4_spritz_drip(Rc4State *state, uint8_t *k_register) {
  state->first_index = (uint8_t)(state->first_index + 1u);

  uint8_t mixed_index =
      (uint8_t)(state->second_index + state->s_box[state->first_index]);

  state->second_index = (uint8_t)(*k_register + state->s_box[mixed_index]);
  *k_register = (uint8_t)(state->first_index + *k_register +
                          state->s_box[state->second_index]);

  uint8_t swap_value = state->s_box[state->first_index];

  state->s_box[state->first_index] = state->s_box[state->second_index];
  state->s_box[state->second_index] = swap_value;

  uint8_t key_index = (uint8_t)(*k_register);
  uint8_t inner_index = (uint8_t)(state->first_index + state->s_box[key_index]);
  uint8_t output_index =
      (uint8_t)(state->second_index + state->s_box[inner_index]);

  return state->s_box[output_index];
}

/*
 * Counts how often each nibble value appears in the stream.
 * Returns the count of the most frequent nibble value.
 */
uint32_t rc4_nibble_histogram_maximum(const uint8_t *stream,
                                      size_t stream_size) {
  uint32_t nibble_histogram[NIBBLE_VALUE_COUNT];

  for (size_t i = 0; i < NIBBLE_VALUE_COUNT; ++i) {
    nibble_histogram[i] = 0u;
  }

  for (size_t i = 0; i < stream_size; ++i) {
    nibble_histogram[stream[i] & 0x0fu]++;
  }

  uint32_t maximum_count = 0u;

  for (size_t i = 0; i < NIBBLE_VALUE_COUNT; ++i) {
    if (nibble_histogram[i] > maximum_count) {
      maximum_count = nibble_histogram[i];
    }
  }

  return maximum_count;
}

/*
 * Encrypts and then decrypts the text with the same key.
 * Returns 1 if the decrypted text matches the original, otherwise 0.
 */
uint32_t rc4_roundtrip_check(const uint8_t *key, size_t key_size,
                             const uint8_t *plain_text, size_t text_size) {
  Rc4State encrypt_state;
  Rc4State decrypt_state;
  uint8_t cipher_text[MESSAGE_BYTE_COUNT];
  uint8_t decrypted_text[MESSAGE_BYTE_COUNT];

  rc4_ksa_with_modulo(&encrypt_state, key, key_size);
  rc4_ksa_with_modulo(&decrypt_state, key, key_size);
  rc4_xor_stream(&encrypt_state, plain_text, cipher_text, text_size);
  rc4_xor_stream(&decrypt_state, cipher_text, decrypted_text, text_size);

  uint32_t is_round_trip_ok = 1u;

  for (size_t i = 0; i < text_size; ++i) {
    is_round_trip_ok &= (uint32_t)(decrypted_text[i] == plain_text[i]);
  }

  return is_round_trip_ok;
}

/*
 * Runs every RC4 variant on generated inputs and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  uint8_t key[KEY_BYTE_COUNT];
  uint8_t plain_text[MESSAGE_BYTE_COUNT];
  uint8_t first_output[MESSAGE_BYTE_COUNT];
  uint8_t second_output[MESSAGE_BYTE_COUNT];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < KEY_BYTE_COUNT; ++i) {
    key[i] = (uint8_t)((seed + (uint32_t)i * 11u) & 0xffu);
  }

  for (size_t i = 0; i < MESSAGE_BYTE_COUNT; ++i) {
    plain_text[i] = (uint8_t)((seed ^ (uint32_t)i * 5u) & 0xffu);
  }

  Rc4State first_state;
  Rc4State second_state;
  Rc4State third_state;

  rc4_ksa_with_modulo(&first_state, key, 13u);
  rc4_ksa_with_power_of_two_mask(&second_state, key, 15u);
  rc4_ksa_with_power_of_two_mask(&third_state, key, 7u);
  rc4_drop_prefix(&first_state, 32u);
  rc4_xor_stream(&first_state, plain_text, first_output, MESSAGE_BYTE_COUNT);
  rc4_xor_stream_unrolled_by_two(&second_state, plain_text, second_output,
                                 MESSAGE_BYTE_COUNT);
  rc4_xor_in_place(&third_state, second_output, MESSAGE_BYTE_COUNT);

  uint16_t rc4a_output_pair = rc4a_step_pair(&first_state, &second_state);
  uint8_t k_register = 0u;
  uint8_t spritz_output_byte = rc4_spritz_drip(&third_state, &k_register);
  uint32_t nibble_histogram_maximum =
      rc4_nibble_histogram_maximum(first_output, MESSAGE_BYTE_COUNT);
  uint32_t is_round_trip_ok =
      rc4_roundtrip_check(key, KEY_BYTE_COUNT, plain_text, MESSAGE_BYTE_COUNT);

  uint32_t checksum = (uint32_t)(first_output[0] ^ first_output[31] ^
                                 second_output[0] ^ second_output[31]) ^
                      (uint32_t)rc4a_output_pair ^
                      (uint32_t)spritz_output_byte ^ nibble_histogram_maximum ^
                      is_round_trip_ok ^ (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & 0x7fu);
}
