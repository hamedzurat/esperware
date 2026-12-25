// @esw loop signed libc char struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define VALUE_COUNT 64u
#define VALUE_MODULUS 101u
#define VALUE_STEP 37u
#define TARGET_INDEX 20u
#define EXIT_CODE_MASK 0x7fu

typedef struct Node {
  uint32_t value;
  struct Node *next;
} Node;

/*
 * Adds a value to the front of the list.
 * Returns true on success, or false if memory allocation fails.
 */
bool list_push_front(Node **head, uint32_t value) {
  Node *node = malloc(sizeof *node);

  if (node == NULL) {
    return false;
  }

  node->value = value;
  node->next = *head;
  *head = node;

  return true;
}

/*
 * Adds a value to the back of the list.
 * Returns true on success, or false if memory allocation fails.
 */
bool list_push_back(Node **head, uint32_t value) {
  Node **link = head;

  while (*link != NULL) {
    link = &(*link)->next;
  }

  return list_push_front(link, value);
}

/*
 * Inserts a value into a list sorted in ascending order.
 * Returns true on success, or false if memory allocation fails.
 */
bool list_insert_sorted(Node **head, uint32_t value) {
  Node **link = head;

  while (*link != NULL && (*link)->value < value) {
    link = &(*link)->next;
  }

  return list_push_front(link, value);
}

/*
 * Sums the values by walking the list with a loop.
 * Returns the sum, or 0 for an empty list.
 */
uint64_t list_sum_iterative(const Node *head) {
  uint64_t sum = 0;

  for (const Node *node = head; node != NULL; node = node->next) {
    sum += node->value;
  }

  return sum;
}

/*
 * Sums the values by walking the list with recursion.
 * Returns the sum, or 0 for an empty list.
 */
uint64_t list_sum_recursive(const Node *head) {
  if (head == NULL) {
    return 0;
  }

  return head->value + list_sum_recursive(head->next);
}

/*
 * Counts the nodes by walking the list with tail recursion.
 * Returns the count, starting from length.
 */
size_t list_length_tail_recursive(const Node *head, size_t length) {
  if (head == NULL) {
    return length;
  }

  return list_length_tail_recursive(head->next, length + 1);
}

/*
 * Finds the zero-based position of the first node with the value.
 * Returns the position, or the list length if the value is missing.
 */
size_t list_find_index(const Node *head, uint32_t value) {
  size_t index = 0;

  while (head != NULL && head->value != value) {
    head = head->next;
    ++index;
  }

  return index;
}

/*
 * Finds the middle node's value with slow and fast pointers.
 * Returns the value, or 0 for an empty list.
 */
uint32_t list_middle_two_pointer(const Node *head) {
  const Node *slow = head;
  const Node *fast = head;

  while (fast != NULL && fast->next != NULL) {
    slow = slow->next;
    fast = fast->next->next;
  }

  return slow != NULL ? slow->value : 0u;
}

/*
 * Removes the first node with the value by tracking the previous node.
 * Returns true if a node was removed, otherwise false.
 */
bool list_remove_with_previous(Node **head, uint32_t value) {
  Node *previous = NULL;
  Node *node = *head;

  while (node != NULL && node->value != value) {
    previous = node;
    node = node->next;
  }

  if (node == NULL) {
    return false;
  }

  if (previous == NULL) {
    *head = node->next;
  } else {
    previous->next = node->next;
  }

  free(node);

  return true;
}

/*
 * Removes the first node with the value by moving a pointer to the link.
 * Returns true if a node was removed, otherwise false.
 */
bool list_remove_with_link(Node **head, uint32_t value) {
  Node **link = head;

  while (*link != NULL && (*link)->value != value) {
    link = &(*link)->next;
  }

  if (*link == NULL) {
    return false;
  }

  Node *removed = *link;

  *link = removed->next;
  free(removed);

  return true;
}

/*
 * Reverses the list in place with a loop.
 * Returns the new head.
 */
Node *list_reverse_iterative(Node *head) {
  Node *previous = NULL;

  while (head != NULL) {
    Node *next = head->next;

    head->next = previous;
    previous = head;
    head = next;
  }

  return previous;
}

/*
 * Reverses the list in place with recursion.
 * Returns the new head.
 */
Node *list_reverse_recursive(Node *head) {
  if (head == NULL || head->next == NULL) {
    return head;
  }

  Node *reversed = list_reverse_recursive(head->next);

  head->next->next = head;
  head->next = NULL;

  return reversed;
}

/*
 * Frees every node in the list.
 */
void list_free(Node *head) {
  while (head != NULL) {
    Node *next = head->next;

    free(head);
    head = next;
  }
}

/*
 * Runs every singly linked list operation on the same generated values.
 * Returns an exit code derived from the operation results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  Node *stack_order = NULL;
  Node *queue_order = NULL;
  Node *sorted_list = NULL;
  bool ok = true;

  for (uint32_t i = 0; ok && i < VALUE_COUNT; ++i) {
    uint32_t value = (i * VALUE_STEP + seed) % VALUE_MODULUS;

    ok = list_push_front(&stack_order, value) &&
         list_push_back(&queue_order, value) &&
         list_insert_sorted(&sorted_list, value);
  }

  uint64_t total = 0;

  if (ok) {
    uint32_t target = (TARGET_INDEX * VALUE_STEP + seed) % VALUE_MODULUS;

    total += list_find_index(stack_order, target);
    total += list_remove_with_previous(&stack_order, target);
    total += list_remove_with_link(&queue_order, target);
    stack_order = list_reverse_iterative(stack_order);
    queue_order = list_reverse_recursive(queue_order);
    total += list_sum_iterative(stack_order);
    total += list_sum_recursive(queue_order);
    total += list_length_tail_recursive(queue_order, 0);
    total += list_middle_two_pointer(sorted_list);
    total += list_find_index(queue_order, target);
  }

  list_free(stack_order);
  list_free(queue_order);
  list_free(sorted_list);

  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
