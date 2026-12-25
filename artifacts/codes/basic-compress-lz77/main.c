// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define SOURCE_LENGTH 48u
#define HASH_TABLE_SIZE 64u
#define DECODE_CAPACITY 64u
#define WINDOW_SIZE 16u
#define MATCH_LIMIT 16u
#define MAX_CHAIN_STEPS 8u
#define HASH_MULTIPLIER 2654435761u
#define HASH_SHIFT 26u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint16_t offset;
  uint16_t length;
  uint8_t next_byte;
} Lz77Token;

/*
 * Returns the length of the common run starting at two positions, checking one
 * byte at a time.
 */
size_t lz77_match_length_byte(const uint8_t *input, size_t first_position,
                              size_t second_position, size_t limit) {
  size_t match_length = 0;

  while (match_length < limit && input[first_position + match_length] ==
                                     input[second_position + match_length]) {
    match_length++;
  }

  return match_length;
}

/*
 * Returns the length of the common run starting at two positions, checking four
 * bytes per step.
 */
size_t lz77_match_length_unrolled4(const uint8_t *input, size_t first_position,
                                   size_t second_position, size_t limit) {
  size_t match_length = 0;

  while (match_length + 4u <= limit) {
    if (input[first_position + match_length] !=
        input[second_position + match_length]) {
      return match_length;
    }

    if (input[first_position + match_length + 1u] !=
        input[second_position + match_length + 1u]) {
      return match_length + 1u;
    }

    if (input[first_position + match_length + 2u] !=
        input[second_position + match_length + 2u]) {
      return match_length + 2u;
    }

    if (input[first_position + match_length + 3u] !=
        input[second_position + match_length + 3u]) {
      return match_length + 3u;
    }

    match_length += 4u;
  }

  while (match_length < limit && input[first_position + match_length] ==
                                     input[second_position + match_length]) {
    match_length++;
  }

  return match_length;
}

/*
 * Finds the longest match in the window by scanning candidates from oldest to
 * newest. Returns the token for the position, with its offset, length and
 * following byte.
 */
Lz77Token lz77_find_brute_forward(const uint8_t *input, size_t length,
                                  size_t position, size_t window_size) {
  size_t start = position > window_size ? position - window_size : 0u;
  size_t best_length = 0;
  size_t best_offset = 0;
  size_t max_length = length - position;

  for (size_t i = start; i < position; ++i) {
    size_t match_length =
        lz77_match_length_byte(input, i, position, max_length);

    if (match_length > best_length) {
      best_length = match_length;
      best_offset = position - i;
    }
  }

  uint8_t next_byte =
      (position + best_length < length) ? input[position + best_length] : 0u;
  return (Lz77Token){(uint16_t)best_offset, (uint16_t)best_length, next_byte};
}

/*
 * Finds the longest match in the window by scanning candidates from newest to
 * oldest. Returns the token for the position, with its offset, length and
 * following byte.
 */
Lz77Token lz77_find_brute_reverse(const uint8_t *input, size_t length,
                                  size_t position, size_t window_size) {
  size_t start = position > window_size ? position - window_size : 0u;
  size_t best_length = 0;
  size_t best_offset = 0;
  size_t max_length = length - position;

  for (size_t i = position; i > start; --i) {
    size_t candidate = i - 1u;
    size_t match_length =
        lz77_match_length_unrolled4(input, candidate, position, max_length);

    if (match_length > best_length) {
      best_length = match_length;
      best_offset = position - candidate;
    }
  }

  uint8_t next_byte =
      (position + best_length < length) ? input[position + best_length] : 0u;
  return (Lz77Token){(uint16_t)best_offset, (uint16_t)best_length, next_byte};
}

/*
 * Hashes the three bytes at position into a table index.
 */
static uint32_t lz77_hash_three_bytes(const uint8_t *input, size_t position) {
  uint32_t packed_bytes = ((uint32_t)input[position] << 16u) |
                          ((uint32_t)input[position + 1u] << 8u) |
                          (uint32_t)input[position + 2u];

  return (packed_bytes * HASH_MULTIPLIER) >> HASH_SHIFT;
}

/*
 * Finds a match using only the most recent position stored for the hash of the
 * next three bytes. Returns the token for the position.
 */
Lz77Token lz77_find_hash_single(const uint8_t *input, size_t length,
                                size_t position, int16_t *hash_heads) {
  size_t best_length = 0;
  size_t best_offset = 0;

  if (position + 3u <= length) {
    uint32_t hash_value = lz77_hash_three_bytes(input, position);
    int16_t candidate = hash_heads[hash_value];

    hash_heads[hash_value] = (int16_t)position;
    if (candidate >= 0) {
      best_length = lz77_match_length_byte(input, (size_t)candidate, position,
                                           length - position);
      best_offset = position - (size_t)candidate;
    }
  }

  uint8_t next_byte =
      (position + best_length < length) ? input[position + best_length] : 0u;
  return (Lz77Token){(uint16_t)best_offset, (uint16_t)best_length, next_byte};
}

/*
 * Finds the longest match among up to max_steps earlier positions with the same
 * hash. Returns the token for the position.
 */
Lz77Token lz77_find_hash_chain(const uint8_t *input, size_t length,
                               size_t position, int16_t *hash_heads,
                               int16_t *previous_positions, size_t max_steps) {
  size_t best_length = 0;
  size_t best_offset = 0;

  if (position + 3u <= length) {
    uint32_t hash_value = lz77_hash_three_bytes(input, position);
    int16_t candidate = hash_heads[hash_value];

    previous_positions[position] = candidate;
    hash_heads[hash_value] = (int16_t)position;

    for (size_t step = 0; step < max_steps && candidate >= 0; ++step) {
      size_t match_length = lz77_match_length_byte(input, (size_t)candidate,
                                                   position, length - position);

      if (match_length > best_length) {
        best_length = match_length;
        best_offset = position - (size_t)candidate;
      }

      candidate = previous_positions[(size_t)candidate];
    }
  }

  uint8_t next_byte =
      (position + best_length < length) ? input[position + best_length] : 0u;
  return (Lz77Token){(uint16_t)best_offset, (uint16_t)best_length, next_byte};
}

/*
 * Encodes the input with greedy matching, writing up to capacity tokens.
 * Returns the number of tokens written.
 */
size_t lz77_encode_greedy(const uint8_t *input, size_t length,
                          size_t window_size, Lz77Token *output_tokens,
                          size_t capacity) {
  size_t position = 0;
  size_t token_count = 0;

  while (position < length && token_count < capacity) {
    Lz77Token token =
        lz77_find_brute_forward(input, length, position, window_size);

    output_tokens[token_count] = token;
    ++token_count;
    position += (size_t)token.length + 1u;
  }

  return token_count;
}

/*
 * Encodes the input with lazy matching, which drops a match if the next
 * position has a much longer one. Returns the number of tokens written.
 */
size_t lz77_encode_lazy(const uint8_t *input, size_t length, size_t window_size,
                        Lz77Token *output_tokens, size_t capacity) {
  size_t position = 0;
  size_t token_count = 0;

  while (position < length && token_count < capacity) {
    Lz77Token current_token =
        lz77_find_brute_reverse(input, length, position, window_size);

    if (current_token.length >= 2u && position + 1u < length) {
      Lz77Token next_token =
          lz77_find_brute_reverse(input, length, position + 1u, window_size);

      if (next_token.length > current_token.length + 1u) {
        current_token = (Lz77Token){0u, 0u, input[position]};
      }
    }

    output_tokens[token_count] = current_token;
    ++token_count;
    position += (size_t)current_token.length + 1u;
  }

  return token_count;
}

/*
 * Rebuilds the input from tokens, copying each match byte by byte so overlaps
 * repeat. Returns the number of bytes written.
 */
size_t lz77_decode_byte_copy(const Lz77Token *tokens, size_t token_count,
                             uint8_t *output, size_t capacity) {
  size_t position = 0;

  for (size_t i = 0; i < token_count && position < capacity; ++i) {
    size_t match_length = tokens[i].length;
    size_t offset = tokens[i].offset;

    for (size_t j = 0; j < match_length && position < capacity; ++j) {
      output[position] =
          (offset > 0u && offset <= position) ? output[position - offset] : 0u;
      position++;
    }

    if (position < capacity) {
      output[position] = tokens[i].next_byte;
      position++;
    }
  }

  return position;
}

/*
 * Rebuilds the input from tokens, filling runs with a repeated byte when the
 * offset is 1. Returns the number of bytes written.
 */
size_t lz77_decode_overlap_rle(const Lz77Token *tokens, size_t token_count,
                               uint8_t *output, size_t capacity) {
  size_t position = 0;

  for (size_t i = 0; i < token_count && position < capacity; ++i) {
    size_t match_length = tokens[i].length;
    size_t offset = tokens[i].offset;

    if (offset == 1u && position > 0u) {
      uint8_t fill_byte = output[position - 1u];

      for (size_t j = 0; j < match_length && position < capacity; ++j) {
        output[position] = fill_byte;
        position++;
      }
    } else {
      for (size_t j = 0; j < match_length && position < capacity; ++j) {
        output[position] = (offset > 0u && offset <= position)
                               ? output[position - offset]
                               : 0u;
        position++;
      }
    }

    if (position < capacity) {
      output[position] = tokens[i].next_byte;
      position++;
    }
  }

  return position;
}

/*
 * Returns an FNV-style hash of every field of every token.
 */
uint32_t lz77_token_checksum(const Lz77Token *tokens, size_t token_count) {
  uint32_t hash_value = FNV_OFFSET_BASIS;

  for (size_t i = 0; i < token_count; ++i) {
    hash_value = (hash_value ^ tokens[i].offset) * FNV_PRIME;
    hash_value = (hash_value ^ tokens[i].length) * FNV_PRIME;
    hash_value = (hash_value ^ tokens[i].next_byte) * FNV_PRIME;
  }

  return hash_value;
}

/*
 * Runs every LZ77 matcher, encoder and decoder on generated bytes.
 * Returns an exit code derived from the match results and decoded bytes.
 */
int main(int argc, char **argv) {
  uint8_t source[SOURCE_LENGTH];
  int16_t previous_positions[SOURCE_LENGTH];
  int16_t hash_heads[HASH_TABLE_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SOURCE_LENGTH; ++i) {
    source[i] = (uint8_t)((seed + (uint32_t)(i % 7u)) & 0x0fu);
    previous_positions[i] = -1;
  }

  for (size_t i = 0; i < HASH_TABLE_SIZE; ++i) {
    hash_heads[i] = -1;
  }

  size_t direct_match_length =
      lz77_match_length_byte(source, 0u, 7u, MATCH_LIMIT);
  size_t unrolled_match_length =
      lz77_match_length_unrolled4(source, 0u, 7u, MATCH_LIMIT);

  Lz77Token forward_token =
      lz77_find_brute_forward(source, SOURCE_LENGTH, 14u, WINDOW_SIZE);
  Lz77Token reverse_token =
      lz77_find_brute_reverse(source, SOURCE_LENGTH, 14u, WINDOW_SIZE);
  Lz77Token single_hash_token =
      lz77_find_hash_single(source, SOURCE_LENGTH, 7u, hash_heads);
  Lz77Token chain_hash_token =
      lz77_find_hash_chain(source, SOURCE_LENGTH, 14u, hash_heads,
                           previous_positions, MAX_CHAIN_STEPS);

  Lz77Token greedy_tokens[SOURCE_LENGTH];
  Lz77Token lazy_tokens[SOURCE_LENGTH];
  size_t greedy_token_count = lz77_encode_greedy(
      source, SOURCE_LENGTH, WINDOW_SIZE, greedy_tokens, SOURCE_LENGTH);
  size_t lazy_token_count = lz77_encode_lazy(source, SOURCE_LENGTH, WINDOW_SIZE,
                                             lazy_tokens, SOURCE_LENGTH);

  uint8_t decoded_greedy[DECODE_CAPACITY];
  uint8_t decoded_lazy[DECODE_CAPACITY];
  size_t greedy_decoded_count = lz77_decode_byte_copy(
      greedy_tokens, greedy_token_count, decoded_greedy, DECODE_CAPACITY);
  size_t lazy_decoded_count = lz77_decode_overlap_rle(
      lazy_tokens, lazy_token_count, decoded_lazy, DECODE_CAPACITY);

  uint32_t greedy_checksum =
      lz77_token_checksum(greedy_tokens, greedy_token_count);
  uint32_t lazy_checksum = lz77_token_checksum(lazy_tokens, lazy_token_count);

  uint32_t result_digest =
      (uint32_t)(direct_match_length ^ unrolled_match_length ^
                 greedy_decoded_count ^ lazy_decoded_count) ^
      forward_token.offset ^ reverse_token.length ^
      single_hash_token.next_byte ^ chain_hash_token.offset ^ greedy_checksum ^
      lazy_checksum ^ decoded_greedy[0] ^ decoded_lazy[0] ^
      (uint32_t)(argv[0][0] == 0);

  return (int)(result_digest & EXIT_CODE_MASK);
}
