// @esw loop array struct bits
#include <stddef.h>
#include <stdint.h>

#define MAX_VARIABLE_COUNT 32u
#define NO_VARIABLE 0xffu
#define NO_COLOR 0xffu
#define VARIABLE_COUNT 12
#define POINT_COUNT 16
#define COLOR_COUNT 4
#define LIVE_VARIABLES_PER_POINT 5u
#define LIVE_POINT_STEP 3u
#define LIVE_VARIABLE_STEP 2u
#define COST_VARIABLE_STEP 7u
#define COST_MODULUS 13u
#define CHECKSUM_MULTIPLIER 31u
#define CHECKSUM_COLOR_MASK 0x1fu
#define CONFLICT_SHIFT 20u
#define EXIT_CODE_MASK 0x7fu

struct ColorResult {
  uint8_t color_by_variable[MAX_VARIABLE_COUNT];
  uint32_t spill_mask;
  size_t spill_count;
};

/*
 * Builds the adjacency mask of every variable from the live set at each program
 * point. Returns the number of interfering variable pairs.
 */
size_t live_build_interference(const uint32_t *live_sets, size_t point_count,
                               size_t variable_count,
                               uint32_t *adjacency_masks) {
  for (size_t variable = 0; variable < variable_count; ++variable) {
    adjacency_masks[variable] = 0;
  }

  for (size_t point = 0; point < point_count; ++point) {
    uint32_t live_mask = live_sets[point];

    for (size_t variable = 0; variable < variable_count; ++variable) {
      if (((live_mask >> variable) & 1u) != 0u) {
        adjacency_masks[variable] |= live_mask & ~(1u << variable);
      }
    }
  }

  size_t edge_count = 0;

  for (size_t first_variable = 0; first_variable < variable_count;
       ++first_variable) {
    for (size_t second_variable = first_variable + 1u;
         second_variable < variable_count; ++second_variable) {
      if (((adjacency_masks[first_variable] >> second_variable) & 1u) != 0u) {
        ++edge_count;
      }
    }
  }

  return edge_count;
}

/*
 * Counts the set bits in a neighbor mask, which is the degree of the variable.
 * Returns the degree.
 */
size_t graph_degree_popcount(uint32_t mask) {
  size_t count = 0;

  while (mask != 0u) {
    mask &= mask - 1u;
    ++count;
  }

  return count;
}

/*
 * Counts the active neighbors of a variable by reading its row of a flat
 * adjacency matrix. Returns the number of active neighbors.
 */
size_t graph_degree_flat_row(const uint8_t *adjacency_matrix, size_t variable,
                             size_t variable_count, uint32_t active_mask) {
  size_t degree = 0;
  const uint8_t *matrix_row = adjacency_matrix + variable * variable_count;

  for (size_t neighbor = 0; neighbor < variable_count; ++neighbor) {
    if (((active_mask >> neighbor) & 1u) != 0u && matrix_row[neighbor] != 0u) {
      ++degree;
    }
  }

  return degree;
}

/*
 * Returns the first active variable with fewer than color_count active
 * neighbors. Returns NO_VARIABLE if every active variable has at least
 * color_count neighbors.
 */
uint8_t simplify_first_low_degree(const uint32_t *adjacency_masks,
                                  size_t variable_count, uint32_t active_mask,
                                  size_t color_count) {
  for (uint8_t variable = 0; variable < (uint8_t)variable_count; ++variable) {
    if (((active_mask >> variable) & 1u) == 0u) {
      continue;
    }

    if (graph_degree_popcount(adjacency_masks[variable] & active_mask) <
        color_count) {
      return variable;
    }
  }

  return NO_VARIABLE;
}

/*
 * Returns the active variable with the smallest degree below color_count.
 * Returns NO_VARIABLE if no active variable has such a degree.
 */
uint8_t simplify_min_degree(const uint32_t *adjacency_masks,
                            size_t variable_count, uint32_t active_mask,
                            size_t color_count) {
  uint8_t best_variable = NO_VARIABLE;
  size_t best_degree = color_count;

  for (uint8_t variable = 0; variable < (uint8_t)variable_count; ++variable) {
    if (((active_mask >> variable) & 1u) == 0u) {
      continue;
    }

    size_t degree =
        graph_degree_popcount(adjacency_masks[variable] & active_mask);

    if (degree < best_degree) {
      best_degree = degree;
      best_variable = variable;
    }
  }

  return best_variable;
}

/*
 * Returns the active variable with the largest degree.
 * Returns NO_VARIABLE if no variable is active.
 */
uint8_t spill_pick_max_degree(const uint32_t *adjacency_masks,
                              size_t variable_count, uint32_t active_mask) {
  uint8_t best_variable = NO_VARIABLE;
  size_t best_degree = 0;

  for (uint8_t variable = 0; variable < (uint8_t)variable_count; ++variable) {
    if (((active_mask >> variable) & 1u) == 0u) {
      continue;
    }

    size_t degree =
        graph_degree_popcount(adjacency_masks[variable] & active_mask);

    if (best_variable == NO_VARIABLE || degree > best_degree) {
      best_degree = degree;
      best_variable = variable;
    }
  }

  return best_variable;
}

/*
 * Returns the active variable with the lowest cost per degree, treating a zero
 * degree as one. Returns NO_VARIABLE if no variable is active.
 */
uint8_t spill_pick_min_cost_degree(const uint32_t *adjacency_masks,
                                   const uint32_t *cost, size_t variable_count,
                                   uint32_t active_mask) {
  uint8_t best_variable = NO_VARIABLE;
  uint64_t best_cost = 0;
  uint64_t best_degree = 1;

  for (uint8_t variable = 0; variable < (uint8_t)variable_count; ++variable) {
    if (((active_mask >> variable) & 1u) == 0u) {
      continue;
    }

    uint64_t degree = (uint64_t)graph_degree_popcount(
        adjacency_masks[variable] & active_mask);

    if (degree == 0u) {
      degree = 1u;
    }

    uint64_t variable_cost = (uint64_t)cost[variable];

    // Compares cost / degree < best_cost / best_degree without division or
    // floats.
    if (best_variable == NO_VARIABLE ||
        variable_cost * best_degree < best_cost * degree) {
      best_variable = variable;
      best_cost = variable_cost;
      best_degree = degree;
    }
  }

  return best_variable;
}

/*
 * Returns the lowest color that is not in used_mask and is below color_count.
 * Returns NO_COLOR if every color is used.
 */
uint8_t select_lowest_color(uint32_t used_mask, size_t color_count) {
  uint32_t available_mask = ~used_mask;

  for (uint8_t color = 0; color < (uint8_t)color_count; ++color) {
    if (((available_mask >> color) & 1u) != 0u) {
      return color;
    }
  }

  return NO_COLOR;
}

/*
 * Returns preferred_color if it is valid and unused, otherwise the lowest free
 * color. Returns NO_COLOR if no color is free.
 */
uint8_t select_biased_color(uint32_t used_mask, uint8_t preferred_color,
                            size_t color_count) {
  if (preferred_color < (uint8_t)color_count &&
      ((used_mask >> preferred_color) & 1u) == 0u) {
    return preferred_color;
  }

  return select_lowest_color(used_mask, color_count);
}

/*
 * Colors the variables with Chaitin's simplify and spill order, spilling when
 * no variable is low degree. Returns the color of each variable, the spill mask
 * and the spill count.
 */
struct ColorResult chaitin_color_strict(const uint32_t *adjacency_masks,
                                        const uint32_t *cost,
                                        size_t variable_count,
                                        size_t color_count) {
  struct ColorResult result;

  for (size_t i = 0; i < MAX_VARIABLE_COUNT; ++i) {
    result.color_by_variable[i] = NO_COLOR;
  }

  result.spill_mask = 0;
  result.spill_count = 0;

  uint32_t active_mask = (1u << variable_count) - 1u;
  uint8_t simplify_stack[MAX_VARIABLE_COUNT];
  size_t stack_size = 0;

  while (active_mask != 0u) {
    uint8_t variable = simplify_first_low_degree(
        adjacency_masks, variable_count, active_mask, color_count);

    if (variable != NO_VARIABLE) {
      simplify_stack[stack_size++] = variable;
    } else {
      variable = spill_pick_min_cost_degree(adjacency_masks, cost,
                                            variable_count, active_mask);
      result.spill_mask |= 1u << variable;
      ++result.spill_count;
    }

    active_mask &= ~(1u << variable);
  }

  while (stack_size > 0) {
    uint8_t variable = simplify_stack[--stack_size];
    uint32_t used_colors = 0;

    for (size_t neighbor = 0; neighbor < variable_count; ++neighbor) {
      if (((adjacency_masks[variable] >> neighbor) & 1u) != 0u &&
          result.color_by_variable[neighbor] < (uint8_t)color_count) {
        used_colors |= 1u << result.color_by_variable[neighbor];
      }
    }

    result.color_by_variable[variable] =
        select_lowest_color(used_colors, color_count);
  }

  return result;
}

/*
 * Colors the variables with Briggs optimistic coloring, preferring the color of
 * each move hint. Returns the color of each variable, the spill mask and the
 * spill count.
 */
struct ColorResult briggs_optimistic_color(const uint32_t *adjacency_masks,
                                           const uint32_t *cost,
                                           const uint8_t *move_hint,
                                           size_t variable_count,
                                           size_t color_count) {
  struct ColorResult result;

  for (size_t i = 0; i < MAX_VARIABLE_COUNT; ++i) {
    result.color_by_variable[i] = NO_COLOR;
  }

  result.spill_mask = 0;
  result.spill_count = 0;

  uint32_t active_mask = (1u << variable_count) - 1u;
  uint8_t simplify_stack[MAX_VARIABLE_COUNT];
  size_t stack_size = 0;

  while (active_mask != 0u) {
    uint8_t variable = simplify_min_degree(adjacency_masks, variable_count,
                                           active_mask, color_count);

    if (variable == NO_VARIABLE) {
      variable = spill_pick_min_cost_degree(adjacency_masks, cost,
                                            variable_count, active_mask);
    }

    simplify_stack[stack_size++] = variable;
    active_mask &= ~(1u << variable);
  }

  while (stack_size > 0) {
    uint8_t variable = simplify_stack[--stack_size];
    uint32_t used_colors = 0;

    for (size_t neighbor = 0; neighbor < variable_count; ++neighbor) {
      if (((adjacency_masks[variable] >> neighbor) & 1u) != 0u &&
          result.color_by_variable[neighbor] < (uint8_t)color_count) {
        used_colors |= 1u << result.color_by_variable[neighbor];
      }
    }

    uint8_t preferred_color =
        move_hint[variable] < (uint8_t)variable_count
            ? result.color_by_variable[move_hint[variable]]
            : NO_COLOR;
    uint8_t color =
        select_biased_color(used_colors, preferred_color, color_count);

    result.color_by_variable[variable] = color;

    if (color == NO_COLOR) {
      result.spill_mask |= 1u << variable;
      ++result.spill_count;
    }
  }

  return result;
}

/*
 * Checks whether two variables can be merged without creating too many
 * high-degree neighbors. Returns 1 if the merge is safe, or 0 if they interfere
 * or the merge is unsafe.
 */
uint32_t coalesce_briggs_safe(const uint32_t *adjacency_masks,
                              size_t variable_count, uint8_t first_variable,
                              uint8_t second_variable, size_t color_count) {
  if (((adjacency_masks[first_variable] >> second_variable) & 1u) != 0u) {
    return 0u;
  }

  uint32_t combined_neighbors =
      (adjacency_masks[first_variable] | adjacency_masks[second_variable]) &
      ~(1u << first_variable) & ~(1u << second_variable);
  size_t high_degree_count = 0;

  for (size_t neighbor = 0; neighbor < variable_count; ++neighbor) {
    if (((combined_neighbors >> neighbor) & 1u) != 0u &&
        graph_degree_popcount(adjacency_masks[neighbor]) >= color_count) {
      ++high_degree_count;
    }
  }

  return high_degree_count < color_count ? 1u : 0u;
}

/*
 * Hashes the colors and counts the interfering pairs that share a color.
 * Returns the conflict count shifted into the high bits, XORed with the hash.
 */
uint32_t verify_coloring_checksum(const uint32_t *adjacency_masks,
                                  const uint8_t *colors, size_t variable_count,
                                  size_t color_count) {
  uint32_t conflict_count = 0;
  uint32_t checksum = 0;

  for (size_t variable = 0; variable < variable_count; ++variable) {
    checksum = checksum * CHECKSUM_MULTIPLIER +
               (uint32_t)(colors[variable] & CHECKSUM_COLOR_MASK);

    if (colors[variable] >= (uint8_t)color_count) {
      continue;
    }

    for (size_t other_variable = variable + 1u; other_variable < variable_count;
         ++other_variable) {
      if (((adjacency_masks[variable] >> other_variable) & 1u) != 0u &&
          colors[variable] == colors[other_variable]) {
        ++conflict_count;
      }
    }
  }

  return (conflict_count << CONFLICT_SHIFT) ^ checksum;
}

/*
 * Runs both coloring strategies and every checker on generated input.
 * Returns an exit code derived from the results and the first byte of argv[0].
 */
int main(int argc, char **argv) {
  const size_t variable_count = VARIABLE_COUNT;
  const size_t point_count = POINT_COUNT;
  const size_t color_count = COLOR_COUNT;
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  uint32_t live_sets[POINT_COUNT];
  uint32_t cost[VARIABLE_COUNT];
  uint8_t move_hint[VARIABLE_COUNT];

  for (size_t point = 0; point < point_count; ++point) {
    uint32_t live_mask = 0;

    for (size_t j = 0; j < LIVE_VARIABLES_PER_POINT; ++j) {
      live_mask |=
          1u << ((seed + point * LIVE_POINT_STEP + j * LIVE_VARIABLE_STEP) %
                 variable_count);
    }

    live_sets[point] = live_mask;
  }

  for (size_t variable = 0; variable < variable_count; ++variable) {
    cost[variable] = (uint32_t)(1u + ((seed + variable * COST_VARIABLE_STEP) %
                                      COST_MODULUS));
    move_hint[variable] =
        (uint8_t)((variable + 1u + (seed & 1u)) % variable_count);
  }

  uint32_t adjacency_masks[VARIABLE_COUNT];
  size_t edge_count = live_build_interference(live_sets, point_count,
                                              variable_count, adjacency_masks);
  uint8_t adjacency_matrix[VARIABLE_COUNT * VARIABLE_COUNT];

  for (size_t first_variable = 0; first_variable < variable_count;
       ++first_variable) {
    for (size_t second_variable = 0; second_variable < variable_count;
         ++second_variable) {
      adjacency_matrix[first_variable * variable_count + second_variable] =
          (uint8_t)((adjacency_masks[first_variable] >> second_variable) & 1u);
    }
  }

  struct ColorResult strict_result =
      chaitin_color_strict(adjacency_masks, cost, variable_count, color_count);
  struct ColorResult briggs_result = briggs_optimistic_color(
      adjacency_masks, cost, move_hint, variable_count, color_count);

  uint32_t all_variables_mask = (1u << variable_count) - 1u;
  uint32_t combined_checksum = (uint32_t)edge_count;

  combined_checksum ^=
      (uint32_t)graph_degree_flat_row(adjacency_matrix, seed % variable_count,
                                      variable_count, all_variables_mask);
  combined_checksum += spill_pick_max_degree(adjacency_masks, variable_count,
                                             all_variables_mask);
  combined_checksum ^=
      coalesce_briggs_safe(adjacency_masks, variable_count, 0u,
                           (uint8_t)(1u + (seed & 3u)), color_count);
  combined_checksum +=
      (uint32_t)strict_result.spill_count + (uint32_t)briggs_result.spill_count;
  combined_checksum ^= strict_result.spill_mask ^ briggs_result.spill_mask;
  combined_checksum +=
      verify_coloring_checksum(adjacency_masks, strict_result.color_by_variable,
                               variable_count, color_count);
  combined_checksum ^=
      verify_coloring_checksum(adjacency_masks, briggs_result.color_by_variable,
                               variable_count, color_count);

  return (int)((combined_checksum + (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
