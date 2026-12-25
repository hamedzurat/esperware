// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 32u
#define VALUE_MASK 0x3fu
#define BUFFER_BYTE_COUNT 128u
#define BUFFER_BIT_COUNT (BUFFER_BYTE_COUNT * 8u)
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint8_t *buffer;
  size_t capacity_bits;
  size_t bit_position;
} BitWriter;

typedef struct {
  const uint8_t *buffer;
  size_t total_bits;
  size_t bit_position;
} BitReader;

/*
 * Writes one bit at the current position, if the writer still has room.
 */
static void bit_writer_put_bit(BitWriter *bit_writer, uint32_t bit) {
  if (bit_writer->bit_position < bit_writer->capacity_bits) {
    if (bit != 0u) {
      bit_writer->buffer[bit_writer->bit_position >> 3u] |=
          (uint8_t)(1u << (7u - (bit_writer->bit_position & 0x7u)));
    }

    ++bit_writer->bit_position;
  }
}

/*
 * Reads one bit at the current position.
 * Returns 0 once the reader has passed the last bit.
 */
static uint32_t bit_reader_get_bit(BitReader *bit_reader) {
  if (bit_reader->bit_position >= bit_reader->total_bits) {
    return 0u;
  }

  uint32_t bit =
      ((uint32_t)bit_reader->buffer[bit_reader->bit_position >> 3u] >>
       (7u - (bit_reader->bit_position & 0x7u))) &
      1u;
  ++bit_reader->bit_position;
  return bit;
}

/*
 * Returns the position of the highest set bit, or 0 for values below 2.
 */
uint32_t gamma_floor_log2(uint32_t value) {
  uint32_t shift_count = 0u;

  while (value > 1u) {
    value >>= 1u;
    ++shift_count;
  }

  return shift_count;
}

/*
 * Returns the number of bits in the gamma code of value, or 0 when value is 0.
 */
uint32_t gamma_bit_length(uint32_t value) {
  if (value == 0u) {
    return 0u;
  }

  return 2u * gamma_floor_log2(value) + 1u;
}

/*
 * Writes the gamma code of value. Writes nothing when value is 0.
 */
void gamma_encode_word(BitWriter *bit_writer, uint32_t value) {
  if (value == 0u) {
    return;
  }

  uint32_t exponent = gamma_floor_log2(value);

  for (uint32_t i = 0; i < exponent; ++i) {
    bit_writer_put_bit(bit_writer, 0u);
  }

  for (int i = (int)exponent; i >= 0; --i) {
    bit_writer_put_bit(bit_writer, (value >> (uint32_t)i) & 1u);
  }
}

/*
 * Reads one gamma code and returns the value it encodes.
 */
uint32_t gamma_decode_word(BitReader *bit_reader) {
  uint32_t zero_count = 0u;

  while (bit_reader->bit_position < bit_reader->total_bits &&
         bit_reader_get_bit(bit_reader) == 0u) {
    ++zero_count;
  }

  uint32_t decoded_value = 1u;
  for (uint32_t i = 0; i < zero_count; ++i) {
    decoded_value = (decoded_value << 1u) | bit_reader_get_bit(bit_reader);
  }

  return decoded_value;
}

/*
 * Stores the bit length of value in out_length and returns value.
 */
uint64_t gamma_pack_codeword(uint32_t value, uint32_t *out_length) {
  uint32_t exponent = gamma_floor_log2(value);

  *out_length = 2u * exponent + 1u;
  return (uint64_t)value;
}

/*
 * Gamma encodes every input value into output, then returns the number of bits
 * written.
 */
size_t gamma_encode_stream(const uint32_t *input, size_t count, uint8_t *output,
                           size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  BitWriter bit_writer = {output, capacity_bytes * 8u, 0u};
  for (size_t i = 0; i < count; ++i) {
    gamma_encode_word(&bit_writer, input[i]);
  }

  return bit_writer.bit_position;
}

/*
 * Gamma decodes values from the input until the bits run out or max_count is
 * reached. Returns the number of values decoded.
 */
size_t gamma_decode_stream(const uint8_t *input, size_t total_bits,
                           uint32_t *output, size_t max_count) {
  BitReader bit_reader = {input, total_bits, 0u};
  size_t decoded_count = 0u;

  while (bit_reader.bit_position < bit_reader.total_bits &&
         decoded_count < max_count) {
    output[decoded_count] = gamma_decode_word(&bit_reader);
    ++decoded_count;
  }

  return decoded_count;
}

/*
 * Gamma encodes every input value plus one, so that zero can be encoded.
 * Returns the number of bits written.
 */
size_t gamma_encode_zero_based(const uint32_t *input, size_t count,
                               uint8_t *output, size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  BitWriter bit_writer = {output, capacity_bytes * 8u, 0u};
  for (size_t i = 0; i < count; ++i) {
    gamma_encode_word(&bit_writer, input[i] + 1u);
  }

  return bit_writer.bit_position;
}

/*
 * Gamma decodes values and subtracts one from each, undoing
 * gamma_encode_zero_based. Returns the number of values decoded.
 */
size_t gamma_decode_zero_based(const uint8_t *input, size_t total_bits,
                               uint32_t *output, size_t max_count) {
  BitReader bit_reader = {input, total_bits, 0u};
  size_t decoded_count = 0u;

  while (bit_reader.bit_position < bit_reader.total_bits &&
         decoded_count < max_count) {
    uint32_t decoded_value = gamma_decode_word(&bit_reader);

    output[decoded_count] = decoded_value > 0u ? decoded_value - 1u : 0u;
    ++decoded_count;
  }

  return decoded_count;
}

/*
 * Writes the Elias delta code of value. Writes nothing when value is 0.
 */
void elias_delta_encode_word(BitWriter *bit_writer, uint32_t value) {
  if (value == 0u) {
    return;
  }

  uint32_t exponent = gamma_floor_log2(value);

  gamma_encode_word(bit_writer, exponent + 1u);
  for (int i = (int)exponent - 1; i >= 0; --i) {
    bit_writer_put_bit(bit_writer, (value >> (uint32_t)i) & 1u);
  }
}

/*
 * Reads one Elias delta code and returns the value it encodes.
 */
uint32_t elias_delta_decode_word(BitReader *bit_reader) {
  uint32_t exponent = gamma_decode_word(bit_reader) - 1u;
  uint32_t decoded_value = 1u;

  for (uint32_t i = 0; i < exponent; ++i) {
    decoded_value = (decoded_value << 1u) | bit_reader_get_bit(bit_reader);
  }

  return decoded_value;
}

/*
 * Returns the total gamma code length, in bits, of all input values.
 */
size_t gamma_stream_bit_count(const uint32_t *input, size_t count) {
  size_t total_bit_count = 0u;

  for (size_t i = 0; i < count; ++i) {
    total_bit_count += gamma_bit_length(input[i]);
  }

  return total_bit_count;
}

/*
 * Runs every gamma and Elias delta codec on generated values.
 * Returns an exit code derived from the encoded lengths and decoded values.
 */
int main(int argc, char **argv) {
  uint32_t values[VALUE_COUNT];
  uint32_t zero_based_values[VALUE_COUNT];
  uint8_t buffer[BUFFER_BYTE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 3u;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = 1u + ((seed + (uint32_t)i * 7u) & VALUE_MASK);
    zero_based_values[i] = (seed + (uint32_t)i * 11u) & VALUE_MASK;
  }

  uint32_t decoded_values[VALUE_COUNT];
  uint32_t codeword_length = 0u;
  uint64_t codeword = gamma_pack_codeword(values[5], &codeword_length);
  size_t encoded_bit_count =
      gamma_encode_stream(values, VALUE_COUNT, buffer, BUFFER_BYTE_COUNT);
  size_t decoded_count = gamma_decode_stream(buffer, encoded_bit_count,
                                             decoded_values, VALUE_COUNT);

  uint32_t result_digest = (uint32_t)codeword ^ codeword_length ^
                           (uint32_t)encoded_bit_count ^
                           (uint32_t)decoded_count ^ decoded_values[19];

  size_t zero_based_bit_count = gamma_encode_zero_based(
      zero_based_values, VALUE_COUNT, buffer, BUFFER_BYTE_COUNT);
  size_t zero_based_decoded_count = gamma_decode_zero_based(
      buffer, zero_based_bit_count, decoded_values, VALUE_COUNT);
  result_digest ^= (uint32_t)zero_based_bit_count ^
                   (uint32_t)zero_based_decoded_count ^ decoded_values[11];

  for (size_t i = 0; i < BUFFER_BYTE_COUNT; ++i) {
    buffer[i] = 0u;
  }

  BitWriter delta_writer = {buffer, BUFFER_BIT_COUNT, 0u};
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    elias_delta_encode_word(&delta_writer, values[i]);
  }

  BitReader delta_reader = {buffer, delta_writer.bit_position, 0u};
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    result_digest ^= elias_delta_decode_word(&delta_reader);
  }

  result_digest ^= (uint32_t)gamma_stream_bit_count(values, VALUE_COUNT);
  return (int)((result_digest ^ (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
