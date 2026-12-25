// @esw loop signed array float
#include <stddef.h>
#include <stdint.h>

#define SAMPLE_COUNT 16
#define DIMENSION 3
#define MAX_DIMENSION 8
#define ITERATION_COUNT 4
#define MINIBATCH_SIZE 4
#define LEARNING_RATE 128
#define ADAGRAD_LEARNING_RATE 256
#define MOMENTUM_COEFFICIENT 768
#define REGULARIZATION_STRENGTH 64
#define MAX_GRADIENT 512
#define EXIT_CODE_MASK 0x7fu

static const int64_t FIXED_POINT_SCALE = 1024;

/*
 * Computes the dot product of the weights and a sample, plus the bias, in fixed
 * point. Returns the predicted value.
 */
int64_t predict_dot_product(const int64_t *weights, int64_t bias,
                            const int64_t *sample, size_t dimension) {
  int64_t dot_product = bias;

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    dot_product += (weights[dimension_index] * sample[dimension_index]) /
                   FIXED_POINT_SCALE;
  }

  return dot_product;
}

/*
 * Computes the mean squared error of the linear model over all samples.
 * Returns the mean loss, or 0 when there are no samples.
 */
int64_t mean_squared_error_loss(const int64_t *features, const int64_t *targets,
                                size_t sample_count, size_t dimension,
                                const int64_t *weights, int64_t bias) {
  int64_t total_squared_error = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    int64_t prediction_error =
        predict_dot_product(weights, bias, features + i * dimension,
                            dimension) -
        targets[i];

    total_squared_error +=
        (prediction_error * prediction_error) / FIXED_POINT_SCALE;
  }

  return (sample_count == 0u) ? 0 : total_squared_error / (int64_t)sample_count;
}

/*
 * Updates the weights and bias once, using the averaged gradient over all
 * samples. Leaves the weights and bias unchanged when there are no samples.
 */
void batch_gradient_step(const int64_t *features, const int64_t *targets,
                         size_t sample_count, size_t dimension,
                         int64_t *weights, int64_t *bias,
                         int64_t learning_rate) {
  int64_t weight_gradients[MAX_DIMENSION];

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    weight_gradients[dimension_index] = 0;
  }

  int64_t bias_gradient = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    const int64_t *sample = features + i * dimension;
    int64_t prediction_error =
        predict_dot_product(weights, *bias, sample, dimension) - targets[i];

    for (size_t dimension_index = 0; dimension_index < dimension;
         ++dimension_index) {
      weight_gradients[dimension_index] +=
          (prediction_error * sample[dimension_index]) / FIXED_POINT_SCALE;
    }

    bias_gradient += prediction_error;
  }

  if (sample_count == 0u) {
    return;
  }

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    weights[dimension_index] -=
        (learning_rate *
         (weight_gradients[dimension_index] / (int64_t)sample_count)) /
        FIXED_POINT_SCALE;
  }

  *bias -= (learning_rate * (bias_gradient / (int64_t)sample_count)) /
           FIXED_POINT_SCALE;
}

/*
 * Updates the weights and bias once, using a single sample.
 * Returns nothing; the weights and bias are updated in place.
 */
void sgd_step(const int64_t *sample, int64_t target, size_t dimension,
              int64_t *weights, int64_t *bias, int64_t learning_rate) {
  int64_t prediction_error =
      predict_dot_product(weights, *bias, sample, dimension) - target;

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    int64_t gradient =
        (prediction_error * sample[dimension_index]) / FIXED_POINT_SCALE;

    weights[dimension_index] -= (learning_rate * gradient) / FIXED_POINT_SCALE;
  }

  *bias -= (learning_rate * prediction_error) / FIXED_POINT_SCALE;
}

/*
 * Updates the weights and bias once, using a contiguous block of samples
 * starting at start_index. Returns nothing; the weights and bias are updated in
 * place.
 */
void minibatch_step(const int64_t *features, const int64_t *targets,
                    size_t start_index, size_t batch_size, size_t dimension,
                    int64_t *weights, int64_t *bias, int64_t learning_rate) {
  batch_gradient_step(features + start_index * dimension, targets + start_index,
                      batch_size, dimension, weights, bias, learning_rate);
}

/*
 * Updates the weights and bias once with momentum, using the averaged gradient
 * over all samples. Returns nothing; the weights, velocity and bias are updated
 * in place.
 */
void momentum_step(const int64_t *features, const int64_t *targets,
                   size_t sample_count, size_t dimension, int64_t *weights,
                   int64_t *velocity, int64_t *bias, int64_t learning_rate,
                   int64_t momentum_coefficient) {
  int64_t weight_gradients[MAX_DIMENSION];

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    weight_gradients[dimension_index] = 0;
  }

  int64_t bias_gradient = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    const int64_t *sample = features + i * dimension;
    int64_t prediction_error =
        predict_dot_product(weights, *bias, sample, dimension) - targets[i];

    for (size_t dimension_index = 0; dimension_index < dimension;
         ++dimension_index) {
      weight_gradients[dimension_index] +=
          (prediction_error * sample[dimension_index]) / FIXED_POINT_SCALE;
    }

    bias_gradient += prediction_error;
  }

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    int64_t gradient =
        (sample_count == 0u)
            ? 0
            : weight_gradients[dimension_index] / (int64_t)sample_count;

    velocity[dimension_index] =
        (momentum_coefficient * velocity[dimension_index] +
         learning_rate * gradient) /
        FIXED_POINT_SCALE;
    weights[dimension_index] -= velocity[dimension_index];
  }

  *bias -= (sample_count == 0u)
               ? 0
               : (learning_rate * (bias_gradient / (int64_t)sample_count)) /
                     FIXED_POINT_SCALE;
}

/*
 * Updates the weights and bias once with Nesterov momentum, evaluating
 * gradients at a lookahead point. Returns nothing; the weights and velocity are
 * updated in place.
 */
void nesterov_step(const int64_t *features, const int64_t *targets,
                   size_t sample_count, size_t dimension, int64_t *weights,
                   int64_t *velocity, int64_t *bias, int64_t learning_rate,
                   int64_t momentum_coefficient) {
  int64_t lookahead_weights[MAX_DIMENSION];

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    lookahead_weights[dimension_index] =
        weights[dimension_index] -
        (momentum_coefficient * velocity[dimension_index]) / FIXED_POINT_SCALE;
  }

  int64_t weight_gradients[MAX_DIMENSION];

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    weight_gradients[dimension_index] = 0;
  }

  for (size_t i = 0; i < sample_count; ++i) {
    const int64_t *sample = features + i * dimension;
    int64_t prediction_error =
        predict_dot_product(lookahead_weights, *bias, sample, dimension) -
        targets[i];

    for (size_t dimension_index = 0; dimension_index < dimension;
         ++dimension_index) {
      weight_gradients[dimension_index] +=
          (prediction_error * sample[dimension_index]) / FIXED_POINT_SCALE;
    }
  }

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    int64_t gradient =
        (sample_count == 0u)
            ? 0
            : weight_gradients[dimension_index] / (int64_t)sample_count;

    velocity[dimension_index] =
        (momentum_coefficient * velocity[dimension_index] +
         learning_rate * gradient) /
        FIXED_POINT_SCALE;
    weights[dimension_index] -= velocity[dimension_index];
  }
}

/*
 * Computes the integer square root of a 64-bit value by the bit-by-bit method.
 * Returns the largest integer whose square is at most value.
 */
uint64_t integer_square_root_u64(uint64_t value) {
  uint64_t result = 0u;
  uint64_t bit_value = 1ull << 62u;

  while (bit_value > value) {
    bit_value >>= 2u;
  }

  while (bit_value != 0u) {
    if (value >= result + bit_value) {
      value -= result + bit_value;
      result = (result >> 1u) + bit_value;
    } else {
      result >>= 1u;
    }

    bit_value >>= 2u;
  }

  return result;
}

/*
 * Updates the weights and bias once with AdaGrad, scaling each weight by its
 * accumulated squared gradients. Returns nothing; the weights, squared gradient
 * sums and bias are updated in place.
 */
void adagrad_step(const int64_t *sample, int64_t target, size_t dimension,
                  int64_t *weights, int64_t *squared_gradient_sum,
                  int64_t *bias, int64_t learning_rate) {
  int64_t prediction_error =
      predict_dot_product(weights, *bias, sample, dimension) - target;

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    int64_t gradient =
        (prediction_error * sample[dimension_index]) / FIXED_POINT_SCALE;

    squared_gradient_sum[dimension_index] +=
        (gradient * gradient) / FIXED_POINT_SCALE;

    int64_t denominator = (int64_t)integer_square_root_u64(
                              (uint64_t)(squared_gradient_sum[dimension_index] *
                                         FIXED_POINT_SCALE)) +
                          1;

    weights[dimension_index] -= (learning_rate * gradient) / denominator;
  }

  *bias -= (learning_rate * prediction_error) / FIXED_POINT_SCALE;
}

/*
 * Updates the weights and bias with a batch step, then shrinks the weights
 * toward zero (L2 penalty). Returns nothing; the weights and bias are updated
 * in place.
 */
void l2_ridge_step(const int64_t *features, const int64_t *targets,
                   size_t sample_count, size_t dimension, int64_t *weights,
                   int64_t *bias, int64_t learning_rate,
                   int64_t regularization_strength) {
  int64_t previous_weights[MAX_DIMENSION];

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    previous_weights[dimension_index] = weights[dimension_index];
  }

  batch_gradient_step(features, targets, sample_count, dimension, weights, bias,
                      learning_rate);

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    weights[dimension_index] -=
        (learning_rate *
         ((regularization_strength * previous_weights[dimension_index]) /
          FIXED_POINT_SCALE)) /
        FIXED_POINT_SCALE;
  }
}

/*
 * Updates the weights and bias with a batch step, then pulls each weight toward
 * zero by a fixed amount (L1 penalty). Returns nothing; the weights and bias
 * are updated in place.
 */
void l1_lasso_step(const int64_t *features, const int64_t *targets,
                   size_t sample_count, size_t dimension, int64_t *weights,
                   int64_t *bias, int64_t learning_rate,
                   int64_t regularization_strength) {
  int64_t previous_weights[MAX_DIMENSION];

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    previous_weights[dimension_index] = weights[dimension_index];
  }

  batch_gradient_step(features, targets, sample_count, dimension, weights, bias,
                      learning_rate);

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    int64_t sign =
        (previous_weights[dimension_index] > 0)
            ? FIXED_POINT_SCALE
            : ((previous_weights[dimension_index] < 0) ? -FIXED_POINT_SCALE
                                                       : 0);

    weights[dimension_index] -=
        (learning_rate *
         ((regularization_strength * sign) / FIXED_POINT_SCALE)) /
        FIXED_POINT_SCALE;
  }
}

/*
 * Updates the weights and bias once, clamping each per-weight gradient to plus
 * or minus max_gradient. Returns nothing; the weights and bias are updated in
 * place.
 */
void gradient_clip_step(const int64_t *sample, int64_t target, size_t dimension,
                        int64_t *weights, int64_t *bias, int64_t learning_rate,
                        int64_t max_gradient) {
  int64_t prediction_error =
      predict_dot_product(weights, *bias, sample, dimension) - target;

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    int64_t gradient =
        (prediction_error * sample[dimension_index]) / FIXED_POINT_SCALE;

    if (gradient > max_gradient) {
      gradient = max_gradient;
    } else if (gradient < -max_gradient) {
      gradient = -max_gradient;
    }

    weights[dimension_index] -= (learning_rate * gradient) / FIXED_POINT_SCALE;
  }

  *bias -= (learning_rate * prediction_error) / FIXED_POINT_SCALE;
}

/*
 * Fits y = intercept + slope * x by ordinary least squares, using closed-form
 * sums instead of iterating. For example, it fits received signal strength
 * against distance to estimate a path-loss line. Returns 0 on success, or -1
 * when there are fewer than two samples or the x values have no spread.
 */
int fit_line_least_squares_closed_form(const double *x_values,
                                       const double *y_values,
                                       size_t sample_count, double *slope,
                                       double *intercept) {
  if (sample_count < 2u) {
    return -1;
  }

  double sum_x = 0.0;
  double sum_y = 0.0;
  double sum_xy = 0.0;
  double sum_xx = 0.0;

  for (size_t i = 0; i < sample_count; ++i) {
    sum_x += x_values[i];
    sum_y += y_values[i];
    sum_xy += x_values[i] * y_values[i];
    sum_xx += x_values[i] * x_values[i];
  }

  double count = (double)sample_count;
  double denominator = count * sum_xx - sum_x * sum_x;

  if (denominator == 0.0) {
    return -1;
  }

  *slope = (count * sum_xy - sum_x * sum_y) / denominator;
  *intercept = (sum_y - *slope * sum_x) / count;

  return 0;
}

/*
 * Trains each gradient descent variant on the same generated data and folds the
 * results into an exit code. Returns an exit code from 0 to 127.
 */
int main(int argc, char **argv) {
  const size_t sample_count = SAMPLE_COUNT;
  const size_t dimension = DIMENSION;
  int64_t features[SAMPLE_COUNT * DIMENSION];
  int64_t targets[SAMPLE_COUNT];
  int64_t weights_batch[DIMENSION] = {0, 0, 0};
  int64_t weights_sgd[DIMENSION] = {0, 0, 0};
  int64_t weights_minibatch[DIMENSION] = {0, 0, 0};
  int64_t weights_momentum[DIMENSION] = {0, 0, 0};
  int64_t weights_nesterov[DIMENSION] = {0, 0, 0};
  int64_t weights_adagrad[DIMENSION] = {0, 0, 0};
  int64_t weights_l2_ridge[DIMENSION] = {0, 0, 0};
  int64_t weights_l1_lasso[DIMENSION] = {0, 0, 0};
  int64_t weights_clip[DIMENSION] = {0, 0, 0};
  int64_t velocity_momentum[DIMENSION] = {0, 0, 0};
  int64_t velocity_nesterov[DIMENSION] = {0, 0, 0};
  int64_t squared_gradient_sum_adagrad[DIMENSION] = {0, 0, 0};
  int64_t bias_batch = 0;
  int64_t bias_sgd = 0;
  int64_t bias_minibatch = 0;
  int64_t bias_momentum = 0;
  int64_t bias_nesterov = 0;
  int64_t bias_adagrad = 0;
  int64_t bias_l2_ridge = 0;
  int64_t bias_l1_lasso = 0;
  int64_t bias_clip = 0;
  int64_t seed = (int64_t)(argc & 0x7);

  for (size_t i = 0; i < sample_count; ++i) {
    for (size_t dimension_index = 0; dimension_index < dimension;
         ++dimension_index) {
      features[i * dimension + dimension_index] =
          (int64_t)(((i + dimension_index + (size_t)seed) & 0x7u) - 3) * 256;
    }

    targets[i] = features[i * dimension] + features[i * dimension + 1u] / 2 -
                 features[i * dimension + 2u] / 4 + 128;
  }

  for (size_t iteration = 0; iteration < ITERATION_COUNT; ++iteration) {
    batch_gradient_step(features, targets, sample_count, dimension,
                        weights_batch, &bias_batch, LEARNING_RATE);
    sgd_step(features + iteration * dimension, targets[iteration], dimension,
             weights_sgd, &bias_sgd, LEARNING_RATE);
    minibatch_step(features, targets, (iteration * MINIBATCH_SIZE) & 0xcu,
                   MINIBATCH_SIZE, dimension, weights_minibatch,
                   &bias_minibatch, LEARNING_RATE);
    momentum_step(features, targets, sample_count, dimension, weights_momentum,
                  velocity_momentum, &bias_momentum, LEARNING_RATE,
                  MOMENTUM_COEFFICIENT);
    nesterov_step(features, targets, sample_count, dimension, weights_nesterov,
                  velocity_nesterov, &bias_nesterov, LEARNING_RATE,
                  MOMENTUM_COEFFICIENT);
    adagrad_step(features + iteration * dimension, targets[iteration],
                 dimension, weights_adagrad, squared_gradient_sum_adagrad,
                 &bias_adagrad, ADAGRAD_LEARNING_RATE);
    l2_ridge_step(features, targets, sample_count, dimension, weights_l2_ridge,
                  &bias_l2_ridge, LEARNING_RATE, REGULARIZATION_STRENGTH);
    l1_lasso_step(features, targets, sample_count, dimension, weights_l1_lasso,
                  &bias_l1_lasso, LEARNING_RATE, REGULARIZATION_STRENGTH);
    gradient_clip_step(features + iteration * dimension, targets[iteration],
                       dimension, weights_clip, &bias_clip, LEARNING_RATE,
                       MAX_GRADIENT);
  }

  int64_t total = mean_squared_error_loss(features, targets, sample_count,
                                          dimension, weights_batch, bias_batch);

  total += bias_batch + bias_sgd + bias_minibatch + bias_momentum +
           bias_nesterov + bias_adagrad + bias_l2_ridge + bias_l1_lasso +
           bias_clip;

  for (size_t dimension_index = 0; dimension_index < dimension;
       ++dimension_index) {
    total +=
        weights_batch[dimension_index] + weights_sgd[dimension_index] +
        weights_minibatch[dimension_index] + weights_momentum[dimension_index] +
        weights_nesterov[dimension_index] + weights_adagrad[dimension_index] +
        weights_l2_ridge[dimension_index] + weights_l1_lasso[dimension_index] +
        weights_clip[dimension_index];
  }

  uint64_t mix = (uint64_t)total ^ (uint64_t)(argv[0][0] == 0);

  double line_x_values[SAMPLE_COUNT];
  double line_y_values[SAMPLE_COUNT];
  double fitted_slope = 0.0;
  double fitted_intercept = 0.0;

  for (size_t i = 0; i < sample_count; ++i) {
    line_x_values[i] = (double)features[i * dimension];
    line_y_values[i] = (double)targets[i];
  }

  int fit_status = fit_line_least_squares_closed_form(
      line_x_values, line_y_values, sample_count, &fitted_slope,
      &fitted_intercept);

  if (fit_status == 0 && fitted_slope > -1.0e6 && fitted_slope < 1.0e6) {
    mix ^= (uint64_t)(int64_t)(fitted_slope * (double)FIXED_POINT_SCALE);
  }

  mix += (uint64_t)(fit_status + 2);

  return (int)(mix & EXIT_CODE_MASK);
}
