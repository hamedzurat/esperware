// @esw loop array
#include <stddef.h>
#include <stdint.h>

#define SAMPLE_COUNT 32u
#define BUFFER_SIZE 64u
#define BITS_PER_BYTE 8u
#define UNARY_MAX_ONES 30u
#define ZERO_ONE_CAPACITY_BITS 512u

/*
 * Writes value one-bits followed by a zero bit, most significant bit first.
 * Returns the bit position after the written code.
 */
size_t encode_unary_ones_then_zero(uint32_t value, uint8_t *output,
                                   size_t bit_position, size_t capacity_bits) {
  for (uint32_t i = 0; i < value && bit_position < capacity_bits; ++i) {
    output[bit_position >> 3u] |= (uint8_t)(1u << (7u - (bit_position & 7u)));
    ++bit_position;
  }

  if (bit_position < capacity_bits) {
    ++bit_position;
  }

  return bit_position;
}

/*
 * Reads one-bits until a zero bit, and advances the bit position past the zero.
 * Returns the number of one-bits read.
 */
uint32_t decode_unary_ones_then_zero(const uint8_t *input, size_t *bit_position,
                                     size_t total_bits) {
  uint32_t ones_count = 0u;

  while (*bit_position < total_bits) {
    uint32_t bit_value =
        ((uint32_t)input[*bit_position >> 3u] >> (7u - (*bit_position & 7u))) &
        1u;

    ++(*bit_position);

    if (bit_value == 0u) {
      break;
    }

    ++ones_count;
  }

  return ones_count;
}

/*
 * Writes value zero-bits followed by a one bit, most significant bit first.
 * Returns the bit position after the written code.
 */
size_t encode_unary_zeros_then_one(uint32_t value, uint8_t *output,
                                   size_t bit_position, size_t capacity_bits) {
  bit_position += value;

  if (bit_position < capacity_bits) {
    output[bit_position >> 3u] |= (uint8_t)(1u << (7u - (bit_position & 7u)));
    ++bit_position;
  }

  return bit_position;
}

/*
 * Reads zero-bits until a one bit, and advances the bit position past the one.
 * Returns the number of zero-bits read.
 */
uint32_t decode_unary_zeros_then_one(const uint8_t *input, size_t *bit_position,
                                     size_t total_bits) {
  uint32_t zeros_count = 0u;

  while (*bit_position < total_bits) {
    uint32_t bit_value =
        ((uint32_t)input[*bit_position >> 3u] >> (7u - (*bit_position & 7u))) &
        1u;

    ++(*bit_position);

    if (bit_value != 0u) {
      break;
    }

    ++zeros_count;
  }

  return zeros_count;
}

/*
 * Builds the unary code word for value with a mask instead of a loop.
 * Returns the code word, with the ones shifted left past a terminating zero.
 */
uint32_t encode_unary_word_branchless(uint32_t value) {
  uint32_t clamped_length = value > UNARY_MAX_ONES ? UNARY_MAX_ONES : value;
  uint32_t ones_mask = (1u << clamped_length) - 1u;

  return ones_mask << 1u;
}

/*
 * Sums the bit length of each value's unary code.
 * Returns the total bit count.
 */
size_t measure_unary_bit_length_sum(const uint32_t *values, size_t length) {
  size_t total_length = 0u;

  for (size_t i = 0; i < length; ++i) {
    total_length += (size_t)values[i] + 1u;
  }

  return total_length;
}

/*
 * Encodes the values as ones-then-zero unary codes, most significant bit first.
 * Returns the number of bits written.
 */
size_t encode_unary_array_msb_first(const uint32_t *values, size_t length,
                                    uint8_t *output,
                                    size_t output_capacity_bytes) {
  for (size_t i = 0; i < output_capacity_bytes; ++i) {
    output[i] = 0u;
  }

  size_t bit_position = 0u;
  size_t output_capacity_bits = output_capacity_bytes * BITS_PER_BYTE;

  for (size_t i = 0; i < length; ++i) {
    bit_position = encode_unary_ones_then_zero(values[i], output, bit_position,
                                               output_capacity_bits);
  }

  return bit_position;
}

/*
 * Decodes ones-then-zero unary codes, most significant bit first.
 * Returns the number of values decoded.
 */
size_t decode_unary_array_msb_first(const uint8_t *input, size_t total_bits,
                                    uint32_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bits && decoded_count < max_count) {
    output[decoded_count++] =
        decode_unary_ones_then_zero(input, &bit_position, total_bits);
  }

  return decoded_count;
}

/*
 * Encodes the values as unary runs, least significant bit first within each
 * byte. Returns the number of bits written.
 */
size_t encode_unary_array_lsb_first(const uint32_t *values, size_t length,
                                    uint8_t *output,
                                    size_t output_capacity_bytes) {
  for (size_t i = 0; i < output_capacity_bytes; ++i) {
    output[i] = 0u;
  }

  size_t bit_position = 0u;
  size_t output_capacity_bits = output_capacity_bytes * BITS_PER_BYTE;

  for (size_t i = 0; i < length; ++i) {
    for (uint32_t k = 0; k < values[i] && bit_position < output_capacity_bits;
         ++k) {
      output[bit_position >> 3u] |= (uint8_t)(1u << (bit_position & 7u));
      ++bit_position;
    }

    if (bit_position < output_capacity_bits) {
      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Decodes unary runs written by encode_unary_array_lsb_first.
 * Returns the number of values decoded.
 */
size_t decode_unary_array_lsb_first(const uint8_t *input, size_t total_bits,
                                    uint32_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bits && decoded_count < max_count) {
    uint32_t run_length = 0u;

    while (bit_position < total_bits) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (bit_position & 7u)) & 1u;

      ++bit_position;

      if (bit_value == 0u) {
        break;
      }

      ++run_length;
    }

    output[decoded_count++] = run_length;
  }

  return decoded_count;
}

/*
 * Runs every unary coder on generated values.
 * Returns an exit code derived from the encoded bits and decoded values.
 */
int main(int argc, char **argv) {
  uint32_t values[SAMPLE_COUNT];
  uint32_t decoded[SAMPLE_COUNT];
  uint8_t encoded[BUFFER_SIZE];
  uint8_t zero_encoded[BUFFER_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    values[i] = (seed + (uint32_t)i * 3u) & 7u;
  }

  for (size_t i = 0; i < BUFFER_SIZE; ++i) {
    zero_encoded[i] = 0u;
  }

  size_t zero_bit_count = 0u;

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    zero_bit_count = encode_unary_zeros_then_one(
        values[i], zero_encoded, zero_bit_count, ZERO_ONE_CAPACITY_BITS);
  }

  size_t zero_bit_position = 0u;
  uint32_t zero_decoded_sum = 0u;

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    zero_decoded_sum += decode_unary_zeros_then_one(
        zero_encoded, &zero_bit_position, zero_bit_count);
  }

  size_t msb_bit_count =
      encode_unary_array_msb_first(values, SAMPLE_COUNT, encoded, BUFFER_SIZE);
  size_t msb_decoded_count = decode_unary_array_msb_first(
      encoded, msb_bit_count, decoded, SAMPLE_COUNT);
  uint32_t checksum =
      zero_decoded_sum ^ (uint32_t)msb_decoded_count ^ decoded[15];

  size_t lsb_bit_count =
      encode_unary_array_lsb_first(values, SAMPLE_COUNT, encoded, BUFFER_SIZE);
  size_t lsb_decoded_count = decode_unary_array_lsb_first(
      encoded, lsb_bit_count, decoded, SAMPLE_COUNT);
  checksum ^= (uint32_t)lsb_decoded_count ^ decoded[23];
  checksum ^= (uint32_t)measure_unary_bit_length_sum(values, SAMPLE_COUNT);
  checksum ^= encode_unary_word_branchless(values[3]);

  return (int)((checksum ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
