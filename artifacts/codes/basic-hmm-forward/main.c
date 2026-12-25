// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define STATE_COUNT 4
#define SYMBOL_COUNT 8
#define OBSERVATION_COUNT 12
#define UNROLLED_STATE_COUNT 4
#define LOG_SUM_TABLE_SIZE 8
#define FIXED_POINT_SHIFT 12
#define RESCALE_LOWER_LIMIT 4096u
#define RESCALE_UPPER_LIMIT 16384u
#define EXACT_MODULUS 1000000007ULL
#define LOW_16_BIT_MASK 0xffffu
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  size_t state_count;
  size_t symbol_count;
  const uint32_t *initial_fixed_point;
  const uint32_t *transition_fixed_point;
  const uint32_t *emission_fixed_point;
} FixedPointModel;

typedef struct {
  size_t state_count;
  size_t symbol_count;
  const int32_t *initial_log;
  const int32_t *transition_log;
  const int32_t *emission_log;
} LogModel;

typedef struct {
  uint32_t mantissa;
  int32_t shift_exponent;
} RescaledResult;

/*
 * Runs the forward algorithm in fixed point, filling the full alpha table.
 * Returns the sum of the last row.
 */
uint32_t forward_fixed_full_table(const FixedPointModel *model,
                                  const uint8_t *observations,
                                  size_t observation_count, uint32_t *alpha) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    alpha[state] = (uint32_t)(((uint64_t)model->initial_fixed_point[state] *
                               model->emission_fixed_point[emission_index]) >>
                              FIXED_POINT_SHIFT);
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      uint64_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];

        sum += (uint64_t)alpha[(time_step - 1) * state_count + previous_state] *
               transition;
      }

      uint32_t normalized_sum = (uint32_t)(sum >> FIXED_POINT_SHIFT);
      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      alpha[time_step * state_count + state] =
          (uint32_t)(((uint64_t)normalized_sum *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += alpha[(observation_count - 1) * state_count + state];
  }

  return total;
}

/*
 * Runs the forward algorithm in fixed point with two rows. Returns the sum of
 * the last row.
 */
uint32_t forward_fixed_two_rows(const FixedPointModel *model,
                                const uint8_t *observations,
                                size_t observation_count,
                                uint32_t *previous_row, uint32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        (uint32_t)(((uint64_t)model->initial_fixed_point[state] *
                    model->emission_fixed_point[emission_index]) >>
                   FIXED_POINT_SHIFT);
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      uint64_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];

        sum += (uint64_t)previous_row[previous_state] * transition;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (uint32_t)(((sum >> FIXED_POINT_SHIFT) *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return total;
}

/*
 * Runs the forward algorithm in fixed point, pushing each previous state's mass
 * forward. Returns the sum of the last row.
 */
uint32_t forward_fixed_push_order(const FixedPointModel *model,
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
    for (size_t state = 0; state < state_count; ++state) {
      current_row[state] = 0;
    }

    for (size_t previous_state = 0; previous_state < state_count;
         ++previous_state) {
      uint64_t base = previous_row[previous_state];

      for (size_t state = 0; state < state_count; ++state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];

        current_row[state] +=
            (uint32_t)((base * transition) >> FIXED_POINT_SHIFT);
      }
    }

    for (size_t state = 0; state < state_count; ++state) {
      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (uint32_t)(((uint64_t)current_row[state] *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return total;
}

/*
 * Runs the forward algorithm in fixed point using a transposed transition
 * matrix. Returns the sum of the last row.
 */
uint32_t forward_fixed_transposed_transition(
    const FixedPointModel *model, const uint32_t *transposed_transition,
    const uint8_t *observations, size_t observation_count,
    uint32_t *previous_row, uint32_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        (uint32_t)(((uint64_t)model->initial_fixed_point[state] *
                    model->emission_fixed_point[emission_index]) >>
                   FIXED_POINT_SHIFT);
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      const uint32_t *column = transposed_transition + state * state_count;
      uint64_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        sum += (uint64_t)previous_row[previous_state] * column[previous_state];
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (uint32_t)(((sum >> FIXED_POINT_SHIFT) *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return total;
}

/*
 * Runs the forward algorithm in fixed point, walking the transition matrix with
 * a pointer. Returns the sum of the last row.
 */
uint32_t forward_fixed_pointer_walk(const FixedPointModel *model,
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
    for (size_t state = 0; state < state_count; ++state) {
      const uint32_t *transition_pointer =
          model->transition_fixed_point + state;
      uint64_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        sum += (uint64_t)previous_row[previous_state] * *transition_pointer;
        transition_pointer += state_count;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (uint32_t)(((sum >> FIXED_POINT_SHIFT) *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return total;
}

/*
 * Runs the forward algorithm in fixed point for exactly four states with
 * unrolled sums. Returns the sum of the last row.
 */
uint32_t forward_fixed_unrolled(const FixedPointModel *model,
                                const uint8_t *observations,
                                size_t observation_count,
                                uint32_t *previous_row, uint32_t *current_row) {
  for (size_t state = 0; state < UNROLLED_STATE_COUNT; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        (uint32_t)(((uint64_t)model->initial_fixed_point[state] *
                    model->emission_fixed_point[emission_index]) >>
                   FIXED_POINT_SHIFT);
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    uint8_t observation_symbol = observations[time_step];

    for (size_t state = 0; state < UNROLLED_STATE_COUNT; ++state) {
      uint64_t sum =
          (uint64_t)previous_row[0] *
              model->transition_fixed_point[0 * UNROLLED_STATE_COUNT + state] +
          (uint64_t)previous_row[1] *
              model->transition_fixed_point[1 * UNROLLED_STATE_COUNT + state] +
          (uint64_t)previous_row[2] *
              model->transition_fixed_point[2 * UNROLLED_STATE_COUNT + state] +
          (uint64_t)previous_row[3] *
              model->transition_fixed_point[3 * UNROLLED_STATE_COUNT + state];
      size_t emission_index = state * model->symbol_count + observation_symbol;

      current_row[state] =
          (uint32_t)(((sum >> FIXED_POINT_SHIFT) *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[0] + previous_row[1] + previous_row[2] + previous_row[3];
}

/*
 * Runs the forward algorithm in fixed point, shifting each row back into range.
 * Returns the sum of the last row as the mantissa and the accumulated shift as
 * the exponent.
 */
RescaledResult forward_fixed_rescaled(const FixedPointModel *model,
                                      const uint8_t *observations,
                                      size_t observation_count,
                                      uint32_t *previous_row,
                                      uint32_t *current_row) {
  size_t state_count = model->state_count;
  int32_t shift_exponent = 0;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        (uint32_t)(((uint64_t)model->initial_fixed_point[state] *
                    model->emission_fixed_point[emission_index]) >>
                   FIXED_POINT_SHIFT);
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    uint32_t row_sum = 0;

    for (size_t state = 0; state < state_count; ++state) {
      uint64_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];

        sum += (uint64_t)previous_row[previous_state] * transition;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (uint32_t)(((sum >> FIXED_POINT_SHIFT) *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
      row_sum += current_row[state];
    }

    while (row_sum > 0 && row_sum < RESCALE_LOWER_LIMIT) {
      for (size_t state = 0; state < state_count; ++state) {
        current_row[state] <<= 1;
      }

      row_sum <<= 1;
      --shift_exponent;
    }

    while (row_sum > RESCALE_UPPER_LIMIT) {
      for (size_t state = 0; state < state_count; ++state) {
        current_row[state] >>= 1;
      }

      row_sum >>= 1;
      ++shift_exponent;
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return (RescaledResult){total, shift_exponent};
}

/*
 * Runs the forward algorithm in fixed point, summing only the neighbouring
 * states of each transition. Returns the sum of the last row.
 */
uint32_t forward_fixed_banded_transition(const FixedPointModel *model,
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
    for (size_t state = 0; state < state_count; ++state) {
      size_t lower_state = state > 0 ? state - 1 : 0;
      size_t upper_state =
          state + 1 < state_count ? state + 1 : state_count - 1;
      uint64_t sum = 0;

      for (size_t previous_state = lower_state; previous_state <= upper_state;
           ++previous_state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];

        sum += (uint64_t)previous_row[previous_state] * transition;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (uint32_t)(((sum >> FIXED_POINT_SHIFT) *
                      model->emission_fixed_point[emission_index]) >>
                     FIXED_POINT_SHIFT);
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return total;
}

/*
 * Runs the forward algorithm with exact arithmetic modulo EXACT_MODULUS.
 * Returns the total modulo it.
 */
uint64_t forward_fixed_modular_exact(const FixedPointModel *model,
                                     const uint8_t *observations,
                                     size_t observation_count,
                                     uint64_t *previous_row,
                                     uint64_t *current_row) {
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] = ((uint64_t)model->initial_fixed_point[state] *
                           model->emission_fixed_point[emission_index]) %
                          EXACT_MODULUS;
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      uint64_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        uint64_t transition =
            model->transition_fixed_point[previous_state * state_count + state];
        uint64_t product =
            (previous_row[previous_state] * transition) % EXACT_MODULUS;

        sum = (sum + product) % EXACT_MODULUS;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] =
          (sum * model->emission_fixed_point[emission_index]) % EXACT_MODULUS;
    }

    uint64_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint64_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total = (total + previous_row[state]) % EXACT_MODULUS;
  }

  return total;
}

/*
 * Runs the forward algorithm in log space, approximating each log sum with a
 * small lookup table. Returns the smallest value in the last row.
 */
int32_t forward_log_sum_approximate(const LogModel *model,
                                    const uint8_t *observations,
                                    size_t observation_count,
                                    int32_t *previous_row,
                                    int32_t *current_row) {
  const int32_t log_sum_bonus[LOG_SUM_TABLE_SIZE] = {10, 7, 5, 3, 2, 1, 1, 0};
  size_t state_count = model->state_count;

  for (size_t state = 0; state < state_count; ++state) {
    size_t emission_index = state * model->symbol_count + observations[0];

    previous_row[state] =
        model->initial_log[state] + model->emission_log[emission_index];
  }

  for (size_t time_step = 1; time_step < observation_count; ++time_step) {
    for (size_t state = 0; state < state_count; ++state) {
      int32_t accumulated = previous_row[0] + model->transition_log[state];

      for (size_t previous_state = 1; previous_state < state_count;
           ++previous_state) {
        int32_t transition =
            model->transition_log[previous_state * state_count + state];
        int32_t candidate = previous_row[previous_state] + transition;
        int32_t lower = accumulated < candidate ? accumulated : candidate;
        int32_t higher = accumulated > candidate ? accumulated : candidate;
        int32_t difference = higher - lower;
        int32_t subtraction =
            difference < LOG_SUM_TABLE_SIZE ? log_sum_bonus[difference] : 0;

        accumulated = lower > subtraction ? lower - subtraction : 0;
      }

      size_t emission_index =
          state * model->symbol_count + observations[time_step];

      current_row[state] = accumulated + model->emission_log[emission_index];
    }

    int32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  int32_t answer = previous_row[0];

  for (size_t state = 1; state < state_count; ++state) {
    if (previous_row[state] < answer) {
      answer = previous_row[state];
    }
  }

  return answer;
}

/*
 * Runs the forward algorithm in fixed point, applying the emission before
 * summing each state. Returns the sum of the last row.
 */
uint32_t forward_fixed_early_emission(const FixedPointModel *model,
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
    uint8_t observation_symbol = observations[time_step];

    for (size_t state = 0; state < state_count; ++state) {
      size_t emission_index = state * model->symbol_count + observation_symbol;
      uint64_t emission = model->emission_fixed_point[emission_index];
      uint32_t sum = 0;

      for (size_t previous_state = 0; previous_state < state_count;
           ++previous_state) {
        uint64_t transition_index = previous_state * state_count + state;
        uint64_t transition =
            ((uint64_t)previous_row[previous_state] *
             model->transition_fixed_point[transition_index]) >>
            FIXED_POINT_SHIFT;

        sum += (uint32_t)((transition * emission) >> FIXED_POINT_SHIFT);
      }

      current_row[state] = sum;
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  uint32_t total = 0;

  for (size_t state = 0; state < state_count; ++state) {
    total += previous_row[state];
  }

  return total;
}

/*
 * Returns the peak share of the row total in fixed point, or 0 if the row sums
 * to 0.
 */
uint32_t forward_alpha_row_concentration(const uint32_t *alpha_row,
                                         size_t state_count) {
  uint32_t sum = 0;
  uint32_t peak = 0;

  for (size_t state = 0; state < state_count; ++state) {
    uint32_t value = alpha_row[state];

    sum += value;
    peak = value > peak ? value : peak;
  }

  return sum > 0 ? (uint32_t)(((uint64_t)peak << FIXED_POINT_SHIFT) / sum) : 0u;
}

/*
 * Runs every forward algorithm variant on the same generated model and returns
 * an exit code from their results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t initial_fixed_point[STATE_COUNT];
  uint32_t transition_fixed_point[STATE_COUNT * STATE_COUNT];
  uint32_t transposed_transition[STATE_COUNT * STATE_COUNT];
  uint32_t emission_fixed_point[STATE_COUNT * SYMBOL_COUNT];
  int32_t initial_log[STATE_COUNT];
  int32_t transition_log[STATE_COUNT * STATE_COUNT];
  int32_t emission_log[STATE_COUNT * SYMBOL_COUNT];

  for (size_t state = 0; state < STATE_COUNT; ++state) {
    initial_fixed_point[state] =
        1024u + ((seed + (uint32_t)state * 113u) & 511u);
    initial_log[state] = (int32_t)(12u + ((seed + (uint32_t)state * 3u) & 7u));

    for (size_t other_state = 0; other_state < STATE_COUNT; ++other_state) {
      uint32_t transition_value =
          768u + ((seed + (uint32_t)(other_state * 89 + state * 61)) & 511u);

      transition_fixed_point[other_state * STATE_COUNT + state] =
          transition_value;
      transposed_transition[state * STATE_COUNT + other_state] =
          transition_value;
      transition_log[other_state * STATE_COUNT + state] =
          (int32_t)(10u +
                    ((seed + (uint32_t)(other_state * 5 + state * 3)) & 15u));
    }

    for (size_t symbol = 0; symbol < SYMBOL_COUNT; ++symbol) {
      emission_fixed_point[state * SYMBOL_COUNT + symbol] =
          2048u + ((seed + (uint32_t)(state * 97 + symbol * 131)) & 1023u);
      emission_log[state * SYMBOL_COUNT + symbol] =
          (int32_t)(8u + ((seed + (uint32_t)(state * 7 + symbol * 5)) & 15u));
    }
  }

  uint8_t observations[OBSERVATION_COUNT];

  for (size_t time_step = 0; time_step < OBSERVATION_COUNT; ++time_step) {
    observations[time_step] = (uint8_t)((seed + (uint32_t)time_step * 5u) & 7u);
  }

  FixedPointModel fixed_model = {STATE_COUNT, SYMBOL_COUNT, initial_fixed_point,
                                 transition_fixed_point, emission_fixed_point};
  LogModel log_model = {STATE_COUNT, SYMBOL_COUNT, initial_log, transition_log,
                        emission_log};
  uint32_t alpha[OBSERVATION_COUNT * STATE_COUNT];
  uint32_t first_fixed_row[STATE_COUNT];
  uint32_t second_fixed_row[STATE_COUNT];
  uint64_t first_modular_row[STATE_COUNT];
  uint64_t second_modular_row[STATE_COUNT];
  int32_t first_log_row[STATE_COUNT];
  int32_t second_log_row[STATE_COUNT];

  uint32_t checksum = forward_fixed_full_table(&fixed_model, observations,
                                               OBSERVATION_COUNT, alpha);

  checksum +=
      forward_fixed_two_rows(&fixed_model, observations, OBSERVATION_COUNT,
                             first_fixed_row, second_fixed_row);
  checksum +=
      forward_fixed_push_order(&fixed_model, observations, OBSERVATION_COUNT,
                               first_fixed_row, second_fixed_row);
  checksum += forward_fixed_transposed_transition(
      &fixed_model, transposed_transition, observations, OBSERVATION_COUNT,
      first_fixed_row, second_fixed_row);
  checksum +=
      forward_fixed_pointer_walk(&fixed_model, observations, OBSERVATION_COUNT,
                                 first_fixed_row, second_fixed_row);
  checksum +=
      forward_fixed_unrolled(&fixed_model, observations, OBSERVATION_COUNT,
                             first_fixed_row, second_fixed_row);

  RescaledResult scaled_result =
      forward_fixed_rescaled(&fixed_model, observations, OBSERVATION_COUNT,
                             first_fixed_row, second_fixed_row);

  checksum += scaled_result.mantissa ^ (uint32_t)scaled_result.shift_exponent;
  checksum += forward_fixed_banded_transition(
      &fixed_model, observations, OBSERVATION_COUNT, first_fixed_row,
      second_fixed_row);
  checksum += (uint32_t)(forward_fixed_modular_exact(
                             &fixed_model, observations, OBSERVATION_COUNT,
                             first_modular_row, second_modular_row) &
                         LOW_16_BIT_MASK);
  checksum += (uint32_t)forward_log_sum_approximate(
      &log_model, observations, OBSERVATION_COUNT, first_log_row,
      second_log_row);
  checksum += forward_fixed_early_emission(&fixed_model, observations,
                                           OBSERVATION_COUNT, first_fixed_row,
                                           second_fixed_row);
  checksum += forward_alpha_row_concentration(
      alpha + (OBSERVATION_COUNT - 1) * STATE_COUNT, STATE_COUNT);

  return (int)((checksum + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
