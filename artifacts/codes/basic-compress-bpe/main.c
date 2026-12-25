// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define ALPHABET_SIZE 16u
#define BASE_TOKEN_ID 16u
#define MAX_STACK_SIZE 64u
#define MAX_EXPANSION_DEPTH 16u
#define KNUTH_HASH_MULTIPLIER 2654435761u
#define SLOT_HASH_SHIFT 24u
#define KEY_TOKEN_SHIFT 16u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define SOURCE_LENGTH 48u
#define PATTERN_PERIOD 5u
#define TOKEN_MASK 7u
#define HASH_TABLE_CAPACITY 64u
#define OUTPUT_CAPACITY 64u
#define MAX_RULES 8u
#define MERGE_COUNT 6u
#define PAIR_COUNT_TABLE_SIZE (ALPHABET_SIZE * ALPHABET_SIZE)
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint16_t left_token;
  uint16_t right_token;
  uint16_t merged_token;
} BpeRule;

typedef struct {
  uint32_t key;
  uint16_t count;
  uint8_t is_used;
} BpeHashSlot;

/*
 * Counts every adjacent pair by comparing each pair against all others.
 * Returns the count of the most frequent pair and stores that pair in best_left
 * and best_right.
 */
uint32_t bpe_count_pair_naive(const uint16_t *tokens, size_t token_count,
                              uint16_t *best_left, uint16_t *best_right) {
  uint32_t best_count = 0u;

  for (size_t i = 0; i + 1u < token_count; ++i) {
    uint16_t left_token = tokens[i];
    uint16_t right_token = tokens[i + 1u];
    uint32_t pair_count = 0u;

    for (size_t j = 0; j + 1u < token_count; ++j) {
      if (tokens[j] == left_token && tokens[j + 1u] == right_token) {
        pair_count++;
      }
    }

    if (pair_count > best_count) {
      best_count = pair_count;
      *best_left = left_token;
      *best_right = right_token;
    }
  }

  return best_count;
}

/*
 * Counts adjacent pairs in a flat alphabet_size by alphabet_size matrix.
 * Returns the count of the most frequent pair and stores that pair in best_left
 * and best_right.
 */
uint32_t bpe_count_pair_matrix(const uint16_t *tokens, size_t token_count,
                               size_t alphabet_size, uint16_t *pair_counts,
                               uint16_t *best_left, uint16_t *best_right) {
  for (size_t i = 0; i < alphabet_size * alphabet_size; ++i) {
    pair_counts[i] = 0u;
  }

  uint32_t best_count = 0u;

  for (size_t i = 0; i + 1u < token_count; ++i) {
    size_t pair_index =
        (size_t)tokens[i] * alphabet_size + (size_t)tokens[i + 1u];
    uint32_t pair_count = (uint32_t)(++pair_counts[pair_index]);

    if (pair_count > best_count) {
      best_count = pair_count;
      *best_left = tokens[i];
      *best_right = tokens[i + 1u];
    }
  }

  return best_count;
}

/*
 * Counts adjacent pairs in an open-addressing hash table with linear probing.
 * Returns the count of the most frequent pair and stores that pair in best_left
 * and best_right.
 */
uint32_t bpe_count_pair_open_hash(const uint16_t *tokens, size_t token_count,
                                  BpeHashSlot *table, size_t capacity,
                                  uint16_t *best_left, uint16_t *best_right) {
  for (size_t i = 0; i < capacity; ++i) {
    table[i] = (BpeHashSlot){0u, 0u, 0u};
  }

  size_t slot_mask = capacity - 1u;
  uint32_t best_count = 0u;

  for (size_t i = 0; i + 1u < token_count; ++i) {
    uint32_t key =
        ((uint32_t)tokens[i] << KEY_TOKEN_SHIFT) | (uint32_t)tokens[i + 1u];
    size_t home_slot =
        (size_t)((key * KNUTH_HASH_MULTIPLIER) >> SLOT_HASH_SHIFT) & slot_mask;

    for (size_t probe = 0; probe < capacity; ++probe) {
      size_t slot_index = (home_slot + probe) & slot_mask;

      if (!table[slot_index].is_used) {
        table[slot_index] = (BpeHashSlot){key, 1u, 1u};
      } else if (table[slot_index].key == key) {
        table[slot_index].count++;
      } else {
        continue;
      }

      if (table[slot_index].count > best_count) {
        best_count = table[slot_index].count;
        *best_left = tokens[i];
        *best_right = tokens[i + 1u];
      }

      break;
    }
  }

  return best_count;
}

/*
 * Replaces every non-overlapping left, right pair in source with merged_token,
 * writing to destination. Returns the number of tokens written.
 */
size_t bpe_merge_out_of_place(const uint16_t *source, size_t token_count,
                              uint16_t left_token, uint16_t right_token,
                              uint16_t merged_token, uint16_t *destination) {
  size_t output_length = 0;

  for (size_t i = 0; i < token_count; ++i) {
    if (i + 1u < token_count && source[i] == left_token &&
        source[i + 1u] == right_token) {
      destination[output_length++] = merged_token;
      i++;
    } else {
      destination[output_length++] = source[i];
    }
  }

  return output_length;
}

/*
 * Replaces every non-overlapping left, right pair in the buffer with
 * merged_token, in place. Returns the new token count.
 */
size_t bpe_merge_in_place(uint16_t *buffer, size_t token_count,
                          uint16_t left_token, uint16_t right_token,
                          uint16_t merged_token) {
  size_t read_index = 0;
  size_t write_index = 0;

  while (read_index < token_count) {
    if (read_index + 1u < token_count && buffer[read_index] == left_token &&
        buffer[read_index + 1u] == right_token) {
      buffer[write_index++] = merged_token;
      read_index += 2u;
    } else {
      buffer[write_index++] = buffer[read_index++];
    }
  }

  return write_index;
}

/*
 * Learns merge rules by repeatedly merging the most frequent pair while it
 * occurs at least twice. Returns the number of rules learned and stores the
 * final token count in out_length.
 */
size_t bpe_train_rules(uint16_t *buffer, size_t token_count,
                       uint16_t next_token_id, size_t merge_limit,
                       BpeRule *rules, size_t *out_length) {
  size_t rule_count = 0;

  for (size_t merge_index = 0; merge_index < merge_limit && token_count >= 2u;
       ++merge_index) {
    uint16_t left_token = 0;
    uint16_t right_token = 0;
    uint32_t pair_count =
        bpe_count_pair_naive(buffer, token_count, &left_token, &right_token);

    if (pair_count < 2u) {
      break;
    }

    rules[rule_count] = (BpeRule){left_token, right_token, next_token_id};
    token_count = bpe_merge_in_place(buffer, token_count, left_token,
                                     right_token, next_token_id);
    next_token_id++;
    rule_count++;
  }

  *out_length = token_count;
  return rule_count;
}

/*
 * Applies each rule in order to the buffer, merging in place.
 * Returns the token count after all rules have run.
 */
size_t bpe_apply_rules_seq(uint16_t *buffer, size_t token_count,
                           const BpeRule *rules, size_t rule_count) {
  for (size_t rule_index = 0; rule_index < rule_count; ++rule_index) {
    token_count = bpe_merge_in_place(
        buffer, token_count, rules[rule_index].left_token,
        rules[rule_index].right_token, rules[rule_index].merged_token);
  }

  return token_count;
}

/*
 * Expands a token back into base tokens by recursing into the rule that
 * produced it. Returns the number of base tokens written to output, at most
 * output_capacity.
 */
size_t bpe_expand_recursive(uint16_t token, const BpeRule *rules,
                            size_t rule_count, uint16_t base_id,
                            uint16_t *output, size_t output_capacity,
                            uint32_t depth) {
  if (output_capacity == 0u) {
    return 0u;
  }

  if (token < base_id || depth > MAX_EXPANSION_DEPTH) {
    output[0] = token;
    return 1u;
  }

  size_t rule_index = (size_t)(token - base_id);

  if (rule_index >= rule_count) {
    output[0] = token;
    return 1u;
  }

  size_t left_length =
      bpe_expand_recursive(rules[rule_index].left_token, rules, rule_count,
                           base_id, output, output_capacity, depth + 1u);
  size_t right_length = bpe_expand_recursive(
      rules[rule_index].right_token, rules, rule_count, base_id,
      output + left_length, output_capacity - left_length, depth + 1u);

  return left_length + right_length;
}

/*
 * Expands every token with an explicit stack instead of recursion.
 * Returns the number of base tokens written to output, at most output_capacity.
 */
size_t bpe_expand_stack(const uint16_t *tokens, size_t token_count,
                        const BpeRule *rules, size_t rule_count,
                        uint16_t base_id, uint16_t *output,
                        size_t output_capacity) {
  uint16_t stack[MAX_STACK_SIZE];
  size_t output_count = 0;

  for (size_t i = 0; i < token_count && output_count < output_capacity; ++i) {
    size_t stack_size = 0;

    stack[stack_size++] = tokens[i];

    while (stack_size > 0u && output_count < output_capacity) {
      uint16_t token = stack[--stack_size];

      if (token >= base_id && (size_t)(token - base_id) < rule_count &&
          stack_size + 2u <= MAX_STACK_SIZE) {
        size_t rule_index = (size_t)(token - base_id);

        stack[stack_size++] = rules[rule_index].right_token;
        stack[stack_size++] = rules[rule_index].left_token;
      } else {
        output[output_count++] = token;
      }
    }
  }

  return output_count;
}

/*
 * Counts the distinct adjacent pairs by checking each pair against the pairs
 * before it. Returns the number of distinct pairs.
 */
uint32_t bpe_count_distinct_pairs(const uint16_t *tokens, size_t token_count) {
  uint32_t distinct_count = 0u;

  for (size_t i = 0; i + 1u < token_count; ++i) {
    uint32_t is_seen = 0u;

    for (size_t j = 0; j < i; ++j) {
      if (tokens[j] == tokens[i] && tokens[j + 1u] == tokens[i + 1u]) {
        is_seen = 1u;
        break;
      }
    }

    distinct_count += (is_seen == 0u) ? 1u : 0u;
  }

  return distinct_count;
}

/*
 * Hashes the rule table with FNV-1a, starting from coded_len.
 * Returns the 32-bit digest.
 */
uint32_t bpe_vocab_digest(const BpeRule *rules, size_t rule_count,
                          size_t coded_len) {
  uint32_t digest = FNV_OFFSET_BASIS ^ (uint32_t)coded_len;

  for (size_t i = 0; i < rule_count; ++i) {
    digest = (digest ^ rules[i].left_token) * FNV_PRIME;
    digest = (digest ^ rules[i].right_token) * FNV_PRIME;
    digest = (digest ^ rules[i].merged_token) * FNV_PRIME;
  }

  return digest;
}

/*
 * Runs every pair counter, merge, rule and expansion routine on generated
 * tokens. Returns an exit code derived from the results and the first byte of
 * argv[0].
 */
int main(int argc, char **argv) {
  uint16_t source_tokens[SOURCE_LENGTH];
  uint16_t buffer_for_training[SOURCE_LENGTH];
  uint16_t buffer_for_applying[SOURCE_LENGTH];
  uint16_t output_one[OUTPUT_CAPACITY];
  uint16_t output_two[OUTPUT_CAPACITY];
  uint16_t pair_counts[PAIR_COUNT_TABLE_SIZE];
  BpeHashSlot hash_table[HASH_TABLE_CAPACITY];
  BpeRule rules[MAX_RULES];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SOURCE_LENGTH; ++i) {
    source_tokens[i] =
        (uint16_t)((seed + (uint32_t)(i % PATTERN_PERIOD)) & TOKEN_MASK);
    buffer_for_training[i] = source_tokens[i];
    buffer_for_applying[i] = source_tokens[i];
  }

  uint16_t naive_left = 0;
  uint16_t naive_right = 0;
  uint16_t matrix_left = 0;
  uint16_t matrix_right = 0;
  uint16_t hash_left = 0;
  uint16_t hash_right = 0;

  uint32_t naive_pair_count = bpe_count_pair_naive(source_tokens, SOURCE_LENGTH,
                                                   &naive_left, &naive_right);
  uint32_t matrix_pair_count =
      bpe_count_pair_matrix(source_tokens, SOURCE_LENGTH, ALPHABET_SIZE,
                            pair_counts, &matrix_left, &matrix_right);
  uint32_t hash_pair_count =
      bpe_count_pair_open_hash(source_tokens, SOURCE_LENGTH, hash_table,
                               HASH_TABLE_CAPACITY, &hash_left, &hash_right);
  size_t merged_length =
      bpe_merge_out_of_place(source_tokens, SOURCE_LENGTH, naive_left,
                             naive_right, BASE_TOKEN_ID, output_one);
  size_t coded_length = 0;
  size_t rule_count =
      bpe_train_rules(buffer_for_training, SOURCE_LENGTH, BASE_TOKEN_ID,
                      MERGE_COUNT, rules, &coded_length);
  size_t rule_applied_length = bpe_apply_rules_seq(
      buffer_for_applying, SOURCE_LENGTH, rules, rule_count);
  size_t expanded_recursive_length =
      rule_count > 0u
          ? bpe_expand_recursive(rules[rule_count - 1u].merged_token, rules,
                                 rule_count, BASE_TOKEN_ID, output_one,
                                 OUTPUT_CAPACITY, 0u)
          : 0u;
  size_t expanded_stack_length =
      bpe_expand_stack(buffer_for_applying, rule_applied_length, rules,
                       rule_count, BASE_TOKEN_ID, output_two, OUTPUT_CAPACITY);
  uint32_t distinct_pair_count =
      bpe_count_distinct_pairs(source_tokens, SOURCE_LENGTH);
  uint32_t vocab_digest = bpe_vocab_digest(rules, rule_count, coded_length);
  uint32_t checksum = naive_pair_count ^ matrix_pair_count ^ hash_pair_count ^
                      (uint32_t)(merged_length ^ rule_applied_length ^
                                 expanded_recursive_length ^
                                 expanded_stack_length ^ rule_count) ^
                      distinct_pair_count ^ vocab_digest ^ output_two[0] ^
                      (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & EXIT_CODE_MASK);
}
