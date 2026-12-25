// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define RANGE_BOTTOM 0x01000000u
#define RANGE_FULL 0xffffffffu
#define RANGE_PROBABILITY_BITS 12u
#define RANGE_SYMBOL_COUNT 4u
#define RANGE_TOTAL_FREQUENCY 8u
#define RANGE_LOG2_TOTAL_FREQUENCY 3u
#define RANGE_FLUSH_BYTE_COUNT 4u
#define ENCODED_BUFFER_SIZE 32u
#define DATA_LENGTH 48u
#define OUTPUT_BUFFER_SIZE 64u
#define DIGEST_MULTIPLIER 7u

typedef struct {
  uint32_t low;
  uint32_t range;
  uint32_t cached_byte;
  uint32_t pending_0xff_byte_count;
} RangeEncoder;

typedef struct {
  uint32_t code;
  uint32_t range;
} RangeDecoder;

/*
 * Narrows the range by dividing it by the total frequency.
 * Returns the range unit used for the update.
 */
uint32_t update_range_by_division(RangeEncoder *encoder,
                                  uint32_t cumulative_frequency,
                                  uint32_t frequency,
                                  uint32_t total_frequency) {
  uint32_t range_unit = encoder->range / total_frequency;

  encoder->low += range_unit * cumulative_frequency;
  encoder->range = range_unit * frequency;

  return range_unit;
}

/*
 * Narrows the range by shifting it right, which needs a power-of-two total
 * frequency. Returns the range unit used for the update.
 */
uint32_t update_range_by_power_of_two_shift(RangeEncoder *encoder,
                                            uint32_t cumulative_frequency,
                                            uint32_t frequency,
                                            uint32_t log2_total_frequency) {
  uint32_t range_unit = encoder->range >> log2_total_frequency;

  encoder->low += range_unit * cumulative_frequency;
  encoder->range = range_unit * frequency;

  return range_unit;
}

/*
 * Narrows the range for a symbol, giving the last symbol all of the remaining
 * range. Returns the range that remains after the update.
 */
uint32_t update_range_for_last_symbol(RangeEncoder *encoder,
                                      uint32_t cumulative_frequency,
                                      uint32_t total_frequency,
                                      uint32_t is_last) {
  uint32_t range_unit = encoder->range / total_frequency;
  uint32_t start_offset = range_unit * cumulative_frequency;

  encoder->low += start_offset;
  encoder->range =
      is_last ? (encoder->range - start_offset)
              : (range_unit * (total_frequency - cumulative_frequency));

  return encoder->range;
}

/*
 * Shifts out top bytes while the range is below the bottom threshold.
 * Returns the number of bytes written.
 */
uint32_t normalize_range_with_shift_loop(RangeEncoder *encoder, uint8_t *output,
                                         size_t *position, size_t capacity) {
  uint32_t emitted_count = 0;

  while (encoder->range < RANGE_BOTTOM && *position < capacity) {
    output[(*position)++] = (uint8_t)(encoder->low >> 24u);
    encoder->low <<= 8u;
    encoder->range <<= 8u;
    emitted_count++;
  }

  return emitted_count;
}

/*
 * Shifts out at most one top byte when the range is below the bottom threshold.
 * Returns 1 if a byte was written, otherwise 0.
 */
uint32_t normalize_range_once_with_branch(RangeEncoder *encoder,
                                          uint8_t *output, size_t *position,
                                          size_t capacity) {
  if (encoder->range < RANGE_BOTTOM && *position < capacity) {
    output[(*position)++] = (uint8_t)(encoder->low >> 24u);
    encoder->low <<= 8u;
    encoder->range <<= 8u;

    return 1u;
  }

  return 0u;
}

/*
 * Adds one to the bytes ending at position, moving backward while each byte
 * wraps to zero. Returns the number of bytes visited.
 */
uint32_t propagate_carry_backward(uint8_t *bytes, size_t position) {
  uint32_t propagated_count = 0;

  while (position > 0u) {
    position--;
    bytes[position] = (uint8_t)(bytes[position] + 1u);
    propagated_count++;

    if (bytes[position] != 0u) {
      break;
    }
  }

  return propagated_count;
}

/*
 * Emits the cached byte and any pending 0xff bytes, delaying them until the
 * carry is known. Returns the number of bytes written.
 */
uint32_t emit_bytes_with_delayed_carry(RangeEncoder *encoder, uint8_t *output,
                                       size_t *position, size_t capacity) {
  uint32_t emitted_count = 0;
  uint32_t carry = (encoder->low < 0xff000000u) ? 0u : 1u;
  uint8_t top_byte = (uint8_t)(encoder->low >> 24u);

  if ((encoder->low & 0xff000000u) != 0xff000000u) {
    if (*position < capacity) {
      output[(*position)++] = (uint8_t)(encoder->cached_byte + carry);
      emitted_count++;
    }

    while (encoder->pending_0xff_byte_count > 0u && *position < capacity) {
      output[(*position)++] = (uint8_t)(carry ? 0x00u : 0xffu);
      encoder->pending_0xff_byte_count--;
      emitted_count++;
    }

    encoder->cached_byte = top_byte;
  } else {
    encoder->pending_0xff_byte_count++;
  }

  encoder->low <<= 8u;
  encoder->range <<= 8u;

  return emitted_count;
}

/*
 * Finds the symbol whose cumulative range contains the target by scanning with
 * a branch. Returns the symbol index.
 */
uint32_t find_symbol_by_branchy_scan(const uint32_t *cumulative_frequencies,
                                     size_t symbol_count, uint32_t target) {
  for (size_t i = 0; i < symbol_count; ++i) {
    if (target < cumulative_frequencies[i + 1u]) {
      return (uint32_t)i;
    }
  }

  return (uint32_t)(symbol_count - 1u);
}

/*
 * Finds the symbol whose cumulative range contains the target by counting
 * without branches. Returns the symbol index.
 */
uint32_t find_symbol_by_branchless_count(const uint32_t *cumulative_frequencies,
                                         size_t symbol_count, uint32_t target) {
  uint32_t symbol = 0;

  for (size_t i = 1; i < symbol_count; ++i) {
    symbol += (uint32_t)(cumulative_frequencies[i] <= target);
  }

  return symbol;
}

/*
 * Decodes one symbol and removes its range from the decoder state.
 * Returns the decoded symbol index.
 */
uint32_t decode_symbol_step(RangeDecoder *decoder,
                            const uint32_t *cumulative_frequencies,
                            size_t symbol_count, uint32_t total_frequency) {
  uint32_t range_unit = decoder->range / total_frequency;
  uint32_t target = decoder->code / (range_unit ? range_unit : 1u);

  if (target >= total_frequency) {
    target = total_frequency - 1u;
  }

  uint32_t symbol =
      find_symbol_by_branchy_scan(cumulative_frequencies, symbol_count, target);
  uint32_t frequency =
      cumulative_frequencies[symbol + 1u] - cumulative_frequencies[symbol];

  decoder->code -= range_unit * cumulative_frequencies[symbol];
  decoder->range = range_unit * frequency;

  return symbol;
}

/*
 * Runs a binary model through the range coder and folds the emitted bytes into
 * a digest. Returns the digest.
 */
uint32_t encode_binary_model_digest(const uint8_t *bits, size_t length,
                                    uint32_t probability_q12) {
  uint32_t low = 0u;
  uint32_t range = RANGE_FULL;
  uint32_t digest = 0u;

  for (size_t i = 0; i < length; ++i) {
    uint32_t bound = (range >> RANGE_PROBABILITY_BITS) * probability_q12;

    if (bits[i] == 0u) {
      range = bound;
    } else {
      low += bound;
      range -= bound;
    }

    if (range < RANGE_BOTTOM) {
      digest = (digest << 8u) ^ (low >> 24u);
      low <<= 8u;
      range <<= 8u;
    }
  }

  return digest ^ low ^ range;
}

/*
 * Encodes and decodes a fixed symbol sequence and folds the decoded symbols
 * into a digest. Returns the digest of the decoded symbols.
 */
uint32_t compute_roundtrip_digest(const uint8_t *source, size_t length) {
  const uint32_t cumulative_frequencies[5] = {0u, 3u, 5u, 7u, 8u};
  RangeEncoder encoder = {0u, RANGE_FULL, 0u, 0u};
  uint8_t encoded_bytes[ENCODED_BUFFER_SIZE];
  size_t position = 0;

  for (size_t i = 0; i < length; ++i) {
    uint32_t symbol = source[i] & 3u;
    uint32_t frequency =
        cumulative_frequencies[symbol + 1u] - cumulative_frequencies[symbol];

    (void)update_range_by_power_of_two_shift(
        &encoder, cumulative_frequencies[symbol], frequency,
        RANGE_LOG2_TOTAL_FREQUENCY);
    (void)normalize_range_with_shift_loop(&encoder, encoded_bytes, &position,
                                          ENCODED_BUFFER_SIZE);
  }

  for (size_t i = 0;
       i < RANGE_FLUSH_BYTE_COUNT && position < ENCODED_BUFFER_SIZE; ++i) {
    encoded_bytes[position++] = (uint8_t)(encoder.low >> 24u);
    encoder.low <<= 8u;
  }

  uint32_t code = ((uint32_t)encoded_bytes[0] << 24u) |
                  ((uint32_t)encoded_bytes[1] << 16u) |
                  ((uint32_t)encoded_bytes[2] << 8u) |
                  (uint32_t)encoded_bytes[3];
  RangeDecoder decoder = {code, RANGE_FULL};
  uint32_t digest = 0;
  size_t read_position = RANGE_FLUSH_BYTE_COUNT;

  for (size_t i = 0; i < length; ++i) {
    digest = (digest * DIGEST_MULTIPLIER) +
             decode_symbol_step(&decoder, cumulative_frequencies,
                                RANGE_SYMBOL_COUNT, RANGE_TOTAL_FREQUENCY);

    while (decoder.range < RANGE_BOTTOM && read_position < position) {
      decoder.code = (decoder.code << 8u) | encoded_bytes[read_position++];
      decoder.range <<= 8u;
    }
  }

  return digest;
}

/*
 * Runs every range coding routine on generated input.
 * Returns an exit code derived from the intermediate results.
 */
int main(int argc, char **argv) {
  uint8_t data[DATA_LENGTH];
  uint8_t output[OUTPUT_BUFFER_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < DATA_LENGTH; ++i) {
    data[i] = (uint8_t)((seed + (uint32_t)i * 5u) & 3u);
  }

  for (size_t i = 0; i < OUTPUT_BUFFER_SIZE; ++i) {
    output[i] = 0xffu;
  }

  output[0] = (uint8_t)(seed & 0x7fu);

  const uint32_t cumulative_frequencies[5] = {0u, 3u, 5u, 7u, 8u};
  RangeEncoder encoder = {0x12345678u + seed, 0x00ffffffu, 0u, 0u};
  size_t position = 0;

  uint32_t division_range = update_range_by_division(&encoder, 3u, 2u, 8u);
  uint32_t shift_range =
      update_range_by_power_of_two_shift(&encoder, 1u, 3u, 3u);
  uint32_t last_symbol_range =
      update_range_for_last_symbol(&encoder, 5u, 8u, seed & 1u);
  uint32_t shift_loop_count =
      normalize_range_with_shift_loop(&encoder, output, &position, 64u);
  uint32_t branch_count =
      normalize_range_once_with_branch(&encoder, output, &position, 64u);
  uint32_t backward_carry_count = propagate_carry_backward(output, 4u);
  uint32_t delayed_emit_count =
      emit_bytes_with_delayed_carry(&encoder, output, &position, 64u);
  uint32_t branchy_symbol = find_symbol_by_branchy_scan(
      cumulative_frequencies, RANGE_SYMBOL_COUNT, seed & 7u);
  uint32_t branchless_symbol = find_symbol_by_branchless_count(
      cumulative_frequencies, RANGE_SYMBOL_COUNT, seed & 7u);
  uint32_t binary_model_digest =
      encode_binary_model_digest(data, 24u, 2048u + (seed & 255u));
  uint32_t roundtrip_digest = compute_roundtrip_digest(data, 12u);

  RangeDecoder decoder = {0x50000000u + (seed << 8u), RANGE_FULL};
  uint32_t decoded_symbol =
      decode_symbol_step(&decoder, cumulative_frequencies, RANGE_SYMBOL_COUNT,
                         RANGE_TOTAL_FREQUENCY);

  uint32_t sum = division_range ^ shift_range ^ last_symbol_range ^
                 shift_loop_count ^ branch_count ^ backward_carry_count ^
                 delayed_emit_count ^ branchy_symbol ^ branchless_symbol ^
                 binary_model_digest ^ roundtrip_digest ^ decoded_symbol ^
                 (uint32_t)(argv[0][0] == 0);

  return (int)(sum & 0x7fu);
}
