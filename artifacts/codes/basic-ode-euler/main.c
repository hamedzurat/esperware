// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define EULER_FIXED_POINT_SCALE 1024
#define RIPPLE_TIME_DIVISOR 64
#define RIPPLE_PHASE_MASK 0x3
#define RIPPLE_AMPLITUDE 16
#define IMPLICIT_ITERATION_COUNT 4u
#define TRACE_STEP_COUNT 16u
#define OSCILLATOR_STEP_COUNT 24u

/*
 * Returns the decay right-hand side -decay_rate * state_value in fixed point.
 */
int64_t euler_rhs_decay(int64_t state_value, int64_t decay_rate) {
  return -(decay_rate * state_value) / EULER_FIXED_POINT_SCALE;
}

/*
 * Returns the decay right-hand side with a constant drive and a periodic ripple
 * term.
 */
int64_t euler_rhs_affine(int64_t current_time, int64_t state_value,
                         int64_t decay_rate, int64_t drive) {
  int64_t ripple = ((current_time / RIPPLE_TIME_DIVISOR) & RIPPLE_PHASE_MASK) *
                   RIPPLE_AMPLITUDE;

  return -(decay_rate * state_value) / EULER_FIXED_POINT_SCALE + drive + ripple;
}

/*
 * Integrates the decay equation with explicit Euler steps.
 * Returns the final state value.
 */
int64_t euler_explicit_scalar(int64_t initial_y, int64_t decay_rate,
                              int64_t time_step, size_t step_count) {
  int64_t state_value = initial_y;

  for (size_t i = 0; i < step_count; ++i) {
    state_value += (time_step * euler_rhs_decay(state_value, decay_rate)) /
                   EULER_FIXED_POINT_SCALE;
  }

  return state_value;
}

/*
 * Integrates the affine equation with explicit Euler steps and stores each
 * state before the step. Writes step_count values to output_trace.
 */
void euler_explicit_trace(int64_t initial_y, int64_t decay_rate, int64_t drive,
                          int64_t time_step, int64_t *output_trace,
                          size_t step_count) {
  int64_t state_value = initial_y;
  int64_t current_time = 0;

  for (size_t i = 0; i < step_count; ++i) {
    output_trace[i] = state_value;
    state_value += (time_step * euler_rhs_affine(current_time, state_value,
                                                 decay_rate, drive)) /
                   EULER_FIXED_POINT_SCALE;
    current_time += time_step;
  }
}

/*
 * Integrates the decay equation with implicit Euler steps.
 * Returns the final state value, or the initial value when the denominator is
 * zero.
 */
int64_t euler_implicit_decay(int64_t initial_y, int64_t decay_rate,
                             int64_t time_step, size_t step_count) {
  int64_t state_value = initial_y;
  int64_t denominator = EULER_FIXED_POINT_SCALE +
                        (decay_rate * time_step) / EULER_FIXED_POINT_SCALE;

  if (denominator == 0) {
    return state_value;
  }

  for (size_t i = 0; i < step_count; ++i) {
    state_value = (state_value * EULER_FIXED_POINT_SCALE) / denominator;
  }

  return state_value;
}

/*
 * Integrates the affine equation with implicit Euler steps solved by
 * fixed-point iteration. Returns the final state value.
 */
int64_t euler_implicit_fixed_point(int64_t initial_y, int64_t decay_rate,
                                   int64_t drive, int64_t time_step,
                                   size_t step_count) {
  int64_t state_value = initial_y;
  int64_t current_time = 0;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t guess = state_value;
    int64_t next_time = current_time + time_step;

    for (size_t j = 0; j < IMPLICIT_ITERATION_COUNT; ++j) {
      guess = state_value + (time_step * euler_rhs_affine(next_time, guess,
                                                          decay_rate, drive)) /
                                EULER_FIXED_POINT_SCALE;
    }

    state_value = guess;
    current_time = next_time;
  }

  return state_value;
}

/*
 * Integrates a harmonic oscillator with explicit Euler steps.
 * Returns the final position and stores the final velocity in output_velocity.
 */
int64_t euler_explicit_osc(int64_t initial_position, int64_t initial_velocity,
                           int64_t angular_frequency_squared, int64_t time_step,
                           size_t step_count, int64_t *output_velocity) {
  int64_t position = initial_position;
  int64_t velocity = initial_velocity;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t acceleration =
        -(angular_frequency_squared * position) / EULER_FIXED_POINT_SCALE;
    int64_t next_position =
        position + (time_step * velocity) / EULER_FIXED_POINT_SCALE;
    int64_t next_velocity =
        velocity + (time_step * acceleration) / EULER_FIXED_POINT_SCALE;

    position = next_position;
    velocity = next_velocity;
  }

  *output_velocity = velocity;
  return position;
}

/*
 * Integrates a harmonic oscillator with symplectic Euler steps.
 * Returns the final position and stores the final velocity in output_velocity.
 */
int64_t euler_symplectic_osc(int64_t initial_position, int64_t initial_velocity,
                             int64_t angular_frequency_squared,
                             int64_t time_step, size_t step_count,
                             int64_t *output_velocity) {
  int64_t position = initial_position;
  int64_t velocity = initial_velocity;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t acceleration =
        -(angular_frequency_squared * position) / EULER_FIXED_POINT_SCALE;

    velocity += (time_step * acceleration) / EULER_FIXED_POINT_SCALE;
    position += (time_step * velocity) / EULER_FIXED_POINT_SCALE;
  }

  *output_velocity = velocity;
  return position;
}

/*
 * Integrates the affine equation with Heun's predictor-corrector method.
 * Returns the final state value.
 */
int64_t euler_heun_corrector(int64_t initial_y, int64_t decay_rate,
                             int64_t drive, int64_t time_step,
                             size_t step_count) {
  int64_t state_value = initial_y;
  int64_t current_time = 0;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t slope_start =
        euler_rhs_affine(current_time, state_value, decay_rate, drive);
    int64_t predicted_y =
        state_value + (time_step * slope_start) / EULER_FIXED_POINT_SCALE;
    int64_t slope_end = euler_rhs_affine(current_time + time_step, predicted_y,
                                         decay_rate, drive);

    state_value +=
        (time_step * (slope_start + slope_end)) / (2 * EULER_FIXED_POINT_SCALE);
    current_time += time_step;
  }

  return state_value;
}

/*
 * Integrates the affine equation with the explicit midpoint method.
 * Returns the final state value.
 */
int64_t euler_midpoint_step(int64_t initial_y, int64_t decay_rate,
                            int64_t drive, int64_t time_step,
                            size_t step_count) {
  int64_t state_value = initial_y;
  int64_t current_time = 0;
  int64_t half_time_step = time_step / 2;

  for (size_t i = 0; i < step_count; ++i) {
    int64_t slope_start =
        euler_rhs_affine(current_time, state_value, decay_rate, drive);
    int64_t midpoint_y =
        state_value + (half_time_step * slope_start) / EULER_FIXED_POINT_SCALE;
    int64_t midpoint_slope = euler_rhs_affine(current_time + half_time_step,
                                              midpoint_y, decay_rate, drive);

    state_value += (time_step * midpoint_slope) / EULER_FIXED_POINT_SCALE;
    current_time += time_step;
  }

  return state_value;
}

/*
 * Integrates the decay equation with two half-size Euler steps per step.
 * Returns the final state value.
 */
int64_t euler_substep_half(int64_t initial_y, int64_t decay_rate,
                           int64_t time_step, size_t step_count) {
  int64_t state_value = initial_y;
  int64_t half_time_step = time_step / 2;

  for (size_t i = 0; i < step_count; ++i) {
    state_value += (half_time_step * euler_rhs_decay(state_value, decay_rate)) /
                   EULER_FIXED_POINT_SCALE;
    state_value += (half_time_step * euler_rhs_decay(state_value, decay_rate)) /
                   EULER_FIXED_POINT_SCALE;
  }

  return state_value;
}

/*
 * Returns the oscillator energy, the kinetic term plus the potential term, in
 * fixed point.
 */
int64_t euler_osc_energy(int64_t position, int64_t velocity,
                         int64_t angular_frequency_squared) {
  return (velocity * velocity) / EULER_FIXED_POINT_SCALE +
         (angular_frequency_squared *
          ((position * position) / EULER_FIXED_POINT_SCALE)) /
             EULER_FIXED_POINT_SCALE;
}

/*
 * Runs every Euler variant with inputs derived from argc and returns an exit
 * code from the results.
 */
int main(int argc, char **argv) {
  int64_t base_value = (int64_t)(argc & 0xf);
  int64_t initial_y = 1024 + base_value * 64;
  int64_t decay_rate = 512 + base_value * 16;
  int64_t drive = 128 + base_value * 8;
  int64_t time_step = 128;
  int64_t trace[TRACE_STEP_COUNT];

  euler_explicit_trace(initial_y, decay_rate, drive, time_step, trace,
                       TRACE_STEP_COUNT);

  int64_t explicit_velocity = 0;
  int64_t symplectic_velocity = 0;
  int64_t explicit_position =
      euler_explicit_osc(1024, base_value * 16, 1024, 64, OSCILLATOR_STEP_COUNT,
                         &explicit_velocity);
  int64_t symplectic_position =
      euler_symplectic_osc(1024, base_value * 16, 1024, 64,
                           OSCILLATOR_STEP_COUNT, &symplectic_velocity);
  int64_t accumulated_value = trace[TRACE_STEP_COUNT - 1u];

  accumulated_value += euler_rhs_decay(initial_y, decay_rate);
  accumulated_value += euler_rhs_affine(256, initial_y, decay_rate, drive);
  accumulated_value +=
      euler_explicit_scalar(initial_y, decay_rate, time_step, TRACE_STEP_COUNT);
  accumulated_value +=
      euler_implicit_decay(initial_y, decay_rate, time_step, TRACE_STEP_COUNT);
  accumulated_value += euler_implicit_fixed_point(initial_y, decay_rate, drive,
                                                  time_step, TRACE_STEP_COUNT);
  accumulated_value += explicit_position + explicit_velocity +
                       symplectic_position + symplectic_velocity;
  accumulated_value += euler_heun_corrector(initial_y, decay_rate, drive,
                                            time_step, TRACE_STEP_COUNT);
  accumulated_value += euler_midpoint_step(initial_y, decay_rate, drive,
                                           time_step, TRACE_STEP_COUNT);
  accumulated_value +=
      euler_substep_half(initial_y, decay_rate, time_step, TRACE_STEP_COUNT);
  accumulated_value +=
      euler_osc_energy(symplectic_position, symplectic_velocity, 1024);
  accumulated_value +=
      euler_osc_energy(explicit_position, explicit_velocity, 1024);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
