// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define LZW_LITERAL_COUNT 256u
#define LZW_FIRST_DYNAMIC_CODE LZW_LITERAL_COUNT
#define LZW_DICTIONARY_CAPACITY 320u
#define LZW_INITIAL_CODE_BITS 9u
#define LZW_MAX_CODE_BITS 12u
#define LZW_CHECKSUM_MULTIPLIER 33u
#define LZW_HASH_MULTIPLIER 2654435761u
#define LZW_HASH_SHIFT 24u
#define LZW_HASH_TABLE_SIZE 64u
#define LZW_HASH_TABLE_MASK (LZW_HASH_TABLE_SIZE - 1u)
#define LZW_TRIE_NODE_COUNT 260u
#define LZW_DECODE_STACK_SIZE 64u
#define LZW_DECODE_BUFFER_SIZE 64u
#define LZW_CLEAR_RESET_LIMIT 270u
#define LZW_SAMPLE_LENGTH 48u
#define LZW_PACKED_PAIR_BYTES 3u

typedef struct {
  int16_t prefix_code;
  uint8_t symbol;
  uint8_t is_used;
} LzwEntry;

typedef struct {
  int16_t first_child;
  int16_t next_sibling;
  uint8_t symbol;
} LzwTrieNode;

/*
 * Marks the literal codes as used and clears every other dictionary entry.
 */
void lzw_initialize_dictionary(LzwEntry *dictionary, size_t capacity) {
  for (size_t i = 0; i < capacity; ++i) {
    dictionary[i].prefix_code = -1;
    dictionary[i].symbol = i < LZW_LITERAL_COUNT ? (uint8_t)i : 0u;
    dictionary[i].is_used = i < LZW_LITERAL_COUNT ? 1u : 0u;
  }
}

/*
 * Searches the dynamic entries in order for a (prefix_code, symbol) pair.
 * Returns the matching code, or -1 if none matches.
 */
int32_t lzw_find_code_linear(const LzwEntry *dictionary, size_t count,
                             int16_t prefix_code, uint8_t symbol) {
  for (size_t index = LZW_FIRST_DYNAMIC_CODE; index < count; ++index) {
    if (dictionary[index].is_used &&
        dictionary[index].prefix_code == prefix_code &&
        dictionary[index].symbol == symbol) {
      return (int32_t)index;
    }
  }

  return -1;
}

/*
 * Searches an open-addressing hash table of codes for a (prefix_code, symbol)
 * pair. Returns the matching code, or -1 if none matches.
 */
int32_t lzw_find_code_open_hash(const LzwEntry *dictionary,
                                const int16_t *hash_table, size_t hash_mask,
                                int16_t prefix_code, uint8_t symbol) {
  uint32_t key = ((uint32_t)(uint16_t)prefix_code << 8u) | (uint32_t)symbol;
  size_t slot =
      (size_t)((key * LZW_HASH_MULTIPLIER) >> LZW_HASH_SHIFT) & hash_mask;

  for (size_t probe_number = 0; probe_number <= hash_mask; ++probe_number) {
    int16_t entry_index = hash_table[(slot + probe_number) & hash_mask];

    if (entry_index < 0) {
      return -1;
    }

    if (dictionary[entry_index].prefix_code == prefix_code &&
        dictionary[entry_index].symbol == symbol) {
      return (int32_t)entry_index;
    }
  }

  return -1;
}

/*
 * Walks the child list of a trie node for the child with the given symbol.
 * Returns the child node, or -1 if there is none.
 */
int32_t lzw_find_trie_child(const LzwTrieNode *nodes, int16_t parent_node,
                            uint8_t symbol) {
  int16_t child = nodes[parent_node].first_child;

  while (child >= 0) {
    if (nodes[child].symbol == symbol) {
      return (int32_t)child;
    }

    child = nodes[child].next_sibling;
  }

  return -1;
}

/*
 * Encodes the source with LZW using a dictionary that never grows past its
 * capacity. Returns the number of output codes written.
 */
size_t lzw_encode_fixed_width(const uint8_t *source, size_t length,
                              uint16_t *output, size_t output_capacity) {
  LzwEntry dictionary[LZW_DICTIONARY_CAPACITY];
  lzw_initialize_dictionary(dictionary, LZW_DICTIONARY_CAPACITY);

  size_t next_code = LZW_FIRST_DYNAMIC_CODE;
  size_t output_count = 0;

  if (length == 0u) {
    return 0u;
  }

  int16_t current_code = (int16_t)source[0];

  for (size_t i = 1u; i < length && output_count < output_capacity; ++i) {
    int32_t existing_code =
        lzw_find_code_linear(dictionary, next_code, current_code, source[i]);

    if (existing_code >= 0) {
      current_code = (int16_t)existing_code;
    } else {
      output[output_count++] = (uint16_t)current_code;

      if (next_code < LZW_DICTIONARY_CAPACITY) {
        dictionary[next_code].prefix_code = current_code;
        dictionary[next_code].symbol = source[i];
        dictionary[next_code].is_used = 1u;
        next_code++;
      }

      current_code = (int16_t)source[i];
    }
  }

  if (output_count < output_capacity) {
    output[output_count++] = (uint16_t)current_code;
  }

  return output_count;
}

/*
 * Grows the bit width until it can hold next_code, up to the maximum code
 * width. Returns the resulting bit width.
 */
uint32_t lzw_code_bit_width(size_t next_code, uint32_t width) {
  while (width < LZW_MAX_CODE_BITS && next_code >= ((size_t)1u << width)) {
    width++;
  }

  return width;
}

/*
 * Encodes the source and resets the dictionary whenever it fills up.
 * Returns a checksum over the emitted codes and the number of resets.
 */
uint32_t lzw_encode_clear_reset(const uint8_t *source, size_t length,
                                size_t limit) {
  LzwEntry dictionary[LZW_DICTIONARY_CAPACITY];
  lzw_initialize_dictionary(dictionary, limit);

  size_t next_code = LZW_FIRST_DYNAMIC_CODE;
  uint32_t reset_count = 0u;
  uint32_t checksum = 0u;
  int16_t current_code = length > 0u ? (int16_t)source[0] : 0;

  for (size_t i = 1u; i < length; ++i) {
    int32_t existing_code =
        lzw_find_code_linear(dictionary, next_code, current_code, source[i]);

    if (existing_code >= 0) {
      current_code = (int16_t)existing_code;
    } else {
      checksum = (checksum * LZW_CHECKSUM_MULTIPLIER) ^
                 (uint32_t)(uint16_t)current_code;

      if (next_code < limit) {
        dictionary[next_code++] = (LzwEntry){current_code, source[i], 1u};
      } else {
        lzw_initialize_dictionary(dictionary, limit);
        next_code = LZW_FIRST_DYNAMIC_CODE;
        reset_count++;
      }

      current_code = (int16_t)source[i];
    }
  }

  return checksum ^ (uint32_t)(uint16_t)current_code ^ (reset_count << 4u);
}

/*
 * Expands a code by following its prefix chain and writes the symbols in
 * forward order. Returns the number of symbols written.
 */
size_t lzw_decode_stack_reverse(const LzwEntry *dictionary, uint16_t code,
                                uint8_t *output, size_t output_capacity) {
  uint8_t stack[LZW_DECODE_STACK_SIZE];
  size_t stack_pointer = 0;
  int16_t current_code = (int16_t)code;

  while (current_code >= 0 && stack_pointer < LZW_DECODE_STACK_SIZE) {
    stack[stack_pointer++] = dictionary[current_code].symbol;
    current_code = dictionary[current_code].prefix_code;
  }

  size_t written = 0;

  while (stack_pointer > 0u && written < output_capacity) {
    output[written++] = stack[--stack_pointer];
  }

  return written;
}

/*
 * Decodes LZW codes, including the case where a code refers to the entry being
 * built. Returns the number of bytes written.
 */
size_t lzw_decode_kwkwk(const uint16_t *codes, size_t code_count,
                        uint8_t *output, size_t output_capacity) {
  LzwEntry dictionary[LZW_DICTIONARY_CAPACITY];
  lzw_initialize_dictionary(dictionary, LZW_DICTIONARY_CAPACITY);

  if (code_count == 0u) {
    return 0u;
  }

  size_t next_code = LZW_FIRST_DYNAMIC_CODE;
  uint16_t previous_code = codes[0];
  size_t output_count = lzw_decode_stack_reverse(dictionary, previous_code,
                                                 output, output_capacity);
  uint8_t first_symbol = output[0];

  for (size_t i = 1u; i < code_count && output_count < output_capacity; ++i) {
    uint16_t code = codes[i];
    uint8_t decoded_chunk[LZW_DECODE_BUFFER_SIZE];
    size_t chunk_length = 0;

    if (code < next_code) {
      chunk_length = lzw_decode_stack_reverse(dictionary, code, decoded_chunk,
                                              LZW_DECODE_BUFFER_SIZE);
    } else {
      // Leave one slot free for the repeated first symbol.
      chunk_length =
          lzw_decode_stack_reverse(dictionary, previous_code, decoded_chunk,
                                   LZW_DECODE_BUFFER_SIZE - 1u);
      decoded_chunk[chunk_length++] = first_symbol;
    }

    first_symbol = decoded_chunk[0];

    for (size_t j = 0; j < chunk_length && output_count < output_capacity;
         ++j) {
      output[output_count++] = decoded_chunk[j];
    }

    if (next_code < LZW_DICTIONARY_CAPACITY) {
      dictionary[next_code++] =
          (LzwEntry){(int16_t)previous_code, first_symbol, 1u};
    }

    previous_code = code;
  }

  return output_count;
}

/*
 * Packs two 12-bit codes into three bytes.
 */
void lzw_pack_12bit_pair(uint16_t first_code, uint16_t second_code,
                         uint8_t output[LZW_PACKED_PAIR_BYTES]) {
  output[0] = (uint8_t)(first_code >> 4u);
  output[1] =
      (uint8_t)(((first_code & 0x0fu) << 4u) | ((second_code >> 8u) & 0x0fu));
  output[2] = (uint8_t)(second_code & 0xffu);
}

/*
 * Unpacks two 12-bit codes from three bytes.
 * Returns the XOR of the two codes.
 */
uint32_t lzw_unpack_12bit_pair(const uint8_t input[LZW_PACKED_PAIR_BYTES],
                               uint16_t *first_code, uint16_t *second_code) {
  *first_code =
      (uint16_t)(((uint16_t)input[0] << 4u) | ((uint16_t)input[1] >> 4u));
  *second_code =
      (uint16_t)((((uint16_t)input[1] & 0x0fu) << 8u) | (uint16_t)input[2]);

  return (uint32_t)(*first_code) ^ (uint32_t)(*second_code);
}

/*
 * Runs every LZW routine on generated input.
 * Returns an exit code derived from the intermediate results.
 */
int main(int argc, char **argv) {
  uint8_t source[LZW_SAMPLE_LENGTH];
  uint16_t codes[LZW_SAMPLE_LENGTH];
  uint8_t decoded[LZW_DECODE_BUFFER_SIZE];
  LzwEntry dictionary[LZW_DICTIONARY_CAPACITY];
  int16_t hash_table[LZW_HASH_TABLE_SIZE];
  LzwTrieNode nodes[LZW_TRIE_NODE_COUNT];

  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < LZW_SAMPLE_LENGTH; ++i) {
    source[i] = (uint8_t)((seed + (uint32_t)(i % 4u)) & 3u);
  }

  for (size_t i = 0; i < LZW_HASH_TABLE_SIZE; ++i) {
    hash_table[i] = -1;
  }

  lzw_initialize_dictionary(dictionary, LZW_DICTIONARY_CAPACITY);
  dictionary[LZW_FIRST_DYNAMIC_CODE] =
      (LzwEntry){(int16_t)source[0], source[1], 1u};

  uint32_t key = ((uint32_t)source[0] << 8u) | (uint32_t)source[1];

  hash_table[(size_t)((key * LZW_HASH_MULTIPLIER) >> LZW_HASH_SHIFT) &
             LZW_HASH_TABLE_MASK] = LZW_FIRST_DYNAMIC_CODE;

  for (size_t i = 0; i < LZW_TRIE_NODE_COUNT; ++i) {
    nodes[i] = (LzwTrieNode){-1, -1, 0u};
  }

  nodes[source[0]].first_child = LZW_FIRST_DYNAMIC_CODE;
  nodes[LZW_FIRST_DYNAMIC_CODE] = (LzwTrieNode){-1, -1, source[1]};

  int32_t linear_hit = lzw_find_code_linear(
      dictionary, LZW_FIRST_DYNAMIC_CODE + 1u, (int16_t)source[0], source[1]);
  int32_t hash_hit =
      lzw_find_code_open_hash(dictionary, hash_table, LZW_HASH_TABLE_MASK,
                              (int16_t)source[0], source[1]);
  int32_t trie_hit = lzw_find_trie_child(nodes, (int16_t)source[0], source[1]);

  size_t code_count = lzw_encode_fixed_width(source, LZW_SAMPLE_LENGTH, codes,
                                             LZW_SAMPLE_LENGTH);
  uint32_t bit_width = lzw_code_bit_width(LZW_FIRST_DYNAMIC_CODE + code_count,
                                          LZW_INITIAL_CODE_BITS);
  uint32_t clear_reset_checksum =
      lzw_encode_clear_reset(source, LZW_SAMPLE_LENGTH, LZW_CLEAR_RESET_LIMIT);

  size_t decoded_stack_length = lzw_decode_stack_reverse(
      dictionary, LZW_FIRST_DYNAMIC_CODE, decoded, LZW_DECODE_BUFFER_SIZE);
  size_t decoded_kwkwk_length =
      lzw_decode_kwkwk(codes, code_count, decoded, LZW_DECODE_BUFFER_SIZE);

  uint8_t packed[LZW_PACKED_PAIR_BYTES];
  lzw_pack_12bit_pair(codes[0], code_count > 1u ? codes[1] : 0u, packed);

  uint16_t unpacked_first_code = 0;
  uint16_t unpacked_second_code = 0;
  uint32_t unpacked_checksum = lzw_unpack_12bit_pair(
      packed, &unpacked_first_code, &unpacked_second_code);

  uint32_t hit_mix = (uint32_t)(linear_hit ^ hash_hit ^ trie_hit);
  uint32_t length_mix =
      (uint32_t)(code_count ^ decoded_stack_length ^ decoded_kwkwk_length);
  uint32_t sum = hit_mix ^ length_mix ^ bit_width ^ clear_reset_checksum ^
                 unpacked_checksum ^ decoded[0] ^ (uint32_t)(argv[0][0] == 0);

  return (int)(sum & 0x7fu);
}
