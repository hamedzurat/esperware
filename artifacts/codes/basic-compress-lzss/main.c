// @esw loop array
#include <stddef.h>
#include <stdint.h>

#define SOURCE_LENGTH 48u
#define RING_SIZE 32u
#define RING_MASK 0x1fu
#define WINDOW_SIZE 32u
#define MIN_MATCH_LENGTH 3u
#define MAX_MATCH_LENGTH 18u
#define FLAG_BIT_COUNT 8u
#define OFFSET_MASK 0x0fffu
#define LENGTH_FIELD_MASK 0x0fu
#define ENCODED_CAPACITY 96u
#define DECODE_CAPACITY 64u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns 1 when a match of match_length is long enough to store as a token,
 * otherwise 0.
 */
uint32_t lzss_is_match_profitable(size_t match_length,
                                  size_t minimum_match_length) {
  return (uint32_t)(match_length >= minimum_match_length);
}

/*
 * Packs an offset and a length into a 16-bit token, with the length stored
 * relative to the minimum.
 */
uint16_t lzss_pack_token(uint16_t offset, uint16_t length,
                         uint16_t minimum_match_length) {
  uint16_t length_field =
      (uint16_t)((length - minimum_match_length) & LENGTH_FIELD_MASK);

  return (uint16_t)(((offset & OFFSET_MASK) << 4u) | length_field);
}

/*
 * Returns the offset stored in a packed token.
 */
uint16_t lzss_unpack_offset(uint16_t packed_token) {
  return (uint16_t)(packed_token >> 4u);
}

/*
 * Returns the match length stored in a packed token.
 */
uint16_t lzss_unpack_length(uint16_t packed_token,
                            uint16_t minimum_match_length) {
  return (uint16_t)((packed_token & LENGTH_FIELD_MASK) + minimum_match_length);
}

/*
 * Finds the longest match in the window before position by scanning every
 * earlier start. Stores the offset in out_offset and returns the match length.
 */
size_t lzss_find_linear_window(const uint8_t *input, size_t length,
                               size_t position, size_t window_size,
                               uint16_t *out_offset) {
  size_t start = position > window_size ? position - window_size : 0u;
  size_t best_length = 0;
  size_t best_offset = 0;
  size_t max_length = length - position;

  if (max_length > MAX_MATCH_LENGTH) {
    max_length = MAX_MATCH_LENGTH;
  }

  for (size_t i = start; i < position; ++i) {
    size_t match_length = 0;

    while (match_length < max_length &&
           input[i + match_length] == input[position + match_length]) {
      match_length++;
    }

    if (match_length > best_length) {
      best_length = match_length;
      best_offset = position - i;
    }
  }

  *out_offset = (uint16_t)best_offset;
  return best_length;
}

/*
 * Finds the longest match between the ring buffer history and the source, using
 * the ring mask for wrapping. Stores the offset in out_offset and returns the
 * match length.
 */
size_t lzss_find_ring_window(const uint8_t *ring_buffer, size_t window_mask,
                             size_t position_index, const uint8_t *source,
                             size_t remaining_length, uint16_t *out_offset) {
  size_t best_length = 0;
  size_t best_offset = 0;
  size_t limit =
      remaining_length > MAX_MATCH_LENGTH ? MAX_MATCH_LENGTH : remaining_length;

  for (size_t distance = 1u; distance <= window_mask; ++distance) {
    size_t base_index = (position_index - distance) & window_mask;
    size_t match_length = 0;

    while (match_length < limit &&
           ring_buffer[(base_index + match_length) & window_mask] ==
               source[match_length]) {
      match_length++;
    }

    if (match_length > best_length) {
      best_length = match_length;
      best_offset = distance;
    }
  }

  *out_offset = (uint16_t)best_offset;
  return best_length;
}

/*
 * Encodes the input in groups of eight items, with a flag byte whose bits are
 * set from the least significant bit. Returns the number of output bytes
 * written.
 */
size_t lzss_encode_flag_lsb(const uint8_t *input, size_t length,
                            uint8_t *output, size_t capacity) {
  size_t position = 0;
  size_t output_position = 0;

  while (position < length && output_position + 1u < capacity) {
    size_t flag_position = output_position++;
    uint8_t flag_byte = 0u;

    for (uint32_t bit = 0u; bit < FLAG_BIT_COUNT && position < length; ++bit) {
      uint16_t offset = 0u;
      size_t match_length = lzss_find_linear_window(input, length, position,
                                                    WINDOW_SIZE, &offset);

      if (lzss_is_match_profitable(match_length, MIN_MATCH_LENGTH) &&
          output_position + 2u <= capacity) {
        uint16_t packed_token =
            lzss_pack_token(offset, (uint16_t)match_length, MIN_MATCH_LENGTH);

        output[output_position++] = (uint8_t)(packed_token >> 8u);
        output[output_position++] = (uint8_t)(packed_token & 0xffu);
        position += match_length;
      } else if (output_position < capacity) {
        flag_byte = (uint8_t)(flag_byte | (uint8_t)(1u << bit));
        output[output_position++] = input[position++];
      }
    }

    output[flag_position] = flag_byte;
  }

  return output_position;
}

/*
 * Encodes the input in groups of eight items, with a flag byte whose bits are
 * set from the most significant bit. Returns the number of output bytes
 * written.
 */
size_t lzss_encode_flag_msb(const uint8_t *input, size_t length,
                            uint8_t *output, size_t capacity) {
  size_t position = 0;
  size_t output_position = 0;

  while (position < length && output_position + 1u < capacity) {
    size_t flag_position = output_position++;
    uint8_t flag_byte = 0u;

    for (uint32_t bit = 0u; bit < FLAG_BIT_COUNT && position < length; ++bit) {
      uint16_t offset = 0u;
      size_t match_length = lzss_find_linear_window(input, length, position,
                                                    WINDOW_SIZE, &offset);

      if (lzss_is_match_profitable(match_length, MIN_MATCH_LENGTH) &&
          output_position + 2u <= capacity) {
        uint16_t packed_token =
            lzss_pack_token(offset, (uint16_t)match_length, MIN_MATCH_LENGTH);

        output[output_position++] = (uint8_t)(packed_token >> 8u);
        output[output_position++] = (uint8_t)(packed_token & 0xffu);
        position += match_length;
      } else if (output_position < capacity) {
        flag_byte = (uint8_t)(flag_byte | (uint8_t)(0x80u >> bit));
        output[output_position++] = input[position++];
      }
    }

    output[flag_position] = flag_byte;
  }

  return output_position;
}

/*
 * Decodes a stream written by lzss_encode_flag_lsb, reading flag bits from the
 * least significant bit. Returns the number of output bytes written.
 */
size_t lzss_decode_flag_lsb(const uint8_t *input, size_t input_length,
                            uint8_t *output, size_t capacity) {
  size_t input_position = 0;
  size_t output_position = 0;

  while (input_position < input_length && output_position < capacity) {
    uint8_t flag_byte = input[input_position++];

    for (uint32_t bit = 0u;
         bit < FLAG_BIT_COUNT && input_position < input_length &&
         output_position < capacity;
         ++bit) {
      if ((flag_byte & (1u << bit)) != 0u) {
        output[output_position++] = input[input_position++];
      } else if (input_position + 1u < input_length) {
        uint16_t packed_token =
            (uint16_t)(((uint16_t)input[input_position] << 8u) |
                       (uint16_t)input[input_position + 1u]);
        input_position += 2u;

        uint16_t offset = lzss_unpack_offset(packed_token);
        uint16_t match_length =
            lzss_unpack_length(packed_token, MIN_MATCH_LENGTH);

        for (uint16_t j = 0; j < match_length && output_position < capacity;
             ++j) {
          output[output_position] = (offset > 0u && offset <= output_position)
                                        ? output[output_position - offset]
                                        : 0u;
          output_position++;
        }
      }
    }
  }

  return output_position;
}

/*
 * Decodes a stream written by lzss_encode_flag_msb, reading flag bits from the
 * most significant bit. Returns the number of output bytes written.
 */
size_t lzss_decode_flag_msb(const uint8_t *input, size_t input_length,
                            uint8_t *output, size_t capacity) {
  size_t input_position = 0;
  size_t output_position = 0;

  while (input_position < input_length && output_position < capacity) {
    uint8_t flag_byte = input[input_position++];

    for (uint32_t bit = 0u;
         bit < FLAG_BIT_COUNT && input_position < input_length &&
         output_position < capacity;
         ++bit) {
      if ((flag_byte & (0x80u >> bit)) != 0u) {
        output[output_position++] = input[input_position++];
      } else if (input_position + 1u < input_length) {
        uint16_t packed_token =
            (uint16_t)(((uint16_t)input[input_position] << 8u) |
                       (uint16_t)input[input_position + 1u]);
        input_position += 2u;

        uint16_t offset = lzss_unpack_offset(packed_token);
        uint16_t match_length =
            lzss_unpack_length(packed_token, MIN_MATCH_LENGTH);

        for (uint16_t j = 0; j < match_length && output_position < capacity;
             ++j) {
          output[output_position] = (offset > 0u && offset <= output_position)
                                        ? output[output_position - offset]
                                        : 0u;
          output_position++;
        }
      }
    }
  }

  return output_position;
}

/*
 * Returns the coded length as a 8.8 fixed-point fraction of the raw length, or
 * 0 when raw_length is 0.
 */
uint32_t lzss_estimate_ratio_q8(size_t raw_length, size_t coded_length) {
  if (raw_length == 0u) {
    return 0u;
  }

  return (uint32_t)(((uint64_t)coded_length << 8u) / raw_length);
}

/*
 * Runs every LZSS search, encoder and decoder on generated bytes.
 * Returns an exit code derived from the match results and decoded bytes.
 */
int main(int argc, char **argv) {
  uint8_t source[SOURCE_LENGTH];
  uint8_t ring_buffer[RING_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SOURCE_LENGTH; ++i) {
    source[i] = (uint8_t)((seed + (uint32_t)(i % 6u)) & 0x1fu);
  }

  for (size_t i = 0; i < RING_SIZE; ++i) {
    ring_buffer[i] = source[i];
  }

  uint16_t linear_offset = 0;
  uint16_t ring_offset = 0;
  size_t linear_length = lzss_find_linear_window(source, SOURCE_LENGTH, 18u,
                                                 RING_SIZE, &linear_offset);
  size_t ring_length = lzss_find_ring_window(ring_buffer, RING_MASK, 18u,
                                             source + 18u, 30u, &ring_offset);

  size_t packed_length =
      linear_length >= MIN_MATCH_LENGTH ? linear_length : MIN_MATCH_LENGTH;
  uint16_t packed_token =
      lzss_pack_token(linear_offset, (uint16_t)packed_length, MIN_MATCH_LENGTH);
  uint16_t unpacked_offset = lzss_unpack_offset(packed_token);
  uint16_t unpacked_length = lzss_unpack_length(packed_token, MIN_MATCH_LENGTH);
  uint32_t profitable =
      lzss_is_match_profitable(linear_length, MIN_MATCH_LENGTH);

  uint8_t encoded_lsb[ENCODED_CAPACITY];
  uint8_t encoded_msb[ENCODED_CAPACITY];
  size_t lsb_encoded_size = lzss_encode_flag_lsb(source, SOURCE_LENGTH,
                                                 encoded_lsb, ENCODED_CAPACITY);
  size_t msb_encoded_size = lzss_encode_flag_msb(source, SOURCE_LENGTH,
                                                 encoded_msb, ENCODED_CAPACITY);

  uint8_t decoded_lsb[DECODE_CAPACITY];
  uint8_t decoded_msb[DECODE_CAPACITY];
  size_t lsb_decoded_size = lzss_decode_flag_lsb(encoded_lsb, lsb_encoded_size,
                                                 decoded_lsb, DECODE_CAPACITY);
  size_t msb_decoded_size = lzss_decode_flag_msb(encoded_msb, msb_encoded_size,
                                                 decoded_msb, DECODE_CAPACITY);

  uint32_t ratio_q8 = lzss_estimate_ratio_q8(SOURCE_LENGTH, lsb_encoded_size);
  uint32_t result_digest =
      (uint32_t)(linear_length ^ ring_length ^ lsb_encoded_size ^
                 msb_encoded_size ^ lsb_decoded_size ^ msb_decoded_size) ^
      ring_offset ^ unpacked_offset ^ unpacked_length ^ profitable ^ ratio_q8 ^
      decoded_lsb[0] ^ decoded_msb[0] ^ (uint32_t)(argv[0][0] == 0);

  return (int)(result_digest & EXIT_CODE_MASK);
}
