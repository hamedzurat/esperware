// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define STATE_COUNT 4
#define SYMBOL_COUNT 8
#define OBSERVATION_COUNT 16
#define UNROLLED_STATE_COUNT 4
#define INFINITE_COST (INT32_MAX / 2)
#define FIXED_POINT_SHIFT 12
#define MAX_ROW_LOWER_LIMIT 2048u
#define HASH_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  size_t state_count;
  size_t symbol_count;
  const int32_t *initial_cost;
  const int32_t *transition_cost;
  const int32_t *emission_cost;
} HmmLogModel;

typedef struct {
  size_t state_count;
  size_t symbol_count;
  const uint32_t *initial_fixed_point;
  const uint32_t *transition_fixed_point;
  const uint32_t *emission_fixed_point;
} HmmProbModel;

/*
 * Runs Viterbi in log cost space, filling the full cost and backpointer tables.
 * Returns the smallest cost in the last row.
 */
int32_t viterbi_log_full_table(const HmmLogModel *model,
                               const uint8_t *observations,
                               size_t observation_count, int32_t *dynamic_costs,
                               uint8_t *backpointers) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    dynamic_costs[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
    backpointers[state] = 0;
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      int32_t best_cost = INFINITE_COST;
      uint8_t best_previous_state = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        int32_t candidate_cost =
            dynamic_costs[(time_step - 1) * state_count + previous_state] +
            model->transition_cost[previous_state * state_count + state];

        if (candidate_cost < best_cost) {
          best_cost = candidate_cost;
          best_previous_state = (uint8_t)previous_state;
        }
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      dynamic_costs[time_step * state_count + state] =
          best_cost + model->emission_cost[emission_index];
      backpointers[time_step * state_count + state] = best_previous_state;
    }
  }

  int32_t best_final_cost =
      dynamic_costs[(observation_count - 1) * state_count];

  for (size_t state = 1; state < state_count; ++state) {
    if (dynamic_costs[(observation_count - 1) * state_count + state] <
        best_final_cost) {
      best_final_cost =
          dynamic_costs[(observation_count - 1) * state_count + state];
    }
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in log cost space with two rows. Returns the smallest cost in
 * the last row.
 */
int32_t viterbi_log_two_rows(const HmmLogModel *model,
                             const uint8_t *observations,
                             size_t observation_count, int32_t *previous_row,
                             int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      int32_t best_cost = previous_row[0] + model->transition_cost[state];

      for (size_t previous_state = 1; previous_state < state_count;
           ++previous_state) {
        int32_t candidate_cost =
            previous_row[previous_state] +
            model->transition_cost[previous_state * state_count + state];

        if (candidate_cost < best_cost) {
          best_cost = candidate_cost;
        }
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = best_cost + model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < best_final_cost) {
      best_final_cost = previous_row[state];
    }
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in log cost space, filling each state's cost column from the
 * previous row. Returns the smallest cost in the last row.
 */
int32_t viterbi_log_column_major(const HmmLogModel *model,
                                 const uint8_t *observations,
                                 size_t observation_count,
                                 int32_t *previous_row, int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      current_row[state] = INFINITE_COST;
    }

    for (size_t previous_state = 0; previous_state < state_count;
         ++previous_state) {
      int32_t base_cost = previous_row[previous_state];

      for (size_t state = 0; state < state_count; ++state) {
        int32_t candidate_cost =
            base_cost +
            model->transition_cost[previous_state * state_count + state];

        if (candidate_cost < current_row[state]) {
          current_row[state] = candidate_cost;
        }
      }
    }

    for (size_t state = 0; state < state_count; ++state) {
      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] += model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < best_final_cost) {
      best_final_cost = previous_row[state];
    }
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in log cost space, reading each transition column through a
 * pointer. Returns the smallest cost in the last row.
 */
int32_t viterbi_log_pointer_walk(const HmmLogModel *model,
                                 const uint8_t *observations,
                                 size_t observation_count,
                                 int32_t *previous_row, int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      const int32_t *transition_pointer = model->transition_cost + state;
      int32_t best_cost = previous_row[0] + *transition_pointer;

      for (size_t previous_state = 1; previous_state < state_count;
           ++previous_state) {
        transition_pointer += state_count;

        int32_t candidate_cost =
            previous_row[previous_state] + *transition_pointer;

        if (candidate_cost < best_cost) {
          best_cost = candidate_cost;
        }
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = best_cost + model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < best_final_cost) {
      best_final_cost = previous_row[state];
    }
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in log cost space, selecting the minimum without branches.
 * Returns the smallest cost in the last row.
 */
int32_t viterbi_log_branchless(const HmmLogModel *model,
                               const uint8_t *observations,
                               size_t observation_count, int32_t *previous_row,
                               int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      int32_t best_cost = previous_row[0] + model->transition_cost[state];

      for (size_t previous_state = 1; previous_state < state_count;
           ++previous_state) {
        int32_t candidate_cost =
            previous_row[previous_state] +
            model->transition_cost[previous_state * state_count + state];

        best_cost = candidate_cost < best_cost ? candidate_cost : best_cost;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = best_cost + model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    best_final_cost = previous_row[state] < best_final_cost
                          ? previous_row[state]
                          : best_final_cost;
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in log cost space for exactly four states with unrolled
 * minimums. Returns the smallest cost in the last row.
 */
int32_t viterbi_log_unrolled(const HmmLogModel *model,
                             const uint8_t *observations,
                             size_t observation_count, int32_t *previous_row,
                             int32_t *current_row) {
  for (size_t state = 0; state < UNROLLED_STATE_COUNT; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < UNROLLED_STATE_COUNT; ++state) {
      int32_t cost_from_0 =
          previous_row[0] +
          model->transition_cost[0 * UNROLLED_STATE_COUNT + state];
      int32_t cost_from_1 =
          previous_row[1] +
          model->transition_cost[1 * UNROLLED_STATE_COUNT + state];
      int32_t cost_from_2 =
          previous_row[2] +
          model->transition_cost[2 * UNROLLED_STATE_COUNT + state];
      int32_t cost_from_3 =
          previous_row[3] +
          model->transition_cost[3 * UNROLLED_STATE_COUNT + state];
      int32_t left_minimum =
          cost_from_0 < cost_from_1 ? cost_from_0 : cost_from_1;
      int32_t right_minimum =
          cost_from_2 < cost_from_3 ? cost_from_2 : cost_from_3;
      int32_t best_cost =
          left_minimum < right_minimum ? left_minimum : right_minimum;
      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = best_cost + model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t left_minimum =
      previous_row[0] < previous_row[1] ? previous_row[0] : previous_row[1];
  int32_t right_minimum =
      previous_row[2] < previous_row[3] ? previous_row[2] : previous_row[3];

  return left_minimum < right_minimum ? left_minimum : right_minimum;
}

/*
 * Runs Viterbi in log cost space, adding the emission cost inside the minimum
 * loop. Returns the smallest cost in the last row.
 */
int32_t viterbi_log_emission_inside(const HmmLogModel *model,
                                    const uint8_t *observations,
                                    size_t observation_count,
                                    int32_t *previous_row,
                                    int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    uint8_t observation_symbol = observations[time_step];

    for (size_t state = 0; state < state_count; ++state) {
      size_t emission_index = state * model->symbol_count + observation_symbol;
      int32_t emission_cost = model->emission_cost[emission_index];
      int32_t best_cost = INFINITE_COST;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        int32_t candidate_cost =
            previous_row[previous_state] +
            model->transition_cost[previous_state * state_count + state] +
            emission_cost;

        if (candidate_cost < best_cost) {
          best_cost = candidate_cost;
        }
      }

      current_row[state] = best_cost;
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < best_final_cost) {
      best_final_cost = previous_row[state];
    }
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in log cost space, only considering neighbouring previous
 * states. Returns the smallest cost in the last row.
 */
int32_t viterbi_log_banded_transition(const HmmLogModel *model,
                                      const uint8_t *observations,
                                      size_t observation_count,
                                      int32_t *previous_row,
                                      int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      size_t lower_state = state > 0 ? state - 1 : 0;
      size_t upper_state =
          state + 1 < state_count ? state + 1 : state_count - 1;
      int32_t best_cost = INFINITE_COST;

      for (size_t previous_state = lower_state; previous_state <= upper_state;
           ++previous_state) {
        int32_t candidate_cost =
            previous_row[previous_state] +
            model->transition_cost[previous_state * state_count + state];

        if (candidate_cost < best_cost) {
          best_cost = candidate_cost;
        }
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = best_cost + model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < best_final_cost) {
      best_final_cost = previous_row[state];
    }
  }

  return best_final_cost;
}

/*
 * Runs Viterbi in fixed-point max-product form. Returns the largest value in
 * the last row.
 */
uint32_t viterbi_fixed_point_probability(const HmmProbModel *model,
                                         const uint8_t *observations,
                                         size_t observation_count,
                                         uint32_t *previous_row,
                                         uint32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        (uint32_t)(((uint64_t)model->initial_fixed_point[state] *
                    model->emission_fixed_point[emission_index]) >>
                   FIXED_POINT_SHIFT);
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    uint32_t max_row_value = 0;

    for (size_t state = 0; state < state_count; ++state) {
      uint32_t best_contribution = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];
        uint32_t contribution =
            (uint32_t)(((uint64_t)previous_row[previous_state] * transition) >>
                       FIXED_POINT_SHIFT);

        best_contribution =
            contribution > best_contribution ? contribution : best_contribution;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      uint64_t emission = model->emission_fixed_point[emission_index];

      current_row[state] =
          (uint32_t)(((uint64_t)best_contribution * emission) >>
                     FIXED_POINT_SHIFT);
      max_row_value = current_row[state] > max_row_value ? current_row[state]
                                                         : max_row_value;
    }

    while (max_row_value > 0 && max_row_value < MAX_ROW_LOWER_LIMIT) {
      for (size_t state = 0; state < state_count; ++state) {
        current_row[state] <<= 1;
      }

      max_row_value <<= 1;
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t best_final_value = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    best_final_value = previous_row[state] > best_final_value
                           ? previous_row[state]
                           : best_final_value;
  }

  return best_final_value;
}

/*
 * Walks the backpointers from the best last state and returns a hash of the
 * path.
 */
uint32_t viterbi_log_backtrace_hash(const int32_t *last_costs,
                                    const uint8_t *backpointers,
                                    size_t state_count,
                                    size_t observation_count, uint8_t *path) {
  size_t best_state = 0;

  for (size_t state = 1; state < state_count; ++state) {
    if (last_costs[state] < last_costs[best_state]) {
      best_state = state;
    }
  }

  path[observation_count - 1] = (uint8_t)best_state;

  for (size_t time_step = observation_count - 1; time_step > 0; --time_step) {
    path[time_step - 1] =
        backpointers[time_step * state_count + path[time_step]];
  }

  uint32_t path_hash = 0;

  for (size_t time_step = 0; time_step < observation_count; ++time_step) {
    path_hash = path_hash * HASH_MULTIPLIER + (uint32_t)(path[time_step] + 1u);
  }

  return path_hash;
}

/*
 * Runs Viterbi in log cost space and returns the gap between the best and
 * second-best last costs.
 */
int32_t viterbi_log_second_best(const HmmLogModel *model,
                                const uint8_t *observations,
                                size_t observation_count, int32_t *previous_row,
                                int32_t *current_row) {
  viterbi_log_two_rows(model, observations, observation_count, previous_row,
                       current_row);

  int32_t best_cost = INFINITE_COST;
  int32_t second_best_cost = INFINITE_COST;

  for (size_t state = 0; state < model->state_count; ++state) {
    int32_t value = previous_row[state];

    if (value < best_cost) {
      second_best_cost = best_cost;
      best_cost = value;
    } else if (value < second_best_cost) {
      second_best_cost = value;
    }
  }

  return second_best_cost - best_cost;
}

/*
 * Runs Viterbi in log cost space using a transposed transition matrix.
 * Returns the smallest cost in the last row.
 */
int32_t viterbi_log_transposed_transition(const HmmLogModel *model,
                                          const int32_t *transposed_transition,
                                          const uint8_t *observations,
                                          size_t observation_count,
                                          int32_t *previous_row,
                                          int32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_cost[state] + model->emission_cost[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      const int32_t *column = transposed_transition + state * state_count;
      int32_t best_cost = previous_row[0] + column[0];

      for (size_t previous_state = 1; previous_state < state_count;
           ++previous_state) {
        int32_t candidate_cost =
            previous_row[previous_state] + column[previous_state];

        if (candidate_cost < best_cost) {
          best_cost = candidate_cost;
        }
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = best_cost + model->emission_cost[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t best_final_cost = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < best_final_cost) {
      best_final_cost = previous_row[state];
    }
  }

  return best_final_cost;
}

/*
 * Runs every Viterbi variant on the same generated model and returns an exit
 * code from their results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  int32_t initial_cost[STATE_COUNT];
  int32_t transition_cost[STATE_COUNT * STATE_COUNT];
  int32_t transposed_transition_cost[STATE_COUNT * STATE_COUNT];
  int32_t emission_cost[STATE_COUNT * SYMBOL_COUNT];
  uint32_t initial_fixed_point[STATE_COUNT];
  uint32_t transition_fixed_point[STATE_COUNT * STATE_COUNT];
  uint32_t emission_fixed_point[STATE_COUNT * SYMBOL_COUNT];

  for (size_t state = 0; state < STATE_COUNT; ++state) {
    initial_cost[state] = (int32_t)(1u + ((seed + (uint32_t)state * 3u) & 7u));
    initial_fixed_point[state] =
        1024u + ((seed + (uint32_t)state * 127u) & 1023u);

    for (size_t other_state = 0; other_state < STATE_COUNT; ++other_state) {
      int32_t transition =
          (int32_t)(1u +
                    ((seed + (uint32_t)(other_state * 5 + state * 3)) & 15u));

      transition_cost[other_state * STATE_COUNT + state] = transition;
      transposed_transition_cost[state * STATE_COUNT + other_state] =
          transition;
      transition_fixed_point[other_state * STATE_COUNT + state] =
          512u + ((seed + (uint32_t)(other_state * 193 + state * 71)) & 1023u);
    }

    for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
      emission_cost[state * SYMBOL_COUNT + symbol] =
          (int32_t)(1u + ((seed + (uint32_t)(state * 7 + symbol * 5)) & 15u));
      emission_fixed_point[state * SYMBOL_COUNT + symbol] =
          1024u + ((seed + (uint32_t)(state * 97 + symbol * 131)) & 2047u);
    }
  }

  uint8_t observations[OBSERVATION_COUNT];

  for (size_t time_step = 0; time_step < OBSERVATION_COUNT; ++time_step) {
    observations[time_step] = (uint8_t)((seed + (uint32_t)time_step * 3u) & 7u);
  }

  HmmLogModel log_model = {STATE_COUNT, SYMBOL_COUNT, initial_cost,
                           transition_cost, emission_cost};
  HmmProbModel prob_model = {STATE_COUNT, SYMBOL_COUNT, initial_fixed_point,
                             transition_fixed_point, emission_fixed_point};
  uint8_t backpointers[OBSERVATION_COUNT * STATE_COUNT];
  uint8_t path[OBSERVATION_COUNT];
  int32_t dynamic_costs[OBSERVATION_COUNT * STATE_COUNT];
  int32_t first_row[STATE_COUNT];
  int32_t second_row[STATE_COUNT];
  uint32_t first_fixed_row[STATE_COUNT];
  uint32_t second_fixed_row[STATE_COUNT];

  int32_t checksum = viterbi_log_full_table(
      &log_model, observations, OBSERVATION_COUNT, dynamic_costs, backpointers);

  checksum += viterbi_log_two_rows(&log_model, observations, OBSERVATION_COUNT,
                                   first_row, second_row);
  checksum += viterbi_log_column_major(
      &log_model, observations, OBSERVATION_COUNT, first_row, second_row);
  checksum += viterbi_log_pointer_walk(
      &log_model, observations, OBSERVATION_COUNT, first_row, second_row);
  checksum += viterbi_log_branchless(&log_model, observations,
                                     OBSERVATION_COUNT, first_row, second_row);
  checksum += viterbi_log_unrolled(&log_model, observations, OBSERVATION_COUNT,
                                   first_row, second_row);
  checksum += viterbi_log_emission_inside(
      &log_model, observations, OBSERVATION_COUNT, first_row, second_row);
  checksum += viterbi_log_banded_transition(
      &log_model, observations, OBSERVATION_COUNT, first_row, second_row);

  uint32_t probability_result = viterbi_fixed_point_probability(
      &prob_model, observations, OBSERVATION_COUNT, first_fixed_row,
      second_fixed_row);
  uint32_t backtrace_hash = viterbi_log_backtrace_hash(
      dynamic_costs + (OBSERVATION_COUNT - 1) * STATE_COUNT, backpointers,
      STATE_COUNT, OBSERVATION_COUNT, path);

  checksum += viterbi_log_second_best(&log_model, observations,
                                      OBSERVATION_COUNT, first_row, second_row);
  checksum += viterbi_log_transposed_transition(
      &log_model, transposed_transition_cost, observations, OBSERVATION_COUNT,
      first_row, second_row);

  return (int)((((uint32_t)checksum ^ probability_result ^ backtrace_hash) +
                (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
