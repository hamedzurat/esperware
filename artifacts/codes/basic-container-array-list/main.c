// @esw loop signed array libc struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define ARRAY_LIST_INITIAL_CAPACITY 4u
#define APPEND_COUNT 64u
#define DIGEST_MULTIPLIER 31u

typedef struct {
  uint32_t *data;
  size_t size;
  size_t capacity;
} ArrayList;

/*
 * Grows the backing buffer, doubling its capacity, until it holds at least
 * min_capacity values. Returns true on success, or false if the allocation
 * fails or would overflow.
 */
bool reserve_array_list_capacity(ArrayList *list, size_t min_capacity) {
  if (min_capacity <= list->capacity) {
    return true;
  }

  size_t capacity =
      list->capacity != 0 ? list->capacity : ARRAY_LIST_INITIAL_CAPACITY;

  while (capacity < min_capacity) {
    if (capacity > SIZE_MAX / (2 * sizeof *list->data)) {
      return false;
    }

    capacity *= 2;
  }

  uint32_t *data = realloc(list->data, capacity * sizeof *data);

  if (data == NULL) {
    return false;
  }

  list->data = data;
  list->capacity = capacity;

  return true;
}

/*
 * Appends a value to the end of the list.
 * Returns true on success, or false if the list could not grow.
 */
bool push_back_value(ArrayList *list, uint32_t value) {
  if (list->size == list->capacity &&
      !reserve_array_list_capacity(list, list->size + 1)) {
    return false;
  }

  list->data[list->size++] = value;

  return true;
}

/*
 * Inserts a value at index, shifting later values one place to the right.
 * Returns true on success, or false if index is past the end or the list could
 * not grow.
 */
bool insert_value_with_shift(ArrayList *list, size_t index, uint32_t value) {
  if (index > list->size ||
      !reserve_array_list_capacity(list, list->size + 1)) {
    return false;
  }

  for (size_t i = list->size; i > index; --i) {
    list->data[i] = list->data[i - 1];
  }

  list->data[index] = value;
  ++list->size;

  return true;
}

/*
 * Removes the value at index, shifting later values one place to the left.
 * Returns the removed value, or 0 if index is out of range.
 */
uint32_t remove_value_preserving_order(ArrayList *list, size_t index) {
  if (index >= list->size) {
    return 0;
  }

  uint32_t removed_value = list->data[index];

  for (size_t i = index + 1; i < list->size; ++i) {
    list->data[i - 1] = list->data[i];
  }

  --list->size;

  return removed_value;
}

/*
 * Removes the value at index by moving the last value into its place.
 * Returns the removed value, or 0 if index is out of range.
 */
uint32_t remove_value_by_swapping_last(ArrayList *list, size_t index) {
  if (index >= list->size) {
    return 0;
  }

  uint32_t removed_value = list->data[index];

  list->data[index] = list->data[--list->size];

  return removed_value;
}

/*
 * Searches a list sorted in ascending order by halving the search range on each
 * step. Returns true and stores the index in found_index if the value is
 * present, otherwise false.
 */
bool find_value_by_binary_search(const ArrayList *list, uint32_t value,
                                 size_t *found_index) {
  size_t low_index = 0u;
  size_t high_index = list->size;

  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2u;

    if (list->data[middle_index] == value) {
      *found_index = middle_index;
      return true;
    }

    if (list->data[middle_index] < value) {
      low_index = middle_index + 1u;
    } else {
      high_index = middle_index;
    }
  }

  return false;
}

/*
 * Exercises every list operation on generated values.
 * Returns an exit code derived from the final contents, or 1 on allocation
 * failure.
 */
int main(int argc, char **argv) {
  ArrayList list = {NULL, 0, 0};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  if (!reserve_array_list_capacity(&list, (size_t)(seed & 7u) + 1)) {
    return 1;
  }

  for (uint32_t i = 0; i < APPEND_COUNT; ++i) {
    if (!push_back_value(&list, seed * (i + 1u))) {
      free(list.data);
      return 1;
    }
  }

  if (!insert_value_with_shift(&list, seed % (list.size + 1), seed ^ 0x55u)) {
    free(list.data);
    return 1;
  }

  uint32_t result = remove_value_preserving_order(&list, seed % list.size);

  result += remove_value_by_swapping_last(&list, (seed * 3u) % list.size);

  for (size_t i = 0; i < list.size; ++i) {
    result = result * DIGEST_MULTIPLIER + list.data[i];
  }

  free(list.data);

  ArrayList sorted_ids = {NULL, 0, 0};

  for (uint32_t i = 0; i < 8u; ++i) {
    if (!push_back_value(&sorted_ids, seed + i * 5u)) {
      free(sorted_ids.data);
      return 1;
    }
  }

  size_t found_index = 0;
  uint32_t search_target = seed + (seed % 8u) * 5u;
  bool sorted_hit =
      find_value_by_binary_search(&sorted_ids, search_target, &found_index);

  free(sorted_ids.data);

  return (int)((result ^ (uint32_t)sorted_hit ^ (uint32_t)found_index) &
               0x7fu) +
         (argv[0][0] == 0);
}
