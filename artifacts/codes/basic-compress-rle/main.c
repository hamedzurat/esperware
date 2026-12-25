// @esw loop signed array
#include <stddef.h>
#include <stdint.h>

#define RLE_MAX_RUN_LENGTH 255u
#define RLE_ESCAPE_MIN_RUN 3u
#define RLE_ESCAPE_RECORD_SIZE 3u
#define RLE_ESCAPE_BYTE 0xffu
#define RLE_PACKBITS_MAX_RUN 128u
#define RLE_BYTE_VALUE_COUNT 256u
#define BITS_PER_BYTE 8u
#define RLE_SOURCE_LENGTH 64u
#define RLE_ENCODED_CAPACITY 160u
#define RLE_BIT_ENCODED_CAPACITY 520u
#define RLE_DECODED_CAPACITY 64u
#define RLE_BIT_SOURCE_LENGTH 16u

/*
 * Encodes the input as (run length, value) pairs, with runs capped at 255.
 * Returns the number of bytes written.
 */
size_t encode_rle_pairs(const uint8_t *input, size_t input_length,
                        uint8_t *output, size_t output_capacity) {
  size_t input_index = 0u;
  size_t output_index = 0u;

  while (input_index < input_length && output_index + 2u <= output_capacity) {
    uint8_t run_value = input[input_index];
    size_t run_length = 1u;

    while (input_index + run_length < input_length &&
           input[input_index + run_length] == run_value &&
           run_length < RLE_MAX_RUN_LENGTH) {
      ++run_length;
    }

    output[output_index++] = (uint8_t)run_length;
    output[output_index++] = run_value;
    input_index += run_length;
  }

  return output_index;
}

/*
 * Decodes (run length, value) pairs back into bytes.
 * Returns the number of bytes written.
 */
size_t decode_rle_pairs(const uint8_t *input, size_t input_length,
                        uint8_t *output, size_t output_capacity) {
  size_t input_index = 0u;
  size_t output_index = 0u;

  while (input_index + 1u < input_length) {
    uint32_t run_length = input[input_index];
    uint8_t run_value = input[input_index + 1u];

    input_index += 2u;

    for (uint32_t k = 0; k < run_length && output_index < output_capacity;
         ++k) {
      output[output_index++] = run_value;
    }
  }

  return output_index;
}

/*
 * Encodes runs of three or more bytes, and every escape byte, as (escape, run
 * length, value) records. Returns the number of bytes written.
 */
size_t encode_rle_escape(const uint8_t *input, size_t input_length,
                         uint8_t escape_byte, uint8_t *output,
                         size_t output_capacity) {
  size_t input_index = 0u;
  size_t output_index = 0u;

  while (input_index < input_length) {
    uint8_t run_value = input[input_index];
    size_t run_length = 1u;

    while (input_index + run_length < input_length &&
           input[input_index + run_length] == run_value &&
           run_length < RLE_MAX_RUN_LENGTH) {
      ++run_length;
    }

    if (run_length >= RLE_ESCAPE_MIN_RUN || run_value == escape_byte) {
      if (output_index + RLE_ESCAPE_RECORD_SIZE > output_capacity) {
        break;
      }

      output[output_index++] = escape_byte;
      output[output_index++] = (uint8_t)run_length;
      output[output_index++] = run_value;
    } else {
      if (output_index + run_length > output_capacity) {
        break;
      }

      for (size_t k = 0; k < run_length; ++k) {
        output[output_index++] = run_value;
      }
    }

    input_index += run_length;
  }

  return output_index;
}

/*
 * Decodes the escape records produced by encode_rle_escape, copying other bytes
 * through. Returns the number of bytes written.
 */
size_t decode_rle_escape(const uint8_t *input, size_t input_length,
                         uint8_t escape_byte, uint8_t *output,
                         size_t output_capacity) {
  size_t input_index = 0u;
  size_t output_index = 0u;

  while (input_index < input_length && output_index < output_capacity) {
    if (input[input_index] == escape_byte && input_index + 2u < input_length) {
      uint32_t run_length = input[input_index + 1u];
      uint8_t run_value = input[input_index + 2u];

      input_index += RLE_ESCAPE_RECORD_SIZE;

      for (uint32_t k = 0; k < run_length && output_index < output_capacity;
           ++k) {
        output[output_index++] = run_value;
      }
    } else {
      output[output_index++] = input[input_index++];
    }
  }

  return output_index;
}

/*
 * Encodes the input with PackBits: a header byte, then either a repeated value
 * or a literal run. Returns the number of bytes written.
 */
size_t encode_rle_packbits(const uint8_t *input, size_t input_length,
                           uint8_t *output, size_t output_capacity) {
  size_t input_index = 0u;
  size_t output_index = 0u;

  while (input_index < input_length) {
    size_t run_length = 1u;

    while (input_index + run_length < input_length &&
           input[input_index + run_length] == input[input_index] &&
           run_length < RLE_PACKBITS_MAX_RUN) {
      ++run_length;
    }

    if (run_length >= 2u) {
      if (output_index + 2u > output_capacity) {
        break;
      }

      output[output_index++] =
          (uint8_t)(RLE_BYTE_VALUE_COUNT - (run_length - 1u));
      output[output_index++] = input[input_index];
      input_index += run_length;
    } else {
      size_t literal_length = 1u;

      while (input_index + literal_length < input_length &&
             literal_length < RLE_PACKBITS_MAX_RUN &&
             !(input_index + literal_length + 1u < input_length &&
               input[input_index + literal_length] ==
                   input[input_index + literal_length + 1u])) {
        ++literal_length;
      }

      if (output_index + 1u + literal_length > output_capacity) {
        break;
      }

      output[output_index++] = (uint8_t)(literal_length - 1u);

      for (size_t k = 0; k < literal_length; ++k) {
        output[output_index++] = input[input_index + k];
      }

      input_index += literal_length;
    }
  }

  return output_index;
}

/*
 * Decodes PackBits data into bytes.
 * Returns the number of bytes written.
 */
size_t decode_rle_packbits(const uint8_t *input, size_t input_length,
                           uint8_t *output, size_t output_capacity) {
  size_t input_index = 0u;
  size_t output_index = 0u;

  while (input_index < input_length && output_index < output_capacity) {
    uint8_t header = input[input_index++];

    if (header <= RLE_PACKBITS_MAX_RUN - 1u) {
      size_t literal_count = (size_t)header + 1u;

      for (size_t k = 0; k < literal_count && input_index < input_length &&
                         output_index < output_capacity;
           ++k) {
        output[output_index++] = input[input_index++];
      }
    } else if (header > RLE_PACKBITS_MAX_RUN && input_index < input_length) {
      size_t repeat_count = (size_t)(RLE_BYTE_VALUE_COUNT + 1u - header);
      uint8_t run_value = input[input_index++];

      for (size_t k = 0; k < repeat_count && output_index < output_capacity;
           ++k) {
        output[output_index++] = run_value;
      }
    }
  }

  return output_index;
}

/*
 * Encodes the bits of the input, most significant bit first, as alternating run
 * lengths. Returns the number of run bytes written.
 */
size_t encode_rle_binary_bits(const uint8_t *input, size_t byte_count,
                              uint8_t *output, size_t output_capacity) {
  uint32_t current_bit = 0u;
  uint32_t run_length = 0u;
  size_t output_index = 0u;

  for (size_t i = 0; i < byte_count; ++i) {
    for (int bit_index = 7; bit_index >= 0; --bit_index) {
      uint32_t bit_value = ((uint32_t)input[i] >> (uint32_t)bit_index) & 1u;

      if (bit_value == current_bit && run_length < RLE_MAX_RUN_LENGTH) {
        ++run_length;
      } else {
        if (output_index >= output_capacity) {
          return output_index;
        }

        output[output_index++] = (uint8_t)run_length;

        if (bit_value == current_bit) {
          if (output_index >= output_capacity) {
            return output_index;
          }

          output[output_index++] = 0u;
          run_length = 1u;
        } else {
          current_bit = bit_value;
          run_length = 1u;
        }
      }
    }
  }

  if (output_index < output_capacity) {
    output[output_index++] = (uint8_t)run_length;
  }

  return output_index;
}

/*
 * Rebuilds the bit stream from alternating run lengths, most significant bit
 * first. Returns the number of bytes the bit stream occupies.
 */
size_t decode_rle_binary_bits(const uint8_t *run_lengths, size_t run_count,
                              uint8_t *output, size_t byte_capacity) {
  for (size_t i = 0; i < byte_capacity; ++i) {
    output[i] = 0u;
  }

  uint32_t current_bit = 0u;
  size_t bit_position = 0u;
  size_t max_bits = byte_capacity * BITS_PER_BYTE;

  for (size_t i = 0; i < run_count; ++i) {
    for (uint32_t k = 0; k < run_lengths[i] && bit_position < max_bits; ++k) {
      if (current_bit != 0u) {
        output[bit_position >> 3u] |=
            (uint8_t)(1u << (7u - (bit_position & 7u)));
      }

      ++bit_position;
    }

    current_bit ^= 1u;
  }

  return (bit_position + 7u) >> 3u;
}

/*
 * Measures the output size of encode_rle_pairs without writing anything.
 * Returns the encoded size in bytes.
 */
size_t measure_rle_pair_encoded_size(const uint8_t *input,
                                     size_t input_length) {
  size_t input_index = 0u;
  size_t encoded_bytes = 0u;

  while (input_index < input_length) {
    size_t run_length = 1u;

    while (input_index + run_length < input_length &&
           input[input_index + run_length] == input[input_index] &&
           run_length < RLE_MAX_RUN_LENGTH) {
      ++run_length;
    }

    encoded_bytes += 2u;
    input_index += run_length;
  }

  return encoded_bytes;
}

/*
 * Counts the runs of equal bytes in the input.
 * Returns the run count, or 0 for empty input.
 */
size_t count_rle_runs(const uint8_t *input, size_t input_length) {
  if (input_length == 0u) {
    return 0u;
  }

  size_t run_count = 1u;

  for (size_t i = 1u; i < input_length; ++i) {
    if (input[i] != input[i - 1u]) {
      ++run_count;
    }
  }

  return run_count;
}

/*
 * Finds the longest run of equal bytes in the input.
 * Returns the longest run length, or 0 for empty input.
 */
size_t measure_rle_max_run_length(const uint8_t *input, size_t input_length) {
  if (input_length == 0u) {
    return 0u;
  }

  const uint8_t *end_pointer = input + input_length;
  size_t max_run = 1u;
  size_t current_run = 1u;

  for (const uint8_t *cursor = input + 1; cursor != end_pointer; ++cursor) {
    current_run = (*cursor == *(cursor - 1)) ? current_run + 1u : 1u;

    if (current_run > max_run) {
      max_run = current_run;
    }
  }

  return max_run;
}

/*
 * Replaces each byte with its difference from the previous byte, modulo 256.
 * Returns the number of bytes written, or 0 if the output is too small.
 */
size_t encode_byte_deltas(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity) {
  if (input_length == 0u || output_capacity < input_length) {
    return 0u;
  }

  output[0] = input[0];

  for (size_t i = 1u; i < input_length; ++i) {
    output[i] = (uint8_t)(input[i] - input[i - 1u]);
  }

  return input_length;
}

/*
 * Rebuilds bytes from the differences written by encode_byte_deltas.
 * Returns the number of bytes written, or 0 if the output is too small.
 */
size_t decode_byte_deltas(const uint8_t *deltas, size_t delta_count,
                          uint8_t *output, size_t output_capacity) {
  if (delta_count == 0u || output_capacity < delta_count) {
    return 0u;
  }

  uint8_t running_value = deltas[0];

  output[0] = running_value;

  for (size_t i = 1u; i < delta_count; ++i) {
    running_value = (uint8_t)(running_value + deltas[i]);
    output[i] = running_value;
  }

  return delta_count;
}

/*
 * Runs every run-length encoder and decoder on generated input.
 * Returns an exit code derived from the decoded bytes and the run measurements.
 */
int main(int argc, char **argv) {
  uint8_t source[RLE_SOURCE_LENGTH];
  uint8_t encoded[RLE_ENCODED_CAPACITY];
  uint8_t decoded[RLE_DECODED_CAPACITY];
  uint8_t bit_encoded[RLE_BIT_ENCODED_CAPACITY];
  uint8_t bit_decoded[RLE_DECODED_CAPACITY];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < RLE_SOURCE_LENGTH; ++i) {
    source[i] = (uint8_t)((seed + (uint32_t)(i / 3u)) & 0x0fu);
  }

  uint32_t checksum = 0u;

  size_t pair_encoded_length = encode_rle_pairs(source, RLE_SOURCE_LENGTH,
                                                encoded, RLE_ENCODED_CAPACITY);
  checksum ^= (uint32_t)decode_rle_pairs(encoded, pair_encoded_length, decoded,
                                         RLE_DECODED_CAPACITY) ^
              decoded[17];

  size_t escape_encoded_length =
      encode_rle_escape(source, RLE_SOURCE_LENGTH, RLE_ESCAPE_BYTE, encoded,
                        RLE_ENCODED_CAPACITY);
  checksum ^= (uint32_t)decode_rle_escape(encoded, escape_encoded_length,
                                          RLE_ESCAPE_BYTE, decoded,
                                          RLE_DECODED_CAPACITY) ^
              decoded[31];

  size_t packbits_encoded_length = encode_rle_packbits(
      source, RLE_SOURCE_LENGTH, encoded, RLE_ENCODED_CAPACITY);
  checksum ^= (uint32_t)decode_rle_packbits(encoded, packbits_encoded_length,
                                            decoded, RLE_DECODED_CAPACITY) ^
              decoded[47];

  size_t bit_run_count = encode_rle_binary_bits(
      source, RLE_BIT_SOURCE_LENGTH, bit_encoded, RLE_BIT_ENCODED_CAPACITY);
  checksum ^=
      (uint32_t)decode_rle_binary_bits(bit_encoded, bit_run_count, bit_decoded,
                                       RLE_BIT_SOURCE_LENGTH) ^
      bit_decoded[5];

  checksum ^=
      (uint32_t)measure_rle_pair_encoded_size(source, RLE_SOURCE_LENGTH);
  checksum ^= (uint32_t)count_rle_runs(source, RLE_SOURCE_LENGTH);
  checksum ^= (uint32_t)measure_rle_max_run_length(source, RLE_SOURCE_LENGTH);

  uint8_t delta_bytes[RLE_SOURCE_LENGTH];
  uint8_t delta_restored[RLE_SOURCE_LENGTH];
  size_t delta_encoded_length = encode_byte_deltas(
      source, RLE_SOURCE_LENGTH, delta_bytes, RLE_SOURCE_LENGTH);
  size_t delta_decoded_length = decode_byte_deltas(
      delta_bytes, delta_encoded_length, delta_restored, RLE_SOURCE_LENGTH);

  return (int)((checksum ^ (uint32_t)delta_decoded_length ^
                (uint32_t)(delta_decoded_length > 0u ? delta_restored[0] : 0u) ^
                (uint32_t)(argv[0][0] == 0)) &
               0x7fu);
}
