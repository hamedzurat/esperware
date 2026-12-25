// @esw loop signed array
#include <stddef.h>
#include <stdint.h>

#define SAMPLE_COUNT 64
#define DIMENSION 4
#define MAX_DIMENSION 8
#define EPOCH_COUNT 3
#define MINI_BATCH_SIZE 8
#define ONLINE_STEP 1
#define BATCH_STEP 2
#define MINI_BATCH_STEP 2
#define POSITIVE_DIMENSION_COUNT 2
#define VALUE_MASK 0x1fu
#define VALUE_OFFSET 16
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u
#define TARGET_SCALE 256
#define RAMP_LIMIT 1024
#define WEIGHT_UPDATE_DIVISOR 2048
#define DIGEST_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the dot product of the weights and a sample, plus the bias, using an
 * index loop. Returns the score truncated to 32 bits.
 */
int32_t score_with_index_loop(const int32_t *weights, int32_t bias,
                              const int32_t *sample, size_t dimension_count) {
  int64_t accumulator = bias;

  for (size_t dimension_index = 0; dimension_index < dimension_count;
       ++dimension_index) {
    accumulator +=
        (int64_t)weights[dimension_index] * (int64_t)sample[dimension_index];
  }

  return (int32_t)accumulator;
}

/*
 * Returns the dot product of the weights and a sample, plus the bias, walking
 * both with pointers. Returns the score truncated to 32 bits.
 */
int32_t score_with_pointer_walk(const int32_t *weights, int32_t bias,
                                const int32_t *sample, size_t dimension_count) {
  int64_t accumulator = bias;
  const int32_t *end_pointer = weights + dimension_count;

  while (weights != end_pointer) {
    accumulator += (int64_t)*weights * (int64_t)*sample;
    ++weights;
    ++sample;
  }

  return (int32_t)accumulator;
}

/*
 * Returns the dot product of four weights and a sample, plus the bias, with the
 * loop unrolled. Returns the score truncated to 32 bits.
 */
int32_t score_unrolled_four(const int32_t *weights, int32_t bias,
                            const int32_t *sample) {
  int64_t accumulator = bias;

  accumulator += (int64_t)weights[0] * (int64_t)sample[0];
  accumulator += (int64_t)weights[1] * (int64_t)sample[1];
  accumulator += (int64_t)weights[2] * (int64_t)sample[2];
  accumulator += (int64_t)weights[3] * (int64_t)sample[3];

  return (int32_t)accumulator;
}

/*
 * Maps a score to +1 when it is non-negative, otherwise -1.
 * Returns the activated label.
 */
int32_t activate_with_branch(int32_t score) {
  if (score >= 0) {
    return 1;
  }

  return -1;
}

/*
 * Maps a score to +1 when it is non-negative, otherwise -1, without a branch.
 * Returns the activated label.
 */
int32_t activate_branchless(int32_t score) {
  return (int32_t)(score >= 0) * 2 - 1;
}

/*
 * Clamps a score to the range from -limit to limit.
 * Returns the clamped score.
 */
int32_t activate_ramp_clipped(int32_t score, int32_t limit) {
  int32_t lower_bounded = score < -limit ? -limit : score;

  return lower_bounded > limit ? limit : lower_bounded;
}

/*
 * Updates the weights after each misclassified sample, one sample at a time.
 * Returns the number of updates made.
 */
size_t train_online(int32_t *weights, int32_t *bias, const int32_t *samples,
                    const int8_t *labels, size_t sample_count,
                    size_t dimension_count, int32_t learning_rate) {
  size_t update_count = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    const int32_t *sample = samples + i * dimension_count;
    int32_t predicted_label = activate_with_branch(
        score_with_index_loop(weights, *bias, sample, dimension_count));

    if (predicted_label != labels[i]) {
      for (size_t dimension_index = 0; dimension_index < dimension_count;
           ++dimension_index) {
        weights[dimension_index] +=
            learning_rate * (int32_t)labels[i] * sample[dimension_index];
      }

      *bias += learning_rate * (int32_t)labels[i];
      ++update_count;
    }
  }

  return update_count;
}

/*
 * Accumulates the updates from all misclassified samples, then applies them
 * averaged over the sample count. Returns the number of misclassified samples.
 */
size_t train_batch(int32_t *weights, int32_t *bias, const int32_t *samples,
                   const int8_t *labels, size_t sample_count,
                   size_t dimension_count, int32_t learning_rate) {
  int64_t weight_gradients[MAX_DIMENSION] = {0};
  int64_t bias_gradient = 0;
  size_t error_count = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    const int32_t *sample = samples + i * dimension_count;
    int32_t predicted_label = activate_branchless(
        score_with_pointer_walk(weights, *bias, sample, dimension_count));

    if (predicted_label != labels[i]) {
      for (size_t dimension_index = 0; dimension_index < dimension_count;
           ++dimension_index) {
        weight_gradients[dimension_index] +=
            (int64_t)labels[i] * (int64_t)sample[dimension_index];
      }

      bias_gradient += labels[i];
      ++error_count;
    }
  }

  for (size_t dimension_index = 0; dimension_index < dimension_count;
       ++dimension_index) {
    weights[dimension_index] +=
        (int32_t)((learning_rate * weight_gradients[dimension_index]) /
                  (int64_t)sample_count);
  }

  *bias += (int32_t)((learning_rate * bias_gradient) / (int64_t)sample_count);

  return error_count;
}

/*
 * Runs the batch update over consecutive mini-batches of samples.
 * Returns the total number of misclassified samples across all batches.
 */
size_t train_mini_batch(int32_t *weights, int32_t *bias, const int32_t *samples,
                        const int8_t *labels, size_t sample_count,
                        size_t dimension_count, size_t batch_size,
                        int32_t learning_rate) {
  size_t error_count = 0;

  for (size_t start_index = 0; start_index < sample_count;
       start_index += batch_size) {
    size_t batch_length = sample_count - start_index < batch_size
                              ? sample_count - start_index
                              : batch_size;
    int64_t weight_gradients[MAX_DIMENSION] = {0};
    int64_t bias_gradient = 0;

    for (size_t j = 0; j < batch_length; ++j) {
      const int32_t *sample = samples + (start_index + j) * dimension_count;
      int32_t predicted_label =
          activate_branchless(score_unrolled_four(weights, *bias, sample));

      if (predicted_label != labels[start_index + j]) {
        for (size_t dimension_index = 0; dimension_index < dimension_count;
             ++dimension_index) {
          weight_gradients[dimension_index] +=
              (int64_t)labels[start_index + j] *
              (int64_t)sample[dimension_index];
        }

        bias_gradient += labels[start_index + j];
        ++error_count;
      }
    }

    for (size_t dimension_index = 0; dimension_index < dimension_count;
         ++dimension_index) {
      weights[dimension_index] +=
          (int32_t)((learning_rate * weight_gradients[dimension_index]) /
                    (int64_t)batch_length);
    }

    *bias += (int32_t)((learning_rate * bias_gradient) / (int64_t)batch_length);
  }

  return error_count;
}

/*
 * Updates the weights on misclassified samples and sums the weights after every
 * sample. Returns the number of updates made.
 */
size_t train_averaged(int32_t *weights, int32_t *bias,
                      int64_t *averaged_weights, int64_t *averaged_bias,
                      const int32_t *samples, const int8_t *labels,
                      size_t sample_count, size_t dimension_count) {
  size_t update_count = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    const int32_t *sample = samples + i * dimension_count;

    if (activate_branchless(score_with_index_loop(
            weights, *bias, sample, dimension_count)) != labels[i]) {
      for (size_t dimension_index = 0; dimension_index < dimension_count;
           ++dimension_index) {
        weights[dimension_index] +=
            (int32_t)labels[i] * sample[dimension_index];
      }

      *bias += (int32_t)labels[i];
      ++update_count;
    }

    for (size_t dimension_index = 0; dimension_index < dimension_count;
         ++dimension_index) {
      averaged_weights[dimension_index] += weights[dimension_index];
    }

    *averaged_bias += *bias;
  }

  return update_count;
}

/*
 * Counts how many samples the linear model classifies correctly.
 * Returns the number of correct predictions.
 */
size_t evaluate_accuracy_with_pointer_walk(const int32_t *weights, int32_t bias,
                                           const int32_t *samples,
                                           const int8_t *labels,
                                           size_t sample_count,
                                           size_t dimension_count) {
  size_t correct_count = 0;
  const int32_t *sample_pointer = samples;

  for (size_t i = 0; i < sample_count; ++i) {
    int32_t predicted_label = activate_branchless(score_with_pointer_walk(
        weights, bias, sample_pointer, dimension_count));

    correct_count += (size_t)(predicted_label == labels[i]);
    sample_pointer += dimension_count;
  }

  return correct_count;
}

/*
 * Keeps the weights with the best accuracy seen so far (the pocket), updating a
 * working copy. Returns the best accuracy reached.
 */
size_t train_pocket(int32_t *best_weights, int32_t *best_bias,
                    int32_t *working_weights, int32_t *working_bias,
                    const int32_t *samples, const int8_t *labels,
                    size_t sample_count, size_t dimension_count) {
  size_t best_accuracy = evaluate_accuracy_with_pointer_walk(
      best_weights, *best_bias, samples, labels, sample_count, dimension_count);

  for (size_t i = 0; i < sample_count; ++i) {
    const int32_t *sample = samples + i * dimension_count;

    if (activate_with_branch(score_unrolled_four(working_weights, *working_bias,
                                                 sample)) != labels[i]) {
      for (size_t dimension_index = 0; dimension_index < dimension_count;
           ++dimension_index) {
        working_weights[dimension_index] +=
            (int32_t)labels[i] * sample[dimension_index];
      }

      *working_bias += (int32_t)labels[i];

      size_t accuracy = evaluate_accuracy_with_pointer_walk(
          working_weights, *working_bias, samples, labels, sample_count,
          dimension_count);

      if (accuracy > best_accuracy) {
        best_accuracy = accuracy;

        for (size_t dimension_index = 0; dimension_index < dimension_count;
             ++dimension_index) {
          best_weights[dimension_index] = working_weights[dimension_index];
        }

        *best_bias = *working_bias;
      }
    }
  }

  return best_accuracy;
}

/*
 * Trains a linear unit on the raw score with the least mean squares (Adaline)
 * rule. Returns the sum of squared errors, each scaled down by TARGET_SCALE.
 */
int64_t train_adaline_lms(int32_t *weights, int32_t *bias,
                          const int32_t *samples, const int8_t *labels,
                          size_t sample_count, size_t dimension_count) {
  int64_t squared_error_sum = 0;

  for (size_t i = 0; i < sample_count; ++i) {
    const int32_t *sample = samples + i * dimension_count;
    int32_t raw_score =
        score_with_index_loop(weights, *bias, sample, dimension_count);
    int32_t target = (int32_t)labels[i] * TARGET_SCALE;
    int64_t error =
        (int64_t)target - (int64_t)activate_ramp_clipped(raw_score, RAMP_LIMIT);

    for (size_t dimension_index = 0; dimension_index < dimension_count;
         ++dimension_index) {
      weights[dimension_index] +=
          (int32_t)((error * (int64_t)sample[dimension_index]) /
                    WEIGHT_UPDATE_DIVISOR);
    }

    *bias += (int32_t)(error / TARGET_SCALE);
    squared_error_sum += (error * error) / TARGET_SCALE;
  }

  return squared_error_sum;
}

/*
 * Runs every perceptron variant on the same generated samples and folds the
 * results into an exit code. Returns an exit code from 0 to 128, with 1 added
 * when argv[0] starts with a zero byte.
 */
int main(int argc, char **argv) {
  int32_t samples[SAMPLE_COUNT * DIMENSION];
  int8_t labels[SAMPLE_COUNT];
  int32_t weights_online[DIMENSION] = {0};
  int32_t weights_batch[DIMENSION] = {0};
  int32_t weights_mini_batch[DIMENSION] = {0};
  int32_t weights_averaged[DIMENSION] = {0};
  int32_t weights_pocket[DIMENSION] = {0};
  int32_t weights_working[DIMENSION] = {0};
  int32_t weights_adaline[DIMENSION] = {0};
  int64_t averaged_weights[DIMENSION] = {0};
  int32_t bias_online = 0;
  int32_t bias_batch = 0;
  int32_t bias_mini_batch = 0;
  int32_t bias_averaged = 0;
  int32_t bias_pocket = 0;
  int32_t bias_working = 0;
  int32_t bias_adaline = 0;
  int64_t averaged_bias = 0;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    int32_t label_sum = 0;

    for (size_t dimension_index = 0; dimension_index < DIMENSION;
         ++dimension_index) {
      seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;

      int32_t value = (int32_t)((seed >> 16) & VALUE_MASK) - VALUE_OFFSET;

      samples[i * DIMENSION + dimension_index] = value;
      label_sum +=
          value * (dimension_index < POSITIVE_DIMENSION_COUNT ? 1 : -1);
    }

    labels[i] = label_sum >= 0 ? 1 : -1;
  }

  uint64_t digest = 0;

  for (size_t epoch_index = 0; epoch_index < EPOCH_COUNT; ++epoch_index) {
    digest = digest * DIGEST_MULTIPLIER +
             train_online(weights_online, &bias_online, samples, labels,
                          SAMPLE_COUNT, DIMENSION, ONLINE_STEP);
    digest = digest * DIGEST_MULTIPLIER +
             train_batch(weights_batch, &bias_batch, samples, labels,
                         SAMPLE_COUNT, DIMENSION, BATCH_STEP);
    digest = digest * DIGEST_MULTIPLIER +
             train_mini_batch(weights_mini_batch, &bias_mini_batch, samples,
                              labels, SAMPLE_COUNT, DIMENSION, MINI_BATCH_SIZE,
                              MINI_BATCH_STEP);
    digest = digest * DIGEST_MULTIPLIER +
             train_averaged(weights_averaged, &bias_averaged, averaged_weights,
                            &averaged_bias, samples, labels, SAMPLE_COUNT,
                            DIMENSION);
    digest =
        digest * DIGEST_MULTIPLIER +
        train_pocket(weights_pocket, &bias_pocket, weights_working,
                     &bias_working, samples, labels, SAMPLE_COUNT, DIMENSION);
    digest =
        digest * DIGEST_MULTIPLIER +
        (uint64_t)train_adaline_lms(weights_adaline, &bias_adaline, samples,
                                    labels, SAMPLE_COUNT, DIMENSION);
  }

  digest =
      digest * DIGEST_MULTIPLIER +
      evaluate_accuracy_with_pointer_walk(weights_online, bias_online, samples,
                                          labels, SAMPLE_COUNT, DIMENSION);
  digest = digest * DIGEST_MULTIPLIER + evaluate_accuracy_with_pointer_walk(
                                            weights_batch, bias_batch, samples,
                                            labels, SAMPLE_COUNT, DIMENSION);
  digest = digest * DIGEST_MULTIPLIER +
           evaluate_accuracy_with_pointer_walk(weights_mini_batch,
                                               bias_mini_batch, samples, labels,
                                               SAMPLE_COUNT, DIMENSION);
  digest = digest * DIGEST_MULTIPLIER +
           (uint64_t)(averaged_weights[0] + averaged_bias);
  digest = digest * DIGEST_MULTIPLIER + (uint64_t)weights_adaline[0];

  return (int)(digest & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
