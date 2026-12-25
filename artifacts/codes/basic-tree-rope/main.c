// @esw loop signed array libc char struct
#include <stdint.h>
#include <stdlib.h>

#define LEAF_CAPACITY 8u
#define TEXT_LENGTH 48u
#define ALPHABET_SIZE 26u
#define TEXT_STEP 7u
#define SECOND_INDEX_OFFSET 19u
#define EXIT_CODE_MASK 0x7fu
#define PAYLOAD_BUFFER_SIZE 16u

typedef struct RopeNode {
  uint32_t weight;
  uint32_t data_length;
  char data[LEAF_CAPACITY];
  struct RopeNode *left;
  struct RopeNode *right;
} RopeNode;

void free_rope(RopeNode *node);

/*
 * Returns the total character count of the rope rooted at node.
 */
static uint32_t compute_total_length(const RopeNode *node) {
  if (node == NULL) {
    return 0u;
  }

  if (node->left == NULL && node->right == NULL) {
    return node->data_length;
  }

  return node->weight + compute_total_length(node->right);
}

/*
 * Joins two ropes under a new internal node.
 * Returns the new root, or left if allocation fails (after freeing right).
 */
RopeNode *concat_ropes(RopeNode *left, RopeNode *right) {
  RopeNode *node = malloc(sizeof *node);

  if (node == NULL) {
    free_rope(right);
    return left;
  }

  node->weight = compute_total_length(left);
  node->data_length = 0u;
  node->left = left;
  node->right = right;
  return node;
}

/*
 * Builds a rope from the first slice_length characters of source, split into
 * leaves of at most LEAF_CAPACITY characters. Returns the root of the new rope,
 * or NULL if a leaf allocation fails.
 */
RopeNode *create_rope_from_slice(const char *source, uint32_t slice_length) {
  if (slice_length <= LEAF_CAPACITY) {
    RopeNode *leaf_node = malloc(sizeof *leaf_node);

    if (leaf_node == NULL) {
      return NULL;
    }

    leaf_node->weight = slice_length;
    leaf_node->data_length = slice_length;
    leaf_node->left = NULL;
    leaf_node->right = NULL;

    for (uint32_t i = 0u; i < slice_length; ++i) {
      leaf_node->data[i] = source[i];
    }

    return leaf_node;
  }

  uint32_t middle_index = slice_length / 2u;
  RopeNode *left = create_rope_from_slice(source, middle_index);
  RopeNode *right = create_rope_from_slice(source + middle_index,
                                           slice_length - middle_index);

  return concat_ropes(left, right);
}

/*
 * Returns the character at index, or '\0' if index is out of range.
 */
char get_char_iterative(const RopeNode *node, uint32_t index) {
  while (node != NULL) {
    if (node->left == NULL && node->right == NULL) {
      return index < node->data_length ? node->data[index] : '\0';
    }

    if (index < node->weight) {
      node = node->left;
    } else {
      index -= node->weight;
      node = node->right;
    }
  }

  return '\0';
}

/*
 * Returns the character at index, or '\0' if index is out of range.
 */
char get_char_recursive(const RopeNode *node, uint32_t index) {
  if (node == NULL) {
    return '\0';
  }

  if (node->left == NULL && node->right == NULL) {
    return index < node->data_length ? node->data[index] : '\0';
  }

  if (index < node->weight) {
    return get_char_recursive(node->left, index);
  }

  return get_char_recursive(node->right, index - node->weight);
}

/*
 * Returns the sum of the bytes stored in every leaf of the rope rooted at node.
 */
uint32_t compute_rope_checksum(const RopeNode *node) {
  if (node == NULL) {
    return 0u;
  }

  if (node->left == NULL && node->right == NULL) {
    uint32_t byte_sum = 0u;

    for (uint32_t i = 0u; i < node->data_length; ++i) {
      byte_sum += (uint8_t)node->data[i];
    }

    return byte_sum;
  }

  return compute_rope_checksum(node->left) + compute_rope_checksum(node->right);
}

/*
 * Copies up to buffer_size characters, starting at start_index, from the rope
 * rooted at node into buffer. Returns the number of characters copied.
 */
uint32_t copy_rope_range_to_buffer(const RopeNode *node, uint32_t start_index,
                                   char *buffer, uint32_t buffer_size) {
  if (node == NULL || buffer_size == 0u) {
    return 0u;
  }

  if (node->left == NULL && node->right == NULL) {
    if (start_index >= node->data_length) {
      return 0u;
    }

    uint32_t copy_count = node->data_length - start_index;

    if (copy_count > buffer_size) {
      copy_count = buffer_size;
    }

    for (uint32_t i = 0u; i < copy_count; ++i) {
      buffer[i] = node->data[start_index + i];
    }

    return copy_count;
  }

  uint32_t copied_count = 0u;

  if (start_index < node->weight) {
    copied_count =
        copy_rope_range_to_buffer(node->left, start_index, buffer, buffer_size);
    start_index = 0u;
  } else {
    start_index -= node->weight;
  }

  if (copied_count < buffer_size) {
    copied_count += copy_rope_range_to_buffer(node->right, start_index,
                                              buffer + copied_count,
                                              buffer_size - copied_count);
  }

  return copied_count;
}

/*
 * Frees every node in the rope rooted at node.
 */
void free_rope(RopeNode *node) {
  if (node == NULL) {
    return;
  }

  free_rope(node->left);
  free_rope(node->right);
  free(node);
}

/*
 * Builds a rope from generated text, reads two characters and a checksum from
 * it, and returns an exit code derived from them.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (uint32_t)(unsigned char)argv[0][0];
  }

  char text[TEXT_LENGTH];

  for (uint32_t i = 0u; i < TEXT_LENGTH; ++i) {
    text[i] = (char)('a' + ((i * TEXT_STEP + seed) % ALPHABET_SIZE));
  }

  RopeNode *left_rope = create_rope_from_slice(text, TEXT_LENGTH / 2u);
  RopeNode *right_rope =
      create_rope_from_slice(text + TEXT_LENGTH / 2u, TEXT_LENGTH / 2u);
  RopeNode *root = concat_ropes(left_rope, right_rope);

  uint32_t first_char = (uint8_t)get_char_iterative(root, seed % TEXT_LENGTH);
  uint32_t second_char = (uint8_t)get_char_recursive(
      root, (seed + SECOND_INDEX_OFFSET) % TEXT_LENGTH);
  uint32_t checksum = compute_rope_checksum(root);
  uint32_t result = first_char + second_char + checksum;
  char payload_buffer[PAYLOAD_BUFFER_SIZE];
  uint32_t copied_count = copy_rope_range_to_buffer(
      root, seed % TEXT_LENGTH, payload_buffer, PAYLOAD_BUFFER_SIZE);

  free_rope(root);
  return (int)((result + copied_count) & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
