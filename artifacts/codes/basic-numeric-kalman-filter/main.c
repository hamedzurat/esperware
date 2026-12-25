// @esw loop signed array struct char
#include <stddef.h>
#include <stdint.h>

static const int64_t FIXED_POINT_SCALE = 1024;

#define MEASUREMENT_COUNT 16u
#define SEED_MASK 0xfu
#define MEASUREMENT_SPACING 256u
#define NOISE_MULTIPLIER 5u
#define NOISE_MASK 0x7u
#define NOISE_CENTER 3
#define NOISE_SCALE 32
#define TIME_STEP 512
#define POSITION_PROCESS_NOISE 32
#define VELOCITY_PROCESS_NOISE 32
#define PROCESS_NOISE 64
#define MEASUREMENT_NOISE 256
#define POSITION_MEASUREMENT_NOISE 256
#define ALPHA_GAIN 512
#define BETA_GAIN 128
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int64_t estimate;
  int64_t covariance;
} KalmanState1D;

typedef struct {
  int64_t position;
  int64_t velocity;
  int64_t covariance_00;
  int64_t covariance_01;
  int64_t covariance_10;
  int64_t covariance_11;
} KalmanState2D;

/*
 * Predicts the next one-dimensional state estimate from the transition and
 * control terms. Returns the predicted estimate in fixed point.
 */
int64_t kalman_1d_predict_state(int64_t estimate, int64_t transition,
                                int64_t control_gain, int64_t control_input) {
  return (transition * estimate + control_gain * control_input) /
         FIXED_POINT_SCALE;
}

/*
 * Predicts the next one-dimensional covariance from the covariance, transition
 * and process noise. Returns the predicted covariance in fixed point.
 */
int64_t kalman_1d_predict_covariance(int64_t covariance, int64_t transition,
                                     int64_t process_noise) {
  int64_t transition_squared = (transition * transition) / FIXED_POINT_SCALE;

  return (transition_squared * covariance) / FIXED_POINT_SCALE + process_noise;
}

/*
 * Computes the difference between a measurement and the predicted measurement.
 * Returns the innovation in fixed point.
 */
int64_t kalman_1d_innovation(int64_t measurement, int64_t observation_model,
                             int64_t estimate) {
  return measurement - (observation_model * estimate) / FIXED_POINT_SCALE;
}

/*
 * Computes the one-dimensional Kalman gain from the predicted covariance and
 * measurement noise. Returns the gain in fixed point, or 0 when the innovation
 * covariance is zero.
 */
int64_t kalman_1d_gain(int64_t covariance, int64_t observation_model,
                       int64_t measurement_noise) {
  int64_t covariance_observation =
      (covariance * observation_model) / FIXED_POINT_SCALE;
  int64_t innovation_covariance =
      (covariance_observation * observation_model) / FIXED_POINT_SCALE +
      measurement_noise;

  if (innovation_covariance == 0) {
    return 0;
  }

  return (covariance_observation * FIXED_POINT_SCALE) / innovation_covariance;
}

/*
 * Computes the covariance update in Joseph form, which is more robust to
 * rounding error. Returns the updated covariance in fixed point.
 */
int64_t kalman_1d_update_covariance_joseph(int64_t covariance, int64_t gain,
                                           int64_t observation_model,
                                           int64_t measurement_noise) {
  int64_t one_minus_gain_observation =
      FIXED_POINT_SCALE - (gain * observation_model) / FIXED_POINT_SCALE;
  int64_t squared_factor =
      (one_minus_gain_observation * one_minus_gain_observation) /
      FIXED_POINT_SCALE;
  int64_t prior_term = (squared_factor * covariance) / FIXED_POINT_SCALE;
  int64_t noise_term =
      (((gain * gain) / FIXED_POINT_SCALE) * measurement_noise) /
      FIXED_POINT_SCALE;

  return prior_term + noise_term;
}

/*
 * Runs one one-dimensional Kalman step with the standard covariance update.
 * Returns the updated state.
 */
KalmanState1D kalman_1d_step_standard(KalmanState1D state, int64_t measurement,
                                      int64_t transition,
                                      int64_t observation_model,
                                      int64_t process_noise,
                                      int64_t measurement_noise) {
  int64_t predicted_estimate =
      kalman_1d_predict_state(state.estimate, transition, 0, 0);
  int64_t predicted_covariance =
      kalman_1d_predict_covariance(state.covariance, transition, process_noise);
  int64_t innovation =
      kalman_1d_innovation(measurement, observation_model, predicted_estimate);
  int64_t gain = kalman_1d_gain(predicted_covariance, observation_model,
                                measurement_noise);
  KalmanState1D updated_state;

  updated_state.estimate =
      predicted_estimate + (gain * innovation) / FIXED_POINT_SCALE;
  updated_state.covariance =
      ((FIXED_POINT_SCALE - (gain * observation_model) / FIXED_POINT_SCALE) *
       predicted_covariance) /
      FIXED_POINT_SCALE;

  return updated_state;
}

/*
 * Runs one one-dimensional Kalman step with the Joseph-form covariance update.
 * Returns the updated state.
 */
KalmanState1D kalman_1d_step_joseph(KalmanState1D state, int64_t measurement,
                                    int64_t transition,
                                    int64_t observation_model,
                                    int64_t process_noise,
                                    int64_t measurement_noise) {
  int64_t predicted_estimate =
      kalman_1d_predict_state(state.estimate, transition, 0, 0);
  int64_t predicted_covariance =
      kalman_1d_predict_covariance(state.covariance, transition, process_noise);
  int64_t innovation =
      kalman_1d_innovation(measurement, observation_model, predicted_estimate);
  int64_t gain = kalman_1d_gain(predicted_covariance, observation_model,
                                measurement_noise);
  KalmanState1D updated_state;

  updated_state.estimate =
      predicted_estimate + (gain * innovation) / FIXED_POINT_SCALE;
  updated_state.covariance = kalman_1d_update_covariance_joseph(
      predicted_covariance, gain, observation_model, measurement_noise);

  return updated_state;
}

/*
 * Advances the two-dimensional position by one time step at the current
 * velocity. Returns the state with the predicted position.
 */
KalmanState2D kalman_2d_predict_state(KalmanState2D state, int64_t time_step) {
  state.position += (state.velocity * time_step) / FIXED_POINT_SCALE;

  return state;
}

/*
 * Propagates the two-dimensional covariance matrix through one time step with
 * process noise added. Returns the state with the predicted covariance.
 */
KalmanState2D kalman_2d_predict_covariance(KalmanState2D state,
                                           int64_t time_step,
                                           int64_t position_process_noise,
                                           int64_t velocity_process_noise) {
  int64_t predicted_00 = state.covariance_00 +
                         (time_step * state.covariance_10) / FIXED_POINT_SCALE;
  int64_t predicted_01 = state.covariance_01 +
                         (time_step * state.covariance_11) / FIXED_POINT_SCALE;
  int64_t predicted_10 = state.covariance_10;
  int64_t predicted_11 = state.covariance_11;

  state.covariance_00 = predicted_00 +
                        (predicted_01 * time_step) / FIXED_POINT_SCALE +
                        position_process_noise;
  state.covariance_01 = predicted_01;
  state.covariance_10 =
      predicted_10 + (predicted_11 * time_step) / FIXED_POINT_SCALE;
  state.covariance_11 = predicted_11 + velocity_process_noise;

  return state;
}

/*
 * Corrects the two-dimensional position and velocity with a position
 * measurement. Returns the updated state, unchanged when the innovation
 * covariance is zero.
 */
KalmanState2D kalman_2d_update_position(KalmanState2D state,
                                        int64_t measurement_position,
                                        int64_t position_measurement_noise) {
  int64_t innovation_covariance =
      state.covariance_00 + position_measurement_noise;

  if (innovation_covariance == 0) {
    return state;
  }

  int64_t gain_position =
      (state.covariance_00 * FIXED_POINT_SCALE) / innovation_covariance;
  int64_t gain_velocity =
      (state.covariance_10 * FIXED_POINT_SCALE) / innovation_covariance;
  int64_t innovation = measurement_position - state.position;

  state.position += (gain_position * innovation) / FIXED_POINT_SCALE;
  state.velocity += (gain_velocity * innovation) / FIXED_POINT_SCALE;

  int64_t original_covariance_00 = state.covariance_00;
  int64_t original_covariance_01 = state.covariance_01;

  state.covariance_00 -=
      (gain_position * original_covariance_00) / FIXED_POINT_SCALE;
  state.covariance_01 -=
      (gain_position * original_covariance_01) / FIXED_POINT_SCALE;
  state.covariance_10 -=
      (gain_velocity * original_covariance_00) / FIXED_POINT_SCALE;
  state.covariance_11 -=
      (gain_velocity * original_covariance_01) / FIXED_POINT_SCALE;

  return state;
}

/*
 * Runs one alpha-beta filter step, adjusting position by alpha and velocity by
 * beta. Returns the updated state.
 */
KalmanState2D kalman_2d_alpha_beta(KalmanState2D state,
                                   int64_t measurement_position,
                                   int64_t time_step, int64_t alpha,
                                   int64_t beta) {
  state.position += (state.velocity * time_step) / FIXED_POINT_SCALE;

  int64_t innovation = measurement_position - state.position;

  state.position += (alpha * innovation) / FIXED_POINT_SCALE;

  if (time_step != 0) {
    state.velocity += ((beta * innovation) / time_step);
  }

  return state;
}

/*
 * Smooths a filtered one-dimensional estimate backward using the next smoothed
 * estimate (Rauch-Tung-Striebel). Returns the smoothed estimate, or the
 * filtered estimate when the predicted covariance is zero.
 */
int64_t kalman_1d_smooth_rts(int64_t filtered_estimate,
                             int64_t filtered_covariance,
                             int64_t next_smoothed_estimate, int64_t transition,
                             int64_t process_noise) {
  int64_t predicted_estimate =
      (transition * filtered_estimate) / FIXED_POINT_SCALE;
  int64_t predicted_covariance = kalman_1d_predict_covariance(
      filtered_covariance, transition, process_noise);

  if (predicted_covariance == 0) {
    return filtered_estimate;
  }

  int64_t smoother_gain =
      (((filtered_covariance * transition) / FIXED_POINT_SCALE) *
       FIXED_POINT_SCALE) /
      predicted_covariance;

  return filtered_estimate +
         (smoother_gain * (next_smoothed_estimate - predicted_estimate)) /
             FIXED_POINT_SCALE;
}

/*
 * Runs one one-dimensional Kalman step, but ignores the measurement when its
 * innovation magnitude exceeds innovation_gate. Returns the updated state, or
 * the predicted state alone when the measurement is rejected.
 */
KalmanState1D kalman_1d_step_with_innovation_gate(
    KalmanState1D state, int64_t measurement, int64_t transition,
    int64_t observation_model, int64_t process_noise, int64_t measurement_noise,
    int64_t innovation_gate) {
  int64_t predicted_estimate =
      kalman_1d_predict_state(state.estimate, transition, 0, 0);
  int64_t predicted_covariance =
      kalman_1d_predict_covariance(state.covariance, transition, process_noise);
  int64_t innovation =
      kalman_1d_innovation(measurement, observation_model, predicted_estimate);
  int64_t absolute_innovation = (innovation < 0) ? -innovation : innovation;
  KalmanState1D gated_state;

  if (absolute_innovation > innovation_gate) {
    gated_state.estimate = predicted_estimate;
    gated_state.covariance = predicted_covariance;

    return gated_state;
  }

  return kalman_1d_step_standard(state, measurement, transition,
                                 observation_model, process_noise,
                                 measurement_noise);
}

/*
 * Runs every Kalman variant on generated measurements and folds the results
 * into an exit code. Returns the low bits of the combined checksum, plus 1 when
 * argv[0] starts with a NUL character.
 */
int main(int argc, char **argv) {
  int64_t measurements[MEASUREMENT_COUNT];
  int64_t seed = (int64_t)(argc & SEED_MASK);

  for (size_t i = 0; i < MEASUREMENT_COUNT; ++i) {
    int64_t noise =
        (int64_t)((i * NOISE_MULTIPLIER + (size_t)seed) & NOISE_MASK) -
        NOISE_CENTER;

    measurements[i] = (int64_t)(i * MEASUREMENT_SPACING) + noise * NOISE_SCALE;
  }

  KalmanState1D standard_state = {0, FIXED_POINT_SCALE};
  KalmanState1D joseph_state = {0, FIXED_POINT_SCALE};
  KalmanState2D state_2d = {0, 0, FIXED_POINT_SCALE, 0, 0, FIXED_POINT_SCALE};
  KalmanState2D alpha_beta_state = {0, 0, 0, 0, 0, 0};
  int64_t checksum = 0;

  for (size_t i = 0; i < MEASUREMENT_COUNT; ++i) {
    standard_state = kalman_1d_step_standard(
        standard_state, measurements[i], FIXED_POINT_SCALE, FIXED_POINT_SCALE,
        PROCESS_NOISE, MEASUREMENT_NOISE);
    joseph_state = kalman_1d_step_joseph(joseph_state, measurements[i],
                                         FIXED_POINT_SCALE, FIXED_POINT_SCALE,
                                         PROCESS_NOISE, MEASUREMENT_NOISE);
    state_2d = kalman_2d_predict_state(state_2d, TIME_STEP);
    state_2d = kalman_2d_predict_covariance(
        state_2d, TIME_STEP, POSITION_PROCESS_NOISE, VELOCITY_PROCESS_NOISE);
    state_2d = kalman_2d_update_position(state_2d, measurements[i],
                                         POSITION_MEASUREMENT_NOISE);
    alpha_beta_state = kalman_2d_alpha_beta(alpha_beta_state, measurements[i],
                                            TIME_STEP, ALPHA_GAIN, BETA_GAIN);
    checksum += standard_state.estimate + joseph_state.covariance +
                state_2d.position + state_2d.velocity +
                alpha_beta_state.position;
  }

  checksum += kalman_1d_smooth_rts(
      standard_state.estimate, standard_state.covariance,
      measurements[MEASUREMENT_COUNT - 1u], FIXED_POINT_SCALE, PROCESS_NOISE);
  checksum += kalman_1d_step_with_innovation_gate(
                  standard_state, measurements[MEASUREMENT_COUNT - 1u],
                  FIXED_POINT_SCALE, FIXED_POINT_SCALE, PROCESS_NOISE,
                  MEASUREMENT_NOISE, FIXED_POINT_SCALE * (1 + seed))
                  .estimate;

  uint64_t combined_checksum = (uint64_t)checksum ^ (uint64_t)(argv[0][0] == 0);

  return (int)(combined_checksum & EXIT_CODE_MASK);
}
