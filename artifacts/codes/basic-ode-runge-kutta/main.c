// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define RUNGE_KUTTA_SCALE 1024
#define TRACE_STEP_COUNT 16u
#define OSCILLATOR_STEP_COUNT 24u
#define INTEGRATION_STEP_COUNT 16u

/*
 * Returns the decay right-hand side -decay_rate * state_value + bias in fixed
 * point.
 */
int64_t runge_kutta_rhs_decay(int64_t state_value, int64_t decay_rate,
                              int64_t bias) {
  return -(decay_rate * state_value) / RUNGE_KUTTA_SCALE + bias;
}

/*
 * Returns the oscillator acceleration -angular_frequency_squared * position in
 * fixed point.
 */
int64_t
runge_kutta_rhs_oscillator_acceleration(int64_t position,
                                        int64_t angular_frequency_squared) {
  return -(angular_frequency_squared * position) / RUNGE_KUTTA_SCALE;
}

/*
 * Advances the decay equation one step with the RK2 midpoint method.
 * Returns the new state value.
 */
int64_t runge_kutta_step_rk2_midpoint(int64_t state_value, int64_t decay_rate,
                                      int64_t bias, int64_t time_step) {
  int64_t first_slope = runge_kutta_rhs_decay(state_value, decay_rate, bias);
  int64_t midpoint_state =
      state_value + (time_step * first_slope) / (2 * RUNGE_KUTTA_SCALE);
  int64_t second_slope =
      runge_kutta_rhs_decay(midpoint_state, decay_rate, bias);

  return state_value + (time_step * second_slope) / RUNGE_KUTTA_SCALE;
}

/*
 * Advances the decay equation one step with Heun's method.
 * Returns the new state value.
 */
int64_t runge_kutta_step_rk2_heun(int64_t state_value, int64_t decay_rate,
                                  int64_t bias, int64_t time_step) {
  int64_t first_slope = runge_kutta_rhs_decay(state_value, decay_rate, bias);
  int64_t stage_state =
      state_value + (time_step * first_slope) / RUNGE_KUTTA_SCALE;
  int64_t second_slope = runge_kutta_rhs_decay(stage_state, decay_rate, bias);

  return state_value +
         (time_step * (first_slope + second_slope)) / (2 * RUNGE_KUTTA_SCALE);
}

/*
 * Advances the decay equation one step with Ralston's method.
 * Returns the new state value.
 */
int64_t runge_kutta_step_rk2_ralston(int64_t state_value, int64_t decay_rate,
                                     int64_t bias, int64_t time_step) {
  int64_t first_slope = runge_kutta_rhs_decay(state_value, decay_rate, bias);
  int64_t stage_state =
      state_value + (2 * time_step * first_slope) / (3 * RUNGE_KUTTA_SCALE);
  int64_t second_slope = runge_kutta_rhs_decay(stage_state, decay_rate, bias);

  return state_value + (time_step * (first_slope + 3 * second_slope)) /
                           (4 * RUNGE_KUTTA_SCALE);
}

/*
 * Advances the decay equation one step with the third-order Kutta method.
 * Returns the new state value.
 */
int64_t runge_kutta_step_rk3_kutta(int64_t state_value, int64_t decay_rate,
                                   int64_t bias, int64_t time_step) {
  int64_t first_slope = runge_kutta_rhs_decay(state_value, decay_rate, bias);
  int64_t second_slope = runge_kutta_rhs_decay(
      state_value + (time_step * first_slope) / (2 * RUNGE_KUTTA_SCALE),
      decay_rate, bias);
  int64_t third_slope = runge_kutta_rhs_decay(
      state_value +
          (time_step * (2 * second_slope - first_slope)) / RUNGE_KUTTA_SCALE,
      decay_rate, bias);

  return state_value +
         (time_step * (first_slope + 4 * second_slope + third_slope)) /
             (6 * RUNGE_KUTTA_SCALE);
}

/*
 * Advances the decay equation one step with the classic fourth-order
 * Runge-Kutta method. Returns the new state value.
 */
int64_t runge_kutta_step_rk4_classic(int64_t state_value, int64_t decay_rate,
                                     int64_t bias, int64_t time_step) {
  int64_t first_slope = runge_kutta_rhs_decay(state_value, decay_rate, bias);
  int64_t second_slope = runge_kutta_rhs_decay(
      state_value + (time_step * first_slope) / (2 * RUNGE_KUTTA_SCALE),
      decay_rate, bias);
  int64_t third_slope = runge_kutta_rhs_decay(
      state_value + (time_step * second_slope) / (2 * RUNGE_KUTTA_SCALE),
      decay_rate, bias);
  int64_t fourth_slope = runge_kutta_rhs_decay(
      state_value + (time_step * third_slope) / RUNGE_KUTTA_SCALE, decay_rate,
      bias);

  return state_value + (time_step * (first_slope + 2 * second_slope +
                                     2 * third_slope + fourth_slope)) /
                           (6 * RUNGE_KUTTA_SCALE);
}

/*
 * Advances the decay equation one step with the fourth-order three-eighths
 * rule. Returns the new state value.
 */
int64_t runge_kutta_step_rk4_three_eighths_rule(int64_t state_value,
                                                int64_t decay_rate,
                                                int64_t bias,
                                                int64_t time_step) {
  int64_t first_slope = runge_kutta_rhs_decay(state_value, decay_rate, bias);
  int64_t second_slope = runge_kutta_rhs_decay(
      state_value + (time_step * first_slope) / (3 * RUNGE_KUTTA_SCALE),
      decay_rate, bias);
  int64_t third_slope = runge_kutta_rhs_decay(
      state_value + (time_step * (3 * second_slope - first_slope)) /
                        (3 * RUNGE_KUTTA_SCALE),
      decay_rate, bias);
  int64_t fourth_slope = runge_kutta_rhs_decay(
      state_value + (time_step * (first_slope - second_slope + third_slope)) /
                        RUNGE_KUTTA_SCALE,
      decay_rate, bias);

  return state_value + (time_step * (first_slope + 3 * second_slope +
                                     3 * third_slope + fourth_slope)) /
                           (8 * RUNGE_KUTTA_SCALE);
}

/*
 * Integrates the decay equation with classic RK4 steps.
 * Returns the final state value.
 */
int64_t runge_kutta_integrate_rk4_scalar(int64_t initial_state,
                                         int64_t decay_rate, int64_t bias,
                                         int64_t time_step, size_t step_count) {
  int64_t state_value = initial_state;

  for (size_t i = 0; i < step_count; ++i) {
    state_value =
        runge_kutta_step_rk4_classic(state_value, decay_rate, bias, time_step);
  }

  return state_value;
}

/*
 * Integrates the decay equation with classic RK4 steps and stores each state
 * before the step. Writes step_count values to output_trace.
 */
void runge_kutta_integrate_rk4_trace(int64_t initial_state, int64_t decay_rate,
                                     int64_t bias, int64_t time_step,
                                     int64_t *output_trace, size_t step_count) {
  int64_t state_value = initial_state;

  for (size_t i = 0; i < step_count; ++i) {
    output_trace[i] = state_value;
    state_value =
        runge_kutta_step_rk4_classic(state_value, decay_rate, bias, time_step);
  }
}

/*
 * Integrates a harmonic oscillator with classic RK4 steps.
 * Returns the final position and stores the final velocity in output_velocity.
 */
int64_t runge_kutta_integrate_rk4_oscillator(int64_t initial_position,
                                             int64_t initial_velocity,
                                             int64_t angular_frequency_squared,
                                             int64_t time_step,
                                             size_t step_count,
                                             int64_t *output_velocity) {
  int64_t position = initial_position;
  int64_t velocity = initial_velocity;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t first_position_slope = velocity;
    int64_t first_velocity_slope = runge_kutta_rhs_oscillator_acceleration(
        position, angular_frequency_squared);
    int64_t second_position_slope =
        velocity + (time_step * first_velocity_slope) / (2 * RUNGE_KUTTA_SCALE);
    int64_t second_velocity_slope = runge_kutta_rhs_oscillator_acceleration(
        position + (time_step * first_position_slope) / (2 * RUNGE_KUTTA_SCALE),
        angular_frequency_squared);
    int64_t third_position_slope =
        velocity +
        (time_step * second_velocity_slope) / (2 * RUNGE_KUTTA_SCALE);
    int64_t third_velocity_slope = runge_kutta_rhs_oscillator_acceleration(
        position +
            (time_step * second_position_slope) / (2 * RUNGE_KUTTA_SCALE),
        angular_frequency_squared);
    int64_t fourth_position_slope =
        velocity + (time_step * third_velocity_slope) / RUNGE_KUTTA_SCALE;
    int64_t fourth_velocity_slope = runge_kutta_rhs_oscillator_acceleration(
        position + (time_step * third_position_slope) / RUNGE_KUTTA_SCALE,
        angular_frequency_squared);

    position +=
        (time_step * (first_position_slope + 2 * second_position_slope +
                      2 * third_position_slope + fourth_position_slope)) /
        (6 * RUNGE_KUTTA_SCALE);
    velocity +=
        (time_step * (first_velocity_slope + 2 * second_velocity_slope +
                      2 * third_velocity_slope + fourth_velocity_slope)) /
        (6 * RUNGE_KUTTA_SCALE);
  }

  *output_velocity = velocity;
  return position;
}

/*
 * Runs every Runge-Kutta variant with inputs derived from argc and returns an
 * exit code from the results.
 */
int main(int argc, char **argv) {
  int64_t base_value = (int64_t)(argc & 0xf);
  int64_t initial_state = 2048 + base_value * 32;
  int64_t decay_rate = 512 + base_value * 16;
  int64_t bias = 128 + base_value * 4;
  int64_t time_step = 128;
  int64_t trace[TRACE_STEP_COUNT];

  runge_kutta_integrate_rk4_trace(initial_state, decay_rate, bias, time_step,
                                  trace, TRACE_STEP_COUNT);

  int64_t output_velocity = 0;
  int64_t final_position = runge_kutta_integrate_rk4_oscillator(
      1024, base_value * 24, 1024, 64, OSCILLATOR_STEP_COUNT, &output_velocity);
  int64_t accumulated_value =
      trace[TRACE_STEP_COUNT - 1u] + final_position + output_velocity;

  accumulated_value += runge_kutta_rhs_decay(initial_state, decay_rate, bias);
  accumulated_value +=
      runge_kutta_rhs_oscillator_acceleration(initial_state, 1024);
  accumulated_value +=
      runge_kutta_step_rk2_midpoint(initial_state, decay_rate, bias, time_step);
  accumulated_value +=
      runge_kutta_step_rk2_heun(initial_state, decay_rate, bias, time_step);
  accumulated_value +=
      runge_kutta_step_rk2_ralston(initial_state, decay_rate, bias, time_step);
  accumulated_value +=
      runge_kutta_step_rk3_kutta(initial_state, decay_rate, bias, time_step);
  accumulated_value +=
      runge_kutta_step_rk4_classic(initial_state, decay_rate, bias, time_step);
  accumulated_value += runge_kutta_step_rk4_three_eighths_rule(
      initial_state, decay_rate, bias, time_step);
  accumulated_value += runge_kutta_integrate_rk4_scalar(
      initial_state, decay_rate, bias, time_step, INTEGRATION_STEP_COUNT);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
