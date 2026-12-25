// @esw loop array
#include <stddef.h>
#include <stdint.h>

#define FIBONACCI_TERM_COUNT 46u
#define VALUE_COUNT 32u
#define VALUE_MASK 0x3fu
#define BUFFER_BYTE_COUNT 128u
#define EXIT_CODE_MASK 0x7fu

/*
 * Fills fibonacci_table with Fibonacci numbers starting at 1 and 2.
 * Returns the number of terms written, which stops early before a 32-bit
 * overflow.
 */
size_t fib_generate_table(uint32_t *fibonacci_table, size_t max_terms) {
  if (max_terms == 0u) {
    return 0u;
  }

  fibonacci_table[0] = 1u;
  if (max_terms == 1u) {
    return 1u;
  }

  fibonacci_table[1] = 2u;
  size_t term_count = 2u;

  while (term_count < max_terms &&
         fibonacci_table[term_count - 1u] <=
             0xffffffffu - fibonacci_table[term_count - 2u]) {
    fibonacci_table[term_count] =
        fibonacci_table[term_count - 1u] + fibonacci_table[term_count - 2u];
    ++term_count;
  }

  return term_count;
}

/*
 * Encodes value as a Fibonacci codeword by greedy Zeckendorf-style selection.
 * Returns the codeword bits and stores the codeword length in out_length.
 */
uint64_t fib_encode_word_table(uint32_t value, const uint32_t *fibonacci_table,
                               size_t term_count, uint32_t *out_length) {
  if (value == 0u || term_count == 0u) {
    *out_length = 0u;
    return 0u;
  }

  size_t largest_term_index = 0u;
  while (largest_term_index + 1u < term_count &&
         fibonacci_table[largest_term_index + 1u] <= value) {
    ++largest_term_index;
  }

  uint64_t codeword = 1ull << (largest_term_index + 1u);
  for (size_t k = largest_term_index + 1u; k > 0u; --k) {
    size_t term_index = k - 1u;

    if (fibonacci_table[term_index] <= value) {
      codeword |= 1ull << term_index;
      value -= fibonacci_table[term_index];
    }
  }

  *out_length = (uint32_t)(largest_term_index + 2u);
  return codeword;
}

/*
 * Encodes value as a Fibonacci codeword, using a table generated on each call.
 * Returns the codeword bits and stores the codeword length in out_length.
 */
uint64_t fib_encode_word_greedy(uint32_t value, uint32_t *out_length) {
  uint32_t fibonacci_table[FIBONACCI_TERM_COUNT];
  size_t term_count = fib_generate_table(fibonacci_table, FIBONACCI_TERM_COUNT);

  return fib_encode_word_table(value, fibonacci_table, term_count, out_length);
}

/*
 * Decodes a Fibonacci codeword by summing the table terms of its set bits.
 * Stops at the first pair of adjacent set bits, which is the terminator.
 */
uint32_t fib_decode_word(uint64_t codeword, uint32_t bit_length,
                         const uint32_t *fibonacci_table, size_t term_count) {
  uint32_t decoded_value = 0u;
  uint32_t previous_bit = 0u;

  for (uint32_t i = 0; i < bit_length && i < term_count; ++i) {
    uint32_t bit = (uint32_t)((codeword >> i) & 1ull);

    if (bit != 0u && previous_bit != 0u) {
      break;
    }

    if (bit != 0u) {
      decoded_value += fibonacci_table[i];
    }

    previous_bit = bit;
  }

  return decoded_value;
}

/*
 * Returns the codeword length of value, or 0 when value is 0.
 */
uint32_t fib_bit_length(uint32_t value, const uint32_t *fibonacci_table,
                        size_t term_count) {
  if (value == 0u) {
    return 0u;
  }

  size_t largest_term_index = 0u;
  while (largest_term_index + 1u < term_count &&
         fibonacci_table[largest_term_index + 1u] <= value) {
    ++largest_term_index;
  }

  return (uint32_t)(largest_term_index + 2u);
}

/*
 * Fibonacci encodes every input value into output, then returns the number of
 * bits written.
 */
size_t fib_encode_stream(const uint32_t *input, size_t count,
                         const uint32_t *fibonacci_table, size_t term_count,
                         uint8_t *output, size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  size_t bit_position = 0u;
  size_t capacity_bits = capacity_bytes * 8u;

  for (size_t i = 0; i < count; ++i) {
    uint32_t codeword_length = 0u;
    uint64_t codeword = fib_encode_word_table(input[i], fibonacci_table,
                                              term_count, &codeword_length);

    for (uint32_t bit_index = 0;
         bit_index < codeword_length && bit_position < capacity_bits;
         ++bit_index) {
      if (((codeword >> bit_index) & 1ull) != 0u) {
        output[bit_position >> 3u] |= (uint8_t)(1u << (bit_position & 0x7u));
      }

      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Fibonacci decodes values from the input until the bits run out or max_count
 * is reached. Returns the number of values decoded.
 */
size_t fib_decode_stream(const uint8_t *input, size_t total_bits,
                         const uint32_t *fibonacci_table, size_t term_count,
                         uint32_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bits && decoded_count < max_count) {
    uint32_t decoded_value = 0u;
    uint32_t previous_bit = 0u;
    size_t term_index = 0u;

    while (bit_position < total_bits) {
      uint32_t bit =
          ((uint32_t)input[bit_position >> 3u] >> (bit_position & 0x7u)) & 1u;

      ++bit_position;
      if (bit != 0u && previous_bit != 0u) {
        break;
      }

      if (bit != 0u && term_index < term_count) {
        decoded_value += fibonacci_table[term_index];
      }

      previous_bit = bit;
      ++term_index;
    }

    output[decoded_count] = decoded_value;
    ++decoded_count;
  }

  return decoded_count;
}

/*
 * Returns 1 when the codeword ends in a "11" terminator with no other adjacent
 * set bits, otherwise 0.
 */
uint32_t fib_has_valid_terminator(uint64_t codeword, uint32_t bit_length) {
  if (bit_length < 2u) {
    return 0u;
  }

  if (((codeword >> (bit_length - 1u)) & 1ull) == 0u ||
      ((codeword >> (bit_length - 2u)) & 1ull) == 0u) {
    return 0u;
  }

  for (uint32_t i = 0; i + 2u < bit_length; ++i) {
    if (((codeword >> i) & 0x3ull) == 0x3ull) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Returns the number of terms in the greedy Zeckendorf representation of value.
 */
uint32_t fib_count_zeckendorf_terms(uint32_t value,
                                    const uint32_t *fibonacci_table,
                                    size_t term_count) {
  uint32_t zeckendorf_term_count = 0u;

  for (size_t k = term_count; k > 0u; --k) {
    uint32_t term_value = fibonacci_table[k - 1u];

    if (term_value <= value) {
      value -= term_value;
      ++zeckendorf_term_count;
    }
  }

  return zeckendorf_term_count;
}

/*
 * Fibonacci encodes every input value plus one, so that zero can be encoded.
 * Returns the number of bits written.
 */
size_t fib_encode_zero_based(const uint32_t *input, size_t count,
                             const uint32_t *fibonacci_table, size_t term_count,
                             uint8_t *output, size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  size_t bit_position = 0u;
  size_t capacity_bits = capacity_bytes * 8u;

  for (size_t i = 0; i < count; ++i) {
    uint32_t codeword_length = 0u;
    uint64_t codeword = fib_encode_word_table(input[i] + 1u, fibonacci_table,
                                              term_count, &codeword_length);

    for (uint32_t bit_index = 0;
         bit_index < codeword_length && bit_position < capacity_bits;
         ++bit_index) {
      if (((codeword >> bit_index) & 1ull) != 0u) {
        output[bit_position >> 3u] |= (uint8_t)(1u << (bit_position & 0x7u));
      }

      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Fibonacci decodes values and subtracts one from each, undoing
 * fib_encode_zero_based. Returns the number of values decoded.
 */
size_t fib_decode_zero_based(const uint8_t *input, size_t total_bits,
                             const uint32_t *fibonacci_table, size_t term_count,
                             uint32_t *output, size_t max_count) {
  size_t decoded_count = fib_decode_stream(input, total_bits, fibonacci_table,
                                           term_count, output, max_count);

  for (size_t i = 0; i < decoded_count; ++i) {
    output[i] = output[i] > 0u ? output[i] - 1u : 0u;
  }

  return decoded_count;
}

/*
 * Scans for the next pair of adjacent set bits at or after from_bit, which ends
 * a codeword. Returns the bit position just after the pair, or total_bits when
 * no pair is found.
 */
size_t fib_resync_after_terminator(const uint8_t *input, size_t total_bits,
                                   size_t from_bit) {
  size_t bit_position = from_bit;
  uint32_t previous_bit = 0u;

  while (bit_position < total_bits) {
    uint32_t bit =
        ((uint32_t)input[bit_position >> 3u] >> (bit_position & 0x7u)) & 1u;

    ++bit_position;
    if (bit != 0u && previous_bit != 0u) {
      return bit_position;
    }

    previous_bit = bit;
  }

  return total_bits;
}

/*
 * Runs every Fibonacci codec on generated values.
 * Returns an exit code derived from the encoded lengths and decoded values.
 */
int main(int argc, char **argv) {
  uint32_t fibonacci_table[FIBONACCI_TERM_COUNT];
  size_t term_count = fib_generate_table(fibonacci_table, FIBONACCI_TERM_COUNT);
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  uint32_t values[VALUE_COUNT];
  uint32_t zero_based_values[VALUE_COUNT];
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = 1u + ((seed + (uint32_t)i * 11u) & VALUE_MASK);
    zero_based_values[i] = (seed + (uint32_t)i * 9u) & VALUE_MASK;
  }

  uint32_t greedy_length = 0u;
  uint64_t greedy_codeword = fib_encode_word_greedy(values[7], &greedy_length);
  uint32_t result_digest = fib_decode_word(greedy_codeword, greedy_length,
                                           fibonacci_table, term_count);
  result_digest ^= fib_has_valid_terminator(greedy_codeword, greedy_length);
  result_digest ^= fib_bit_length(values[7], fibonacci_table, term_count);
  result_digest ^=
      fib_count_zeckendorf_terms(values[13], fibonacci_table, term_count);

  uint8_t buffer[BUFFER_BYTE_COUNT];
  uint32_t decoded_values[VALUE_COUNT];
  size_t stream_bit_count =
      fib_encode_stream(values, VALUE_COUNT, fibonacci_table, term_count,
                        buffer, BUFFER_BYTE_COUNT);
  size_t stream_decoded_count =
      fib_decode_stream(buffer, stream_bit_count, fibonacci_table, term_count,
                        decoded_values, VALUE_COUNT);
  result_digest ^= (uint32_t)stream_bit_count ^ (uint32_t)stream_decoded_count ^
                   decoded_values[21];

  size_t zero_based_bit_count =
      fib_encode_zero_based(zero_based_values, VALUE_COUNT, fibonacci_table,
                            term_count, buffer, BUFFER_BYTE_COUNT);
  size_t zero_based_decoded_count =
      fib_decode_zero_based(buffer, zero_based_bit_count, fibonacci_table,
                            term_count, decoded_values, VALUE_COUNT);
  result_digest ^= (uint32_t)zero_based_bit_count ^
                   (uint32_t)zero_based_decoded_count ^ decoded_values[15];

  size_t resync_bit_position =
      fib_resync_after_terminator(buffer, zero_based_bit_count, 5u);

  return (int)((result_digest ^ (uint32_t)resync_bit_position ^
                (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
