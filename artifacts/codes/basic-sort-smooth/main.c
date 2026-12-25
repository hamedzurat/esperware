// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define LEONARDO_COUNT 10
#define ORDER_STACK_CAPACITY 16
#define VALUE_COUNT 64
#define VALUE_STRIDE 37u
#define SEED_STRIDE 11u
#define VALUE_MODULUS 101u
#define EXIT_CODE_MASK 0x7fu

/*
 * Restores the heap below root_index for a tree of tree_order, following the
 * larger child at each level. Returns the index where the sifted value ended.
 */
size_t leonardo_sift_down_loop(uint32_t *values, const size_t *leonardo,
                               size_t root_index, unsigned tree_order) {
  uint32_t sifted_value = values[root_index];
  while (tree_order >= 2u) {
    size_t right_index = root_index - 1;
    size_t left_index = right_index - leonardo[tree_order - 2u];
    size_t child_index = left_index;
    unsigned child_order = tree_order - 1u;
    if (values[right_index] > values[left_index]) {
      child_index = right_index;
      child_order = tree_order - 2u;
    }

    if (values[child_index] <= sifted_value) {
      break;
    }

    values[root_index] = values[child_index];
    root_index = child_index;
    tree_order = child_order;
  }

  values[root_index] = sifted_value;
  return root_index;
}

/*
 * Restores the heap below root_index by recursing down the larger child.
 * Returns the index where the sifted value ended.
 */
size_t leonardo_sift_down_tail(uint32_t *values, const size_t *leonardo,
                               size_t root_index, unsigned tree_order) {
  if (tree_order < 2u) {
    return root_index;
  }

  size_t right_index = root_index - 1;
  size_t left_index = right_index - leonardo[tree_order - 2u];
  int is_right_chosen = values[right_index] > values[left_index];
  size_t child_index = is_right_chosen ? right_index : left_index;
  if (values[child_index] <= values[root_index]) {
    return root_index;
  }

  uint32_t swapped_value = values[root_index];
  values[root_index] = values[child_index];
  values[child_index] = swapped_value;
  return leonardo_sift_down_tail(values, leonardo, child_index,
                                 tree_order - (is_right_chosen ? 2u : 1u));
}

/*
 * Trickles the value at root_index down past its stepsons, then restores the
 * heap below it. Returns the index where the sifted value ended.
 */
size_t leonardo_trinkle(uint32_t *values, const size_t *leonardo,
                        const unsigned *orders, size_t order_depth,
                        size_t root_index) {
  uint32_t sifted_value = values[root_index];
  unsigned tree_order = orders[--order_depth];
  while (order_depth > 0) {
    size_t stepson_index = root_index - leonardo[tree_order];
    if (values[stepson_index] <= sifted_value) {
      break;
    }

    if (tree_order >= 2u) {
      size_t right_index = root_index - 1;
      size_t left_index = right_index - leonardo[tree_order - 2u];
      if (values[right_index] >= values[stepson_index] ||
          values[left_index] >= values[stepson_index]) {
        break;
      }
    }

    values[root_index] = values[stepson_index];
    root_index = stepson_index;
    tree_order = orders[--order_depth];
  }

  values[root_index] = sifted_value;
  return leonardo_sift_down_loop(values, leonardo, root_index, tree_order);
}

/*
 * Smooth sorts the values with a fixed order stack, which is sized for up to 64
 * values. Returns the middle value of the sorted values, or 0 when the count is
 * zero.
 */
uint32_t smooth_sort_order_stack(uint32_t *values, const size_t *leonardo,
                                 size_t value_count) {
  unsigned tree_orders[ORDER_STACK_CAPACITY];
  size_t stack_depth = 0;
  for (size_t i = 0; i < value_count; ++i) {
    if (stack_depth >= 2 &&
        tree_orders[stack_depth - 2] == tree_orders[stack_depth - 1] + 1u) {
      --stack_depth;
      ++tree_orders[stack_depth - 1];
    } else {
      tree_orders[stack_depth] =
          stack_depth > 0 && tree_orders[stack_depth - 1] == 1u ? 0u : 1u;
      ++stack_depth;
    }

    leonardo_trinkle(values, leonardo, tree_orders, stack_depth, i);
  }

  for (size_t end_index = value_count; end_index > 1; --end_index) {
    unsigned tree_order = tree_orders[--stack_depth];
    if (tree_order >= 2u) {
      size_t right_index = end_index - 2;
      size_t left_index = right_index - leonardo[tree_order - 2u];
      tree_orders[stack_depth++] = tree_order - 1u;
      leonardo_trinkle(values, leonardo, tree_orders, stack_depth, left_index);
      tree_orders[stack_depth++] = tree_order - 2u;
      leonardo_trinkle(values, leonardo, tree_orders, stack_depth, right_index);
    }
  }

  return value_count == 0 ? 0u : values[value_count / 2];
}

/*
 * Builds a bitmask of the Leonardo forest shape after adding value_count
 * values. Returns the mask.
 */
uint32_t leonardo_forest_mask(size_t value_count) {
  uint32_t forest_mask = 0;
  for (size_t i = 0; i < value_count; ++i) {
    uint32_t lowest_bit = forest_mask & (0u - forest_mask);
    if (forest_mask & (lowest_bit << 1)) {
      forest_mask =
          (forest_mask & ~(lowest_bit | (lowest_bit << 1))) | (lowest_bit << 2);
    } else {
      forest_mask |= (forest_mask & 2u) ? 1u : 2u;
    }
  }

  return forest_mask;
}

/*
 * Runs the smooth sort helpers on generated values and combines their results.
 * Returns an exit code derived from the combined result.
 */
int main(int argc, char **argv) {
  // leonardo[k] is the node count of a Leonardo tree of order k.
  size_t leonardo[LEONARDO_COUNT] = {1, 1};
  for (size_t k = 2; k < LEONARDO_COUNT; ++k) {
    leonardo[k] = leonardo[k - 1] + leonardo[k - 2] + 1;
  }

  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t values[VALUE_COUNT];
  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] =
        ((uint32_t)i * VALUE_STRIDE + seed * SEED_STRIDE) % VALUE_MODULUS;
  }

  const unsigned tree_orders[2] = {5u, 4u};
  size_t loop_slot =
      leonardo_sift_down_loop(values, leonardo, 14, tree_orders[0]);
  size_t tail_slot =
      leonardo_sift_down_tail(values + 15, leonardo, 8, tree_orders[1]);
  size_t trinkle_slot = leonardo_trinkle(values, leonardo, tree_orders, 2, 23);
  uint32_t middle_value =
      smooth_sort_order_stack(values, leonardo, VALUE_COUNT);
  uint32_t forest_mask =
      leonardo_forest_mask((size_t)(seed % VALUE_COUNT) + 1u);

  uint32_t slot_sum = (uint32_t)(loop_slot + tail_slot + trinkle_slot);
  uint32_t combined_result = middle_value + values[0] +
                             values[VALUE_COUNT - 1] + slot_sum + forest_mask;
  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
