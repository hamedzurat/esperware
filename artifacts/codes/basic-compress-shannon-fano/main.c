// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define SF_SYMBOL_COUNT 16u
#define SF_MAX_CODE_LENGTH 16u
#define SF_TRIE_NODE_CAPACITY 64u
#define SF_STACK_CAPACITY 32u
#define SF_SAMPLE_LENGTH 64u
#define BITS_PER_BYTE 8u

typedef struct {
  uint32_t code;
  uint32_t code_length;
} SymbolCode;

typedef struct {
  int32_t children[2];
  int32_t symbol;
} TrieNode;

typedef struct {
  size_t begin_index;
  size_t end_index;
  uint32_t code;
  uint32_t code_length;
} SymbolRange;

/*
 * Counts how often each 4-bit symbol appears in the input.
 */
void count_symbol_frequencies(const uint8_t *input, size_t input_length,
                              uint32_t frequencies[SF_SYMBOL_COUNT]) {
  for (size_t i = 0; i < SF_SYMBOL_COUNT; ++i) {
    frequencies[i] = 0u;
  }

  for (size_t i = 0; i < input_length; ++i) {
    ++frequencies[input[i] & 0xfu];
  }
}

/*
 * Collects the symbols that occur and sorts them by frequency, highest first.
 * Returns the number of symbols that occur.
 */
size_t
collect_symbols_sorted_by_frequency(const uint32_t frequencies[SF_SYMBOL_COUNT],
                                    uint8_t sorted_symbols[SF_SYMBOL_COUNT]) {
  size_t symbol_count = 0u;

  for (size_t symbol = 0; symbol < SF_SYMBOL_COUNT; ++symbol) {
    if (frequencies[symbol] > 0u) {
      sorted_symbols[symbol_count++] = (uint8_t)symbol;
    }
  }

  // Insertion sort: higher frequency first, and ties go to the lower symbol
  // value.
  for (size_t i = 1u; i < symbol_count; ++i) {
    uint8_t key_symbol = sorted_symbols[i];
    size_t insert_index = i;

    while (insert_index > 0u &&
           (frequencies[sorted_symbols[insert_index - 1u]] <
                frequencies[key_symbol] ||
            (frequencies[sorted_symbols[insert_index - 1u]] ==
                 frequencies[key_symbol] &&
             sorted_symbols[insert_index - 1u] > key_symbol))) {
      sorted_symbols[insert_index] = sorted_symbols[insert_index - 1u];
      --insert_index;
    }

    sorted_symbols[insert_index] = key_symbol;
  }

  return symbol_count;
}

/*
 * Finds the split point that makes the two halves of the range closest in total
 * frequency. Returns the index of the first symbol in the right half.
 */
size_t
find_split_with_best_balance(const uint32_t frequencies[SF_SYMBOL_COUNT],
                             const uint8_t sorted_symbols[SF_SYMBOL_COUNT],
                             size_t begin_index, size_t end_index) {
  uint32_t total_frequency = 0u;

  for (size_t i = begin_index; i < end_index; ++i) {
    total_frequency += frequencies[sorted_symbols[i]];
  }

  uint32_t left_frequency = 0u;
  uint32_t best_difference = total_frequency;
  size_t split_index = begin_index + 1u;

  for (size_t i = begin_index; i + 1u < end_index; ++i) {
    left_frequency += frequencies[sorted_symbols[i]];

    uint32_t right_frequency = total_frequency - left_frequency;
    uint32_t difference = left_frequency > right_frequency
                              ? left_frequency - right_frequency
                              : right_frequency - left_frequency;

    if (difference < best_difference) {
      best_difference = difference;
      split_index = i + 1u;
    }
  }

  return split_index;
}

/*
 * Finds the first split point where the left half reaches half of the total
 * frequency. Returns the index of the first symbol in the right half.
 */
size_t find_split_at_half_sum(const uint32_t frequencies[SF_SYMBOL_COUNT],
                              const uint8_t sorted_symbols[SF_SYMBOL_COUNT],
                              size_t begin_index, size_t end_index) {
  uint32_t total_frequency = 0u;

  for (size_t i = begin_index; i < end_index; ++i) {
    total_frequency += frequencies[sorted_symbols[i]];
  }

  uint32_t half_frequency = total_frequency >> 1u;
  uint32_t left_frequency = 0u;

  for (size_t i = begin_index; i + 1u < end_index; ++i) {
    left_frequency += frequencies[sorted_symbols[i]];

    if (left_frequency >= half_frequency) {
      return i + 1u;
    }
  }

  return begin_index + 1u;
}

/*
 * Assigns Shannon-Fano codes to the symbols in a range by recursing on each
 * split. Writes the codes into codes; returns nothing.
 */
void assign_codes_recursively(const uint32_t frequencies[SF_SYMBOL_COUNT],
                              const uint8_t sorted_symbols[SF_SYMBOL_COUNT],
                              size_t begin_index, size_t end_index,
                              uint32_t code, uint32_t code_length,
                              SymbolCode codes[SF_SYMBOL_COUNT]) {
  if (begin_index >= end_index) {
    return;
  }

  if (end_index - begin_index == 1u) {
    codes[sorted_symbols[begin_index]].code = code;
    codes[sorted_symbols[begin_index]].code_length =
        code_length == 0u ? 1u : code_length;
    return;
  }

  size_t split_index = find_split_with_best_balance(frequencies, sorted_symbols,
                                                    begin_index, end_index);

  assign_codes_recursively(frequencies, sorted_symbols, begin_index,
                           split_index, code << 1u, code_length + 1u, codes);
  assign_codes_recursively(frequencies, sorted_symbols, split_index, end_index,
                           (code << 1u) | 1u, code_length + 1u, codes);
}

/*
 * Assigns Shannon-Fano codes to the symbols using an explicit stack instead of
 * recursion. Writes the codes into codes; returns nothing.
 */
void assign_codes_iteratively(const uint32_t frequencies[SF_SYMBOL_COUNT],
                              const uint8_t sorted_symbols[SF_SYMBOL_COUNT],
                              size_t symbol_count,
                              SymbolCode codes[SF_SYMBOL_COUNT]) {
  SymbolRange stack[SF_STACK_CAPACITY];
  size_t stack_top = 0u;

  if (symbol_count == 0u) {
    return;
  }

  stack[stack_top].begin_index = 0u;
  stack[stack_top].end_index = symbol_count;
  stack[stack_top].code = 0u;
  stack[stack_top].code_length = 0u;
  ++stack_top;

  while (stack_top > 0u) {
    SymbolRange frame = stack[--stack_top];

    if (frame.end_index - frame.begin_index == 1u) {
      codes[sorted_symbols[frame.begin_index]].code = frame.code;
      codes[sorted_symbols[frame.begin_index]].code_length =
          frame.code_length == 0u ? 1u : frame.code_length;
      continue;
    }

    size_t split_index = find_split_at_half_sum(
        frequencies, sorted_symbols, frame.begin_index, frame.end_index);

    stack[stack_top].begin_index = split_index;
    stack[stack_top].end_index = frame.end_index;
    stack[stack_top].code = (frame.code << 1u) | 1u;
    stack[stack_top].code_length = frame.code_length + 1u;
    ++stack_top;

    stack[stack_top].begin_index = frame.begin_index;
    stack[stack_top].end_index = split_index;
    stack[stack_top].code = frame.code << 1u;
    stack[stack_top].code_length = frame.code_length + 1u;
    ++stack_top;
  }
}

/*
 * Encodes the input symbols as bits, most significant bit first, into the
 * output buffer. Returns the number of bits written.
 */
size_t encode_symbols_to_bits(const uint8_t *input, size_t input_length,
                              const SymbolCode codes[SF_SYMBOL_COUNT],
                              uint8_t *output, size_t output_capacity_bytes) {
  for (size_t i = 0; i < output_capacity_bytes; ++i) {
    output[i] = 0u;
  }

  size_t bit_position = 0u;
  size_t output_capacity_bits = output_capacity_bytes * BITS_PER_BYTE;

  for (size_t i = 0; i < input_length; ++i) {
    SymbolCode symbol_code = codes[input[i] & 0xfu];

    for (int bit_index = (int)symbol_code.code_length - 1;
         bit_index >= 0 && bit_position < output_capacity_bits; --bit_index) {
      if (((symbol_code.code >> (uint32_t)bit_index) & 1u) != 0u) {
        output[bit_position >> 3u] |=
            (uint8_t)(1u << (7u - (bit_position & 7u)));
      }

      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Decodes bits by growing a code one bit at a time and searching the codes at
 * each length. Returns the number of symbols decoded.
 */
size_t decode_bits_with_linear_search(const uint8_t *input,
                                      size_t total_bit_count,
                                      const SymbolCode codes[SF_SYMBOL_COUNT],
                                      uint8_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bit_count && decoded_count < max_count) {
    uint32_t accumulated_code = 0u;
    uint32_t code_length = 0u;
    int32_t found_symbol = -1;

    while (bit_position < total_bit_count && code_length < SF_MAX_CODE_LENGTH &&
           found_symbol < 0) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (7u - (bit_position & 7u))) &
          1u;

      ++bit_position;
      accumulated_code = (accumulated_code << 1u) | bit_value;
      ++code_length;

      for (size_t symbol = 0; symbol < SF_SYMBOL_COUNT; ++symbol) {
        if (codes[symbol].code_length == code_length &&
            codes[symbol].code == accumulated_code) {
          found_symbol = (int32_t)symbol;
          break;
        }
      }
    }

    if (found_symbol >= 0) {
      output[decoded_count++] = (uint8_t)found_symbol;
    }
  }

  return decoded_count;
}

/*
 * Builds a binary trie from the codes, with each leaf holding its symbol.
 * Returns the number of trie nodes used.
 */
size_t build_decoding_trie(const SymbolCode codes[SF_SYMBOL_COUNT],
                           TrieNode trie[SF_TRIE_NODE_CAPACITY]) {
  size_t used_node_count = 1u;

  trie[0].children[0] = -1;
  trie[0].children[1] = -1;
  trie[0].symbol = -1;

  for (size_t symbol = 0; symbol < SF_SYMBOL_COUNT; ++symbol) {
    if (codes[symbol].code_length == 0u) {
      continue;
    }

    int32_t node_index = 0;

    for (int bit_index = (int)codes[symbol].code_length - 1; bit_index >= 0;
         --bit_index) {
      uint32_t bit_value = (codes[symbol].code >> (uint32_t)bit_index) & 1u;

      if (trie[node_index].children[bit_value] < 0) {
        trie[used_node_count].children[0] = -1;
        trie[used_node_count].children[1] = -1;
        trie[used_node_count].symbol = -1;
        trie[node_index].children[bit_value] = (int32_t)used_node_count;
        ++used_node_count;
      }

      node_index = trie[node_index].children[bit_value];
    }

    trie[node_index].symbol = (int32_t)symbol;
  }

  return used_node_count;
}

/*
 * Decodes bits by walking the trie from the root until each leaf is reached.
 * Returns the number of symbols decoded.
 */
size_t decode_bits_with_trie(const uint8_t *input, size_t total_bit_count,
                             const TrieNode trie[SF_TRIE_NODE_CAPACITY],
                             uint8_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bit_count && decoded_count < max_count) {
    int32_t node_index = 0;

    while (node_index >= 0 && trie[node_index].symbol < 0 &&
           bit_position < total_bit_count) {
      uint32_t bit_value =
          ((uint32_t)input[bit_position >> 3u] >> (7u - (bit_position & 7u))) &
          1u;

      ++bit_position;
      node_index = trie[node_index].children[bit_value];
    }

    if (node_index >= 0 && trie[node_index].symbol >= 0) {
      output[decoded_count++] = (uint8_t)trie[node_index].symbol;
    } else {
      break;
    }
  }

  return decoded_count;
}

/*
 * Sums each symbol's frequency times its code length.
 * Returns the total encoded bit count.
 */
size_t measure_weighted_code_length(const uint32_t frequencies[SF_SYMBOL_COUNT],
                                    const SymbolCode codes[SF_SYMBOL_COUNT]) {
  size_t total_length = 0u;

  for (size_t symbol = 0; symbol < SF_SYMBOL_COUNT; ++symbol) {
    total_length += (size_t)frequencies[symbol] * codes[symbol].code_length;
  }

  return total_length;
}

/*
 * Builds Shannon-Fano codes two ways, round-trips the sample through each
 * decoder, and mixes the results into an exit code.
 */
int main(int argc, char **argv) {
  uint8_t source[SF_SAMPLE_LENGTH];
  uint32_t frequencies[SF_SYMBOL_COUNT];
  uint8_t sorted_symbols[SF_SYMBOL_COUNT];
  SymbolCode recursive_codes[SF_SYMBOL_COUNT];
  SymbolCode iterative_codes[SF_SYMBOL_COUNT];
  TrieNode trie[SF_TRIE_NODE_CAPACITY];
  uint8_t encoded[SF_SAMPLE_LENGTH];
  uint8_t decoded[SF_SAMPLE_LENGTH];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SF_SAMPLE_LENGTH; ++i) {
    source[i] = (uint8_t)(((seed + (uint32_t)i * 5u) % 13u) & 0x0fu);
  }

  for (size_t symbol = 0; symbol < SF_SYMBOL_COUNT; ++symbol) {
    recursive_codes[symbol].code = 0u;
    recursive_codes[symbol].code_length = 0u;
    iterative_codes[symbol].code = 0u;
    iterative_codes[symbol].code_length = 0u;
  }

  count_symbol_frequencies(source, SF_SAMPLE_LENGTH, frequencies);

  size_t symbol_count =
      collect_symbols_sorted_by_frequency(frequencies, sorted_symbols);

  assign_codes_recursively(frequencies, sorted_symbols, 0u, symbol_count, 0u,
                           0u, recursive_codes);
  assign_codes_iteratively(frequencies, sorted_symbols, symbol_count,
                           iterative_codes);

  size_t recursive_bit_count = encode_symbols_to_bits(
      source, SF_SAMPLE_LENGTH, recursive_codes, encoded, SF_SAMPLE_LENGTH);
  size_t recursive_decoded_count = decode_bits_with_linear_search(
      encoded, recursive_bit_count, recursive_codes, decoded, SF_SAMPLE_LENGTH);
  size_t iterative_bit_count = encode_symbols_to_bits(
      source, SF_SAMPLE_LENGTH, iterative_codes, encoded, SF_SAMPLE_LENGTH);
  size_t trie_node_count = build_decoding_trie(iterative_codes, trie);
  size_t trie_decoded_count = decode_bits_with_trie(
      encoded, iterative_bit_count, trie, decoded, SF_SAMPLE_LENGTH);

  uint32_t checksum = (uint32_t)(symbol_count ^ recursive_bit_count ^
                                 iterative_bit_count ^ recursive_decoded_count ^
                                 trie_decoded_count ^ trie_node_count) ^
                      decoded[13];

  checksum ^=
      (uint32_t)measure_weighted_code_length(frequencies, recursive_codes);
  checksum ^=
      (uint32_t)measure_weighted_code_length(frequencies, iterative_codes);

  return (int)((checksum ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
