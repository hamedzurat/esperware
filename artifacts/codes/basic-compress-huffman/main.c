// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define SOURCE_LENGTH 64u
#define SYMBOL_COUNT 16u
#define SYMBOL_MASK 0xfu
#define MAX_NODE_COUNT 32u
#define MAX_CODE_LENGTH 16u
#define LENGTH_TABLE_SIZE (MAX_CODE_LENGTH + 1u)
#define PACKED_LENGTH_BYTE_COUNT (SYMBOL_COUNT / 2u)
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t frequency;
  int32_t left_index;
  int32_t right_index;
  int32_t symbol;
} HuffNode;

typedef struct {
  uint32_t code;
  uint32_t length;
} HuffCode;

/*
 * Counts how often each symbol (4-bit value) appears in the input.
 */
void huff_count_frequencies(const uint8_t *input, size_t length,
                            uint32_t frequencies[SYMBOL_COUNT]) {
  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    frequencies[symbol] = 0u;
  }

  for (size_t i = 0; i < length; ++i) {
    ++frequencies[input[i] & SYMBOL_MASK];
  }
}

/*
 * Builds a Huffman tree by joining the two smallest active nodes, found by a
 * full scan each round. Stores the node count in out_node_count and returns the
 * root index, or -1 when no symbol occurs.
 */
int32_t huff_build_scan(const uint32_t frequencies[SYMBOL_COUNT],
                        HuffNode nodes[MAX_NODE_COUNT],
                        size_t *out_node_count) {
  uint8_t active_flags[MAX_NODE_COUNT];
  size_t node_count = 0u;

  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    if (frequencies[symbol] > 0u) {
      nodes[node_count].frequency = frequencies[symbol];
      nodes[node_count].left_index = -1;
      nodes[node_count].right_index = -1;
      nodes[node_count].symbol = (int32_t)symbol;
      active_flags[node_count] = 1u;
      ++node_count;
    }
  }

  size_t remaining_count = node_count;
  while (remaining_count > 1u) {
    size_t smallest_index = node_count;
    size_t second_smallest_index = node_count;

    for (size_t i = 0; i < node_count; ++i) {
      if (active_flags[i] == 0u) {
        continue;
      }

      if (smallest_index == node_count ||
          nodes[i].frequency < nodes[smallest_index].frequency) {
        second_smallest_index = smallest_index;
        smallest_index = i;
      } else if (second_smallest_index == node_count ||
                 nodes[i].frequency < nodes[second_smallest_index].frequency) {
        second_smallest_index = i;
      }
    }

    active_flags[smallest_index] = 0u;
    active_flags[second_smallest_index] = 0u;

    nodes[node_count].frequency = nodes[smallest_index].frequency +
                                  nodes[second_smallest_index].frequency;
    nodes[node_count].left_index = (int32_t)smallest_index;
    nodes[node_count].right_index = (int32_t)second_smallest_index;
    nodes[node_count].symbol = -1;
    active_flags[node_count] = 1u;
    ++node_count;
    --remaining_count;
  }

  *out_node_count = node_count;
  return node_count > 0u ? (int32_t)(node_count - 1u) : -1;
}

/*
 * Pushes a node index onto the min-heap ordered by frequency.
 */
static void heap_push(const HuffNode nodes[MAX_NODE_COUNT],
                      size_t heap[MAX_NODE_COUNT], size_t *heap_size,
                      size_t node_index) {
  size_t position = (*heap_size)++;
  heap[position] = node_index;

  while (position > 0u) {
    size_t parent_position = (position - 1u) >> 1u;

    if (nodes[heap[parent_position]].frequency <=
        nodes[heap[position]].frequency) {
      break;
    }

    size_t swapped_index = heap[parent_position];
    heap[parent_position] = heap[position];
    heap[position] = swapped_index;
    position = parent_position;
  }
}

/*
 * Removes and returns the node index with the smallest frequency from the
 * min-heap.
 */
static size_t heap_pop(const HuffNode nodes[MAX_NODE_COUNT],
                       size_t heap[MAX_NODE_COUNT], size_t *heap_size) {
  size_t popped_index = heap[0];
  size_t last_index = heap[--(*heap_size)];
  size_t position = 0u;

  while (position * 2u + 1u < *heap_size) {
    size_t child_position = position * 2u + 1u;

    if (child_position + 1u < *heap_size &&
        nodes[heap[child_position + 1u]].frequency <
            nodes[heap[child_position]].frequency) {
      ++child_position;
    }

    if (nodes[last_index].frequency <= nodes[heap[child_position]].frequency) {
      break;
    }

    heap[position] = heap[child_position];
    position = child_position;
  }

  if (*heap_size > 0u) {
    heap[position] = last_index;
  }

  return popped_index;
}

/*
 * Builds a Huffman tree by joining the two smallest nodes taken from a
 * min-heap. Stores the node count in out_node_count and returns the root index,
 * or -1 when no symbol occurs.
 */
int32_t huff_build_heap(const uint32_t frequencies[SYMBOL_COUNT],
                        HuffNode nodes[MAX_NODE_COUNT],
                        size_t *out_node_count) {
  size_t heap[MAX_NODE_COUNT];
  size_t heap_size = 0u;
  size_t node_count = 0u;

  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    if (frequencies[symbol] > 0u) {
      nodes[node_count].frequency = frequencies[symbol];
      nodes[node_count].left_index = -1;
      nodes[node_count].right_index = -1;
      nodes[node_count].symbol = (int32_t)symbol;
      heap_push(nodes, heap, &heap_size, node_count);
      ++node_count;
    }
  }

  while (heap_size > 1u) {
    size_t first_index = heap_pop(nodes, heap, &heap_size);
    size_t second_index = heap_pop(nodes, heap, &heap_size);

    nodes[node_count].frequency =
        nodes[first_index].frequency + nodes[second_index].frequency;
    nodes[node_count].left_index = (int32_t)first_index;
    nodes[node_count].right_index = (int32_t)second_index;
    nodes[node_count].symbol = -1;
    heap_push(nodes, heap, &heap_size, node_count);
    ++node_count;
  }

  *out_node_count = node_count;
  return heap_size == 1u ? (int32_t)heap[0] : -1;
}

/*
 * Assigns each leaf its code and length by walking the tree recursively.
 */
void huff_extract_codes_recursive(const HuffNode nodes[MAX_NODE_COUNT],
                                  int32_t node_index, uint32_t code,
                                  uint32_t length,
                                  HuffCode codes[SYMBOL_COUNT]) {
  if (node_index < 0) {
    return;
  }

  if (nodes[node_index].symbol >= 0) {
    codes[nodes[node_index].symbol].code = code;
    codes[nodes[node_index].symbol].length = length == 0u ? 1u : length;
    return;
  }

  huff_extract_codes_recursive(nodes, nodes[node_index].left_index, code << 1u,
                               length + 1u, codes);
  huff_extract_codes_recursive(nodes, nodes[node_index].right_index,
                               (code << 1u) | 1u, length + 1u, codes);
}

/*
 * Assigns each leaf its code and length by walking the tree with an explicit
 * stack.
 */
void huff_extract_codes_stack(const HuffNode nodes[MAX_NODE_COUNT],
                              int32_t root_index,
                              HuffCode codes[SYMBOL_COUNT]) {
  int32_t stack_node_indexes[MAX_NODE_COUNT];
  uint32_t stack_codes[MAX_NODE_COUNT];
  uint32_t stack_lengths[MAX_NODE_COUNT];
  size_t stack_size = 0u;

  if (root_index < 0) {
    return;
  }

  stack_node_indexes[stack_size] = root_index;
  stack_codes[stack_size] = 0u;
  stack_lengths[stack_size] = 0u;
  ++stack_size;

  while (stack_size > 0u) {
    --stack_size;
    int32_t node_index = stack_node_indexes[stack_size];
    uint32_t code = stack_codes[stack_size];
    uint32_t length = stack_lengths[stack_size];

    if (nodes[node_index].symbol >= 0) {
      codes[nodes[node_index].symbol].code = code;
      codes[nodes[node_index].symbol].length = length == 0u ? 1u : length;
    } else {
      stack_node_indexes[stack_size] = nodes[node_index].right_index;
      stack_codes[stack_size] = (code << 1u) | 1u;
      stack_lengths[stack_size] = length + 1u;
      ++stack_size;

      stack_node_indexes[stack_size] = nodes[node_index].left_index;
      stack_codes[stack_size] = code << 1u;
      stack_lengths[stack_size] = length + 1u;
      ++stack_size;
    }
  }
}

/*
 * Rebuilds the codes as canonical Huffman codes from the code lengths alone.
 * Stores the number of coded symbols in out_symbol_count.
 */
void huff_build_canonical(const HuffCode source_codes[SYMBOL_COUNT],
                          HuffCode canonical_codes[SYMBOL_COUNT],
                          uint32_t first_codes[LENGTH_TABLE_SIZE],
                          uint32_t length_counts[LENGTH_TABLE_SIZE],
                          uint8_t ordered_symbols[SYMBOL_COUNT],
                          size_t *out_symbol_count) {
  for (size_t i = 0; i < LENGTH_TABLE_SIZE; ++i) {
    length_counts[i] = 0u;
    first_codes[i] = 0u;
  }

  size_t used_symbol_count = 0u;
  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    canonical_codes[symbol].code = 0u;
    canonical_codes[symbol].length = source_codes[symbol].length;

    if (source_codes[symbol].length > 0u &&
        source_codes[symbol].length <= MAX_CODE_LENGTH) {
      ++length_counts[source_codes[symbol].length];
      ordered_symbols[used_symbol_count++] = (uint8_t)symbol;
    }
  }

  /* Sort by code length, then by symbol value. */
  for (size_t i = 1u; i < used_symbol_count; ++i) {
    uint8_t key_symbol = ordered_symbols[i];
    size_t insert_position = i;

    while (insert_position > 0u &&
           (source_codes[ordered_symbols[insert_position - 1u]].length >
                source_codes[key_symbol].length ||
            (source_codes[ordered_symbols[insert_position - 1u]].length ==
                 source_codes[key_symbol].length &&
             ordered_symbols[insert_position - 1u] > key_symbol))) {
      ordered_symbols[insert_position] = ordered_symbols[insert_position - 1u];
      --insert_position;
    }

    ordered_symbols[insert_position] = key_symbol;
  }

  uint32_t next_code_value = 0u;
  for (uint32_t code_length = 1u; code_length <= MAX_CODE_LENGTH;
       ++code_length) {
    first_codes[code_length] = next_code_value;
    next_code_value = (next_code_value + length_counts[code_length]) << 1u;
  }

  uint32_t next_codes[LENGTH_TABLE_SIZE];
  for (size_t i = 0; i < LENGTH_TABLE_SIZE; ++i) {
    next_codes[i] = first_codes[i];
  }

  for (size_t i = 0; i < used_symbol_count; ++i) {
    uint8_t symbol = ordered_symbols[i];
    canonical_codes[symbol].code = next_codes[canonical_codes[symbol].length]++;
  }

  *out_symbol_count = used_symbol_count;
}

/*
 * Encodes every input symbol with its code, writing the bits into output.
 * Returns the number of bits written.
 */
size_t huff_encode_stream(const uint8_t *input, size_t length,
                          const HuffCode codes[SYMBOL_COUNT], uint8_t *output,
                          size_t capacity_bytes) {
  for (size_t i = 0; i < capacity_bytes; ++i) {
    output[i] = 0u;
  }

  size_t bit_position = 0u;
  size_t capacity_bits = capacity_bytes * 8u;

  for (size_t i = 0; i < length; ++i) {
    HuffCode symbol_code = codes[input[i] & SYMBOL_MASK];

    for (int bit_index = (int)symbol_code.length - 1;
         bit_index >= 0 && bit_position < capacity_bits; --bit_index) {
      if (((symbol_code.code >> (uint32_t)bit_index) & 1u) != 0u) {
        output[bit_position >> 3u] |=
            (uint8_t)(1u << (7u - (bit_position & 0x7u)));
      }

      ++bit_position;
    }
  }

  return bit_position;
}

/*
 * Decodes symbols by walking the tree from the root for each symbol.
 * Returns the number of symbols decoded.
 */
size_t huff_decode_tree(const uint8_t *input, size_t total_bits,
                        const HuffNode nodes[MAX_NODE_COUNT],
                        int32_t root_index, uint8_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bits && decoded_count < max_count &&
         root_index >= 0) {
    int32_t current_index = root_index;

    while (nodes[current_index].symbol < 0 && bit_position < total_bits) {
      uint32_t bit = ((uint32_t)input[bit_position >> 3u] >>
                      (7u - (bit_position & 0x7u))) &
                     1u;

      ++bit_position;
      current_index = bit == 0u ? nodes[current_index].left_index
                                : nodes[current_index].right_index;
    }

    if (nodes[current_index].symbol >= 0) {
      output[decoded_count] = (uint8_t)nodes[current_index].symbol;
      ++decoded_count;
    }
  }

  return decoded_count;
}

/*
 * Decodes symbols from canonical codes, reading one bit at a time until a code
 * matches. Returns the number of symbols decoded.
 */
size_t huff_decode_canonical(const uint8_t *input, size_t total_bits,
                             const uint32_t first_codes[LENGTH_TABLE_SIZE],
                             const uint32_t length_counts[LENGTH_TABLE_SIZE],
                             const uint8_t ordered_symbols[SYMBOL_COUNT],
                             uint8_t *output, size_t max_count) {
  size_t bit_position = 0u;
  size_t decoded_count = 0u;

  while (bit_position < total_bits && decoded_count < max_count) {
    uint32_t code = 0u;
    size_t ordered_offset = 0u;

    for (uint32_t code_length = 1u;
         code_length <= MAX_CODE_LENGTH && bit_position < total_bits;
         ++code_length) {
      uint32_t bit = ((uint32_t)input[bit_position >> 3u] >>
                      (7u - (bit_position & 0x7u))) &
                     1u;

      ++bit_position;
      code = (code << 1u) | bit;

      if (length_counts[code_length] > 0u && code >= first_codes[code_length] &&
          code - first_codes[code_length] < length_counts[code_length]) {
        output[decoded_count] =
            ordered_symbols[ordered_offset + (code - first_codes[code_length])];
        ++decoded_count;
        break;
      }

      ordered_offset += length_counts[code_length];
    }
  }

  return decoded_count;
}

/*
 * Returns the total number of bits needed to encode the frequencies with the
 * codes.
 */
size_t huff_total_bits(const uint32_t frequencies[SYMBOL_COUNT],
                       const HuffCode codes[SYMBOL_COUNT]) {
  size_t total_bit_count = 0u;

  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    total_bit_count += (size_t)frequencies[symbol] * codes[symbol].length;
  }

  return total_bit_count;
}

/*
 * Returns the longest code length, or 0 when no code is set.
 */
uint32_t huff_max_length(const HuffCode codes[SYMBOL_COUNT]) {
  uint32_t max_length = 0u;

  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    if (codes[symbol].length > max_length) {
      max_length = codes[symbol].length;
    }
  }

  return max_length;
}

/*
 * Returns 1 when the code lengths satisfy the Kraft inequality, otherwise 0.
 */
uint32_t huff_kraft_check(const HuffCode codes[SYMBOL_COUNT]) {
  uint32_t max_length = huff_max_length(codes);
  if (max_length == 0u || max_length > MAX_CODE_LENGTH) {
    return 0u;
  }

  uint32_t capacity = 1u << max_length;
  uint32_t kraft_sum = 0u;

  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    if (codes[symbol].length > 0u) {
      kraft_sum += 1u << (max_length - codes[symbol].length);
    }
  }

  return (uint32_t)(kraft_sum <= capacity);
}

/*
 * Packs each symbol's code length into a 4-bit nibble, two symbols per byte,
 * for a compact table. Returns 1 on success, or 0 when a length is too large
 * for a nibble.
 */
uint32_t
huff_pack_code_lengths_into_nibbles(const HuffCode codes[SYMBOL_COUNT],
                                    uint8_t packed[PACKED_LENGTH_BYTE_COUNT]) {
  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    if (codes[symbol].length > 0xfu) {
      return 0u;
    }
  }

  for (size_t byte_index = 0; byte_index < PACKED_LENGTH_BYTE_COUNT;
       ++byte_index) {
    uint32_t low_length = codes[2u * byte_index].length & 0xfu;
    uint32_t high_length = codes[2u * byte_index + 1u].length & 0xfu;

    packed[byte_index] = (uint8_t)(low_length | (high_length << 4u));
  }

  return 1u;
}

/*
 * Runs every Huffman builder and decoder on generated symbols.
 * Returns an exit code derived from the bit counts and decoded symbols.
 */
int main(int argc, char **argv) {
  uint8_t source[SOURCE_LENGTH];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 3u;

  for (size_t i = 0; i < SOURCE_LENGTH; ++i) {
    source[i] =
        (uint8_t)(((seed + (uint32_t)i * (uint32_t)i) >> 1u) & SYMBOL_MASK);
  }

  uint32_t frequencies[SYMBOL_COUNT];
  HuffCode recursive_codes[SYMBOL_COUNT];
  HuffCode stack_codes[SYMBOL_COUNT];

  for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
    recursive_codes[symbol].code = 0u;
    recursive_codes[symbol].length = 0u;
    stack_codes[symbol].code = 0u;
    stack_codes[symbol].length = 0u;
  }

  huff_count_frequencies(source, SOURCE_LENGTH, frequencies);

  HuffNode scan_nodes[MAX_NODE_COUNT];
  HuffNode heap_nodes[MAX_NODE_COUNT];
  size_t scan_node_count = 0u;
  size_t heap_node_count = 0u;
  int32_t scan_root =
      huff_build_scan(frequencies, scan_nodes, &scan_node_count);
  int32_t heap_root =
      huff_build_heap(frequencies, heap_nodes, &heap_node_count);

  huff_extract_codes_recursive(scan_nodes, scan_root, 0u, 0u, recursive_codes);
  huff_extract_codes_stack(heap_nodes, heap_root, stack_codes);

  HuffCode canonical_codes[SYMBOL_COUNT];
  uint32_t first_codes[LENGTH_TABLE_SIZE];
  uint32_t length_counts[LENGTH_TABLE_SIZE];
  uint8_t ordered_symbols[SYMBOL_COUNT];
  size_t used_symbol_count = 0u;
  huff_build_canonical(stack_codes, canonical_codes, first_codes, length_counts,
                       ordered_symbols, &used_symbol_count);

  uint8_t encoded[SOURCE_LENGTH];
  uint8_t decoded[SOURCE_LENGTH];
  size_t canonical_bit_count = huff_encode_stream(
      source, SOURCE_LENGTH, canonical_codes, encoded, SOURCE_LENGTH);
  size_t canonical_decoded_count = huff_decode_canonical(
      encoded, canonical_bit_count, first_codes, length_counts, ordered_symbols,
      decoded, SOURCE_LENGTH);

  size_t tree_bit_count = huff_encode_stream(
      source, SOURCE_LENGTH, recursive_codes, encoded, SOURCE_LENGTH);
  size_t tree_decoded_count = huff_decode_tree(
      encoded, tree_bit_count, scan_nodes, scan_root, decoded, SOURCE_LENGTH);

  uint32_t result_digest = (uint32_t)(canonical_bit_count ^ tree_bit_count ^
                                      canonical_decoded_count ^
                                      tree_decoded_count ^ used_symbol_count) ^
                           decoded[19];
  result_digest ^= (uint32_t)huff_total_bits(frequencies, canonical_codes);
  result_digest ^=
      huff_max_length(recursive_codes) ^ huff_kraft_check(canonical_codes);

  uint8_t packed_code_lengths[PACKED_LENGTH_BYTE_COUNT];
  uint32_t lengths_packed_ok =
      huff_pack_code_lengths_into_nibbles(canonical_codes, packed_code_lengths);

  return (int)((result_digest ^ lengths_packed_ok ^
                (uint32_t)packed_code_lengths[0] ^
                (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
