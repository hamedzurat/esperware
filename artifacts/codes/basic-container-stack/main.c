// @esw loop array libc char enum struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define HASH_MULTIPLIER 31u
#define VALUE_STRIDE 7u
#define EXIT_CODE_MASK 0x7fu

// Each variant keeps the same LIFO order with an index, a pointer, heap links,
// or call frames.
enum { STACK_CAPACITY = 64 };

typedef struct Node {
  uint32_t value;
  struct Node *next;
} Node;

/*
 * Pushes up to STACK_CAPACITY values onto an indexed array stack, then pops
 * them into a hash. Returns the hash of the popped values.
 */
uint32_t hash_values_with_index_stack(const uint32_t *values, size_t count) {
  uint32_t stack_items[STACK_CAPACITY];
  size_t stack_count = 0;

  for (size_t i = 0; i < count && stack_count < STACK_CAPACITY; ++i) {
    stack_items[stack_count++] = values[i];
  }

  uint32_t result = 0;

  while (stack_count > 0) {
    result = result * HASH_MULTIPLIER + stack_items[--stack_count];
  }

  return result;
}

/*
 * Pushes up to STACK_CAPACITY values onto a pointer-based stack, then pops them
 * into a hash. Returns the hash of the popped values.
 */
uint32_t hash_values_with_pointer_stack(const uint32_t *values, size_t count) {
  uint32_t stack_items[STACK_CAPACITY];
  uint32_t *top = stack_items;
  const uint32_t *stack_end = stack_items + STACK_CAPACITY;

  for (size_t i = 0; i < count && top != stack_end; ++i) {
    *top++ = values[i];
  }

  uint32_t result = 0;

  while (top != stack_items) {
    result = result * HASH_MULTIPLIER + *--top;
  }

  return result;
}

/*
 * Pushes a new node holding the value onto the linked stack.
 * Returns 1 on success, or 0 if the node could not be allocated.
 */
int push_value_onto_linked_stack(Node **top, uint32_t value) {
  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return 0;
  }

  node->value = value;
  node->next = *top;
  *top = node;
  return 1;
}

/*
 * Removes the top node from the linked stack and returns its value. The stack
 * must not be empty.
 */
uint32_t pop_value_from_linked_stack(Node **top) {
  Node *node = *top;
  uint32_t value = node->value;

  *top = node->next;
  free(node);
  return value;
}

/*
 * Pushes values onto a heap-linked stack, then pops them into a hash.
 * Returns the hash of the popped values, or 0 if any push failed.
 */
uint32_t hash_values_with_linked_stack(const uint32_t *values, size_t count) {
  Node *top = NULL;
  int is_push_complete = 1;

  for (size_t i = 0; is_push_complete && i < count; ++i) {
    is_push_complete = push_value_onto_linked_stack(&top, values[i]);
  }

  uint32_t result = 0;

  while (top != NULL) {
    result = result * HASH_MULTIPLIER + pop_value_from_linked_stack(&top);
  }

  return is_push_complete ? result : 0u;
}

/*
 * Hashes the values by recursing once per value, so the last value is combined
 * first. Returns the hash of all count values.
 */
uint32_t hash_values_with_call_stack(const uint32_t *values, size_t count) {
  if (count == 0) {
    return 0;
  }

  uint32_t hash_of_remaining_values =
      hash_values_with_call_stack(values + 1, count - 1);

  return hash_of_remaining_values * HASH_MULTIPLIER + values[0];
}

/*
 * Runs every stack variant on the same generated values and combines their
 * hashes. Returns an exit code derived from the combined hash.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t values[STACK_CAPACITY];

  for (size_t i = 0; i < STACK_CAPACITY; ++i) {
    values[i] = (uint32_t)i * VALUE_STRIDE + seed;
  }

  uint32_t result = hash_values_with_index_stack(values, STACK_CAPACITY) +
                    hash_values_with_pointer_stack(values, STACK_CAPACITY - 3) +
                    hash_values_with_linked_stack(values, STACK_CAPACITY - 7) +
                    hash_values_with_call_stack(values, STACK_CAPACITY - 12);

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
