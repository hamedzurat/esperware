// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define NIL_INDEX 0xffffffffu
#define NODE_CAPACITY 64u
#define BITS_PER_WORD 64u
#define WORD_INDEX_SHIFT 6u
#define BIT_INDEX_MASK 0x3fu
#define COLOR_WHITE 0u
#define COLOR_GREY 1u
#define COLOR_BLACK 2u
#define RECURSION_DEPTH_LIMIT 6u
#define TRICOLOR_STEP_BUDGET 10u
#define GREY_COUNT 8u
#define VALUE_STRIDE 3u
#define GREY_STRIDE 7u
#define EXIT_CODE_MASK 0x7fu

struct MarkSweepNode {
  uint32_t left_index;
  uint32_t right_index;
  uint32_t value;
  uint8_t mark;
};

/*
 * Marks the nodes reachable from index within depth, recursing on both
 * children. Returns the number of nodes newly marked.
 */
uint32_t mark_reachable_recursive(struct MarkSweepNode *nodes, size_t count,
                                  uint32_t node_index, uint32_t depth) {
  if (depth == 0 || node_index >= count || nodes[node_index].mark != 0) {
    return 0;
  }

  nodes[node_index].mark = 1u;

  uint32_t marked_count = 1u;

  marked_count += mark_reachable_recursive(
      nodes, count, nodes[node_index].left_index, depth - 1u);
  marked_count += mark_reachable_recursive(
      nodes, count, nodes[node_index].right_index, depth - 1u);

  return marked_count;
}

/*
 * Marks the nodes reachable from root using an explicit depth-first stack.
 * Returns the number of nodes newly marked.
 */
uint32_t mark_reachable_depth_first_stack(struct MarkSweepNode *nodes,
                                          size_t count, uint32_t root_index) {
  uint32_t pending_stack[NODE_CAPACITY];
  size_t stack_top = 0;
  uint32_t marked_count = 0;

  if (root_index < count) {
    pending_stack[stack_top++] = root_index;
  }

  while (stack_top > 0) {
    uint32_t node_index = pending_stack[--stack_top];

    if (node_index >= count || nodes[node_index].mark != 0) {
      continue;
    }

    nodes[node_index].mark = 1u;
    marked_count += 1u;

    if (nodes[node_index].right_index < count && stack_top < NODE_CAPACITY) {
      pending_stack[stack_top++] = nodes[node_index].right_index;
    }

    if (nodes[node_index].left_index < count && stack_top < NODE_CAPACITY) {
      pending_stack[stack_top++] = nodes[node_index].left_index;
    }
  }

  return marked_count;
}

/*
 * Marks the nodes reachable from root using a breadth-first queue.
 * Returns the number of nodes dequeued.
 */
uint32_t mark_reachable_breadth_first_queue(struct MarkSweepNode *nodes,
                                            size_t count, uint32_t root_index) {
  uint32_t queue[NODE_CAPACITY];
  size_t head = 0;
  size_t tail = 0;
  uint32_t marked_count = 0;

  if (root_index < count && nodes[root_index].mark == 0) {
    nodes[root_index].mark = 1u;
    queue[tail++] = root_index;
  }

  while (head < tail) {
    uint32_t node_index = queue[head++];

    marked_count += 1u;

    uint32_t left_index = nodes[node_index].left_index;
    uint32_t right_index = nodes[node_index].right_index;

    if (left_index < count && nodes[left_index].mark == 0 &&
        tail < NODE_CAPACITY) {
      nodes[left_index].mark = 1u;
      queue[tail++] = left_index;
    }

    if (right_index < count && nodes[right_index].mark == 0 &&
        tail < NODE_CAPACITY) {
      nodes[right_index].mark = 1u;
      queue[tail++] = right_index;
    }
  }

  return marked_count;
}

/*
 * Marks the nodes reachable from root in a bitset, using a depth-first stack.
 * Returns the number of bits newly set.
 */
uint32_t mark_reachable_bitset_depth_first(const struct MarkSweepNode *nodes,
                                           size_t count, uint32_t root_index,
                                           uint64_t *bits) {
  uint32_t pending_stack[NODE_CAPACITY];
  size_t stack_top = 0;
  uint32_t marked_count = 0;

  if (root_index < count) {
    pending_stack[stack_top++] = root_index;
  }

  while (stack_top > 0) {
    uint32_t node_index = pending_stack[--stack_top];

    if (node_index >= count) {
      continue;
    }

    uint64_t bit_mask = 1ull << (node_index & BIT_INDEX_MASK);

    if ((bits[node_index >> WORD_INDEX_SHIFT] & bit_mask) != 0) {
      continue;
    }

    bits[node_index >> WORD_INDEX_SHIFT] |= bit_mask;
    marked_count += 1u;

    if (nodes[node_index].left_index < count && stack_top < NODE_CAPACITY) {
      pending_stack[stack_top++] = nodes[node_index].left_index;
    }

    if (nodes[node_index].right_index < count && stack_top < NODE_CAPACITY) {
      pending_stack[stack_top++] = nodes[node_index].right_index;
    }
  }

  return marked_count;
}

/*
 * Runs up to budget tricolor steps, turning one grey node black per step and
 * greying its white children. Returns the number of nodes turned black. Colors:
 * COLOR_WHITE, COLOR_GREY, COLOR_BLACK.
 */
uint32_t mark_reachable_tricolor_steps(const struct MarkSweepNode *nodes,
                                       size_t count, uint8_t *color,
                                       uint32_t budget) {
  uint32_t blackened_count = 0;

  for (uint32_t step = 0; step < budget; ++step) {
    uint32_t found_index = NIL_INDEX;

    for (size_t i = 0; i < count; ++i) {
      if (color[i] == COLOR_GREY) {
        found_index = (uint32_t)i;
        break;
      }
    }

    if (found_index == NIL_INDEX) {
      break;
    }

    color[found_index] = COLOR_BLACK;
    blackened_count += 1u;

    uint32_t left_index = nodes[found_index].left_index;
    uint32_t right_index = nodes[found_index].right_index;

    if (left_index < count && color[left_index] == COLOR_WHITE) {
      color[left_index] = COLOR_GREY;
    }

    if (right_index < count && color[right_index] == COLOR_WHITE) {
      color[right_index] = COLOR_GREY;
    }
  }

  return blackened_count;
}

/*
 * Marks each grey index that is not yet marked, walking the grey list by
 * pointer. Returns the sum of the values of the newly marked nodes.
 */
uint32_t mark_reachable_pointer_walk(struct MarkSweepNode *nodes, size_t count,
                                     const uint32_t *grey, size_t grey_length) {
  uint32_t marked_value_sum = 0;
  const uint32_t *end = grey + grey_length;

  for (const uint32_t *pointer = grey; pointer != end; ++pointer) {
    uint32_t node_index = *pointer;

    if (node_index < count && nodes[node_index].mark == 0) {
      nodes[node_index].mark = 1u;
      marked_value_sum += nodes[node_index].value;
    }
  }

  return marked_value_sum;
}

/*
 * Clears the value of each unmarked node and resets every mark. Returns the
 * number of nodes freed.
 */
uint32_t sweep_flag_array_of_structs(struct MarkSweepNode *nodes,
                                     size_t count) {
  uint32_t freed_count = 0;

  for (size_t i = 0; i < count; ++i) {
    if (nodes[i].mark == 0) {
      nodes[i].value = 0;
      freed_count += 1u;
    } else {
      nodes[i].mark = 0;
    }
  }

  return freed_count;
}

/*
 * Clears the value of each unmarked node and resets every mark, without
 * branching. Returns the number freed.
 */
uint32_t sweep_struct_of_arrays_branchless(uint8_t *marks, uint32_t *values,
                                           size_t count) {
  uint32_t freed_count = 0;

  for (size_t i = 0; i < count; ++i) {
    uint32_t is_free = (uint32_t)(marks[i] == 0);
    uint32_t keep_mask = (uint32_t)0 - (is_free ^ 1u);

    values[i] &= keep_mask;
    marks[i] = 0;
    freed_count += is_free;
  }

  return freed_count;
}

/*
 * Pushes each unmarked node onto a free list through its left index, and resets
 * every mark. Stores the list head in free_list_head_out and returns the number
 * of nodes pushed.
 */
uint32_t sweep_free_list_push(struct MarkSweepNode *nodes, size_t count,
                              uint32_t *free_list_head_out) {
  uint32_t free_list_head = NIL_INDEX;
  uint32_t free_count = 0;

  for (size_t i = 0; i < count; ++i) {
    if (nodes[i].mark == 0) {
      nodes[i].left_index = free_list_head;
      free_list_head = (uint32_t)i;
      free_count += 1u;
    } else {
      nodes[i].mark = 0;
    }
  }

  *free_list_head_out = free_list_head;
  return free_count;
}

/*
 * Allocates the next unmarked index at or after cursor, clearing marks it
 * passes over. Returns the index, or NIL_INDEX if none is left.
 */
uint32_t sweep_lazy_allocate(uint8_t *marks, size_t count, size_t *cursor) {
  size_t i = *cursor;

  while (i < count) {
    if (marks[i] == 0) {
      marks[i] = 1u;
      *cursor = i + 1u;
      return (uint32_t)i;
    }

    marks[i] = 0;
    i += 1u;
  }

  *cursor = count;
  return NIL_INDEX;
}

/*
 * Counts the zero bits in each word, then clears every word. Returns the number
 * of zero bits.
 */
uint32_t sweep_bitset_words(uint64_t *bits, size_t word_count) {
  uint32_t free_slot_count = 0;

  for (size_t word_index = 0; word_index < word_count; ++word_index) {
    uint64_t inverted_word = ~bits[word_index];

    for (uint32_t bit_index = 0; bit_index < BITS_PER_WORD; ++bit_index) {
      free_slot_count += (uint32_t)((inverted_word >> bit_index) & 1ull);
    }

    bits[word_index] = 0ull;
  }

  return free_slot_count;
}

/*
 * Counts the set bits across all words with the SWAR popcount method. Returns
 * the total.
 */
uint32_t count_live_nodes_popcount(const uint64_t *bits, size_t word_count) {
  uint32_t total_count = 0;

  for (size_t word_index = 0; word_index < word_count; ++word_index) {
    uint64_t word = bits[word_index];

    word = word - ((word >> 1) & 0x5555555555555555ull);
    word =
        (word & 0x3333333333333333ull) + ((word >> 2) & 0x3333333333333333ull);
    word = (word + (word >> 4)) & 0x0f0f0f0f0f0f0f0full;
    total_count += (uint32_t)((word * 0x0101010101010101ull) >> 56);
  }

  return total_count;
}

/*
 * Runs every mark and sweep variant on the same generated heap.
 * Returns an exit code derived from the results and argv[0].
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct MarkSweepNode nodes_a[NODE_CAPACITY];
  struct MarkSweepNode nodes_b[NODE_CAPACITY];
  struct MarkSweepNode nodes_c[NODE_CAPACITY];
  uint8_t marks[NODE_CAPACITY];
  uint8_t color[NODE_CAPACITY];
  uint32_t values[NODE_CAPACITY];
  uint64_t bits[1];
  uint32_t grey[GREY_COUNT];

  bits[0] = 0ull;

  for (size_t i = 0; i < NODE_CAPACITY; ++i) {
    uint32_t left_index = (i * 2u + 1u + (seed & 0x3u)) % NODE_CAPACITY;
    uint32_t right_index = (i * 2u + 2u + (seed & 0x1u)) % NODE_CAPACITY;
    struct MarkSweepNode node = {left_index, right_index, (uint32_t)(i + seed),
                                 0u};

    nodes_a[i] = node;
    nodes_b[i] = node;
    nodes_c[i] = node;
    marks[i] = (uint8_t)((i + seed) & 0x1u);
    color[i] = COLOR_WHITE;
    values[i] = (uint32_t)(i * VALUE_STRIDE + seed);
  }

  for (size_t i = 0; i < GREY_COUNT; ++i) {
    grey[i] = (uint32_t)((i * GREY_STRIDE + seed) % NODE_CAPACITY);
  }

  color[seed % NODE_CAPACITY] = COLOR_GREY;

  uint32_t root = seed % NODE_CAPACITY;
  uint32_t combined_result = 0;

  combined_result += mark_reachable_recursive(nodes_a, NODE_CAPACITY, root,
                                              RECURSION_DEPTH_LIMIT);
  combined_result += mark_reachable_depth_first_stack(
      nodes_b, NODE_CAPACITY, (root + 3u) % NODE_CAPACITY);
  combined_result += mark_reachable_breadth_first_queue(
      nodes_c, NODE_CAPACITY, (root + 5u) % NODE_CAPACITY);
  combined_result += mark_reachable_bitset_depth_first(
      nodes_a, NODE_CAPACITY, (root + 9u) % NODE_CAPACITY, bits);
  combined_result += count_live_nodes_popcount(bits, 1u);
  combined_result += mark_reachable_tricolor_steps(nodes_a, NODE_CAPACITY,
                                                   color, TRICOLOR_STEP_BUDGET);
  combined_result +=
      mark_reachable_pointer_walk(nodes_a, NODE_CAPACITY, grey, GREY_COUNT);
  combined_result += sweep_flag_array_of_structs(nodes_a, NODE_CAPACITY);
  combined_result +=
      sweep_struct_of_arrays_branchless(marks, values, NODE_CAPACITY);

  uint32_t free_list_head = NIL_INDEX;

  combined_result +=
      sweep_free_list_push(nodes_b, NODE_CAPACITY, &free_list_head);
  combined_result += (free_list_head == NIL_INDEX ? 0u : free_list_head);

  size_t cursor = (size_t)(seed & 0x7u);

  combined_result += sweep_lazy_allocate(color, NODE_CAPACITY, &cursor);
  combined_result += sweep_bitset_words(bits, 1u);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
