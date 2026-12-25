// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define NIL_INDEX 0xffffffffu
#define OBJECT_CAPACITY 48u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define FIRST_CHILD_STRIDE 2u
#define SECOND_CHILD_STRIDE 3u
#define PAYLOAD_STRIDE 7u
#define MARK_MODULUS 3u
#define RELOCATION_OFFSET 5u
#define EXIT_CODE_MASK 0x7fu

struct MarkCompactObject {
  uint32_t first_child;
  uint32_t second_child;
  uint32_t payload;
  uint8_t mark;
};

struct MarkCompactBreakEntry {
  uint32_t old_start;
  uint32_t new_start;
  uint32_t length;
};

/*
 * Marks the objects reachable from root with an explicit stack. Returns the
 * number of objects newly marked.
 */
uint32_t mark_objects_with_stack(struct MarkCompactObject *heap,
                                 size_t object_count, uint32_t root_index) {
  uint32_t pending_stack[OBJECT_CAPACITY];
  size_t stack_top = 0;
  uint32_t live_count = 0;

  if (root_index < object_count) {
    pending_stack[stack_top++] = root_index;
  }

  while (stack_top > 0) {
    uint32_t object_index = pending_stack[--stack_top];

    if (object_index >= object_count || heap[object_index].mark != 0) {
      continue;
    }

    heap[object_index].mark = 1u;
    live_count += 1u;

    if (heap[object_index].first_child < object_count &&
        stack_top < OBJECT_CAPACITY) {
      pending_stack[stack_top++] = heap[object_index].first_child;
    }

    if (heap[object_index].second_child < object_count &&
        stack_top < OBJECT_CAPACITY) {
      pending_stack[stack_top++] = heap[object_index].second_child;
    }
  }

  return live_count;
}

/*
 * Assigns each marked object the next index in order, and NIL_INDEX to each
 * unmarked one. Returns the number of marked objects.
 */
size_t compute_forwarding_sliding(const struct MarkCompactObject *heap,
                                  size_t object_count,
                                  uint32_t *forwarding_indices) {
  size_t destination_index = 0;

  for (size_t i = 0; i < object_count; ++i) {
    if (heap[i].mark != 0) {
      forwarding_indices[i] = (uint32_t)(destination_index++);
    } else {
      forwarding_indices[i] = NIL_INDEX;
    }
  }

  return destination_index;
}

/*
 * Assigns forwarding indices from a bitset of live objects, without branching.
 * Returns the number of live objects.
 */
size_t compute_forwarding_word_scan(uint64_t mark_bits, size_t object_count,
                                    uint32_t *forwarding_indices) {
  size_t destination_index = 0;

  for (size_t i = 0; i < object_count; ++i) {
    uint32_t is_live = (uint32_t)((mark_bits >> i) & 1ull);

    forwarding_indices[i] = is_live ? (uint32_t)destination_index : NIL_INDEX;
    destination_index += is_live;
  }

  return destination_index;
}

/*
 * Rewrites the children of each marked object to their forwarded indices.
 * Returns the number of children kept.
 */
uint32_t update_references_index(struct MarkCompactObject *heap,
                                 size_t object_count,
                                 const uint32_t *forwarding_indices) {
  uint32_t updated_count = 0;

  for (size_t i = 0; i < object_count; ++i) {
    if (heap[i].mark == 0) {
      continue;
    }

    uint32_t first_child = heap[i].first_child;
    uint32_t second_child = heap[i].second_child;

    heap[i].first_child = first_child < object_count
                              ? forwarding_indices[first_child]
                              : NIL_INDEX;
    heap[i].second_child = second_child < object_count
                               ? forwarding_indices[second_child]
                               : NIL_INDEX;
    updated_count += (uint32_t)(heap[i].first_child != NIL_INDEX) +
                     (uint32_t)(heap[i].second_child != NIL_INDEX);
  }

  return updated_count;
}

/*
 * Rewrites the children of each marked object in struct-of-arrays form. Returns
 * the sum of the new first children.
 */
uint32_t update_references_struct_of_arrays(
    uint32_t *first_child, uint32_t *second_child, const uint8_t *marks,
    size_t object_count, const uint32_t *forwarding_indices) {
  uint32_t child_index_sum = 0;

  for (size_t i = 0; i < object_count; ++i) {
    if (marks[i] == 0) {
      continue;
    }

    first_child[i] = first_child[i] < object_count
                         ? forwarding_indices[first_child[i]]
                         : NIL_INDEX;
    second_child[i] = second_child[i] < object_count
                          ? forwarding_indices[second_child[i]]
                          : NIL_INDEX;
    child_index_sum += (first_child[i] == NIL_INDEX ? 0u : first_child[i]);
  }

  return child_index_sum;
}

/*
 * Moves each marked object to its forwarded index, clearing its mark in the
 * copy. Returns the number moved.
 */
size_t slide_objects_array_of_structs(struct MarkCompactObject *heap,
                                      size_t object_count,
                                      const uint32_t *forwarding_indices) {
  size_t live_count = 0;

  for (size_t i = 0; i < object_count; ++i) {
    if (heap[i].mark != 0 && forwarding_indices[i] != NIL_INDEX) {
      struct MarkCompactObject moved_object = heap[i];

      moved_object.mark = 0;
      heap[forwarding_indices[i]] = moved_object;
      live_count += 1u;
    }
  }

  return live_count;
}

/*
 * Slides payloads down over dead slots without branching. Returns the number of
 * live payloads.
 */
size_t slide_payloads_branchless(uint32_t *payloads, const uint8_t *marks,
                                 size_t object_count) {
  size_t destination_index = 0;

  for (size_t i = 0; i < object_count; ++i) {
    uint32_t is_live = (uint32_t)(marks[i] != 0);

    payloads[destination_index] =
        is_live ? payloads[i] : payloads[destination_index];
    destination_index += is_live;
  }

  return destination_index;
}

/*
 * Plans forwarding indices with two fingers, moving live objects from the top
 * into free slots at the bottom. Returns the first free index.
 */
size_t plan_two_finger_forwarding(const uint8_t *marks, size_t object_count,
                                  uint32_t *forwarding_indices) {
  size_t free_index = 0;
  size_t scan_index = object_count;

  for (size_t i = 0; i < object_count; ++i) {
    forwarding_indices[i] = marks[i] ? (uint32_t)i : NIL_INDEX;
  }

  while (free_index < scan_index) {
    while (free_index < scan_index && marks[free_index] != 0) {
      free_index += 1u;
    }

    while (free_index < scan_index && marks[scan_index - 1u] == 0) {
      scan_index -= 1u;
    }

    if (free_index < scan_index) {
      size_t source_index = scan_index - 1u;

      forwarding_indices[source_index] = (uint32_t)free_index;
      free_index += 1u;
      scan_index -= 1u;
    }
  }

  return free_index;
}

/*
 * Moves each live object to the index planned for it, scanning from the top.
 * Returns the number moved.
 */
uint32_t execute_two_finger_moves(struct MarkCompactObject *heap,
                                  size_t object_count,
                                  const uint32_t *forwarding_indices) {
  uint32_t moved_count = 0;

  for (size_t i = object_count; i > 0; --i) {
    size_t object_index = i - 1u;

    if (heap[object_index].mark != 0 &&
        forwarding_indices[object_index] < object_index) {
      heap[forwarding_indices[object_index]] = heap[object_index];
      heap[forwarding_indices[object_index]].mark = 0;
      heap[object_index].mark = 0;
      moved_count += 1u;
    }
  }

  return moved_count;
}

/*
 * Records each run of marked objects in the break table, up to capacity
 * entries. Returns the number of entries written.
 */
size_t build_break_table(const uint8_t *marks, size_t object_count,
                         struct MarkCompactBreakEntry *table, size_t capacity) {
  size_t entry_count = 0;
  size_t new_position = 0;
  size_t i = 0;

  while (i < object_count && entry_count < capacity) {
    while (i < object_count && marks[i] == 0) {
      i += 1u;
    }

    size_t start_index = i;

    while (i < object_count && marks[i] != 0) {
      i += 1u;
    }

    if (i > start_index) {
      uint32_t length = (uint32_t)(i - start_index);

      table[entry_count].old_start = (uint32_t)start_index;
      table[entry_count].new_start = (uint32_t)new_position;
      table[entry_count].length = length;
      new_position += length;
      entry_count += 1u;
    }
  }

  return entry_count;
}

/*
 * Finds the new index of an old index by binary search of the break table.
 * Returns NIL_INDEX if it is not in a run.
 */
uint32_t lookup_break_table(const struct MarkCompactBreakEntry *table,
                            size_t entry_count, uint32_t old_index) {
  size_t low_index = 0;
  size_t high_index = entry_count;

  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2u;
    uint32_t start_index = table[middle_index].old_start;

    if (old_index < start_index) {
      high_index = middle_index;
    } else if (old_index >= start_index + table[middle_index].length) {
      low_index = middle_index + 1u;
    } else {
      return table[middle_index].new_start + (old_index - start_index);
    }
  }

  return NIL_INDEX;
}

/*
 * Returns an FNV-1a hash of the payloads of the first live_count objects.
 */
uint32_t compute_compact_checksum(const struct MarkCompactObject *heap,
                                  size_t live_count) {
  uint32_t checksum = FNV_OFFSET_BASIS;

  for (size_t i = 0; i < live_count; ++i) {
    checksum ^= heap[i].payload;
    checksum *= FNV_PRIME;
  }

  return checksum;
}

/*
 * Runs every mark and compaction variant on the same generated heap.
 * Returns an exit code derived from the results and argv[0].
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct MarkCompactObject heap_a[OBJECT_CAPACITY], heap_b[OBJECT_CAPACITY];
  uint32_t forwarding_a[OBJECT_CAPACITY], forwarding_b[OBJECT_CAPACITY],
      forwarding_c[OBJECT_CAPACITY];
  uint32_t soa_first_child[OBJECT_CAPACITY], soa_second_child[OBJECT_CAPACITY],
      payloads[OBJECT_CAPACITY];
  uint8_t marks[OBJECT_CAPACITY];
  struct MarkCompactBreakEntry break_table[OBJECT_CAPACITY];
  uint64_t mark_bits = 0ull;

  for (size_t i = 0; i < OBJECT_CAPACITY; ++i) {
    uint32_t first_child =
        (uint32_t)((i * FIRST_CHILD_STRIDE + 1u + (seed & 0x1u)) %
                   OBJECT_CAPACITY);
    uint32_t second_child =
        (uint32_t)((i * SECOND_CHILD_STRIDE + 2u + (seed & 0x3u)) %
                   OBJECT_CAPACITY);
    struct MarkCompactObject object = {
        first_child, second_child, (uint32_t)(i * PAYLOAD_STRIDE + seed), 0u};

    heap_a[i] = object;
    heap_b[i] = object;
    soa_first_child[i] = first_child;
    soa_second_child[i] = second_child;
    payloads[i] = object.payload;
    marks[i] = (uint8_t)(((i + seed) % MARK_MODULUS) != 0u);
    heap_b[i].mark = marks[i];

    if (marks[i]) {
      mark_bits |= (1ull << i);
    }
  }

  uint32_t combined_result = 0;

  combined_result +=
      mark_objects_with_stack(heap_a, OBJECT_CAPACITY, seed % OBJECT_CAPACITY);

  size_t live_a =
      compute_forwarding_sliding(heap_a, OBJECT_CAPACITY, forwarding_a);

  combined_result += (uint32_t)compute_forwarding_word_scan(
      mark_bits, OBJECT_CAPACITY, forwarding_b);
  combined_result +=
      update_references_index(heap_a, OBJECT_CAPACITY, forwarding_a);
  combined_result += update_references_struct_of_arrays(
      soa_first_child, soa_second_child, marks, OBJECT_CAPACITY, forwarding_b);
  combined_result += (uint32_t)slide_objects_array_of_structs(
      heap_a, OBJECT_CAPACITY, forwarding_a);
  combined_result +=
      (uint32_t)slide_payloads_branchless(payloads, marks, OBJECT_CAPACITY);
  combined_result += (uint32_t)plan_two_finger_forwarding(
      marks, OBJECT_CAPACITY, forwarding_c);
  combined_result +=
      execute_two_finger_moves(heap_b, OBJECT_CAPACITY, forwarding_c);

  size_t break_table_length =
      build_break_table(marks, OBJECT_CAPACITY, break_table, OBJECT_CAPACITY);

  combined_result += (uint32_t)break_table_length;

  uint32_t relocated_index =
      lookup_break_table(break_table, break_table_length,
                         (seed + RELOCATION_OFFSET) % OBJECT_CAPACITY);

  combined_result += (relocated_index == NIL_INDEX ? 0u : relocated_index + 1u);
  combined_result += compute_compact_checksum(heap_a, live_a);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
