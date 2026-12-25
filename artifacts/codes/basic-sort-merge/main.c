// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define JOINED_VALUE_COUNT (2 * VALUE_COUNT)
#define VALUE_STRIDE 37u
#define RECURSIVE_MODULUS 101u
#define RECURSIVE_BIAS 50
#define ITERATIVE_MODULUS 89u
#define ITERATIVE_BIAS 44
#define LIST_MODULUS 97u
#define LIST_BIAS 48
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

struct ListNode {
  int32_t value;
  struct ListNode *next;
};

/*
 * Merges the sorted runs source[left..middle) and source[middle..right) into
 * target using branches. Returns nothing.
 */
void merge_runs_branching(const int32_t *source, size_t left, size_t middle,
                          size_t right, int32_t *target) {
  size_t i = left;
  size_t j = middle;
  size_t output_index = left;

  while (i < middle && j < right) {
    if (source[j] < source[i]) {
      target[output_index++] = source[j++];
    } else {
      target[output_index++] = source[i++];
    }
  }

  while (i < middle) {
    target[output_index++] = source[i++];
  }

  while (j < right) {
    target[output_index++] = source[j++];
  }
}

/*
 * Merges the sorted runs source[left..middle) and source[middle..right) into
 * target without branching. Returns the number of values taken from the right
 * run.
 */
size_t merge_runs_branchless(const int32_t *source, size_t left, size_t middle,
                             size_t right, int32_t *target) {
  size_t i = left;
  size_t j = middle;
  size_t output_index = left;
  size_t right_taken_count = 0;

  while (i < middle && j < right) {
    int32_t left_value = source[i];
    int32_t right_value = source[j];
    size_t is_right_chosen = (size_t)(right_value < left_value);

    target[output_index++] = is_right_chosen ? right_value : left_value;
    i += 1u - is_right_chosen;
    j += is_right_chosen;
    right_taken_count += is_right_chosen;
  }

  while (i < middle) {
    target[output_index++] = source[i++];
  }

  while (j < right) {
    target[output_index++] = source[j++];
  }

  return right_taken_count;
}

/*
 * Sorts values[left..right) recursively, using scratch as the merge buffer.
 * Returns the number of merges made.
 */
size_t merge_sort_top_down(int32_t *values, int32_t *scratch, size_t left,
                           size_t right) {
  if (right - left < 2) {
    return 0;
  }

  size_t middle = left + (right - left) / 2;
  size_t merge_count = 1;
  merge_count += merge_sort_top_down(values, scratch, left, middle);
  merge_count += merge_sort_top_down(values, scratch, middle, right);
  merge_runs_branching(values, left, middle, right, scratch);

  for (size_t i = left; i < right; ++i) {
    values[i] = scratch[i];
  }

  return merge_count;
}

/*
 * Sorts value_count values bottom up, alternating between values and scratch on
 * each width. Returns the buffer that holds the sorted values.
 */
int32_t *merge_sort_bottom_up(int32_t *values, int32_t *scratch,
                              size_t value_count) {
  int32_t *source = values;
  int32_t *target = scratch;

  for (size_t width = 1; width < value_count; width *= 2) {
    for (size_t left = 0; left < value_count; left += 2 * width) {
      size_t middle = value_count - left > width ? left + width : value_count;
      size_t right =
          value_count - middle > width ? middle + width : value_count;
      merge_runs_branching(source, left, middle, right, target);
    }

    int32_t *swap_buffer = source;
    source = target;
    target = swap_buffer;
  }

  return source;
}

/*
 * Merges two sorted linked lists by relinking their nodes.
 * Returns the head of the merged list.
 */
struct ListNode *merge_lists(struct ListNode *first_list,
                             struct ListNode *second_list) {
  struct ListNode *merged_head = NULL;
  struct ListNode **tail_link = &merged_head;

  while (first_list != NULL && second_list != NULL) {
    struct ListNode **lower_link =
        second_list->value < first_list->value ? &second_list : &first_list;
    *tail_link = *lower_link;
    tail_link = &(*lower_link)->next;
    *lower_link = (*lower_link)->next;
  }

  *tail_link = first_list != NULL ? first_list : second_list;
  return merged_head;
}

/*
 * Sorts a linked list with a merge sort by splitting it at the middle.
 * Returns the head of the sorted list.
 */
struct ListNode *merge_sort_list(struct ListNode *list_head) {
  if (list_head == NULL || list_head->next == NULL) {
    return list_head;
  }

  struct ListNode *slow_node = list_head;
  struct ListNode *fast_node = list_head->next;
  while (fast_node != NULL && fast_node->next != NULL) {
    slow_node = slow_node->next;
    fast_node = fast_node->next->next;
  }

  struct ListNode *second_half = slow_node->next;
  slow_node->next = NULL;
  return merge_lists(merge_sort_list(list_head), merge_sort_list(second_half));
}

/*
 * Merges two sorted runs into output, keeping only one copy of each repeated
 * value. Returns the number of values written.
 */
size_t merge_runs_dropping_duplicates(const int32_t *first_run,
                                      size_t first_count,
                                      const int32_t *second_run,
                                      size_t second_count, int32_t *output) {
  size_t i = 0;
  size_t j = 0;
  size_t output_count = 0;

  while (i < first_count || j < second_count) {
    int32_t next_value;
    if (j >= second_count ||
        (i < first_count && first_run[i] <= second_run[j])) {
      next_value = first_run[i++];
    } else {
      next_value = second_run[j++];
    }

    if (output_count == 0 || output[output_count - 1] != next_value) {
      output[output_count++] = next_value;
    }
  }

  return output_count;
}

/*
 * Runs every merge sort variant on generated values and digests the results.
 * Returns an exit code derived from the merge counts and the digest.
 */
int main(int argc, char **argv) {
  int32_t recursive_values[VALUE_COUNT];
  int32_t iterative_values[VALUE_COUNT];
  int32_t top_down_scratch[VALUE_COUNT];
  int32_t bottom_up_scratch[VALUE_COUNT];
  struct ListNode list_nodes[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t mixed_value = (uint32_t)i * VALUE_STRIDE + seed;
    recursive_values[i] =
        (int32_t)(mixed_value % RECURSIVE_MODULUS) - RECURSIVE_BIAS;
    iterative_values[i] =
        (int32_t)(mixed_value % ITERATIVE_MODULUS) - ITERATIVE_BIAS;
    list_nodes[i].value = (int32_t)(mixed_value % LIST_MODULUS) - LIST_BIAS;
    list_nodes[i].next = i + 1 < VALUE_COUNT ? &list_nodes[i + 1] : NULL;
  }

  size_t merge_count =
      merge_sort_top_down(recursive_values, top_down_scratch, 0, VALUE_COUNT);
  const int32_t *bottom_up_sorted =
      merge_sort_bottom_up(iterative_values, bottom_up_scratch, VALUE_COUNT);

  int32_t joined_values[JOINED_VALUE_COUNT];
  int32_t merged_values[JOINED_VALUE_COUNT];
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    joined_values[i] = recursive_values[i];
    joined_values[i + VALUE_COUNT] = bottom_up_sorted[i];
  }

  size_t right_taken_count = merge_runs_branchless(
      joined_values, 0, VALUE_COUNT, JOINED_VALUE_COUNT, merged_values);

  uint32_t value_digest = (uint32_t)(merge_count + right_taken_count);
  for (size_t i = 0; i < JOINED_VALUE_COUNT; ++i) {
    value_digest =
        value_digest * DIGEST_MULTIPLIER + (uint32_t)merged_values[i];
  }

  for (const struct ListNode *node = merge_sort_list(&list_nodes[0]);
       node != NULL; node = node->next) {
    value_digest = value_digest * DIGEST_MULTIPLIER + (uint32_t)node->value;
  }

  int32_t unique_values[JOINED_VALUE_COUNT];
  size_t unique_count = merge_runs_dropping_duplicates(
      recursive_values, VALUE_COUNT, bottom_up_sorted, VALUE_COUNT,
      unique_values);
  return (int)((value_digest + (uint32_t)unique_count) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
