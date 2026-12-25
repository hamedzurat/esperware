// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define FULL_RANGE_MASK 0xffffu
#define HALF_RANGE 0x8000u
#define QUARTER_RANGE 0x4000u
#define MAX_ALPHABET_SIZE 16u
#define HASH_MULTIPLIER 131u
#define DIGEST_MULTIPLIER 5u
#define NARROW_SHIFT 3u
#define SYMBOL_COUNT 4u
#define SYMBOL_MASK 3u
#define DATA_LENGTH 48u
#define DATA_STEP 7u
#define ENCODE_TEST_LENGTH 16u
#define ALPHABET_TEST_SIZE 4u
#define ROUNDTRIP_TEST_LENGTH 4u
#define DECODE_TEST_CODE 0x7000u
#define EXIT_CODE_MASK 0x7fu
#define PRECISION_BITS 16u

typedef struct {
  uint32_t low;
  uint32_t high;
  uint32_t underflow_count;
} ArithState;

typedef struct {
  uint32_t code;
  uint32_t bit_count;
} ArithOut;

/*
 * Fills cdf with the running totals of freq, where cdf[0] is 0 and cdf[i + 1]
 * is the sum of freq[0..i]. Returns the total frequency.
 */
uint32_t arith_build_cdf(const uint32_t *freq, uint32_t *cdf,
                         size_t symbol_count) {
  uint32_t total = 0;

  cdf[0] = 0;

  for (size_t i = 0; i < symbol_count; ++i) {
    total += freq[i];
    cdf[i + 1] = total;
  }

  return total;
}

/*
 * Narrows the interval to the part for [lower_cumulative, upper_cumulative) by
 * division. Returns the updated state.
 */
ArithState arith_narrow_mul_div(ArithState state, uint32_t lower_cumulative,
                                uint32_t upper_cumulative, uint32_t total) {
  uint64_t range = (uint64_t)(state.high - state.low) + 1u;

  state.high = state.low + (uint32_t)((range * upper_cumulative) / total) - 1u;
  state.low = state.low + (uint32_t)((range * lower_cumulative) / total);
  return state;
}

/*
 * Narrows the interval to the part for [lower_cumulative, upper_cumulative) by
 * shifting by a power of two. Returns the updated state.
 */
ArithState arith_narrow_pow2_shift(ArithState state, uint32_t lower_cumulative,
                                   uint32_t upper_cumulative, uint32_t shift) {
  uint64_t range = (uint64_t)(state.high - state.low) + 1u;

  state.high = state.low + (uint32_t)((range * upper_cumulative) >> shift) - 1u;
  state.low = state.low + (uint32_t)((range * lower_cumulative) >> shift);
  return state;
}

/*
 * Emits every settled leading bit of the interval, followed by any pending
 * underflow bits. Returns the emitted code and its bit count.
 */
ArithOut arith_emit_msb_loop(ArithState *state, uint32_t half_range,
                             uint32_t mask) {
  ArithOut output = {0, 0};

  while (((state->low ^ state->high) & half_range) == 0u) {
    uint32_t emitted_bit = (state->low & half_range) != 0u ? 1u : 0u;

    output.code = (output.code << 1u) | emitted_bit;
    output.bit_count++;

    while (state->underflow_count > 0u) {
      output.code = (output.code << 1u) | (emitted_bit ^ 1u);
      output.bit_count++;
      state->underflow_count--;
    }

    state->low = (state->low << 1u) & mask;
    state->high = ((state->high << 1u) | 1u) & mask;
  }

  return output;
}

/*
 * Rescales the interval while it straddles the middle, counting each step as a
 * pending underflow bit. Returns the number of steps taken.
 */
uint32_t arith_emit_underflow_e3(ArithState *state, uint32_t quarter_range,
                                 uint32_t mask) {
  uint32_t three_quarter_range = quarter_range * 3u;
  uint32_t renormalize_count = 0;

  while (state->low >= quarter_range && state->high < three_quarter_range) {
    state->underflow_count++;
    state->low = ((state->low - quarter_range) << 1u) & mask;
    state->high = (((state->high - quarter_range) << 1u) | 1u) & mask;
    renormalize_count++;
  }

  return renormalize_count;
}

/*
 * Finds the first symbol whose cumulative bound is above scaled, scanning from
 * the start. Returns that symbol, or the last symbol if none qualifies.
 */
uint32_t arith_find_symbol_linear(const uint32_t *cdf, size_t symbol_count,
                                  uint32_t scaled) {
  for (size_t i = 0; i < symbol_count; ++i) {
    if (scaled < cdf[i + 1]) {
      return (uint32_t)i;
    }
  }

  return (uint32_t)(symbol_count - 1u);
}

/*
 * Binary-searches the cdf for the last symbol whose lower bound is at most
 * scaled. Returns that symbol index.
 */
uint32_t arith_find_symbol_binary(const uint32_t *cdf, size_t symbol_count,
                                  uint32_t scaled) {
  size_t low_index = 0;
  size_t high_index = symbol_count;

  while (low_index + 1u < high_index) {
    size_t mid_index = low_index + ((high_index - low_index) >> 1u);

    if (cdf[mid_index] <= scaled) {
      low_index = mid_index;
    } else {
      high_index = mid_index;
    }
  }

  return (uint32_t)low_index;
}

/*
 * Counts the cdf bounds that are at most scaled, without branches.
 * Returns the symbol index.
 */
uint32_t arith_find_symbol_branchless(const uint32_t *cdf, size_t symbol_count,
                                      uint32_t scaled) {
  uint32_t symbol = 0;

  for (size_t i = 1; i < symbol_count; ++i) {
    symbol += (uint32_t)(cdf[i] <= scaled);
  }

  return symbol;
}

/*
 * Encodes the source bytes with a fixed cdf, storing the total emitted bit
 * count in bit_count_out. Returns a hash of the emitted codes combined with the
 * final interval.
 */
uint32_t arith_encode_static(const uint8_t *source, size_t length,
                             const uint32_t *cdf, uint32_t total,
                             uint32_t *bit_count_out) {
  const uint32_t mask = FULL_RANGE_MASK;
  ArithState state = {0u, mask, 0u};
  uint32_t combined_hash = 0;
  uint32_t total_bit_count = 0;

  for (size_t i = 0; i < length; ++i) {
    uint32_t symbol = source[i];

    state = arith_narrow_mul_div(state, cdf[symbol], cdf[symbol + 1u], total);

    ArithOut output = arith_emit_msb_loop(&state, HALF_RANGE, mask);

    combined_hash =
        (combined_hash * HASH_MULTIPLIER) ^ (output.code + output.bit_count);
    total_bit_count += output.bit_count;
    total_bit_count += arith_emit_underflow_e3(&state, QUARTER_RANGE, mask);
  }

  *bit_count_out = total_bit_count;
  return combined_hash ^ state.low ^ state.high;
}

/*
 * Encodes the source bytes with a frequency model that starts uniform and
 * learns as it goes. Returns a hash of the emitted codes combined with the
 * final low bound.
 */
uint32_t arith_encode_adaptive(const uint8_t *source, size_t length,
                               size_t alphabet_size) {
  uint32_t freq[MAX_ALPHABET_SIZE] = {0u};
  uint32_t cdf[MAX_ALPHABET_SIZE + 1u] = {0u};

  for (size_t i = 0; i < alphabet_size; ++i) {
    freq[i] = 1u;
  }

  ArithState state = {0u, FULL_RANGE_MASK, 0u};
  uint32_t combined_hash = 0;

  for (size_t i = 0; i < length; ++i) {
    uint32_t total = arith_build_cdf(freq, cdf, alphabet_size);
    uint32_t symbol = (uint32_t)(source[i] % alphabet_size);

    state = arith_narrow_mul_div(state, cdf[symbol], cdf[symbol + 1u], total);

    ArithOut output = arith_emit_msb_loop(&state, HALF_RANGE, FULL_RANGE_MASK);

    (void)arith_emit_underflow_e3(&state, QUARTER_RANGE, FULL_RANGE_MASK);
    combined_hash =
        (combined_hash << 3u) ^ (combined_hash >> 5u) ^ output.code ^ symbol;
    freq[symbol]++;
  }

  return combined_hash ^ state.low;
}

/*
 * Decodes one symbol from the code value by scaling it into the cdf, then
 * narrows the state. Returns the decoded symbol.
 */
uint32_t arith_decode_step_scaled(ArithState *state, const uint32_t *cdf,
                                  size_t symbol_count, uint32_t total,
                                  uint32_t code) {
  uint64_t range = (uint64_t)(state->high - state->low) + 1u;
  uint64_t numerator = ((uint64_t)(code - state->low) + 1u) * total - 1u;
  uint32_t scaled = (uint32_t)(numerator / range);
  uint32_t symbol = arith_find_symbol_binary(cdf, symbol_count, scaled);

  *state = arith_narrow_mul_div(*state, cdf[symbol], cdf[symbol + 1u], total);
  return symbol;
}

/*
 * Encodes the source with a power-of-two narrowing, decodes the midpoint code
 * and hashes the symbols. Returns the digest of the decoded symbols XOR the
 * code.
 */
uint32_t arith_roundtrip_digest(const uint8_t *source, size_t length) {
  uint32_t freq[SYMBOL_COUNT] = {4u, 2u, 1u, 1u};
  uint32_t cdf[SYMBOL_COUNT + 1u];
  uint32_t total = arith_build_cdf(freq, cdf, SYMBOL_COUNT);
  ArithState encoder_state = {0u, FULL_RANGE_MASK, 0u};

  for (size_t i = 0; i < length; ++i) {
    uint32_t symbol = source[i] & SYMBOL_MASK;

    encoder_state = arith_narrow_pow2_shift(encoder_state, cdf[symbol],
                                            cdf[symbol + 1u], NARROW_SHIFT);
  }

  uint32_t code =
      encoder_state.low + ((encoder_state.high - encoder_state.low) >> 1u);
  ArithState decoder_state = {0u, FULL_RANGE_MASK, 0u};
  uint32_t digest = 0;

  for (size_t i = 0; i < length; ++i) {
    uint32_t symbol = arith_decode_step_scaled(&decoder_state, cdf,
                                               SYMBOL_COUNT, total, code);

    digest = (digest * DIGEST_MULTIPLIER) + symbol;
  }

  return digest ^ code;
}

/*
 * Picks the fewest leading bits that name a code inside the final interval, and
 * writes that code left-aligned in PRECISION_BITS bits to code_out. Returns the
 * number of bits to transmit.
 */
uint32_t arith_flush_shortest_code(const ArithState *state,
                                   uint32_t *code_out) {
  for (uint32_t bit_count = 1u; bit_count <= PRECISION_BITS; ++bit_count) {
    uint32_t unused_bit_count = PRECISION_BITS - bit_count;
    uint64_t unit = (uint64_t)1u << unused_bit_count;
    uint64_t rounded_up_prefix = ((uint64_t)state->low + unit - 1u) / unit;
    uint64_t candidate_code = rounded_up_prefix * unit;

    if (candidate_code <= state->high) {
      *code_out = (uint32_t)candidate_code;
      return bit_count;
    }
  }

  *code_out = state->low;
  return PRECISION_BITS;
}

/*
 * Runs every arithmetic coding routine on generated data and folds the results
 * into an exit code. Returns a value from 0 to EXIT_CODE_MASK, plus 1 when
 * argv[0] is empty.
 */
int main(int argc, char **argv) {
  uint8_t data[DATA_LENGTH];
  uint32_t freq[SYMBOL_COUNT] = {0u, 0u, 0u, 0u};
  uint32_t cdf[SYMBOL_COUNT + 1u];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < DATA_LENGTH; ++i) {
    data[i] = (uint8_t)((seed + (uint32_t)i * DATA_STEP) & SYMBOL_MASK);
    freq[data[i]]++;
  }

  uint32_t total = arith_build_cdf(freq, cdf, SYMBOL_COUNT);
  uint32_t total_bit_count = 0;
  ArithState initial_state = {0u, FULL_RANGE_MASK, 0u};
  ArithState mul_div_state =
      arith_narrow_mul_div(initial_state, cdf[1], cdf[2], total);
  ArithState shift_state =
      arith_narrow_pow2_shift(initial_state, 1u, 3u, NARROW_SHIFT);
  ArithOut first_output =
      arith_emit_msb_loop(&mul_div_state, HALF_RANGE, FULL_RANGE_MASK);
  uint32_t renormalize_count =
      arith_emit_underflow_e3(&shift_state, QUARTER_RANGE, FULL_RANGE_MASK);
  uint32_t linear_symbol =
      arith_find_symbol_linear(cdf, SYMBOL_COUNT, total >> 1u);
  uint32_t binary_symbol =
      arith_find_symbol_binary(cdf, SYMBOL_COUNT, total >> 1u);
  uint32_t branchless_symbol =
      arith_find_symbol_branchless(cdf, SYMBOL_COUNT, total >> 1u);
  uint32_t static_encoded_hash = arith_encode_static(
      data, ENCODE_TEST_LENGTH, cdf, total, &total_bit_count);
  uint32_t adaptive_encoded_hash =
      arith_encode_adaptive(data, ENCODE_TEST_LENGTH, ALPHABET_TEST_SIZE);
  uint32_t roundtrip_digest =
      arith_roundtrip_digest(data, ROUNDTRIP_TEST_LENGTH);
  ArithState decoder_state = {0u, FULL_RANGE_MASK, 0u};
  uint32_t decoded_symbol = arith_decode_step_scaled(
      &decoder_state, cdf, SYMBOL_COUNT, total, DECODE_TEST_CODE + seed);
  uint32_t checksum = total ^ total_bit_count ^ first_output.code ^
                      renormalize_count ^ linear_symbol ^ binary_symbol ^
                      branchless_symbol ^ static_encoded_hash ^
                      adaptive_encoded_hash ^ roundtrip_digest ^
                      decoded_symbol ^ (uint32_t)(argv[0][0] == 0);

  ArithState flush_state =
      arith_narrow_mul_div(initial_state, cdf[1], cdf[2], total);
  uint32_t flush_code = 0;
  uint32_t flush_bit_count =
      arith_flush_shortest_code(&flush_state, &flush_code);

  return (int)((checksum ^ flush_bit_count ^ flush_code) & EXIT_CODE_MASK);
}
