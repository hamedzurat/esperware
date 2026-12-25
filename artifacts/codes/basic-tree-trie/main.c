// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define ALPHABET_SIZE 26u
#define WORD_COUNT 24u
#define WORD_LENGTH 5u
#define LETTER_VARIETY 6u
#define WORD_INDEX_STEP 3u
#define LETTER_INDEX_STEP 5u
#define PREFIX_LENGTH 2u
#define PREFIX_LETTER_OFFSET 5u
#define EXIT_CODE_MASK 0x7fu

typedef struct TrieNode {
  struct TrieNode *children[ALPHABET_SIZE];
  uint32_t subtree_words;
  uint8_t is_terminal;
} TrieNode;

/*
 * Allocates an empty trie node.
 * Returns the new node, or NULL if allocation fails.
 */
static TrieNode *create_trie_node(void) {
  TrieNode *node = malloc(sizeof *node);

  if (node == NULL) {
    return NULL;
  }

  for (uint32_t i = 0u; i < ALPHABET_SIZE; ++i) {
    node->children[i] = NULL;
  }

  node->subtree_words = 0u;
  node->is_terminal = 0u;
  return node;
}

/*
 * Returns 1 if word is stored in the trie, otherwise 0.
 */
int contains_word(const TrieNode *root, const char *word) {
  if (root == NULL) {
    return 0;
  }

  const TrieNode *current_node = root;

  for (uint32_t i = 0u; word[i] != '\0'; ++i) {
    uint32_t letter_index = (uint32_t)(unsigned char)(word[i] - 'a');

    if (letter_index >= ALPHABET_SIZE ||
        current_node->children[letter_index] == NULL) {
      return 0;
    }

    current_node = current_node->children[letter_index];
  }

  return current_node->is_terminal != 0u;
}

/*
 * Inserts word into the trie, counting it under every node on its path.
 * Does nothing if root is NULL or word is already present. Stops early on a
 * non-lowercase letter or a failed allocation.
 */
void insert_word(TrieNode *root, const char *word) {
  if (root == NULL || contains_word(root, word)) {
    return;
  }

  TrieNode *current_node = root;

  current_node->subtree_words += 1u;

  for (uint32_t i = 0u; word[i] != '\0'; ++i) {
    uint32_t letter_index = (uint32_t)(unsigned char)(word[i] - 'a');

    if (letter_index >= ALPHABET_SIZE) {
      return;
    }

    if (current_node->children[letter_index] == NULL) {
      current_node->children[letter_index] = create_trie_node();

      if (current_node->children[letter_index] == NULL) {
        return;
      }
    }

    current_node = current_node->children[letter_index];
    current_node->subtree_words += 1u;
  }

  current_node->is_terminal = 1u;
}

/*
 * Returns the number of inserted words that start with prefix, or 0 if no node
 * matches.
 */
uint32_t count_words_with_prefix(const TrieNode *root, const char *prefix) {
  if (root == NULL) {
    return 0u;
  }

  const TrieNode *current_node = root;

  for (uint32_t i = 0u; prefix[i] != '\0'; ++i) {
    uint32_t letter_index = (uint32_t)(unsigned char)(prefix[i] - 'a');

    if (letter_index >= ALPHABET_SIZE ||
        current_node->children[letter_index] == NULL) {
      return 0u;
    }

    current_node = current_node->children[letter_index];
  }

  return current_node->subtree_words;
}

/*
 * Frees every node in the trie rooted at node.
 */
void free_trie(TrieNode *node) {
  if (node == NULL) {
    return;
  }

  for (uint32_t i = 0u; i < ALPHABET_SIZE; ++i) {
    free_trie(node->children[i]);
  }

  free(node);
}

/*
 * Inserts generated words, counts words under a generated prefix, checks one
 * word, and returns an exit code derived from those values.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  TrieNode *root = create_trie_node();
  char word_buffer[WORD_LENGTH + 1u];

  word_buffer[WORD_LENGTH] = '\0';

  for (uint32_t i = 0u; i < WORD_COUNT; ++i) {
    for (uint32_t j = 0u; j < WORD_LENGTH; ++j) {
      word_buffer[j] =
          (char)('a' + ((seed + i * WORD_INDEX_STEP + j * LETTER_INDEX_STEP) %
                        LETTER_VARIETY));
    }

    insert_word(root, word_buffer);
  }

  char prefix[PREFIX_LENGTH + 1u];

  prefix[0] = (char)('a' + (seed % LETTER_VARIETY));
  prefix[1] = (char)('a' + ((seed + PREFIX_LETTER_OFFSET) % LETTER_VARIETY));
  prefix[PREFIX_LENGTH] = '\0';

  uint32_t prefix_count = count_words_with_prefix(root, prefix);
  int is_word_present = contains_word(root, word_buffer);
  uint32_t total_words = root != NULL ? root->subtree_words : 0u;
  uint32_t result = prefix_count + (uint32_t)is_word_present + total_words;

  free_trie(root);
  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
