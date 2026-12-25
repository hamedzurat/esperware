// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define BITS_PER_BYTE 8u
#define SAMPLE_LENGTH 48u
#define BUFFER_SIZE 64u

typedef struct {
  uint32_t base_length;
  uint32_t short_code_count;
} TruncatedParams;

/*
 * Returns the position of the highest set bit of value, or 0 for values
 * below 2.
 */
uint32_t compute_floor_log2(uint32_t value) {
  uint32_t bit_count = 0u;

  while (value > 1u) {
    value >>= 1u;
    ++bit_count;
  }

  return bit_count;
}

/*
 * Computes the base code length and the number of short codes for an alphabet.
 * Returns the parameters; both fields are 0 for an alphabet of size 0 or 1.
 */
TruncatedParams compute_truncated_params(uint32_t alphabet_size) {
  TruncatedParams params = {0u, 0u};

  if (alphabet_size <= 1u) {
    return params;
  }

  params.base_length = compute_floor_log2(alphabet_size);
  params.short_code_count = (1u << (params.base_length + 1u)) - alphabet_size;

  return params;
}

/*
 * Returns the code length of a symbol.
 */
uint32_t compute_code_length(uint32_t symbol, TruncatedParams params) {
  return symbol < params.short_code_count ? params.base_length
                                          : params.base_length + 1u;
}

/*
 * Encodes a symbol with a branch that picks the short or long code.
 * Writes the code length to output_length and returns the code word.
 */
uint32_t encode_symbol_with_branch(uint32_t symbol, TruncatedParams params,
                                   uint32_t *output_length) {
  if (symbol < params.short_code_count) {
    *output_length = params.base_length;
    return symbol;
  }

  *output_length = params.base_length + 1u;
  return symbol + params.short_code_count;
}

/*
 * Encodes a symbol with a mask instead of a branch.
 * Writes the code length to output_length and returns the code word.
 */
uint32_t encode_symbol_branchless(uint32_t symbol, TruncatedParams params,
                                  uint32_t *output_length) {
  uint32_t is_long_code = (uint32_t)(symbol >= params.short_code_count);

  *output_length = params.base_length + is_long_code;

  return symbol + (params.short_code_count & (0u - is_long_code));
}

/*
 * Encodes the input symbols as bits, most significant bit first.
 * Returns the number of bits written.
 */
size_t encode_stream_msb_first(const uint32_t *input, size_t input_length,
                               uint32_t alphabet_size, uint8_t *output,
                               size_t output_capacity_bytes) {
  for (size_t i = 0; i < output_capacity_bytes; ++i) {
    output[i] = 0u;
  }

  TruncatedParams params = compute_truncated_params(alphabet_size);
  size_t bit_position = 0u;
  size_t output_capacity_bits = output_capacity_bytes * BITS_PER_BYTE;

  for (size_t i = 0; i < input_length; ++i) {
    uint32_t code_length = 0u;
    uint32_t code_word = encode_symbol_with_branch(input[i] % alphabet_size,
                                                   params, &code_length);

    for (int bit_index = (int)code_length - 1;
         bit_index >= 0 && bit_position < output_capacity_bits; --bit_index) {
      if (((code_word >> (uint32_t)bit_index) & 1u) != 0u) {
        output[bit_position >> 3u] |=
            (uint8_t)(1u << (7u - (bit_position & 7u)));
      }

      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Decodes truncated binary codes read most significant bit first.
 * Returns the number of symbols decoded.
 */
size_t decode_stream_msb_first(const uint8_t *input, size_t total_bits,
                               uint32_t alphabet_size, uint32_t *output,
                               size_t max_count) {
  TruncatedParams params = compute_truncated_params(alphabet_size);
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position + params.base_length <= total_bits &&
         decoded_count < max_count) {
    uint32_t decoded_value = 0u;

    for (uint32_t i = 0; i < params.base_length; ++i) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (7u - (bit_position & 7u))) &
          1u;

      decoded_value = (decoded_value << 1u) | bit_value;
      ++bit_position;
    }

    if (decoded_value >= params.short_code_count && bit_position < total_bits) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (7u - (bit_position & 7u))) &
          1u;

      decoded_value =
          ((decoded_value << 1u) | bit_value) - params.short_code_count;
      ++bit_position;
    }

    output[decoded_count++] = decoded_value;
  }

  return decoded_count;
}

/*
 * Encodes the input symbols as bits, least significant bit first within each
 * byte. Returns the number of bits written.
 */
size_t encode_stream_lsb_first(const uint32_t *input, size_t input_length,
                               uint32_t alphabet_size, uint8_t *output,
                               size_t output_capacity_bytes) {
  for (size_t i = 0; i < output_capacity_bytes; ++i) {
    output[i] = 0u;
  }

  TruncatedParams params = compute_truncated_params(alphabet_size);
  size_t bit_position = 0u;
  size_t output_capacity_bits = output_capacity_bytes * BITS_PER_BYTE;

  for (size_t i = 0; i < input_length; ++i) {
    uint32_t code_length = 0u;
    uint32_t code_word = encode_symbol_branchless(input[i] % alphabet_size,
                                                  params, &code_length);

    for (int bit_index = (int)code_length - 1;
         bit_index >= 0 && bit_position < output_capacity_bits; --bit_index) {
      if (((code_word >> (uint32_t)bit_index) & 1u) != 0u) {
        output[bit_position >> 3u] |= (uint8_t)(1u << (bit_position & 7u));
      }

      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Decodes truncated binary codes read least significant bit first within each
 * byte. Returns the number of symbols decoded.
 */
size_t decode_stream_lsb_first(const uint8_t *input, size_t total_bits,
                               uint32_t alphabet_size, uint32_t *output,
                               size_t max_count) {
  TruncatedParams params = compute_truncated_params(alphabet_size);
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position + params.base_length <= total_bits &&
         decoded_count < max_count) {
    uint32_t decoded_value = 0u;

    for (uint32_t i = 0; i < params.base_length; ++i) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (bit_position & 7u)) & 1u;

      decoded_value = (decoded_value << 1u) | bit_value;
      ++bit_position;
    }

    if (decoded_value >= params.short_code_count && bit_position < total_bits) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (bit_position & 7u)) & 1u;

      decoded_value =
          ((decoded_value << 1u) | bit_value) - params.short_code_count;
      ++bit_position;
    }

    output[decoded_count++] = decoded_value;
  }

  return decoded_count;
}

/*
 * Sums the code lengths of all input symbols.
 * Returns the total number of bits.
 */
size_t measure_total_code_bits(const uint32_t *input, size_t input_length,
                               uint32_t alphabet_size) {
  TruncatedParams params = compute_truncated_params(alphabet_size);
  size_t total_bits = 0u;

  for (size_t i = 0; i < input_length; ++i) {
    total_bits += compute_code_length(input[i] % alphabet_size, params);
  }

  return total_bits;
}

/*
 * Measures how many bits truncated binary saves compared with fixed-width
 * codes. Returns the saved bit count, or 0 if there is no saving.
 */
size_t measure_savings_versus_fixed(const uint32_t *input, size_t input_length,
                                    uint32_t alphabet_size) {
  TruncatedParams params = compute_truncated_params(alphabet_size);
  size_t fixed_bits = input_length * ((1u << params.base_length) < alphabet_size
                                          ? params.base_length + 1u
                                          : params.base_length);
  size_t truncated_bits =
      measure_total_code_bits(input, input_length, alphabet_size);

  return fixed_bits >= truncated_bits ? fixed_bits - truncated_bits : 0u;
}

/*
 * Runs both truncated binary streams on generated symbols.
 * Returns an exit code derived from the bit counts and decoded values.
 */
int main(int argc, char **argv) {
  uint32_t symbols[SAMPLE_LENGTH];
  uint32_t decoded[SAMPLE_LENGTH];
  uint8_t encoded_bytes[BUFFER_SIZE];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 13u;
  uint32_t alphabet_size = 5u + (seed & 7u);

  for (size_t i = 0; i < SAMPLE_LENGTH; ++i) {
    symbols[i] = (seed + (uint32_t)i * 3u) % alphabet_size;
  }

  size_t msb_bit_count = encode_stream_msb_first(
      symbols, SAMPLE_LENGTH, alphabet_size, encoded_bytes, BUFFER_SIZE);
  size_t msb_decoded_count = decode_stream_msb_first(
      encoded_bytes, msb_bit_count, alphabet_size, decoded, SAMPLE_LENGTH);
  uint32_t checksum =
      (uint32_t)msb_bit_count ^ (uint32_t)msb_decoded_count ^ decoded[17];

  size_t lsb_bit_count = encode_stream_lsb_first(
      symbols, SAMPLE_LENGTH, alphabet_size, encoded_bytes, BUFFER_SIZE);
  size_t lsb_decoded_count = decode_stream_lsb_first(
      encoded_bytes, lsb_bit_count, alphabet_size, decoded, SAMPLE_LENGTH);
  checksum ^=
      (uint32_t)lsb_bit_count ^ (uint32_t)lsb_decoded_count ^ decoded[29];
  checksum ^= (uint32_t)measure_savings_versus_fixed(symbols, SAMPLE_LENGTH,
                                                     alphabet_size);

  return (int)((checksum ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
