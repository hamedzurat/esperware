// @esw loop signed array struct bits
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_CLAUSE_COUNT 24
#define MAX_LITERAL_COUNT 48
#define MAX_VARIABLE_COUNT 16
#define MAX_STACK_DEPTH 16
#define LITERALS_PER_CLAUSE 3u
#define VARIABLE_COUNT 8u
#define CLAUSE_COUNT 14u
#define SEED_ARGC_MULTIPLIER 19u
#define TEST_TRUE_MASK 0x11u
#define TEST_FALSE_MASK 0x04u
#define EXIT_CODE_MASK 0x7fu

struct conjunctive_normal_form_formula {
  uint32_t variable_count;
  uint32_t clause_count;
  uint32_t positive_literal_masks[MAX_CLAUSE_COUNT];
  uint32_t negative_literal_masks[MAX_CLAUSE_COUNT];
};

/*
 * Evaluates one clause given as an array of literals against the assignments.
 * Returns 1 if satisfied, -1 if every literal is false, or 0 if the clause is
 * still open.
 */
int32_t evaluate_clause_literals(const int8_t *literals, size_t literal_count,
                                 const int8_t *assignments) {
  uint32_t has_unassigned_literal = 0u;

  for (size_t i = 0; i < literal_count; ++i) {
    int32_t literal = (int32_t)literals[i];
    size_t variable_index = (size_t)(literal > 0 ? literal - 1 : -literal - 1);
    int32_t assigned_value = (int32_t)assignments[variable_index];

    if (assigned_value == 0) {
      has_unassigned_literal = 1u;
    } else if ((literal > 0 && assigned_value > 0) ||
               (literal < 0 && assigned_value < 0)) {
      return 1;
    }
  }

  return has_unassigned_literal != 0u ? 0 : -1;
}

/*
 * Evaluates one clause given as literal bitmasks against the true and false
 * masks. Returns 1 if satisfied, -1 if every literal is false, or 0 if the
 * clause is still open.
 */
int32_t evaluate_clause_bitmask(uint32_t positive_literal_mask,
                                uint32_t negative_literal_mask,
                                uint32_t true_mask, uint32_t false_mask) {
  uint32_t satisfied_mask = (positive_literal_mask & true_mask) |
                            (negative_literal_mask & false_mask);

  if (satisfied_mask != 0u) {
    return 1;
  }

  uint32_t unassigned_mask = (positive_literal_mask & ~false_mask) |
                             (negative_literal_mask & ~true_mask);

  return unassigned_mask == 0u ? -1 : 0;
}

/*
 * Finds the first unsatisfied clause with exactly one unassigned literal,
 * scanning the literal array. Returns that literal (signed by polarity), or 0
 * if there is no such clause.
 */
int32_t find_unit_clause_scan(const int8_t *literals,
                              const uint16_t *clause_offsets,
                              size_t clause_count, const int8_t *assignments) {
  for (size_t clause_index = 0; clause_index < clause_count; ++clause_index) {
    uint32_t is_satisfied = 0u;
    uint32_t unassigned_count = 0u;
    int32_t unit_literal = 0;

    for (uint16_t i = clause_offsets[clause_index];
         i < clause_offsets[clause_index + 1]; ++i) {
      int32_t literal = (int32_t)literals[i];
      size_t variable_index =
          (size_t)(literal > 0 ? literal - 1 : -literal - 1);
      int32_t assigned_value = (int32_t)assignments[variable_index];

      if (assigned_value == 0) {
        ++unassigned_count;
        unit_literal = literal;
      } else if ((literal > 0 && assigned_value > 0) ||
                 (literal < 0 && assigned_value < 0)) {
        is_satisfied = 1u;
        break;
      }
    }

    if (is_satisfied == 0u && unassigned_count == 1u) {
      return unit_literal;
    }
  }

  return 0;
}

/*
 * Finds the first unsatisfied clause with exactly one unassigned literal, using
 * bitmasks. Returns that literal (signed by polarity), or 0 if there is no such
 * clause.
 */
int32_t
find_unit_clause_bitmask(const struct conjunctive_normal_form_formula *formula,
                         uint32_t true_mask, uint32_t false_mask) {
  for (uint32_t clause_index = 0; clause_index < formula->clause_count;
       ++clause_index) {
    uint32_t positive_mask = formula->positive_literal_masks[clause_index];
    uint32_t negative_mask = formula->negative_literal_masks[clause_index];
    uint32_t satisfied_mask =
        (positive_mask & true_mask) | (negative_mask & false_mask);

    if (satisfied_mask != 0u) {
      continue;
    }

    uint32_t unassigned_positive_mask = positive_mask & ~false_mask;
    uint32_t unassigned_negative_mask = negative_mask & ~true_mask;
    uint32_t unassigned_mask =
        unassigned_positive_mask | unassigned_negative_mask;

    if (unassigned_mask != 0u &&
        (unassigned_mask & (unassigned_mask - 1u)) == 0u) {
      uint32_t variable_index = 0u;

      while ((unassigned_mask & (1u << variable_index)) == 0u) {
        ++variable_index;
      }

      return unassigned_positive_mask != 0u ? (int32_t)(variable_index + 1u)
                                            : -(int32_t)(variable_index + 1u);
    }
  }

  return 0;
}

/*
 * Repeatedly assigns unit clauses in the true and false masks until nothing
 * changes. Returns 0 if a clause becomes empty (conflict), otherwise 1.
 */
uint32_t propagate_unit_clauses_bitmask(
    const struct conjunctive_normal_form_formula *formula, uint32_t *true_mask,
    uint32_t *false_mask) {
  uint32_t has_changed = 1u;

  while (has_changed != 0u) {
    has_changed = 0u;

    for (uint32_t clause_index = 0; clause_index < formula->clause_count;
         ++clause_index) {
      uint32_t positive_mask = formula->positive_literal_masks[clause_index];
      uint32_t negative_mask = formula->negative_literal_masks[clause_index];

      if (((positive_mask & *true_mask) | (negative_mask & *false_mask)) !=
          0u) {
        continue;
      }

      uint32_t unassigned_positive_mask = positive_mask & ~(*false_mask);
      uint32_t unassigned_negative_mask = negative_mask & ~(*true_mask);
      uint32_t unassigned_mask =
          unassigned_positive_mask | unassigned_negative_mask;

      if (unassigned_mask == 0u) {
        return 0u;
      }

      if ((unassigned_mask & (unassigned_mask - 1u)) == 0u) {
        if (unassigned_positive_mask != 0u) {
          *true_mask |= unassigned_positive_mask;
        } else {
          *false_mask |= unassigned_negative_mask;
        }

        has_changed = 1u;
      }
    }
  }

  return 1u;
}

/*
 * Finds a variable that appears with only one polarity in the open clauses.
 * Returns it as a signed literal, or 0 if there is none.
 */
int32_t
find_pure_literal_scan(const struct conjunctive_normal_form_formula *formula,
                       uint32_t true_mask, uint32_t false_mask) {
  uint32_t seen_positive_mask = 0u;
  uint32_t seen_negative_mask = 0u;

  for (uint32_t clause_index = 0; clause_index < formula->clause_count;
       ++clause_index) {
    uint32_t positive_mask = formula->positive_literal_masks[clause_index];
    uint32_t negative_mask = formula->negative_literal_masks[clause_index];

    if (((positive_mask & true_mask) | (negative_mask & false_mask)) != 0u) {
      continue;
    }

    seen_positive_mask |= positive_mask & ~false_mask;
    seen_negative_mask |= negative_mask & ~true_mask;
  }

  uint32_t pure_positive_mask = seen_positive_mask & ~seen_negative_mask;
  uint32_t pure_negative_mask = seen_negative_mask & ~seen_positive_mask;
  uint32_t assigned_mask = true_mask | false_mask;

  pure_positive_mask &= ~assigned_mask;
  pure_negative_mask &= ~assigned_mask;

  for (uint32_t variable_index = 0; variable_index < formula->variable_count;
       ++variable_index) {
    if ((pure_positive_mask & (1u << variable_index)) != 0u) {
      return (int32_t)(variable_index + 1u);
    }

    if ((pure_negative_mask & (1u << variable_index)) != 0u) {
      return -(int32_t)(variable_index + 1u);
    }
  }

  return 0;
}

/*
 * Picks the lowest-numbered variable that is not yet assigned.
 * Returns that index, or variable_count if every variable is assigned.
 */
uint32_t choose_first_unassigned_variable(uint32_t variable_count,
                                          uint32_t assigned_mask) {
  for (uint32_t variable_index = 0; variable_index < variable_count;
       ++variable_index) {
    if ((assigned_mask & (1u << variable_index)) == 0u) {
      return variable_index;
    }
  }

  return variable_count;
}

/*
 * Picks the variable that occurs most often in the shortest open clauses (MOMS
 * heuristic). Returns the variable index, falling back to the first unassigned
 * variable on ties.
 */
uint32_t choose_variable_moms_bitmask(
    const struct conjunctive_normal_form_formula *formula, uint32_t true_mask,
    uint32_t false_mask) {
  uint32_t min_unassigned_count = formula->variable_count + 1u;
  uint32_t occurrence_counts[MAX_VARIABLE_COUNT];

  for (uint32_t variable_index = 0; variable_index < formula->variable_count;
       ++variable_index) {
    occurrence_counts[variable_index] = 0u;
  }

  for (uint32_t clause_index = 0; clause_index < formula->clause_count;
       ++clause_index) {
    uint32_t positive_mask = formula->positive_literal_masks[clause_index];
    uint32_t negative_mask = formula->negative_literal_masks[clause_index];

    if (((positive_mask & true_mask) | (negative_mask & false_mask)) != 0u) {
      continue;
    }

    uint32_t unassigned_mask =
        (positive_mask & ~false_mask) | (negative_mask & ~true_mask);
    uint32_t remaining_mask = unassigned_mask;
    uint32_t unassigned_count = 0u;

    while (remaining_mask != 0u) {
      remaining_mask &= remaining_mask - 1u;
      ++unassigned_count;
    }

    if (unassigned_count < min_unassigned_count) {
      min_unassigned_count = unassigned_count;

      for (uint32_t variable_index = 0;
           variable_index < formula->variable_count; ++variable_index) {
        occurrence_counts[variable_index] = 0u;
      }
    }

    if (unassigned_count == min_unassigned_count) {
      for (uint32_t variable_index = 0;
           variable_index < formula->variable_count; ++variable_index) {
        if ((unassigned_mask & (1u << variable_index)) != 0u) {
          occurrence_counts[variable_index]++;
        }
      }
    }
  }

  uint32_t best_variable_index = choose_first_unassigned_variable(
      formula->variable_count, true_mask | false_mask);
  uint32_t best_occurrence_count = 0u;

  for (uint32_t variable_index = 0; variable_index < formula->variable_count;
       ++variable_index) {
    if (occurrence_counts[variable_index] > best_occurrence_count) {
      best_occurrence_count = occurrence_counts[variable_index];
      best_variable_index = variable_index;
    }
  }

  return best_variable_index;
}

/*
 * Solves the formula by recursive branching, checking clauses only when all
 * variables are assigned. Returns 1 and stores the true mask in model_out if
 * satisfiable, otherwise 0.
 */
uint32_t dpll_solve_naive_recursive(
    const struct conjunctive_normal_form_formula *formula, uint32_t true_mask,
    uint32_t false_mask, uint32_t *model_out) {
  uint32_t is_all_satisfied = 1u;

  for (uint32_t clause_index = 0; clause_index < formula->clause_count;
       ++clause_index) {
    int32_t clause_status = evaluate_clause_bitmask(
        formula->positive_literal_masks[clause_index],
        formula->negative_literal_masks[clause_index], true_mask, false_mask);

    if (clause_status < 0) {
      return 0u;
    }

    if (clause_status == 0) {
      is_all_satisfied = 0u;
    }
  }

  if (is_all_satisfied != 0u) {
    *model_out = true_mask;
    return 1u;
  }

  uint32_t variable_index = choose_first_unassigned_variable(
      formula->variable_count, true_mask | false_mask);

  if (variable_index >= formula->variable_count) {
    return 0u;
  }

  uint32_t variable_bit = 1u << variable_index;

  if (dpll_solve_naive_recursive(formula, true_mask | variable_bit, false_mask,
                                 model_out) != 0u) {
    return 1u;
  }

  return dpll_solve_naive_recursive(formula, true_mask,
                                    false_mask | variable_bit, model_out);
}

/*
 * Solves the formula by recursive branching, propagating unit clauses before
 * each branch. Returns 1 and stores the true mask in model_out if satisfiable,
 * otherwise 0.
 */
uint32_t
dpll_solve_unit_recursive(const struct conjunctive_normal_form_formula *formula,
                          uint32_t true_mask, uint32_t false_mask,
                          uint32_t *model_out) {
  if (propagate_unit_clauses_bitmask(formula, &true_mask, &false_mask) == 0u) {
    return 0u;
  }

  uint32_t is_all_satisfied = 1u;

  for (uint32_t clause_index = 0; clause_index < formula->clause_count;
       ++clause_index) {
    if (((formula->positive_literal_masks[clause_index] & true_mask) |
         (formula->negative_literal_masks[clause_index] & false_mask)) == 0u) {
      is_all_satisfied = 0u;
      break;
    }
  }

  if (is_all_satisfied != 0u) {
    *model_out = true_mask;
    return 1u;
  }

  uint32_t variable_index = choose_first_unassigned_variable(
      formula->variable_count, true_mask | false_mask);

  if (variable_index >= formula->variable_count) {
    return 0u;
  }

  uint32_t variable_bit = 1u << variable_index;

  if (dpll_solve_unit_recursive(formula, true_mask | variable_bit, false_mask,
                                model_out) != 0u) {
    return 1u;
  }

  return dpll_solve_unit_recursive(formula, true_mask,
                                   false_mask | variable_bit, model_out);
}

/*
 * Solves the formula by recursive branching, with unit propagation, pure
 * literal elimination and MOMS. Returns 1 and stores the true mask in model_out
 * if satisfiable, otherwise 0.
 */
uint32_t
dpll_solve_full_recursive(const struct conjunctive_normal_form_formula *formula,
                          uint32_t true_mask, uint32_t false_mask,
                          uint32_t *model_out) {
  if (propagate_unit_clauses_bitmask(formula, &true_mask, &false_mask) == 0u) {
    return 0u;
  }

  int32_t pure_literal = find_pure_literal_scan(formula, true_mask, false_mask);

  while (pure_literal != 0) {
    uint32_t variable_index =
        (uint32_t)(pure_literal > 0 ? pure_literal - 1 : -pure_literal - 1);

    if (pure_literal > 0) {
      true_mask |= 1u << variable_index;
    } else {
      false_mask |= 1u << variable_index;
    }

    pure_literal = find_pure_literal_scan(formula, true_mask, false_mask);
  }

  uint32_t is_all_satisfied = 1u;

  for (uint32_t clause_index = 0; clause_index < formula->clause_count;
       ++clause_index) {
    if (((formula->positive_literal_masks[clause_index] & true_mask) |
         (formula->negative_literal_masks[clause_index] & false_mask)) == 0u) {
      is_all_satisfied = 0u;
      break;
    }
  }

  if (is_all_satisfied != 0u) {
    *model_out = true_mask;
    return 1u;
  }

  uint32_t variable_index =
      choose_variable_moms_bitmask(formula, true_mask, false_mask);

  if (variable_index >= formula->variable_count) {
    return 0u;
  }

  uint32_t variable_bit = 1u << variable_index;

  if (dpll_solve_full_recursive(formula, true_mask | variable_bit, false_mask,
                                model_out) != 0u) {
    return 1u;
  }

  return dpll_solve_full_recursive(formula, true_mask,
                                   false_mask | variable_bit, model_out);
}

/*
 * Solves the formula with an explicit stack instead of recursion, with unit
 * propagation and MOMS. Returns 1 and stores the true mask in model_out if
 * satisfiable, otherwise 0.
 */
uint32_t dpll_solve_iterative_trail(
    const struct conjunctive_normal_form_formula *formula,
    uint32_t *model_out) {
  uint32_t stack_true_masks[MAX_STACK_DEPTH];
  uint32_t stack_false_masks[MAX_STACK_DEPTH];
  uint32_t stack_variable_indices[MAX_STACK_DEPTH];
  uint32_t stack_branch_states[MAX_STACK_DEPTH];
  size_t stack_top_index = 0;

  stack_true_masks[0] = 0u;
  stack_false_masks[0] = 0u;
  stack_branch_states[0] = 0u;
  stack_variable_indices[0] = formula->variable_count;

  while (true) {
    uint32_t current_true_mask = stack_true_masks[stack_top_index];
    uint32_t current_false_mask = stack_false_masks[stack_top_index];

    switch (stack_branch_states[stack_top_index]) {
    case 0u: {
      if (propagate_unit_clauses_bitmask(formula, &current_true_mask,
                                         &current_false_mask) == 0u) {
        if (stack_top_index == 0u) {
          return 0u;
        }

        --stack_top_index;
        continue;
      }

      uint32_t variable_index = choose_variable_moms_bitmask(
          formula, current_true_mask, current_false_mask);

      if (variable_index >= formula->variable_count) {
        *model_out = current_true_mask;
        return 1u;
      }

      stack_true_masks[stack_top_index] = current_true_mask;
      stack_false_masks[stack_top_index] = current_false_mask;
      stack_variable_indices[stack_top_index] = variable_index;
      stack_branch_states[stack_top_index] = 1u;

      if (stack_top_index + 1u < MAX_STACK_DEPTH) {
        ++stack_top_index;
        stack_true_masks[stack_top_index] =
            current_true_mask | (1u << variable_index);
        stack_false_masks[stack_top_index] = current_false_mask;
        stack_branch_states[stack_top_index] = 0u;
      }

      break;
    }

    case 1u: {
      uint32_t variable_index = stack_variable_indices[stack_top_index];

      stack_branch_states[stack_top_index] = 2u;

      if (stack_top_index + 1u < MAX_STACK_DEPTH) {
        ++stack_top_index;
        stack_true_masks[stack_top_index] = current_true_mask;
        stack_false_masks[stack_top_index] =
            current_false_mask | (1u << variable_index);
        stack_branch_states[stack_top_index] = 0u;
      }

      break;
    }

    default: {
      if (stack_top_index == 0u) {
        return 0u;
      }

      --stack_top_index;
      break;
    }
    }
  }
}

int main(int argc, char **argv) {
  struct conjunctive_normal_form_formula formula;

  formula.variable_count = VARIABLE_COUNT;
  formula.clause_count = CLAUSE_COUNT;

  uint32_t seed = (uint32_t)argc * SEED_ARGC_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];
  int8_t literals[MAX_LITERAL_COUNT];
  uint16_t clause_offsets[CLAUSE_COUNT + 1u];
  size_t literal_count = 0;

  for (uint32_t clause_index = 0; clause_index < formula.clause_count;
       ++clause_index) {
    clause_offsets[clause_index] = (uint16_t)literal_count;
    formula.positive_literal_masks[clause_index] = 0u;
    formula.negative_literal_masks[clause_index] = 0u;

    for (uint32_t k = 0; k < LITERALS_PER_CLAUSE; ++k) {
      uint32_t variable_index =
          (clause_index * LITERALS_PER_CLAUSE + k + seed) %
          formula.variable_count;
      uint32_t is_negative = ((clause_index + k * 2u + (seed >> k)) & 1u);
      uint32_t used_mask = formula.positive_literal_masks[clause_index] |
                           formula.negative_literal_masks[clause_index];

      if ((used_mask & (1u << variable_index)) != 0u) {
        continue;
      }

      if (is_negative != 0u) {
        formula.negative_literal_masks[clause_index] |= 1u << variable_index;
        literals[literal_count++] = (int8_t)(-(int32_t)(variable_index + 1u));
      } else {
        formula.positive_literal_masks[clause_index] |= 1u << variable_index;
        literals[literal_count++] = (int8_t)(variable_index + 1u);
      }
    }
  }

  clause_offsets[formula.clause_count] = (uint16_t)literal_count;

  int8_t assignments[VARIABLE_COUNT] = {1, 0, -1, 0, 1, 0, 0, 0};
  uint32_t test_true_mask = TEST_TRUE_MASK;
  uint32_t test_false_mask = TEST_FALSE_MASK;
  int32_t scan_clause_result = evaluate_clause_literals(
      literals, (size_t)clause_offsets[1], assignments);
  int32_t bitmask_clause_result = evaluate_clause_bitmask(
      formula.positive_literal_masks[0], formula.negative_literal_masks[0],
      test_true_mask, test_false_mask);
  int32_t scan_unit_literal = find_unit_clause_scan(
      literals, clause_offsets, formula.clause_count, assignments);
  int32_t bitmask_unit_literal =
      find_unit_clause_bitmask(&formula, test_true_mask, test_false_mask);
  int32_t scan_pure_literal = find_pure_literal_scan(&formula, 0u, 0u);
  uint32_t sequential_variable = choose_first_unassigned_variable(
      formula.variable_count, test_true_mask | test_false_mask);
  uint32_t moms_variable = choose_variable_moms_bitmask(&formula, 0u, 0u);
  uint32_t naive_model = 0u;
  uint32_t unit_model = 0u;
  uint32_t full_model = 0u;
  uint32_t trail_model = 0u;
  uint32_t naive_result =
      dpll_solve_naive_recursive(&formula, 0u, 0u, &naive_model);
  uint32_t unit_result =
      dpll_solve_unit_recursive(&formula, 0u, 0u, &unit_model);
  uint32_t full_result =
      dpll_solve_full_recursive(&formula, 0u, 0u, &full_model);
  uint32_t trail_result = dpll_solve_iterative_trail(&formula, &trail_model);
  uint32_t propagated_true_mask = test_true_mask;
  uint32_t propagated_false_mask = test_false_mask;
  uint32_t propagate_result = propagate_unit_clauses_bitmask(
      &formula, &propagated_true_mask, &propagated_false_mask);
  uint32_t result_accumulator =
      (uint32_t)(scan_clause_result + bitmask_clause_result +
                 scan_unit_literal + bitmask_unit_literal + scan_pure_literal) +
      sequential_variable + moms_variable + propagate_result +
      propagated_true_mask + propagated_false_mask;

  result_accumulator ^= naive_result + unit_result + full_result +
                        trail_result + naive_model + unit_model + full_model +
                        trail_model;

  return (int)(result_accumulator & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
