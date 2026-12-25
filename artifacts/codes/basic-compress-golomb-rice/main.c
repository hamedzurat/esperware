// @esw loop signed array struct bits
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 32u
#define GOLOMB_VALUE_COUNT 16u
#define GOLOMB_DIVISOR 5u
#define VALUE_MASK 0x1fu
#define VALUE_BIAS 16
#define BUFFER_BYTE_COUNT 128u
#define BUFFER_BIT_COUNT (BUFFER_BYTE_COUNT * 8u)
#define MAX_RICE_PARAMETER 16u
#define MAX_SWEEP_PARAMETER 6u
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
 * Returns the number of bits Rice coding uses for value with the given
 * parameter.
 */
uint32_t rice_bit_length(uint32_t value, uint32_t rice_parameter) {
  return (value >> rice_parameter) + 1u + rice_parameter;
}

/*
 * Writes value as a Rice code: a unary quotient followed by the low
 * rice_parameter bits.
 */
void rice_encode_word(BitWriter *bit_writer, uint32_t value,
                      uint32_t rice_parameter) {
  uint32_t quotient = value >> rice_parameter;
  uint32_t remainder = value & ((1u << rice_parameter) - 1u);

  for (uint32_t i = 0; i < quotient; ++i) {
    bit_writer_put_bit(bit_writer, 1u);
  }

  bit_writer_put_bit(bit_writer, 0u);
  for (int i = (int)rice_parameter - 1; i >= 0; --i) {
    bit_writer_put_bit(bit_writer, (remainder >> (uint32_t)i) & 1u);
  }
}

/*
 * Reads one Rice code and returns the value it encodes.
 */
uint32_t rice_decode_word(BitReader *bit_reader, uint32_t rice_parameter) {
  uint32_t quotient = 0u;
  while (bit_reader->bit_position < bit_reader->total_bits &&
         bit_reader_get_bit(bit_reader) != 0u) {
    ++quotient;
  }

  uint32_t remainder = 0u;
  for (uint32_t i = 0; i < rice_parameter; ++i) {
    remainder = (remainder << 1u) | bit_reader_get_bit(bit_reader);
  }

  return (quotient << rice_parameter) | remainder;
}

/*
 * Rice encodes every input value into output, then returns the number of bits
 * written.
 */
size_t rice_encode_stream(const uint32_t *input, size_t count,
                          uint32_t rice_parameter, uint8_t *output,
                          size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  BitWriter bit_writer = {output, capacity_bytes * 8u, 0u};
  for (size_t i = 0; i < count; ++i) {
    rice_encode_word(&bit_writer, input[i], rice_parameter);
  }

  return bit_writer.bit_position;
}

/*
 * Rice decodes values from the input until the bits run out or max_count is
 * reached. Returns the number of values decoded.
 */
size_t rice_decode_stream(const uint8_t *input, size_t total_bits,
                          uint32_t rice_parameter, uint32_t *output,
                          size_t max_count) {
  BitReader bit_reader = {input, total_bits, 0u};
  size_t decoded_count = 0u;

  while (bit_reader.bit_position < bit_reader.total_bits &&
         decoded_count < max_count) {
    output[decoded_count] = rice_decode_word(&bit_reader, rice_parameter);
    ++decoded_count;
  }

  return decoded_count;
}

/*
 * Returns the Rice parameter closest to the mean of the values, capped at
 * MAX_RICE_PARAMETER.
 */
uint32_t rice_choose_parameter_from_mean(const uint32_t *input, size_t count) {
  if (count == 0u) {
    return 0u;
  }

  uint64_t total = 0u;
  for (size_t i = 0; i < count; ++i) {
    total += input[i];
  }

  uint64_t mean_value = total / count;
  uint32_t rice_parameter = 0u;

  while (mean_value > 1u && rice_parameter < MAX_RICE_PARAMETER) {
    mean_value >>= 1u;
    ++rice_parameter;
  }

  return rice_parameter;
}

/*
 * Writes value as a truncated Golomb code with the given divisor.
 * The remainder uses one bit fewer for the smaller codes, as in truncated
 * binary.
 */
void golomb_encode_truncated(BitWriter *bit_writer, uint32_t value,
                             uint32_t divisor) {
  uint32_t quotient = value / divisor;
  uint32_t remainder = value % divisor;

  for (uint32_t i = 0; i < quotient; ++i) {
    bit_writer_put_bit(bit_writer, 1u);
  }

  bit_writer_put_bit(bit_writer, 0u);

  uint32_t bit_count = 0u;
  uint32_t shifted_divisor = divisor;
  while (shifted_divisor > 1u) {
    shifted_divisor >>= 1u;
    ++bit_count;
  }

  if ((1u << bit_count) < divisor) {
    ++bit_count;
  }

  uint32_t cutoff = (1u << bit_count) - divisor;
  if (remainder < cutoff) {
    for (int i = (int)bit_count - 2; i >= 0; --i) {
      bit_writer_put_bit(bit_writer, (remainder >> (uint32_t)i) & 1u);
    }
  } else {
    uint32_t extended_remainder = remainder + cutoff;
    for (int i = (int)bit_count - 1; i >= 0; --i) {
      bit_writer_put_bit(bit_writer, (extended_remainder >> (uint32_t)i) & 1u);
    }
  }
}

/*
 * Reads one truncated Golomb code with the given divisor and returns the value
 * it encodes.
 */
uint32_t golomb_decode_truncated(BitReader *bit_reader, uint32_t divisor) {
  uint32_t quotient = 0u;
  while (bit_reader->bit_position < bit_reader->total_bits &&
         bit_reader_get_bit(bit_reader) != 0u) {
    ++quotient;
  }

  uint32_t bit_count = 0u;
  uint32_t shifted_divisor = divisor;
  while (shifted_divisor > 1u) {
    shifted_divisor >>= 1u;
    ++bit_count;
  }

  if ((1u << bit_count) < divisor) {
    ++bit_count;
  }

  uint32_t cutoff = (1u << bit_count) - divisor;
  uint32_t remainder = 0u;
  for (uint32_t i = 0; i + 1u < bit_count; ++i) {
    remainder = (remainder << 1u) | bit_reader_get_bit(bit_reader);
  }

  if (remainder >= cutoff) {
    remainder = ((remainder << 1u) | bit_reader_get_bit(bit_reader)) - cutoff;
  }

  return quotient * divisor + remainder;
}

/*
 * Zigzag maps each signed value to an unsigned value, then Rice encodes it.
 * Returns the number of bits written.
 */
size_t rice_encode_signed_zigzag(const int32_t *input, size_t count,
                                 uint32_t rice_parameter, uint8_t *output,
                                 size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  BitWriter bit_writer = {output, capacity_bytes * 8u, 0u};
  for (size_t i = 0; i < count; ++i) {
    uint32_t unsigned_value = (uint32_t)input[i];
    uint32_t zigzag_value =
        (unsigned_value << 1u) ^ (0u - (unsigned_value >> 31u));

    rice_encode_word(&bit_writer, zigzag_value, rice_parameter);
  }

  return bit_writer.bit_position;
}

/*
 * Rice decodes zigzag values and maps each one back to a signed value.
 * Returns the number of values decoded.
 */
size_t rice_decode_signed_zigzag(const uint8_t *input, size_t total_bits,
                                 uint32_t rice_parameter, int32_t *output,
                                 size_t max_count) {
  BitReader bit_reader = {input, total_bits, 0u};
  size_t decoded_count = 0u;

  while (bit_reader.bit_position < bit_reader.total_bits &&
         decoded_count < max_count) {
    uint32_t zigzag_value = rice_decode_word(&bit_reader, rice_parameter);

    output[decoded_count] =
        (int32_t)((zigzag_value >> 1u) ^ (0u - (zigzag_value & 1u)));
    ++decoded_count;
  }

  return decoded_count;
}

/*
 * Tries every Rice parameter from 0 to max_parameter and returns the smallest
 * total bit count.
 */
size_t rice_best_parameter_sweep(const uint32_t *input, size_t count,
                                 uint32_t max_parameter) {
  size_t best_bit_count = 0u;

  for (uint32_t rice_parameter = 0; rice_parameter <= max_parameter;
       ++rice_parameter) {
    size_t total_bit_count = 0u;
    for (size_t i = 0; i < count; ++i) {
      total_bit_count += rice_bit_length(input[i], rice_parameter);
    }

    if (rice_parameter == 0u || total_bit_count < best_bit_count) {
      best_bit_count = total_bit_count;
    }
  }

  return best_bit_count;
}

/*
 * Runs every Rice and Golomb codec on generated values.
 * Returns an exit code derived from the encoded lengths and decoded values.
 */
int main(int argc, char **argv) {
  uint32_t values[VALUE_COUNT];
  int32_t signed_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = (seed + (uint32_t)i * 5u) & VALUE_MASK;
    signed_values[i] = (int32_t)values[i] - VALUE_BIAS;
  }

  uint8_t buffer[BUFFER_BYTE_COUNT];
  uint32_t decoded_values[VALUE_COUNT];
  uint32_t rice_parameter =
      rice_choose_parameter_from_mean(values, VALUE_COUNT);
  size_t rice_bit_count = rice_encode_stream(
      values, VALUE_COUNT, rice_parameter, buffer, BUFFER_BYTE_COUNT);
  size_t rice_decoded_count = rice_decode_stream(
      buffer, rice_bit_count, rice_parameter, decoded_values, VALUE_COUNT);
  uint32_t result_digest = rice_parameter ^ (uint32_t)rice_bit_count ^
                           (uint32_t)rice_decoded_count ^ decoded_values[17];

  for (size_t i = 0; i < BUFFER_BYTE_COUNT; ++i) {
    buffer[i] = 0u;
  }

  BitWriter golomb_writer = {buffer, BUFFER_BIT_COUNT, 0u};
  for (size_t i = 0; i < GOLOMB_VALUE_COUNT; ++i) {
    golomb_encode_truncated(&golomb_writer, values[i], GOLOMB_DIVISOR);
  }

  BitReader golomb_reader = {buffer, golomb_writer.bit_position, 0u};
  for (size_t i = 0; i < GOLOMB_VALUE_COUNT; ++i) {
    result_digest ^= golomb_decode_truncated(&golomb_reader, GOLOMB_DIVISOR);
  }

  int32_t signed_decoded_values[VALUE_COUNT];
  size_t zigzag_bit_count = rice_encode_signed_zigzag(
      signed_values, VALUE_COUNT, 2u, buffer, BUFFER_BYTE_COUNT);
  size_t zigzag_decoded_count = rice_decode_signed_zigzag(
      buffer, zigzag_bit_count, 2u, signed_decoded_values, VALUE_COUNT);
  result_digest ^=
      (uint32_t)zigzag_decoded_count ^ (uint32_t)signed_decoded_values[9];

  result_digest ^= (uint32_t)rice_best_parameter_sweep(values, VALUE_COUNT,
                                                       MAX_SWEEP_PARAMETER);
  return (int)((result_digest ^ (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
