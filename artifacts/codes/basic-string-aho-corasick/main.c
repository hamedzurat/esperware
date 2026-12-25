// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define AHO_CORASICK_MAX_NODES 64
#define ALPHABET_SIZE 16
#define TEXT_LENGTH 64

typedef struct {
  uint16_t next_states[AHO_CORASICK_MAX_NODES * ALPHABET_SIZE];
  uint16_t failure_links[AHO_CORASICK_MAX_NODES];
  uint16_t dictionary_links[AHO_CORASICK_MAX_NODES];
  uint32_t output_mask[AHO_CORASICK_MAX_NODES];
  uint16_t output_count[AHO_CORASICK_MAX_NODES];
  uint16_t depth[AHO_CORASICK_MAX_NODES];
  size_t node_count;
} AhoCorasickTrie;

/*
 * Clears every node of the trie and leaves only the root node in use.
 */
void aho_corasick_trie_init(AhoCorasickTrie *trie) {
  for (size_t i = 0; i < AHO_CORASICK_MAX_NODES * ALPHABET_SIZE; ++i) {
    trie->next_states[i] = 0;
  }

  for (size_t i = 0; i < AHO_CORASICK_MAX_NODES; ++i) {
    trie->failure_links[i] = 0;
    trie->dictionary_links[i] = 0;
    trie->output_mask[i] = 0;
    trie->output_count[i] = 0;
    trie->depth[i] = 0;
  }

  trie->node_count = 1;
}

/*
 * Adds a pattern to the trie and marks its final node as an output.
 * Returns the final node, or 0 if the trie has no room for new nodes.
 */
uint16_t aho_corasick_insert_pattern(AhoCorasickTrie *trie,
                                     const uint8_t *pattern,
                                     size_t pattern_length,
                                     uint32_t pattern_id) {
  uint16_t current_node = 0;

  for (size_t i = 0; i < pattern_length; ++i) {
    size_t symbol_index = (size_t)(pattern[i] - 'a') % ALPHABET_SIZE;
    uint16_t next_node =
        trie->next_states[(size_t)current_node * ALPHABET_SIZE + symbol_index];

    if (next_node == 0) {
      if (trie->node_count >= AHO_CORASICK_MAX_NODES) {
        return 0;
      }

      next_node = (uint16_t)trie->node_count++;
      trie->next_states[(size_t)current_node * ALPHABET_SIZE + symbol_index] =
          next_node;
      trie->depth[next_node] = (uint16_t)(trie->depth[current_node] + 1u);
    }

    current_node = next_node;
  }

  if (pattern_id < 32u) {
    trie->output_mask[current_node] |= (1u << pattern_id);
  }

  trie->output_count[current_node] =
      (uint16_t)(trie->output_count[current_node] + 1u);

  return current_node;
}

/*
 * Fills in the failure links and the dictionary links by walking the trie
 * breadth first.
 */
void aho_corasick_build_failure_links_breadth_first(AhoCorasickTrie *trie) {
  uint16_t queue[AHO_CORASICK_MAX_NODES];
  size_t head = 0;
  size_t tail = 0;

  for (size_t symbol_index = 0; symbol_index < ALPHABET_SIZE; ++symbol_index) {
    uint16_t next_node = trie->next_states[symbol_index];

    if (next_node != 0) {
      trie->failure_links[next_node] = 0;
      queue[tail++] = next_node;
    }
  }

  while (head < tail) {
    uint16_t parent_node = queue[head++];

    for (size_t symbol_index = 0; symbol_index < ALPHABET_SIZE;
         ++symbol_index) {
      uint16_t child_node =
          trie->next_states[(size_t)parent_node * ALPHABET_SIZE + symbol_index];

      if (child_node == 0) {
        continue;
      }

      uint16_t candidate_node = trie->failure_links[parent_node];

      while (candidate_node != 0 &&
             trie->next_states[(size_t)candidate_node * ALPHABET_SIZE +
                               symbol_index] == 0) {
        candidate_node = trie->failure_links[candidate_node];
      }

      uint16_t failure_node =
          trie->next_states[(size_t)candidate_node * ALPHABET_SIZE +
                            symbol_index];

      trie->failure_links[child_node] = failure_node;
      trie->dictionary_links[child_node] =
          (trie->output_mask[failure_node] != 0)
              ? failure_node
              : trie->dictionary_links[failure_node];
      trie->output_mask[child_node] |= trie->output_mask[failure_node];
      trie->output_count[child_node] =
          (uint16_t)(trie->output_count[child_node] +
                     trie->output_count[failure_node]);
      queue[tail++] = child_node;
    }
  }
}

/*
 * Fills in every missing transition so each node can move on any symbol without
 * following failure links.
 */
void aho_corasick_build_complete_goto_table(AhoCorasickTrie *trie) {
  uint16_t queue[AHO_CORASICK_MAX_NODES];
  size_t head = 0;
  size_t tail = 0;

  for (size_t symbol_index = 0; symbol_index < ALPHABET_SIZE; ++symbol_index) {
    uint16_t next_node = trie->next_states[symbol_index];

    if (next_node != 0) {
      queue[tail++] = next_node;
    }
  }

  while (head < tail) {
    uint16_t parent_node = queue[head++];
    uint16_t failure_node = trie->failure_links[parent_node];

    for (size_t symbol_index = 0; symbol_index < ALPHABET_SIZE;
         ++symbol_index) {
      uint16_t child_node =
          trie->next_states[(size_t)parent_node * ALPHABET_SIZE + symbol_index];

      if (child_node != 0) {
        queue[tail++] = child_node;
      } else {
        trie->next_states[(size_t)parent_node * ALPHABET_SIZE + symbol_index] =
            trie->next_states[(size_t)failure_node * ALPHABET_SIZE +
                              symbol_index];
      }
    }
  }
}

/*
 * Counts the outputs found in the text, following failure links at each
 * mismatch. Returns the hit count.
 */
size_t aho_corasick_count_hits_with_failure_loop(const AhoCorasickTrie *trie,
                                                 const uint8_t *text,
                                                 size_t text_length) {
  uint16_t state = 0;
  size_t hit_count = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    while (state != 0 &&
           trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index] ==
               0) {
      state = trie->failure_links[state];
    }

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];
    hit_count += trie->output_count[state];
  }

  return hit_count;
}

/*
 * Counts the outputs found in the text with a complete transition table.
 * Returns the hit count.
 */
size_t aho_corasick_count_hits_with_dfa(const AhoCorasickTrie *trie,
                                        const uint8_t *text,
                                        size_t text_length) {
  uint16_t state = 0;
  size_t hit_count = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];
    hit_count += trie->output_count[state];
  }

  return hit_count;
}

/*
 * Returns the position just after the first text symbol that completes a match,
 * or text_length + 1 if none does.
 */
size_t aho_corasick_first_match_end(const AhoCorasickTrie *trie,
                                    const uint8_t *text, size_t text_length) {
  uint16_t state = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];

    if (trie->output_mask[state] != 0) {
      return i + 1;
    }
  }

  return text_length + 1;
}

/*
 * Returns the bit mask of every pattern id that appears in the text.
 */
uint32_t aho_corasick_match_mask(const AhoCorasickTrie *trie,
                                 const uint8_t *text, size_t text_length) {
  uint16_t state = 0;
  uint32_t seen_mask = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];
    seen_mask |= trie->output_mask[state];
  }

  return seen_mask;
}

/*
 * Counts the outputs reached by following dictionary links from each text
 * position. Returns the link count.
 */
size_t aho_corasick_count_dictionary_links(const AhoCorasickTrie *trie,
                                           const uint8_t *text,
                                           size_t text_length) {
  uint16_t state = 0;
  size_t link_count = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];

    for (uint16_t dictionary_node = state; dictionary_node != 0;
         dictionary_node = trie->dictionary_links[dictionary_node]) {
      if (trie->output_count[dictionary_node] != 0) {
        ++link_count;
      }
    }
  }

  return link_count;
}

/*
 * Sums the depth of every node that completes a match.
 * Returns the sum.
 */
size_t aho_corasick_sum_match_depths(const AhoCorasickTrie *trie,
                                     const uint8_t *text, size_t text_length) {
  uint16_t state = 0;
  size_t total_depth = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];

    if (trie->output_mask[state] != 0) {
      total_depth += trie->depth[state];
    }
  }

  return total_depth;
}

/*
 * Counts matches that do not overlap, restarting from the root after each
 * match. Returns the match count.
 */
size_t aho_corasick_count_nonoverlapping_matches(const AhoCorasickTrie *trie,
                                                 const uint8_t *text,
                                                 size_t text_length) {
  uint16_t state = 0;
  size_t match_count = 0;

  for (size_t i = 0; i < text_length; ++i) {
    size_t symbol_index = (size_t)(text[i] - 'a') % ALPHABET_SIZE;

    state = trie->next_states[(size_t)state * ALPHABET_SIZE + symbol_index];

    if (trie->output_mask[state] != 0) {
      ++match_count;
      state = 0;
    }
  }

  return match_count;
}

/*
 * Builds a trie from generated patterns, runs every search on generated text,
 * and returns an exit code derived from the checksum.
 */
int main(int argc, char **argv) {
  AhoCorasickTrie trie;

  aho_corasick_trie_init(&trie);

  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  uint8_t first_pattern[3];
  uint8_t second_pattern[4];
  uint8_t suffix_pattern[2];
  uint8_t gapped_pattern[3];

  for (size_t i = 0; i < 3; ++i) {
    first_pattern[i] = (uint8_t)('a' + ((i + seed) & 0x7u));
  }

  for (size_t i = 0; i < 4; ++i) {
    second_pattern[i] = (uint8_t)('a' + ((i + seed + 1u) & 0x7u));
  }

  suffix_pattern[0] = first_pattern[1];
  suffix_pattern[1] = first_pattern[2];
  gapped_pattern[0] = second_pattern[0];
  gapped_pattern[1] = second_pattern[2];
  gapped_pattern[2] = second_pattern[3];

  uint16_t end_node_sum = 0;

  end_node_sum = (uint16_t)(end_node_sum + aho_corasick_insert_pattern(
                                               &trie, first_pattern, 3, 0));
  end_node_sum = (uint16_t)(end_node_sum + aho_corasick_insert_pattern(
                                               &trie, second_pattern, 4, 1));
  end_node_sum = (uint16_t)(end_node_sum + aho_corasick_insert_pattern(
                                               &trie, suffix_pattern, 2, 2));
  end_node_sum = (uint16_t)(end_node_sum + aho_corasick_insert_pattern(
                                               &trie, gapped_pattern, 3, 3));
  aho_corasick_build_failure_links_breadth_first(&trie);

  uint8_t text[TEXT_LENGTH];

  for (size_t i = 0; i < TEXT_LENGTH; ++i) {
    text[i] = (uint8_t)('a' + ((i * 5u + seed) & 0x7u));
  }

  text[12] = first_pattern[0];
  text[13] = first_pattern[1];
  text[14] = first_pattern[2];
  text[30] = second_pattern[0];
  text[31] = second_pattern[1];
  text[32] = second_pattern[2];
  text[33] = second_pattern[3];

  size_t checksum = end_node_sum;

  checksum +=
      aho_corasick_count_hits_with_failure_loop(&trie, text, TEXT_LENGTH);
  aho_corasick_build_complete_goto_table(&trie);
  checksum += aho_corasick_count_hits_with_dfa(&trie, text, TEXT_LENGTH);
  checksum += aho_corasick_first_match_end(&trie, text, TEXT_LENGTH);
  checksum += aho_corasick_match_mask(&trie, text, TEXT_LENGTH);
  checksum += aho_corasick_count_dictionary_links(&trie, text, TEXT_LENGTH);
  checksum += aho_corasick_sum_match_depths(&trie, text, TEXT_LENGTH);
  checksum +=
      aho_corasick_count_nonoverlapping_matches(&trie, text, TEXT_LENGTH);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
