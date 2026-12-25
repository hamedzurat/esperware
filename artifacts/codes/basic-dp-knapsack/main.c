// @esw loop array char struct bits
#include <stddef.h>
#include <stdint.h>

#define ITEM_COUNT 16u
#define CAPACITY 48u
#define ITEM_ROW_COUNT 33u
#define CAPACITY_SLOT_COUNT 65u
#define VALUE_SLOT_COUNT 257u
#define VALUE_LIMIT 256u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define EXIT_CODE_MASK 0x7fu

struct Item {
  uint32_t weight;
  uint32_t value;
};

/*
 * Returns the larger of the two values.
 */
static uint32_t select_maximum_u32(uint32_t first, uint32_t second) {
  return first > second ? first : second;
}

/*
 * Returns the larger of the two values, selecting it with a bit mask instead of
 * a branch.
 */
static uint32_t select_maximum_u32_branchless(uint32_t first, uint32_t second) {
  uint32_t selection_mask = 0u - (uint32_t)(second > first);

  return first ^ ((first ^ second) & selection_mask);
}

/*
 * Fills a two dimensional table of the best value for each item and capacity.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_2d_table(const struct Item *items,
                                           size_t item_count, size_t capacity) {
  uint32_t best_value_table[ITEM_ROW_COUNT * CAPACITY_SLOT_COUNT];
  size_t row_width = capacity + 1u;

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_table[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;
    size_t previous_row_offset = i * row_width;
    size_t current_row_offset = (i + 1u) * row_width;

    for (size_t current_capacity = 0; current_capacity <= capacity;
         ++current_capacity) {
      uint32_t skip_value =
          best_value_table[previous_row_offset + current_capacity];

      if (item_weight <= current_capacity) {
        uint32_t take_value =
            best_value_table[previous_row_offset +
                             (current_capacity - item_weight)] +
            item_value;

        best_value_table[current_row_offset + current_capacity] =
            take_value > skip_value ? take_value : skip_value;
      } else {
        best_value_table[current_row_offset + current_capacity] = skip_value;
      }
    }
  }

  return best_value_table[item_count * row_width + capacity];
}

/*
 * Fills one row of best values, scanning the capacity backward for each item.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_rolling_reverse(const struct Item *items,
                                                  size_t item_count,
                                                  size_t capacity) {
  uint32_t best_value_row[CAPACITY_SLOT_COUNT];

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    for (size_t current_capacity = capacity; current_capacity >= item_weight;
         --current_capacity) {
      uint32_t candidate_value =
          best_value_row[current_capacity - item_weight] + item_value;

      if (candidate_value > best_value_row[current_capacity]) {
        best_value_row[current_capacity] = candidate_value;
      }

      if (current_capacity == 0u) {
        break;
      }
    }
  }

  return best_value_row[capacity];
}

/*
 * Fills two rows of best values, swapping them after each item.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_two_rolling_rows(const struct Item *items,
                                                   size_t item_count,
                                                   size_t capacity) {
  uint32_t first_row[CAPACITY_SLOT_COUNT];
  uint32_t second_row[CAPACITY_SLOT_COUNT];
  uint32_t *previous_row = first_row;
  uint32_t *current_row = second_row;

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    previous_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    for (size_t current_capacity = 0; current_capacity <= capacity;
         ++current_capacity) {
      uint32_t best_value = previous_row[current_capacity];

      if (item_weight <= current_capacity) {
        best_value = select_maximum_u32(
            best_value,
            previous_row[current_capacity - item_weight] + item_value);
      }

      current_row[current_capacity] = best_value;
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[capacity];
}

/*
 * Fills one row of best values, choosing each maximum without a branch.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_branchless_select(const struct Item *items,
                                                    size_t item_count,
                                                    size_t capacity) {
  uint32_t best_value_row[CAPACITY_SLOT_COUNT];

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    for (size_t current_capacity = capacity; current_capacity >= item_weight;
         --current_capacity) {
      best_value_row[current_capacity] = select_maximum_u32_branchless(
          best_value_row[current_capacity],
          best_value_row[current_capacity - item_weight] + item_value);

      if (current_capacity == 0u) {
        break;
      }
    }
  }

  return best_value_row[capacity];
}

/*
 * Fills one row of best values, walking a pointer down from the capacity.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_pointer_walk(const struct Item *items,
                                               size_t item_count,
                                               size_t capacity) {
  uint32_t best_value_row[CAPACITY_SLOT_COUNT];

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    size_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    if (item_weight > capacity) {
      continue;
    }

    uint32_t *destination = best_value_row + capacity;
    const uint32_t *lowest_destination = best_value_row + item_weight;

    while (destination >= lowest_destination) {
      uint32_t candidate_value = *(destination - item_weight) + item_value;

      if (candidate_value > *destination) {
        *destination = candidate_value;
      }

      if (destination == best_value_row) {
        break;
      }

      --destination;
    }
  }

  return best_value_row[capacity];
}

/*
 * Fills one row of best values, reading the weights and values from two
 * separate arrays. Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_separate_arrays(const uint32_t *weights,
                                                  const uint32_t *values,
                                                  size_t item_count,
                                                  size_t capacity) {
  uint32_t best_value_row[CAPACITY_SLOT_COUNT];

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = weights[i];
    uint32_t item_value = values[i];

    for (size_t current_capacity = capacity; current_capacity >= item_weight;
         --current_capacity) {
      uint32_t candidate_value =
          best_value_row[current_capacity - item_weight] + item_value;

      if (candidate_value > best_value_row[current_capacity]) {
        best_value_row[current_capacity] = candidate_value;
      }

      if (current_capacity == 0u) {
        break;
      }
    }
  }

  return best_value_row[capacity];
}

/*
 * Pushes each item's value forward into the next row of best values.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_push_forward(const struct Item *items,
                                               size_t item_count,
                                               size_t capacity) {
  uint32_t first_row[CAPACITY_SLOT_COUNT];
  uint32_t second_row[CAPACITY_SLOT_COUNT];
  uint32_t *current_row = first_row;
  uint32_t *next_row = second_row;

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    current_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    for (size_t current_capacity = 0; current_capacity <= capacity;
         ++current_capacity) {
      next_row[current_capacity] = current_row[current_capacity];
    }

    for (size_t current_capacity = 0;
         current_capacity + item_weight <= capacity; ++current_capacity) {
      uint32_t candidate_value = current_row[current_capacity] + item_value;

      if (candidate_value > next_row[current_capacity + item_weight]) {
        next_row[current_capacity + item_weight] = candidate_value;
      }
    }

    uint32_t *swapped_row = current_row;

    current_row = next_row;
    next_row = swapped_row;
  }

  return current_row[capacity];
}

/*
 * Fills the table, then walks it back to mark which items were chosen.
 * Returns the best total value that fits in the capacity, XORed with the chosen
 * item mask.
 */
uint32_t compute_01_knapsack_with_reconstruction_mask(const struct Item *items,
                                                      size_t item_count,
                                                      size_t capacity) {
  uint32_t best_value_table[ITEM_ROW_COUNT * CAPACITY_SLOT_COUNT];
  size_t row_width = capacity + 1u;

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_table[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    for (size_t current_capacity = 0; current_capacity <= capacity;
         ++current_capacity) {
      uint32_t best_value = best_value_table[i * row_width + current_capacity];

      if (item_weight <= current_capacity) {
        best_value = select_maximum_u32(
            best_value,
            best_value_table[i * row_width + (current_capacity - item_weight)] +
                item_value);
      }

      best_value_table[(i + 1u) * row_width + current_capacity] = best_value;
    }
  }

  uint32_t chosen_item_mask = 0u;
  size_t remaining_capacity = capacity;

  for (size_t i = item_count; i > 0u; --i) {
    uint32_t value_with_item =
        best_value_table[i * row_width + remaining_capacity];
    uint32_t value_without_item =
        best_value_table[(i - 1u) * row_width + remaining_capacity];

    if (value_with_item != value_without_item) {
      chosen_item_mask |= 1u << ((i - 1u) & 0x1fu);
      remaining_capacity -= items[i - 1u].weight;
    }
  }

  return best_value_table[item_count * row_width + capacity] ^ chosen_item_mask;
}

/*
 * Indexes the table by total value, storing the least weight that reaches each
 * value. Returns the largest value whose least weight fits in the capacity, or
 * 0 if none does.
 */
uint32_t find_max_value_with_value_indexed_table(const struct Item *items,
                                                 size_t item_count,
                                                 uint32_t capacity) {
  const uint32_t infinite_weight = UINT32_MAX / 2u;
  uint32_t minimum_weight_by_value[VALUE_SLOT_COUNT];
  size_t max_value = 0u;

  for (size_t i = 0; i < item_count; ++i) {
    max_value += items[i].value;
  }

  if (max_value > VALUE_LIMIT) {
    max_value = VALUE_LIMIT;
  }

  minimum_weight_by_value[0] = 0u;

  for (size_t target_value = 1u; target_value <= max_value; ++target_value) {
    minimum_weight_by_value[target_value] = infinite_weight;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    for (size_t target_value = max_value; target_value >= item_value;
         --target_value) {
      uint32_t candidate_weight =
          minimum_weight_by_value[target_value - item_value] + item_weight;

      if (candidate_weight < minimum_weight_by_value[target_value]) {
        minimum_weight_by_value[target_value] = candidate_weight;
      }

      if (target_value == 0u) {
        break;
      }
    }
  }

  for (size_t target_value = max_value; target_value > 0u; --target_value) {
    if (minimum_weight_by_value[target_value] <= capacity) {
      return (uint32_t)target_value;
    }
  }

  return 0u;
}

/*
 * Returns the best value for the first i items within capacity w, memoized in
 * the table. Returns the best total value, using the memo table to skip work
 * already done.
 */
static uint32_t compute_knapsack_memo_step(const struct Item *items,
                                           size_t item_index,
                                           size_t current_capacity,
                                           size_t row_width,
                                           uint32_t *memo_table) {
  if (item_index == 0u || current_capacity == 0u) {
    return 0u;
  }

  uint32_t *memo_cell = &memo_table[item_index * row_width + current_capacity];

  if (*memo_cell != UINT32_MAX) {
    return *memo_cell;
  }

  uint32_t best_value = compute_knapsack_memo_step(
      items, item_index - 1u, current_capacity, row_width, memo_table);
  uint32_t item_weight = items[item_index - 1u].weight;

  if (item_weight <= current_capacity) {
    uint32_t take_value =
        compute_knapsack_memo_step(items, item_index - 1u,
                                   current_capacity - item_weight, row_width,
                                   memo_table) +
        items[item_index - 1u].value;

    if (take_value > best_value) {
      best_value = take_value;
    }
  }

  *memo_cell = best_value;
  return best_value;
}

/*
 * Solves the 0/1 knapsack by recursion with a memo table.
 * Returns the best total value that fits in the capacity.
 */
uint32_t compute_01_knapsack_with_memo_recursion(const struct Item *items,
                                                 size_t item_count,
                                                 size_t capacity) {
  uint32_t memo_table[ITEM_ROW_COUNT * CAPACITY_SLOT_COUNT];
  size_t row_width = capacity + 1u;

  for (size_t i = 0; i < (item_count + 1u) * row_width; ++i) {
    memo_table[i] = UINT32_MAX;
  }

  return compute_knapsack_memo_step(items, item_count, capacity, row_width,
                                    memo_table);
}

/*
 * Fills one row of best values where each item may be taken any number of
 * times. Returns the best total value that fits in the capacity.
 */
uint32_t compute_unbounded_knapsack_forward(const struct Item *items,
                                            size_t item_count,
                                            size_t capacity) {
  uint32_t best_value_row[CAPACITY_SLOT_COUNT];

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t item_weight = items[i].weight;
    uint32_t item_value = items[i].value;

    if (item_weight == 0u) {
      continue;
    }

    for (size_t current_capacity = item_weight; current_capacity <= capacity;
         ++current_capacity) {
      uint32_t candidate_value =
          best_value_row[current_capacity - item_weight] + item_value;

      if (candidate_value > best_value_row[current_capacity]) {
        best_value_row[current_capacity] = candidate_value;
      }
    }
  }

  return best_value_row[capacity];
}

/*
 * Splits each item's limit into binary groups, then runs the 0/1 knapsack over
 * the groups. Returns the best total value that fits in the capacity.
 */
uint32_t compute_bounded_knapsack_with_binary_split(const struct Item *items,
                                                    const uint32_t *limits,
                                                    size_t item_count,
                                                    size_t capacity) {
  uint32_t best_value_row[CAPACITY_SLOT_COUNT];

  for (size_t current_capacity = 0; current_capacity <= capacity;
       ++current_capacity) {
    best_value_row[current_capacity] = 0u;
  }

  for (size_t i = 0; i < item_count; ++i) {
    uint32_t remaining_count = limits[i];
    uint32_t step_count = 1u;

    while (remaining_count > 0u) {
      uint32_t take_count =
          remaining_count < step_count ? remaining_count : step_count;
      uint32_t group_weight = items[i].weight * take_count;
      uint32_t group_value = items[i].value * take_count;

      for (size_t current_capacity = capacity; current_capacity >= group_weight;
           --current_capacity) {
        uint32_t candidate_value =
            best_value_row[current_capacity - group_weight] + group_value;

        if (candidate_value > best_value_row[current_capacity]) {
          best_value_row[current_capacity] = candidate_value;
        }

        if (current_capacity == 0u) {
          break;
        }
      }

      remaining_count -= take_count;
      step_count <<= 1u;
    }
  }

  return best_value_row[capacity];
}

/*
 * Packs items by the highest value per weight first, taking a fraction of the
 * first item that does not fit. Marks the taken items in is_taken and returns
 * the packed value rounded down.
 */
uint32_t compute_fractional_knapsack_value(const struct Item *items,
                                           size_t item_count, uint32_t capacity,
                                           uint8_t *is_taken) {
  uint64_t packed_value = 0u;
  uint64_t remaining_capacity = capacity;

  for (size_t i = 0; i < item_count; ++i) {
    is_taken[i] = 0u;
  }

  for (size_t round = 0; round < item_count; ++round) {
    size_t best_index = item_count;

    for (size_t i = 0; i < item_count; ++i) {
      if (is_taken[i] != 0u) {
        continue;
      }

      if (best_index == item_count ||
          (uint64_t)items[i].value * items[best_index].weight >
              (uint64_t)items[best_index].value * items[i].weight) {
        best_index = i;
      }
    }

    if (best_index == item_count) {
      break;
    }

    is_taken[best_index] = 1u;

    uint64_t item_weight = items[best_index].weight;
    uint64_t item_value = items[best_index].value;

    if (item_weight <= remaining_capacity) {
      packed_value += item_value;
      remaining_capacity -= item_weight;
    } else {
      packed_value += item_value * remaining_capacity / item_weight;
      break;
    }
  }

  return (uint32_t)packed_value;
}

/*
 * Runs every knapsack variant on the same generated items.
 * Returns an exit code derived from the summed best values.
 */
int main(int argc, char **argv) {
  struct Item items[ITEM_COUNT];
  uint32_t weights[ITEM_COUNT];
  uint32_t values[ITEM_COUNT];
  uint32_t limits[ITEM_COUNT];
  uint32_t seed = (uint32_t)argc * 13u + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < ITEM_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    uint32_t weight = 1u + ((seed >> 16u) & 0xbu);
    uint32_t value = 1u + ((seed >> 8u) & 0xfu);

    items[i].weight = weight;
    items[i].value = value;
    weights[i] = weight;
    values[i] = value;
    limits[i] = 1u + ((seed >> 4u) & 0x3u);
  }

  uint32_t checksum = 0u;

  checksum += compute_01_knapsack_with_2d_table(items, ITEM_COUNT, CAPACITY);
  checksum +=
      compute_01_knapsack_with_rolling_reverse(items, ITEM_COUNT, CAPACITY);
  checksum +=
      compute_01_knapsack_with_two_rolling_rows(items, ITEM_COUNT, CAPACITY);
  checksum +=
      compute_01_knapsack_with_branchless_select(items, ITEM_COUNT, CAPACITY);
  checksum +=
      compute_01_knapsack_with_pointer_walk(items, ITEM_COUNT, CAPACITY);
  checksum += compute_01_knapsack_with_separate_arrays(weights, values,
                                                       ITEM_COUNT, CAPACITY);
  checksum +=
      compute_01_knapsack_with_push_forward(items, ITEM_COUNT, CAPACITY);
  checksum +=
      compute_01_knapsack_with_reconstruction_mask(items, ITEM_COUNT, CAPACITY);
  checksum += find_max_value_with_value_indexed_table(items, ITEM_COUNT,
                                                      (uint32_t)CAPACITY);
  checksum +=
      compute_01_knapsack_with_memo_recursion(items, ITEM_COUNT, CAPACITY);
  checksum += compute_unbounded_knapsack_forward(items, ITEM_COUNT, CAPACITY);
  checksum += compute_bounded_knapsack_with_binary_split(items, limits,
                                                         ITEM_COUNT, CAPACITY);
  uint8_t fractional_taken[ITEM_COUNT];
  uint32_t fractional_value = compute_fractional_knapsack_value(
      items, ITEM_COUNT, CAPACITY, fractional_taken);

  return (int)(((checksum ^ fractional_value) + (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
