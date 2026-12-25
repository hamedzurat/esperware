// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define NIL_INDEX 0xffffffffu
#define SEMISPACE_CAPACITY 32u
#define FORWARD_FLAG_BIT 0x80000000u
#define ROOT_COUNT 4u
#define FIRST_CHILD_CUTOFF 15u
#define SECOND_CHILD_CUTOFF 18u
#define RECLAIMED_WEIGHT 3u
#define TENURED_WEIGHT 16u
#define AGE_THRESHOLD 6u
#define TAG_MASK 0x0fu
#define EXIT_CODE_MASK 0x7fu

struct CopyObject {
  uint32_t first_child;
  uint32_t second_child;
  uint32_t forwarding_index;
  uint32_t tag;
};

struct CopyObjectArrays {
  uint32_t first_child[SEMISPACE_CAPACITY];
  uint32_t second_child[SEMISPACE_CAPACITY];
  uint32_t forwarding_index[SEMISPACE_CAPACITY];
  uint32_t tag[SEMISPACE_CAPACITY];
};

/*
 * Copies one object into to_space unless it was already forwarded. Returns its
 * new index, or NIL_INDEX.
 */
uint32_t copy_forward_single(struct CopyObject *from_space,
                             struct CopyObject *to_space, size_t capacity,
                             uint32_t object_index, size_t *free_ptr) {
  if (object_index >= capacity) {
    return NIL_INDEX;
  }

  if (from_space[object_index].forwarding_index != NIL_INDEX) {
    return from_space[object_index].forwarding_index;
  }

  if (*free_ptr >= capacity) {
    return NIL_INDEX;
  }

  uint32_t destination_index = (uint32_t)(*free_ptr);

  *free_ptr += 1u;
  to_space[destination_index] = from_space[object_index];
  to_space[destination_index].forwarding_index = NIL_INDEX;
  from_space[object_index].forwarding_index = destination_index;

  return destination_index;
}

/*
 * Forwards one object without branching on whether it was already copied.
 * Returns its new index, or NIL_INDEX.
 */
uint32_t copy_forward_branchless_index(struct CopyObject *from_space,
                                       struct CopyObject *to_space,
                                       size_t capacity, uint32_t object_index,
                                       size_t *free_ptr) {
  if (object_index >= capacity || *free_ptr >= capacity) {
    return object_index < capacity ? from_space[object_index].forwarding_index
                                   : NIL_INDEX;
  }

  uint32_t is_already_forwarded =
      (uint32_t)(from_space[object_index].forwarding_index != NIL_INDEX);
  uint32_t destination_index = (uint32_t)(*free_ptr);
  uint32_t chosen_index = is_already_forwarded
                              ? from_space[object_index].forwarding_index
                              : destination_index;

  to_space[destination_index] = from_space[object_index];
  to_space[destination_index].forwarding_index = NIL_INDEX;
  from_space[object_index].forwarding_index = chosen_index;
  *free_ptr += (size_t)(is_already_forwarded ^ 1u);

  return chosen_index;
}

/*
 * Copies the roots and then scans to_space breadth first, forwarding both
 * children of each copied object. Returns the number of objects copied.
 */
size_t copy_cheney_scan_breadth_first(struct CopyObject *from_space,
                                      struct CopyObject *to_space,
                                      size_t capacity, const uint32_t *roots,
                                      size_t root_count) {
  size_t scan_index = 0;
  size_t free_ptr = 0;

  for (size_t i = 0; i < root_count; ++i) {
    (void)copy_forward_single(from_space, to_space, capacity, roots[i],
                              &free_ptr);
  }

  while (scan_index < free_ptr) {
    to_space[scan_index].first_child =
        copy_forward_single(from_space, to_space, capacity,
                            to_space[scan_index].first_child, &free_ptr);
    to_space[scan_index].second_child =
        copy_forward_single(from_space, to_space, capacity,
                            to_space[scan_index].second_child, &free_ptr);
    scan_index += 1u;
  }

  return free_ptr;
}

/*
 * Copies one root and then scans to_space with a pointer, forwarding both
 * children of each copied object. Returns the number of objects copied.
 */
size_t copy_cheney_scan_ptr(struct CopyObject *from_space,
                            struct CopyObject *to_space, size_t capacity,
                            uint32_t root_index) {
  size_t free_ptr = 0;

  (void)copy_forward_single(from_space, to_space, capacity, root_index,
                            &free_ptr);

  struct CopyObject *scan_ptr = to_space;

  while ((size_t)(scan_ptr - to_space) < free_ptr) {
    scan_ptr->first_child = copy_forward_single(
        from_space, to_space, capacity, scan_ptr->first_child, &free_ptr);
    scan_ptr->second_child = copy_forward_single(
        from_space, to_space, capacity, scan_ptr->second_child, &free_ptr);
    ++scan_ptr;
  }

  return free_ptr;
}

/*
 * Copies the graph from one root, using an explicit stack of pending objects.
 * Returns the number of objects copied.
 */
size_t copy_depth_first_stack(struct CopyObject *from_space,
                              struct CopyObject *to_space, size_t capacity,
                              uint32_t root_index) {
  uint32_t pending_stack[SEMISPACE_CAPACITY];
  size_t stack_top = 0;
  size_t free_ptr = 0;
  uint32_t copied_root_index = copy_forward_single(
      from_space, to_space, capacity, root_index, &free_ptr);

  if (copied_root_index != NIL_INDEX) {
    pending_stack[stack_top++] = copied_root_index;
  }

  while (stack_top > 0) {
    uint32_t current_index = pending_stack[--stack_top];
    uint32_t first_child_index =
        copy_forward_single(from_space, to_space, capacity,
                            to_space[current_index].first_child, &free_ptr);
    uint32_t second_child_index =
        copy_forward_single(from_space, to_space, capacity,
                            to_space[current_index].second_child, &free_ptr);

    to_space[current_index].first_child = first_child_index;
    to_space[current_index].second_child = second_child_index;

    if (second_child_index != NIL_INDEX && stack_top < SEMISPACE_CAPACITY) {
      pending_stack[stack_top++] = second_child_index;
    }

    if (first_child_index != NIL_INDEX && stack_top < SEMISPACE_CAPACITY) {
      pending_stack[stack_top++] = first_child_index;
    }
  }

  return free_ptr;
}

/*
 * Copies the graph from one root, forwarding the second child before the first
 * in each scanned object. Returns the number of objects copied.
 */
size_t copy_minor_first_pair(struct CopyObject *from_space,
                             struct CopyObject *to_space, size_t capacity,
                             uint32_t root_index) {
  size_t scan_index = 0;
  size_t free_ptr = 0;

  (void)copy_forward_single(from_space, to_space, capacity, root_index,
                            &free_ptr);

  while (scan_index < free_ptr) {
    to_space[scan_index].second_child =
        copy_forward_single(from_space, to_space, capacity,
                            to_space[scan_index].second_child, &free_ptr);
    to_space[scan_index].first_child =
        copy_forward_single(from_space, to_space, capacity,
                            to_space[scan_index].first_child, &free_ptr);
    scan_index += 1u;
  }

  return free_ptr;
}

/*
 * Forwards each root in place and returns the sum of the new root indices,
 * counting each as index plus one.
 */
uint32_t copy_update_roots_array(struct CopyObject *from_space,
                                 struct CopyObject *to_space, size_t capacity,
                                 uint32_t *roots, size_t root_count,
                                 size_t *free_ptr) {
  uint32_t root_index_sum = 0;

  for (size_t i = 0; i < root_count; ++i) {
    roots[i] =
        copy_forward_single(from_space, to_space, capacity, roots[i], free_ptr);
    root_index_sum += roots[i] == NIL_INDEX ? 0u : roots[i] + 1u;
  }

  return root_index_sum;
}

/*
 * Compacts the rooted objects of a structure-of-arrays heap into to_space.
 * Returns the number copied.
 */
size_t copy_compact_tagged_soa(struct CopyObjectArrays *from_space,
                               struct CopyObjectArrays *to_space,
                               size_t object_count, const uint32_t *roots,
                               size_t root_count) {
  size_t free_ptr = 0;

  for (size_t i = 0; i < root_count; ++i) {
    uint32_t object_index = roots[i];

    if (object_index < object_count &&
        from_space->forwarding_index[object_index] == NIL_INDEX &&
        free_ptr < object_count) {
      to_space->first_child[free_ptr] = from_space->first_child[object_index];
      to_space->second_child[free_ptr] = from_space->second_child[object_index];
      to_space->tag[free_ptr] = from_space->tag[object_index];
      to_space->forwarding_index[free_ptr] = NIL_INDEX;
      from_space->forwarding_index[object_index] = (uint32_t)free_ptr;
      free_ptr += 1u;
    }
  }

  return free_ptr;
}

/*
 * Splits objects by age: those at or above age_threshold go to tenured, the
 * rest to survivor. Returns a weighted count of both groups.
 */
uint32_t copy_with_age_promote(const struct CopyObject *from_space,
                               size_t object_count, struct CopyObject *survivor,
                               struct CopyObject *tenured,
                               uint32_t age_threshold) {
  size_t survivor_index = 0;
  size_t tenured_index = 0;

  for (size_t i = 0; i < object_count; ++i) {
    if ((from_space[i].tag & 0xffu) >= age_threshold) {
      tenured[tenured_index++] = from_space[i];
    } else {
      survivor[survivor_index++] = from_space[i];
    }
  }

  return (uint32_t)(tenured_index * TENURED_WEIGHT + survivor_index);
}

/*
 * Marks each tag with the forward bit, starting at start_index. Returns the sum
 * of tags seen as already marked.
 */
uint32_t copy_check_forwarded_mask(uint32_t *tags, size_t count,
                                   uint32_t start_index) {
  uint32_t moved_total = 0;

  for (size_t i = 0; i < count; ++i) {
    uint32_t tag_index = (start_index + (uint32_t)i) % (uint32_t)count;

    if ((tags[tag_index] & FORWARD_FLAG_BIT) != 0) {
      moved_total += tags[tag_index] & 0xffu;
    } else {
      tags[tag_index] |= FORWARD_FLAG_BIT;
    }
  }

  return moved_total;
}

/*
 * Returns a weighted score of the reclaimed space plus the change in copied
 * count since the last cycle.
 */
uint32_t copy_swap_semispace_metrics(size_t capacity, size_t copied_count,
                                     size_t previous_copied_count) {
  uint32_t reclaimed_count =
      capacity > copied_count ? (uint32_t)(capacity - copied_count) : 0u;
  uint32_t copied_delta =
      copied_count >= previous_copied_count
          ? (uint32_t)(copied_count - previous_copied_count)
          : (uint32_t)(previous_copied_count - copied_count);

  return reclaimed_count * RECLAIMED_WEIGHT + copied_delta;
}

/*
 * Copies the objects whose tag shares a bit with mask into to_space. Returns
 * the number copied.
 */
size_t copy_evacuate_filter_tag(const struct CopyObject *from_space,
                                struct CopyObject *to_space, size_t count,
                                uint32_t mask) {
  size_t destination_index = 0;

  for (size_t i = 0; i < count; ++i) {
    if ((from_space[i].tag & mask) != 0) {
      to_space[destination_index++] = from_space[i];
    }
  }

  return destination_index;
}

/*
 * Runs every copying variant on the same generated heap.
 * Returns an exit code derived from the results and argv[0].
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct CopyObject from_a[SEMISPACE_CAPACITY], from_b[SEMISPACE_CAPACITY],
      from_c[SEMISPACE_CAPACITY], from_d[SEMISPACE_CAPACITY];
  struct CopyObject to_a[SEMISPACE_CAPACITY], to_b[SEMISPACE_CAPACITY],
      to_c[SEMISPACE_CAPACITY], to_d[SEMISPACE_CAPACITY];
  struct CopyObject survivor[SEMISPACE_CAPACITY], tenured[SEMISPACE_CAPACITY];
  struct CopyObjectArrays arrays_from, arrays_to;
  uint32_t roots[ROOT_COUNT];
  uint32_t tags[SEMISPACE_CAPACITY];

  for (size_t i = 0; i < SEMISPACE_CAPACITY; ++i) {
    uint32_t first_child = (i * 2u + 1u + (seed & 0x1u)) % SEMISPACE_CAPACITY;
    uint32_t second_child = (i * 2u + 2u + (seed & 0x3u)) % SEMISPACE_CAPACITY;

    if (i > FIRST_CHILD_CUTOFF) {
      first_child = NIL_INDEX;
    }

    if (i > SECOND_CHILD_CUTOFF) {
      second_child = NIL_INDEX;
    }

    struct CopyObject object = {first_child, second_child, NIL_INDEX,
                                (uint32_t)((i + seed) & TAG_MASK)};

    from_a[i] = object;
    from_b[i] = object;
    from_c[i] = object;
    from_d[i] = object;
    arrays_from.first_child[i] = first_child;
    arrays_from.second_child[i] = second_child;
    arrays_from.forwarding_index[i] = NIL_INDEX;
    arrays_from.tag[i] = object.tag;
    tags[i] = object.tag | ((i & 0x3u) == 0u ? FORWARD_FLAG_BIT : 0u);
  }

  for (size_t i = 0; i < ROOT_COUNT; ++i) {
    roots[i] = (uint32_t)((i * 3u + seed) % 16u);
  }

  uint32_t combined_result = 0;
  size_t breadth_first_copied = copy_cheney_scan_breadth_first(
      from_a, to_a, SEMISPACE_CAPACITY, roots, ROOT_COUNT);
  size_t pointer_scan_copied =
      copy_cheney_scan_ptr(from_b, to_b, SEMISPACE_CAPACITY, roots[0]);
  size_t depth_first_copied =
      copy_depth_first_stack(from_c, to_c, SEMISPACE_CAPACITY, roots[1]);
  size_t minor_first_copied =
      copy_minor_first_pair(from_d, to_d, SEMISPACE_CAPACITY, roots[2]);
  size_t forward_free_index = 0;

  combined_result += copy_forward_single(from_b, to_b, SEMISPACE_CAPACITY,
                                         roots[2], &forward_free_index);
  combined_result += copy_forward_branchless_index(
      from_b, to_b, SEMISPACE_CAPACITY, roots[3], &forward_free_index);
  combined_result += copy_update_roots_array(
      from_c, to_c, SEMISPACE_CAPACITY, roots, ROOT_COUNT, &forward_free_index);
  combined_result += (uint32_t)(breadth_first_copied + pointer_scan_copied +
                                depth_first_copied + minor_first_copied);
  combined_result += (uint32_t)copy_compact_tagged_soa(
      &arrays_from, &arrays_to, SEMISPACE_CAPACITY, roots, ROOT_COUNT);
  combined_result += copy_with_age_promote(to_a, breadth_first_copied, survivor,
                                           tenured, AGE_THRESHOLD);
  combined_result += copy_check_forwarded_mask(tags, SEMISPACE_CAPACITY,
                                               seed % SEMISPACE_CAPACITY);
  combined_result += copy_swap_semispace_metrics(
      SEMISPACE_CAPACITY, breadth_first_copied, pointer_scan_copied);
  combined_result += (uint32_t)copy_evacuate_filter_tag(
      to_b, survivor, pointer_scan_copied, 0x1u);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
