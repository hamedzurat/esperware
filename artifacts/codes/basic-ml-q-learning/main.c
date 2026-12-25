// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define ACTION_COUNT 4
#define ACTION_UP 0
#define ACTION_DOWN 1
#define ACTION_LEFT 2
#define ACTION_RIGHT 3
#define GRID_SIZE 4
#define STATE_COUNT (GRID_SIZE * GRID_SIZE)
#define GOAL_STATE (STATE_COUNT - 1)
#define STATE_INDEX_MASK 0xfu
#define MAX_ACTION_COUNT 8
#define Q_TABLE_ENTRY_COUNT (STATE_COUNT * ACTION_COUNT)
#define EPISODE_COUNT 8
#define MAX_EPISODE_STEPS 16
#define FIXED_POINT_SCALE 256
#define PERCENT_SCALE 100u
#define LEARNING_RATE_Q8 64
#define DISCOUNT_FACTOR_Q8 230
#define GOAL_REWARD_Q8 2560
#define STEP_PENALTY_Q8 (-256)
#define EPSILON_PERCENT 25
#define EXPECTED_EPSILON_Q8 51
#define TRACE_LEARNING_RATE_Q8 32
#define TRACE_DECAY_Q8 180
#define WEIGHT_OFFSET_Q8 64
#define INITIAL_VALUE_BIAS 64
#define INITIAL_VALUE_MASK 0x7fu
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the largest value in the row, using a conditional branch.
 */
int32_t max_action_branch(const int32_t *row, size_t action_count) {
  int32_t best_value = row[0];

  for (size_t i = 1; i < action_count; ++i) {
    if (row[i] > best_value) {
      best_value = row[i];
    }
  }

  return best_value;
}

/*
 * Returns the largest value in the row, using a conditional move.
 */
int32_t max_action_branchless(const int32_t *row, size_t action_count) {
  int32_t best_value = row[0];

  for (size_t i = 1; i < action_count; ++i) {
    best_value = row[i] > best_value ? row[i] : best_value;
  }

  return best_value;
}

/*
 * Returns the index of the first largest value in the row.
 */
size_t argmax_action_branchless(const int32_t *row, size_t action_count) {
  int32_t best_value = row[0];
  size_t best_index = 0;

  for (size_t i = 1; i < action_count; ++i) {
    int is_better = row[i] > best_value;

    best_value = is_better ? row[i] : best_value;
    best_index = is_better ? i : best_index;
  }

  return best_index;
}

/*
 * Picks an action with epsilon-greedy exploration, advancing the seed.
 * Returns the chosen action index.
 */
size_t select_action_epsilon_greedy_deterministic(const int32_t *row,
                                                  size_t action_count,
                                                  uint32_t *seed,
                                                  uint32_t epsilon_percent) {
  *seed = *seed * LCG_MULTIPLIER + LCG_INCREMENT;

  if (((*seed >> 16) % PERCENT_SCALE) < epsilon_percent) {
    return (*seed >> 8) % action_count;
  }

  return argmax_action_branchless(row, action_count);
}

/*
 * Picks an action with probability proportional to the squared Q values,
 * advancing the seed. Returns the chosen action index.
 */
size_t select_action_boltzmann_q8(const int32_t *row, size_t action_count,
                                  uint32_t *seed) {
  int32_t minimum_value = row[0];

  for (size_t i = 1; i < action_count; ++i) {
    minimum_value = row[i] < minimum_value ? row[i] : minimum_value;
  }

  uint64_t total_weight = 0;
  uint64_t weights[MAX_ACTION_COUNT];

  for (size_t i = 0; i < action_count; ++i) {
    // Shift so the smallest value maps to WEIGHT_OFFSET_Q8 before squaring.
    int64_t shifted_value =
        (int64_t)row[i] - (int64_t)minimum_value + WEIGHT_OFFSET_Q8;

    weights[i] = (uint64_t)(shifted_value * shifted_value);
    total_weight += weights[i];
  }

  *seed = *seed * LCG_MULTIPLIER + LCG_INCREMENT;

  uint64_t random_weight =
      (uint64_t)(*seed >> 8) % (total_weight ? total_weight : 1u);
  uint64_t cumulative_weight = 0;

  for (size_t i = 0; i < action_count; ++i) {
    cumulative_weight += weights[i];
    if (random_weight < cumulative_weight) {
      return i;
    }
  }

  return action_count - 1;
}

/*
 * Applies one Q-learning update to a row-major table and returns the new value.
 */
int32_t q_update_qlearning_row(int32_t *q_table, size_t state, size_t action,
                               int32_t reward_q8, size_t next_state,
                               int32_t learning_rate_q8, int32_t discount_q8) {
  size_t table_index = state * ACTION_COUNT + action;
  int32_t best_next_value =
      max_action_branch(q_table + next_state * ACTION_COUNT, ACTION_COUNT);
  int64_t target_value =
      (int64_t)reward_q8 +
      ((int64_t)discount_q8 * best_next_value) / FIXED_POINT_SCALE;
  int64_t temporal_difference = target_value - (int64_t)q_table[table_index];

  q_table[table_index] +=
      (int32_t)(((int64_t)learning_rate_q8 * temporal_difference) /
                FIXED_POINT_SCALE);
  return q_table[table_index];
}

/*
 * Applies one Q-learning update to a column-major table and returns the new
 * value.
 */
int32_t q_update_qlearning_column(int32_t *q_column_table, size_t state,
                                  size_t action, int32_t reward_q8,
                                  size_t next_state, int32_t learning_rate_q8,
                                  int32_t discount_q8) {
  int32_t action_values[ACTION_COUNT];

  for (size_t i = 0; i < ACTION_COUNT; ++i) {
    action_values[i] = q_column_table[i * STATE_COUNT + next_state];
  }

  int32_t best_next_value = max_action_branchless(action_values, ACTION_COUNT);
  size_t table_index = action * STATE_COUNT + state;
  int64_t target_value =
      (int64_t)reward_q8 +
      ((int64_t)discount_q8 * best_next_value) / FIXED_POINT_SCALE;
  int64_t temporal_difference =
      target_value - (int64_t)q_column_table[table_index];

  q_column_table[table_index] +=
      (int32_t)(((int64_t)learning_rate_q8 * temporal_difference) /
                FIXED_POINT_SCALE);
  return q_column_table[table_index];
}

/*
 * Applies one SARSA update using the action actually taken next.
 * Returns the new value.
 */
int32_t q_update_sarsa_step(int32_t *q_table, size_t state, size_t action,
                            int32_t reward_q8, size_t next_state,
                            size_t next_action, int32_t learning_rate_q8,
                            int32_t discount_q8) {
  size_t table_index = state * ACTION_COUNT + action;
  int32_t next_q_value = q_table[next_state * ACTION_COUNT + next_action];
  int64_t target_value =
      (int64_t)reward_q8 +
      ((int64_t)discount_q8 * next_q_value) / FIXED_POINT_SCALE;
  int64_t temporal_difference = target_value - (int64_t)q_table[table_index];

  q_table[table_index] +=
      (int32_t)(((int64_t)learning_rate_q8 * temporal_difference) /
                FIXED_POINT_SCALE);
  return q_table[table_index];
}

/*
 * Applies one Expected SARSA update, averaging the next row under the
 * epsilon-greedy policy. Returns the new value.
 */
int32_t q_update_expected_sarsa(int32_t *q_table, size_t state, size_t action,
                                int32_t reward_q8, size_t next_state,
                                int32_t learning_rate_q8, int32_t discount_q8,
                                int32_t epsilon_q8) {
  const int32_t *next_row = q_table + next_state * ACTION_COUNT;
  size_t greedy_action = argmax_action_branchless(next_row, ACTION_COUNT);
  int64_t expected_value = 0;

  for (size_t i = 0; i < ACTION_COUNT; ++i) {
    int64_t greedy_bonus =
        i == greedy_action ? FIXED_POINT_SCALE - epsilon_q8 : 0;
    int64_t action_probability = epsilon_q8 / ACTION_COUNT + greedy_bonus;

    expected_value += action_probability * (int64_t)next_row[i];
  }

  expected_value /= FIXED_POINT_SCALE;

  size_t table_index = state * ACTION_COUNT + action;
  int64_t target_value =
      (int64_t)reward_q8 +
      ((int64_t)discount_q8 * expected_value) / FIXED_POINT_SCALE;
  int64_t temporal_difference = target_value - (int64_t)q_table[table_index];

  q_table[table_index] +=
      (int32_t)(((int64_t)learning_rate_q8 * temporal_difference) /
                FIXED_POINT_SCALE);
  return q_table[table_index];
}

/*
 * Applies one Double Q-learning update: q_table_a picks the next action,
 * q_table_b evaluates it. Returns the new value in q_table_a.
 */
int32_t q_update_double_q(int32_t *q_table_a, int32_t *q_table_b, size_t state,
                          size_t action, int32_t reward_q8, size_t next_state,
                          int32_t learning_rate_q8, int32_t discount_q8) {
  size_t table_index = state * ACTION_COUNT + action;
  size_t best_action = argmax_action_branchless(
      q_table_a + next_state * ACTION_COUNT, ACTION_COUNT);
  int32_t evaluated_value = q_table_b[next_state * ACTION_COUNT + best_action];
  int64_t target_value =
      (int64_t)reward_q8 +
      ((int64_t)discount_q8 * evaluated_value) / FIXED_POINT_SCALE;
  int64_t temporal_difference = target_value - (int64_t)q_table_a[table_index];

  q_table_a[table_index] +=
      (int32_t)(((int64_t)learning_rate_q8 * temporal_difference) /
                FIXED_POINT_SCALE);
  return q_table_a[table_index];
}

/*
 * Spreads a scaled TD error over every entry by its eligibility trace, then
 * decays the traces. Returns the sum of the updated table entries.
 */
int64_t q_update_eligibility_trace(int32_t *q_table, int32_t *eligibility_trace,
                                   size_t entry_count, size_t active_index,
                                   int32_t delta_q8, int32_t learning_rate_q8,
                                   int32_t decay_q8) {
  eligibility_trace[active_index] += FIXED_POINT_SCALE;

  int64_t q_table_sum = 0;

  for (size_t i = 0; i < entry_count; ++i) {
    q_table[i] += (int32_t)(((int64_t)learning_rate_q8 * delta_q8 *
                             eligibility_trace[i]) /
                            (FIXED_POINT_SCALE * FIXED_POINT_SCALE));
    eligibility_trace[i] =
        (int32_t)(((int64_t)eligibility_trace[i] * decay_q8) /
                  FIXED_POINT_SCALE);
    q_table_sum += q_table[i];
  }

  return q_table_sum;
}

/*
 * Runs one epsilon-greedy Q-learning episode on the grid, stopping at the goal
 * state. Returns the sum of the new Q values produced by each step.
 */
int32_t run_qlearning_episode(int32_t *q_table, size_t start_state,
                              uint32_t *seed) {
  size_t state = start_state & STATE_INDEX_MASK;
  int32_t total_update = 0;

  for (size_t step = 0; step < MAX_EPISODE_STEPS; ++step) {
    size_t action = select_action_epsilon_greedy_deterministic(
        q_table + state * ACTION_COUNT, ACTION_COUNT, seed, EPSILON_PERCENT);
    size_t row = state / GRID_SIZE;
    size_t column = state % GRID_SIZE;

    if (action == ACTION_UP && row > 0) {
      --row;
    } else if (action == ACTION_DOWN && row < GRID_SIZE - 1) {
      ++row;
    } else if (action == ACTION_LEFT && column > 0) {
      --column;
    } else if (action == ACTION_RIGHT && column < GRID_SIZE - 1) {
      ++column;
    }

    size_t next_state = row * GRID_SIZE + column;
    int32_t reward_q8 =
        next_state == GOAL_STATE ? GOAL_REWARD_Q8 : STEP_PENALTY_Q8;

    total_update +=
        q_update_qlearning_row(q_table, state, action, reward_q8, next_state,
                               LEARNING_RATE_Q8, DISCOUNT_FACTOR_Q8);
    state = next_state;

    if (state == GOAL_STATE) {
      break;
    }
  }

  return total_update;
}

int main(int argc, char **argv) {
  int32_t q_row_table[Q_TABLE_ENTRY_COUNT];
  int32_t q_column_table[Q_TABLE_ENTRY_COUNT];
  int32_t q_sarsa_table[Q_TABLE_ENTRY_COUNT];
  int32_t q_expected_table[Q_TABLE_ENTRY_COUNT];
  int32_t q_table_a[Q_TABLE_ENTRY_COUNT];
  int32_t q_table_b[Q_TABLE_ENTRY_COUNT];
  int32_t eligibility_trace[Q_TABLE_ENTRY_COUNT] = {0};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < Q_TABLE_ENTRY_COUNT; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

    int32_t initial_value =
        (int32_t)((seed >> 16) & INITIAL_VALUE_MASK) - INITIAL_VALUE_BIAS;

    q_row_table[i] = initial_value;
    q_column_table[i] = initial_value;
    q_sarsa_table[i] = initial_value;
    q_expected_table[i] = initial_value;
    q_table_a[i] = initial_value;
    q_table_b[i] = initial_value;
  }

  uint64_t digest = 0;

  for (size_t episode_index = 0; episode_index < EPISODE_COUNT;
       ++episode_index) {
    digest = digest * DIGEST_MULTIPLIER +
             (uint64_t)run_qlearning_episode(q_row_table, episode_index, &seed);

    size_t state = (seed + episode_index) & STATE_INDEX_MASK;
    size_t action = select_action_boltzmann_q8(
        q_sarsa_table + state * ACTION_COUNT, ACTION_COUNT, &seed);
    size_t next_state = (state + 1u) & STATE_INDEX_MASK;
    int32_t reward_q8 =
        next_state == GOAL_STATE ? GOAL_REWARD_Q8 : STEP_PENALTY_Q8;
    size_t next_action = argmax_action_branchless(
        q_sarsa_table + next_state * ACTION_COUNT, ACTION_COUNT);

    digest = digest * DIGEST_MULTIPLIER +
             (uint32_t)q_update_qlearning_column(
                 q_column_table, state, action, reward_q8, next_state,
                 LEARNING_RATE_Q8, DISCOUNT_FACTOR_Q8);
    digest = digest * DIGEST_MULTIPLIER +
             (uint32_t)q_update_sarsa_step(
                 q_sarsa_table, state, action, reward_q8, next_state,
                 next_action, LEARNING_RATE_Q8, DISCOUNT_FACTOR_Q8);
    digest = digest * DIGEST_MULTIPLIER +
             (uint32_t)q_update_expected_sarsa(
                 q_expected_table, state, action, reward_q8, next_state,
                 LEARNING_RATE_Q8, DISCOUNT_FACTOR_Q8, EXPECTED_EPSILON_Q8);
    digest = digest * DIGEST_MULTIPLIER +
             (uint32_t)q_update_double_q(q_table_a, q_table_b, state, action,
                                         reward_q8, next_state,
                                         LEARNING_RATE_Q8, DISCOUNT_FACTOR_Q8);
    digest = digest * DIGEST_MULTIPLIER +
             (uint64_t)q_update_eligibility_trace(
                 q_row_table, eligibility_trace, Q_TABLE_ENTRY_COUNT,
                 state * ACTION_COUNT + action, reward_q8 / 4,
                 TRACE_LEARNING_RATE_Q8, TRACE_DECAY_Q8);
  }

  for (size_t i = 0; i < Q_TABLE_ENTRY_COUNT; ++i) {
    digest = digest * DIGEST_MULTIPLIER + (uint32_t)q_row_table[i] +
             (uint32_t)q_column_table[i] + (uint32_t)q_expected_table[i] +
             (uint32_t)q_table_a[i];
  }

  return (int)(digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
