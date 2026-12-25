// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_RUN_COUNT 16
#define RUN_COUNT 6
#define TOTAL_VALUE_COUNT 48
#define TOP_COUNT 12
#define RUN_SEED_STEP 2u
#define RUN_SEED_BIAS 6
#define RUN_VALUE_STRIDE 3u
#define VALUE_MODULUS 4u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t value;
  size_t run;
} HeapNode;

typedef struct {
  int32_t value;
  size_t run;
  size_t position;
} StreamCursor;

/*
 * Merges the runs by scanning every run head on each output step.
 * Returns the number of values written, or 0 if there are too many runs.
 */
size_t merge_k_way_linear_scan(const int32_t *runs, const size_t *offsets,
                               const size_t *lengths, size_t run_count,
                               int32_t *output) {
  size_t run_positions[MAX_RUN_COUNT];

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;
  }

  size_t written = 0;

  while (1) {
    size_t best_run = run_count;
    int32_t best_value = 0;

    for (size_t run_index = 0; run_index < run_count; ++run_index) {
      if (run_positions[run_index] < lengths[run_index]) {
        int32_t value = runs[offsets[run_index] + run_positions[run_index]];

        if (best_run == run_count || value < best_value) {
          best_value = value;
          best_run = run_index;
        }
      }
    }

    if (best_run == run_count) {
      break;
    }

    output[written] = best_value;
    ++written;
    run_positions[best_run]++;
  }

  return written;
}

/*
 * Merges the runs by scanning a list of active cursors, dropping each run when
 * it is exhausted. Returns the number of values written, or 0 if there are too
 * many runs.
 */
size_t merge_k_way_cursor_scan(const int32_t *runs, const size_t *offsets,
                               const size_t *lengths, size_t run_count,
                               int32_t *output) {
  StreamCursor cursors[MAX_RUN_COUNT];
  size_t active_count = 0;

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    if (lengths[run_index] > 0) {
      cursors[active_count].value = runs[offsets[run_index]];
      cursors[active_count].run = run_index;
      cursors[active_count].position = 0;
      ++active_count;
    }
  }

  size_t written = 0;

  while (active_count > 0) {
    size_t best_cursor = 0;

    for (size_t i = 1; i < active_count; ++i) {
      if (cursors[i].value < cursors[best_cursor].value) {
        best_cursor = i;
      }
    }

    output[written] = cursors[best_cursor].value;
    ++written;

    size_t run_index = cursors[best_cursor].run;

    cursors[best_cursor].position++;

    if (cursors[best_cursor].position < lengths[run_index]) {
      cursors[best_cursor].value =
          runs[offsets[run_index] + cursors[best_cursor].position];
    } else {
      --active_count;
      cursors[best_cursor] = cursors[active_count];
    }
  }

  return written;
}

/*
 * Merges the runs with a binary min-heap that is rebuilt by sifting each
 * insertion up. Returns the number of values written, or 0 if there are too
 * many runs.
 */
size_t merge_k_way_min_heap(const int32_t *runs, const size_t *offsets,
                            const size_t *lengths, size_t run_count,
                            int32_t *output) {
  HeapNode heap[MAX_RUN_COUNT];
  size_t run_positions[MAX_RUN_COUNT];
  size_t heap_size = 0;

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;

    if (lengths[run_index] > 0) {
      size_t node_index = heap_size;

      ++heap_size;
      heap[node_index].value = runs[offsets[run_index]];
      heap[node_index].run = run_index;

      while (node_index > 0 &&
             heap[node_index].value < heap[(node_index - 1u) / 2u].value) {
        size_t parent_index = (node_index - 1u) / 2u;
        HeapNode swapped_node = heap[node_index];

        heap[node_index] = heap[parent_index];
        heap[parent_index] = swapped_node;
        node_index = parent_index;
      }
    }
  }

  size_t written = 0;

  while (heap_size > 0) {
    HeapNode top_node = heap[0];

    output[written] = top_node.value;
    ++written;
    run_positions[top_node.run]++;

    if (run_positions[top_node.run] < lengths[top_node.run]) {
      heap[0].value = runs[offsets[top_node.run] + run_positions[top_node.run]];
      heap[0].run = top_node.run;
    } else {
      --heap_size;
      heap[0] = heap[heap_size];
    }

    size_t node_index = 0;

    while (2u * node_index + 1u < heap_size) {
      size_t child_index = 2u * node_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].value < heap[child_index].value) {
        ++child_index;
      }

      if (heap[node_index].value <= heap[child_index].value) {
        break;
      }

      HeapNode swapped_node = heap[node_index];

      heap[node_index] = heap[child_index];
      heap[child_index] = swapped_node;
      node_index = child_index;
    }
  }

  return written;
}

/*
 * Merges the runs with a heap that heapifies once, then replaces the root in
 * place on each step. Returns the number of values written, or 0 if there are
 * too many runs.
 */
size_t merge_k_way_heap_replace_root(const int32_t *runs, const size_t *offsets,
                                     const size_t *lengths, size_t run_count,
                                     int32_t *output) {
  HeapNode heap[MAX_RUN_COUNT];
  size_t run_positions[MAX_RUN_COUNT];
  size_t heap_size = 0;

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;

    if (lengths[run_index] > 0) {
      heap[heap_size].value = runs[offsets[run_index]];
      heap[heap_size].run = run_index;
      ++heap_size;
    }
  }

  for (size_t heapify_start = heap_size / 2u; heapify_start > 0;
       --heapify_start) {
    size_t node_index = heapify_start - 1u;

    while (2u * node_index + 1u < heap_size) {
      size_t child_index = 2u * node_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].value < heap[child_index].value) {
        ++child_index;
      }

      if (heap[node_index].value <= heap[child_index].value) {
        break;
      }

      HeapNode swapped_node = heap[node_index];

      heap[node_index] = heap[child_index];
      heap[child_index] = swapped_node;
      node_index = child_index;
    }
  }

  size_t written = 0;

  while (heap_size > 0) {
    size_t run_index = heap[0].run;

    output[written] = heap[0].value;
    ++written;
    run_positions[run_index]++;

    if (run_positions[run_index] < lengths[run_index]) {
      heap[0].value = runs[offsets[run_index] + run_positions[run_index]];
    } else {
      --heap_size;
      heap[0] = heap[heap_size];
    }

    if (heap_size == 0) {
      break;
    }

    size_t node_index = 0;
    HeapNode sifted_node = heap[0];

    while (2u * node_index + 1u < heap_size) {
      size_t child_index = 2u * node_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].value < heap[child_index].value) {
        ++child_index;
      }

      if (sifted_node.value <= heap[child_index].value) {
        break;
      }

      heap[node_index] = heap[child_index];
      node_index = child_index;
    }

    heap[node_index] = sifted_node;
  }

  return written;
}

/*
 * Merges the runs with a complete binary tree of winners, replaying one
 * leaf-to-root path per step. Returns the number of values written, or 0 if
 * there are no runs or too many runs.
 */
size_t merge_k_way_tournament_tree(const int32_t *runs, const size_t *offsets,
                                   const size_t *lengths, size_t run_count,
                                   int32_t *output) {
  size_t run_positions[MAX_RUN_COUNT];
  int32_t head_values[MAX_RUN_COUNT];
  size_t tree[2 * MAX_RUN_COUNT];

  if (run_count == 0 || run_count > MAX_RUN_COUNT) {
    return 0;
  }

  size_t leaf_base = 1;

  while (leaf_base < run_count) {
    leaf_base <<= 1u;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;
    head_values[run_index] =
        lengths[run_index] > 0 ? runs[offsets[run_index]] : INT32_MAX;
    tree[leaf_base + run_index] = run_index;
  }

  for (size_t run_index = run_count; run_index < leaf_base; ++run_index) {
    tree[leaf_base + run_index] = run_count;
  }

  for (size_t node_index = leaf_base - 1u; node_index > 0; --node_index) {
    size_t left_node = tree[node_index * 2u];
    size_t right_node = tree[node_index * 2u + 1u];
    int32_t left_value =
        left_node < run_count ? head_values[left_node] : INT32_MAX;
    int32_t right_value =
        right_node < run_count ? head_values[right_node] : INT32_MAX;

    tree[node_index] = (left_value <= right_value) ? left_node : right_node;
  }

  size_t written = 0;

  while (tree[1] < run_count && run_positions[tree[1]] < lengths[tree[1]]) {
    size_t winner_run = tree[1];

    output[written] = head_values[winner_run];
    ++written;
    run_positions[winner_run]++;

    if (run_positions[winner_run] < lengths[winner_run]) {
      head_values[winner_run] =
          runs[offsets[winner_run] + run_positions[winner_run]];
    } else {
      head_values[winner_run] = INT32_MAX;
    }

    for (size_t node_index = (leaf_base + winner_run) >> 1u; node_index > 0;
         node_index >>= 1u) {
      size_t left_node = tree[node_index * 2u];
      size_t right_node = tree[node_index * 2u + 1u];
      int32_t left_value =
          left_node < run_count ? head_values[left_node] : INT32_MAX;
      int32_t right_value =
          right_node < run_count ? head_values[right_node] : INT32_MAX;

      tree[node_index] = (left_value <= right_value) ? left_node : right_node;
    }
  }

  return written;
}

/*
 * Merges the runs with a loser tree, where each internal node keeps the loser
 * of its match. Returns the number of values written, or 0 if there are no runs
 * or too many runs.
 */
size_t merge_k_way_loser_tree(const int32_t *runs, const size_t *offsets,
                              const size_t *lengths, size_t run_count,
                              int32_t *output) {
  size_t run_positions[MAX_RUN_COUNT];
  int32_t head_values[MAX_RUN_COUNT + 1];
  size_t loser_tree[MAX_RUN_COUNT] = {0};

  if (run_count == 0 || run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;
    head_values[run_index] =
        lengths[run_index] > 0 ? runs[offsets[run_index]] : INT32_MAX;
    loser_tree[run_index] = run_count;
  }

  head_values[run_count] = INT32_MIN;

  for (size_t run_index = run_count; run_index > 0; --run_index) {
    size_t start_run = run_index - 1u;
    size_t node_index = (start_run + run_count) >> 1u;
    size_t candidate_run = start_run;

    while (node_index > 0) {
      if (head_values[candidate_run] > head_values[loser_tree[node_index]]) {
        size_t swapped_run = candidate_run;

        candidate_run = loser_tree[node_index];
        loser_tree[node_index] = swapped_run;
      }

      node_index >>= 1u;
    }

    loser_tree[0] = candidate_run;
  }

  size_t written = 0;

  while (loser_tree[0] < run_count &&
         run_positions[loser_tree[0]] < lengths[loser_tree[0]]) {
    size_t winner_run = loser_tree[0];

    output[written] = head_values[winner_run];
    ++written;
    run_positions[winner_run]++;

    if (run_positions[winner_run] < lengths[winner_run]) {
      head_values[winner_run] =
          runs[offsets[winner_run] + run_positions[winner_run]];
    } else {
      head_values[winner_run] = INT32_MAX;
    }

    size_t node_index = (winner_run + run_count) >> 1u;
    size_t candidate_run = winner_run;

    while (node_index > 0) {
      if (loser_tree[node_index] < run_count &&
          head_values[candidate_run] > head_values[loser_tree[node_index]]) {
        size_t swapped_run = candidate_run;

        candidate_run = loser_tree[node_index];
        loser_tree[node_index] = swapped_run;
      }

      node_index >>= 1u;
    }

    loser_tree[0] = candidate_run;
  }

  return written;
}

/*
 * Copies all runs into the output, then merges adjacent pairs of runs back and
 * forth until one run remains. Returns the number of values written, or 0 if
 * there are no runs or too many runs.
 */
size_t merge_k_way_pairwise_two_pass(const int32_t *runs, const size_t *offsets,
                                     const size_t *lengths, size_t run_count,
                                     int32_t *output, int32_t *scratch) {
  size_t run_offsets[MAX_RUN_COUNT];
  size_t run_lengths[MAX_RUN_COUNT];

  if (run_count == 0 || run_count > MAX_RUN_COUNT) {
    return 0;
  }

  size_t total = 0;

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_offsets[run_index] = total;
    run_lengths[run_index] = lengths[run_index];

    for (size_t i = 0; i < lengths[run_index]; ++i) {
      output[total + i] = runs[offsets[run_index] + i];
    }

    total += lengths[run_index];
  }

  int32_t *source = output;
  int32_t *destination = scratch;
  size_t num_runs = run_count;

  while (num_runs > 1) {
    size_t next_runs = 0;
    size_t write_index = 0;

    for (size_t run_index = 0; run_index < num_runs; run_index += 2u) {
      if (run_index + 1u == num_runs) {
        size_t start = write_index;

        for (size_t i = 0; i < run_lengths[run_index]; ++i) {
          destination[write_index] = source[run_offsets[run_index] + i];
          ++write_index;
        }

        run_offsets[next_runs] = start;
        run_lengths[next_runs] = run_lengths[run_index];
      } else {
        size_t start = write_index;
        size_t i = 0;
        size_t j = 0;
        size_t left_length = run_lengths[run_index];
        size_t right_length = run_lengths[run_index + 1u];
        const int32_t *left_run = source + run_offsets[run_index];
        const int32_t *right_run = source + run_offsets[run_index + 1u];

        while (i < left_length && j < right_length) {
          if (left_run[i] <= right_run[j]) {
            destination[write_index] = left_run[i];
            ++i;
          } else {
            destination[write_index] = right_run[j];
            ++j;
          }

          ++write_index;
        }

        while (i < left_length) {
          destination[write_index] = left_run[i];
          ++i;
          ++write_index;
        }

        while (j < right_length) {
          destination[write_index] = right_run[j];
          ++j;
          ++write_index;
        }

        run_offsets[next_runs] = start;
        run_lengths[next_runs] = left_length + right_length;
      }

      ++next_runs;
    }

    int32_t *swapped_buffer = source;

    source = destination;
    destination = swapped_buffer;
    num_runs = next_runs;
  }

  if (source != output) {
    for (size_t i = 0; i < total; ++i) {
      output[i] = source[i];
    }
  }

  return total;
}

/*
 * Merges the runs one at a time into a growing sorted prefix, using scratch as
 * the work buffer. Returns the number of values written, or 0 if there are no
 * runs.
 */
size_t merge_k_way_sequential_fold(const int32_t *runs, const size_t *offsets,
                                   const size_t *lengths, size_t run_count,
                                   int32_t *output, int32_t *scratch) {
  if (run_count == 0) {
    return 0;
  }

  size_t accumulated_length = lengths[0];

  for (size_t i = 0; i < accumulated_length; ++i) {
    output[i] = runs[offsets[0] + i];
  }

  for (size_t run_index = 1; run_index < run_count; ++run_index) {
    size_t i = 0;
    size_t j = 0;
    size_t write_index = 0;
    size_t right_length = lengths[run_index];
    const int32_t *right_run = runs + offsets[run_index];

    while (i < accumulated_length && j < right_length) {
      if (output[i] <= right_run[j]) {
        scratch[write_index] = output[i];
        ++i;
      } else {
        scratch[write_index] = right_run[j];
        ++j;
      }

      ++write_index;
    }

    while (i < accumulated_length) {
      scratch[write_index] = output[i];
      ++i;
      ++write_index;
    }

    while (j < right_length) {
      scratch[write_index] = right_run[j];
      ++j;
      ++write_index;
    }

    for (size_t copy_index = 0; copy_index < write_index; ++copy_index) {
      output[copy_index] = scratch[copy_index];
    }

    accumulated_length = write_index;
  }

  return accumulated_length;
}

/*
 * Merges the runs with a min-heap, skipping any value equal to the last value
 * written. Returns the number of distinct values written, or 0 if there are too
 * many runs.
 */
size_t merge_k_way_dedup_min_heap(const int32_t *runs, const size_t *offsets,
                                  const size_t *lengths, size_t run_count,
                                  int32_t *output) {
  HeapNode heap[MAX_RUN_COUNT];
  size_t run_positions[MAX_RUN_COUNT];
  size_t heap_size = 0;

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;

    if (lengths[run_index] > 0) {
      size_t node_index = heap_size;

      ++heap_size;
      heap[node_index].value = runs[offsets[run_index]];
      heap[node_index].run = run_index;

      while (node_index > 0 &&
             heap[node_index].value < heap[(node_index - 1u) / 2u].value) {
        size_t parent_index = (node_index - 1u) / 2u;
        HeapNode swapped_node = heap[node_index];

        heap[node_index] = heap[parent_index];
        heap[parent_index] = swapped_node;
        node_index = parent_index;
      }
    }
  }

  size_t written = 0;

  while (heap_size > 0) {
    HeapNode top_node = heap[0];

    if (written == 0 || output[written - 1u] != top_node.value) {
      output[written] = top_node.value;
      ++written;
    }

    run_positions[top_node.run]++;

    if (run_positions[top_node.run] < lengths[top_node.run]) {
      heap[0].value = runs[offsets[top_node.run] + run_positions[top_node.run]];
      heap[0].run = top_node.run;
    } else {
      --heap_size;
      heap[0] = heap[heap_size];
    }

    size_t node_index = 0;

    while (2u * node_index + 1u < heap_size) {
      size_t child_index = 2u * node_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].value < heap[child_index].value) {
        ++child_index;
      }

      if (heap[node_index].value <= heap[child_index].value) {
        break;
      }

      HeapNode swapped_node = heap[node_index];

      heap[node_index] = heap[child_index];
      heap[child_index] = swapped_node;
      node_index = child_index;
    }
  }

  return written;
}

/*
 * Merges the runs with a min-heap and stops after output_limit values.
 * Returns the number of values written, or 0 if there are too many runs.
 */
size_t merge_k_way_top_m_heap(const int32_t *runs, const size_t *offsets,
                              const size_t *lengths, size_t run_count,
                              size_t output_limit, int32_t *output) {
  HeapNode heap[MAX_RUN_COUNT];
  size_t run_positions[MAX_RUN_COUNT];
  size_t heap_size = 0;

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;

    if (lengths[run_index] > 0) {
      size_t node_index = heap_size;

      ++heap_size;
      heap[node_index].value = runs[offsets[run_index]];
      heap[node_index].run = run_index;

      while (node_index > 0 &&
             heap[node_index].value < heap[(node_index - 1u) / 2u].value) {
        size_t parent_index = (node_index - 1u) / 2u;
        HeapNode swapped_node = heap[node_index];

        heap[node_index] = heap[parent_index];
        heap[parent_index] = swapped_node;
        node_index = parent_index;
      }
    }
  }

  size_t written = 0;

  while (heap_size > 0 && written < output_limit) {
    HeapNode top_node = heap[0];

    output[written] = top_node.value;
    ++written;
    run_positions[top_node.run]++;

    if (run_positions[top_node.run] < lengths[top_node.run]) {
      heap[0].value = runs[offsets[top_node.run] + run_positions[top_node.run]];
      heap[0].run = top_node.run;
    } else {
      --heap_size;
      heap[0] = heap[heap_size];
    }

    size_t node_index = 0;

    while (2u * node_index + 1u < heap_size) {
      size_t child_index = 2u * node_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].value < heap[child_index].value) {
        ++child_index;
      }

      if (heap[node_index].value <= heap[child_index].value) {
        break;
      }

      HeapNode swapped_node = heap[node_index];

      heap[node_index] = heap[child_index];
      heap[child_index] = swapped_node;
      node_index = child_index;
    }
  }

  return written;
}

/*
 * Merges the runs in descending order by reading each run from its end with a
 * max-heap. Returns the number of values written, or 0 if there are too many
 * runs.
 */
size_t merge_k_way_reverse_max_heap(const int32_t *runs, const size_t *offsets,
                                    const size_t *lengths, size_t run_count,
                                    int32_t *output) {
  HeapNode heap[MAX_RUN_COUNT];
  size_t remaining_counts[MAX_RUN_COUNT];
  size_t heap_size = 0;

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    remaining_counts[run_index] = lengths[run_index];

    if (remaining_counts[run_index] > 0) {
      size_t node_index = heap_size;

      ++heap_size;
      heap[node_index].value =
          runs[offsets[run_index] + remaining_counts[run_index] - 1u];
      heap[node_index].run = run_index;

      while (node_index > 0 &&
             heap[node_index].value > heap[(node_index - 1u) / 2u].value) {
        size_t parent_index = (node_index - 1u) / 2u;
        HeapNode swapped_node = heap[node_index];

        heap[node_index] = heap[parent_index];
        heap[parent_index] = swapped_node;
        node_index = parent_index;
      }
    }
  }

  size_t written = 0;

  while (heap_size > 0) {
    HeapNode top_node = heap[0];

    output[written] = top_node.value;
    ++written;
    remaining_counts[top_node.run]--;

    if (remaining_counts[top_node.run] > 0) {
      heap[0].value =
          runs[offsets[top_node.run] + remaining_counts[top_node.run] - 1u];
      heap[0].run = top_node.run;
    } else {
      --heap_size;
      heap[0] = heap[heap_size];
    }

    size_t node_index = 0;

    while (2u * node_index + 1u < heap_size) {
      size_t child_index = 2u * node_index + 1u;

      if (child_index + 1u < heap_size &&
          heap[child_index + 1u].value > heap[child_index].value) {
        ++child_index;
      }

      if (heap[node_index].value >= heap[child_index].value) {
        break;
      }

      HeapNode swapped_node = heap[node_index];

      heap[node_index] = heap[child_index];
      heap[child_index] = swapped_node;
      node_index = child_index;
    }
  }

  return written;
}

/*
 * Walks the runs in merged order and counts the value changes, including the
 * first value. Returns the number of distinct values, or 0 if there are too
 * many runs.
 */
size_t count_distinct_values_in_k_way_merge(const int32_t *runs,
                                            const size_t *offsets,
                                            const size_t *lengths,
                                            size_t run_count) {
  size_t run_positions[MAX_RUN_COUNT];

  if (run_count > MAX_RUN_COUNT) {
    return 0;
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    run_positions[run_index] = 0;
  }

  size_t distinct_count = 0;
  int32_t previous_value = 0;

  while (1) {
    size_t best_run = run_count;
    int32_t best_value = 0;

    for (size_t run_index = 0; run_index < run_count; ++run_index) {
      if (run_positions[run_index] < lengths[run_index]) {
        int32_t value = runs[offsets[run_index] + run_positions[run_index]];

        if (best_run == run_count || value < best_value) {
          best_value = value;
          best_run = run_index;
        }
      }
    }

    if (best_run == run_count) {
      break;
    }

    if (distinct_count == 0 || best_value != previous_value) {
      previous_value = best_value;
      ++distinct_count;
    }

    run_positions[best_run]++;
  }

  return distinct_count;
}

/*
 * Finds the value at the 1-based rank across all sorted runs, by binary
 * searching the value range and counting values at or below each probe. Writes
 * the value to selected_value. Returns 1 on success, or 0 if the rank is zero
 * or larger than the total count.
 */
int select_rank_across_sorted_runs(const int32_t *runs, const size_t *offsets,
                                   const size_t *lengths, size_t run_count,
                                   size_t rank, int32_t *selected_value) {
  size_t total_count = 0;
  int64_t low = INT32_MAX;
  int64_t high = INT32_MIN;

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    if (lengths[run_index] == 0) {
      continue;
    }

    total_count += lengths[run_index];

    if (runs[offsets[run_index]] < low) {
      low = runs[offsets[run_index]];
    }

    if (runs[offsets[run_index] + lengths[run_index] - 1u] > high) {
      high = runs[offsets[run_index] + lengths[run_index] - 1u];
    }
  }

  if (rank == 0 || rank > total_count) {
    return 0;
  }

  while (low < high) {
    int64_t middle = low + (high - low) / 2;
    size_t at_or_below = 0;

    for (size_t run_index = 0; run_index < run_count; ++run_index) {
      size_t left = 0;
      size_t right = lengths[run_index];

      while (left < right) {
        size_t probe = left + (right - left) / 2u;

        if (runs[offsets[run_index] + probe] <= middle) {
          left = probe + 1u;
        } else {
          right = probe;
        }
      }

      at_or_below += left;
    }

    if (at_or_below >= rank) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }

  *selected_value = (int32_t)low;
  return 1;
}

/*
 * Builds six sorted runs from the arguments, runs every merge variant, and
 * combines the results. Returns an exit code derived from the combined
 * checksum.
 */
int main(int argc, char **argv) {
  const size_t run_count = RUN_COUNT;
  const size_t offsets[RUN_COUNT] = {0, 8, 17, 23, 33, 41};
  const size_t lengths[RUN_COUNT] = {8, 9, 6, 10, 8, 7};
  int32_t runs[TOTAL_VALUE_COUNT];
  int32_t output[TOTAL_VALUE_COUNT];
  int32_t scratch[TOTAL_VALUE_COUNT];
  int32_t seed = (int32_t)((unsigned)argc & 0x0fu);

  if (argv[0][0]) {
    seed += (int32_t)((unsigned char)argv[0][0] & 0x07u);
  }

  for (size_t run_index = 0; run_index < run_count; ++run_index) {
    int32_t run_value =
        seed + (int32_t)(run_index * RUN_SEED_STEP) - RUN_SEED_BIAS;

    for (size_t i = 0; i < lengths[run_index]; ++i) {
      run_value +=
          (int32_t)((i + run_index * RUN_VALUE_STRIDE + (unsigned)argc) %
                    VALUE_MODULUS);
      runs[offsets[run_index] + i] = run_value;
    }
  }

  uint64_t checksum = 0;

  checksum += (uint64_t)merge_k_way_linear_scan(runs, offsets, lengths,
                                                run_count, output) +
              (uint32_t)output[11];
  checksum += (uint64_t)merge_k_way_cursor_scan(runs, offsets, lengths,
                                                run_count, output) +
              (uint32_t)output[19];
  checksum += (uint64_t)merge_k_way_min_heap(runs, offsets, lengths, run_count,
                                             output) +
              (uint32_t)output[25];
  checksum += (uint64_t)merge_k_way_heap_replace_root(runs, offsets, lengths,
                                                      run_count, output) +
              (uint32_t)output[31];
  checksum += (uint64_t)merge_k_way_tournament_tree(runs, offsets, lengths,
                                                    run_count, output) +
              (uint32_t)output[37];
  checksum += (uint64_t)merge_k_way_loser_tree(runs, offsets, lengths,
                                               run_count, output) +
              (uint32_t)output[41];
  checksum += (uint64_t)merge_k_way_pairwise_two_pass(
                  runs, offsets, lengths, run_count, output, scratch) +
              (uint32_t)output[7];
  checksum += (uint64_t)merge_k_way_sequential_fold(
                  runs, offsets, lengths, run_count, output, scratch) +
              (uint32_t)output[15];
  checksum += (uint64_t)merge_k_way_dedup_min_heap(runs, offsets, lengths,
                                                   run_count, output) +
              (uint32_t)output[0];
  checksum += (uint64_t)merge_k_way_top_m_heap(runs, offsets, lengths,
                                               run_count, TOP_COUNT, output) +
              (uint32_t)output[11];
  checksum += (uint64_t)merge_k_way_reverse_max_heap(runs, offsets, lengths,
                                                     run_count, output) +
              (uint32_t)output[3];
  checksum += (uint64_t)count_distinct_values_in_k_way_merge(
      runs, offsets, lengths, run_count);

  int32_t selected_value = 0;

  if (select_rank_across_sorted_runs(runs, offsets, lengths, run_count,
                                     1u + (unsigned)seed % TOTAL_VALUE_COUNT,
                                     &selected_value)) {
    checksum += (uint32_t)selected_value;
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
