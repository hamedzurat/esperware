// @esw loop signed array libc float char struct
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SAMPLE_COUNT 48u
#define SLIDING_WINDOW_SIZE 12u
#define VALUE_MODULUS 251
#define VALUE_BIAS 125
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  double count;
  double mean;
  double sum_squared_deviations;
} WelfordState;

/*
 * Copies the bits of a double into a 64-bit integer without changing them.
 * Returns the bit pattern.
 */
static uint64_t convert_double_to_bits(double value) {
  uint64_t bits = 0u;

  memcpy(&bits, &value, sizeof(bits));

  return bits;
}

/*
 * Computes the sample variance with a two-pass algorithm over the mean.
 * Returns 0.0 for fewer than two values.
 */
double compute_variance_naive_two_pass_double(const double *values,
                                              size_t count) {
  if (count < 2u) {
    return 0.0;
  }

  double sum = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    sum += values[i];
  }

  double mean = sum / (double)count;
  double sum_squared_deviations = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double deviation = values[i] - mean;

    sum_squared_deviations += deviation * deviation;
  }

  return sum_squared_deviations / (double)(count - 1u);
}

/*
 * Computes the sample variance from running sums of values and squared values.
 * Returns 0.0 for fewer than two values.
 */
double compute_variance_naive_one_pass_double(const double *values,
                                              size_t count) {
  if (count < 2u) {
    return 0.0;
  }

  double sum = 0.0;
  double sum_of_squares = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    sum += values[i];
    sum_of_squares += values[i] * values[i];
  }

  double observation_count = (double)count;

  return (sum_of_squares - (sum * sum) / observation_count) /
         (observation_count - 1.0);
}

/*
 * Computes the sample variance with Welford's online update.
 * Returns 0.0 for fewer than two values.
 */
double compute_variance_welford_online_double(const double *values,
                                              size_t count) {
  if (count < 2u) {
    return 0.0;
  }

  double mean = 0.0;
  double sum_squared_deviations = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double observation_count = (double)(i + 1u);
    double old_deviation = values[i] - mean;

    mean += old_deviation / observation_count;

    double new_deviation = values[i] - mean;

    sum_squared_deviations += old_deviation * new_deviation;
  }

  return sum_squared_deviations / (double)(count - 1u);
}

/*
 * Computes the population variance with Welford's online update.
 * Returns 0.0 for an empty input.
 */
double compute_variance_welford_population_double(const double *values,
                                                  size_t count) {
  if (count == 0u) {
    return 0.0;
  }

  double mean = 0.0;
  double sum_squared_deviations = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double old_deviation = values[i] - mean;

    mean += old_deviation / (double)(i + 1u);
    sum_squared_deviations += old_deviation * (values[i] - mean);
  }

  return sum_squared_deviations / (double)count;
}

/*
 * Computes the sample variance with Welford's update and Kahan compensation.
 * Returns 0.0 for fewer than two values.
 */
double compute_variance_welford_compensated_double(const double *values,
                                                   size_t count) {
  if (count < 2u) {
    return 0.0;
  }

  double mean = 0.0;
  double sum_squared_deviations = 0.0;
  double compensation = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double old_deviation = values[i] - mean;

    mean += old_deviation / (double)(i + 1u);

    double deviation_product = old_deviation * (values[i] - mean);
    double compensated_product = deviation_product - compensation;
    double updated_sum_squared_deviations =
        sum_squared_deviations + compensated_product;

    compensation = (updated_sum_squared_deviations - sum_squared_deviations) -
                   compensated_product;
    sum_squared_deviations = updated_sum_squared_deviations;
  }

  return sum_squared_deviations / (double)(count - 1u);
}

/*
 * Computes the weighted variance with Welford's update, skipping values with
 * non-positive weights. Returns 0.0 when the total weight is not positive.
 */
double compute_variance_weighted_double(const double *values,
                                        const double *weights, size_t count) {
  double weight_sum = 0.0;
  double mean = 0.0;
  double sum_squared_deviations = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double weight = weights[i];

    if (weight <= 0.0) {
      continue;
    }

    double next_weight_sum = weight_sum + weight;
    double deviation = values[i] - mean;
    double mean_step = deviation * (weight / next_weight_sum);

    mean += mean_step;
    sum_squared_deviations += weight_sum * deviation * mean_step;
    weight_sum = next_weight_sum;
  }

  return weight_sum > 0.0 ? (sum_squared_deviations / weight_sum) : 0.0;
}

/*
 * Accumulates count, mean and sum of squared deviations over a chunk of values.
 * Returns the chunk state.
 */
static WelfordState accumulate_welford_chunk_state(const double *values,
                                                   size_t count) {
  WelfordState state = {0.0, 0.0, 0.0};

  for (size_t i = 0u; i < count; ++i) {
    state.count += 1.0;

    double old_deviation = values[i] - state.mean;

    state.mean += old_deviation / state.count;
    state.sum_squared_deviations += old_deviation * (values[i] - state.mean);
  }

  return state;
}

/*
 * Computes the sample variance by splitting the values in two and merging the
 * halves with Chan's formula. Returns 0.0 for fewer than two values.
 */
double compute_variance_chan_merge_double(const double *values, size_t count) {
  if (count < 2u) {
    return 0.0;
  }

  size_t split_index = count >> 1u;
  WelfordState left_chunk = accumulate_welford_chunk_state(values, split_index);
  WelfordState right_chunk =
      accumulate_welford_chunk_state(values + split_index, count - split_index);
  double observation_count = left_chunk.count + right_chunk.count;
  double mean_difference = right_chunk.mean - left_chunk.mean;
  double cross_term =
      mean_difference * mean_difference *
      (left_chunk.count * right_chunk.count / observation_count);
  double sum_squared_deviations = left_chunk.sum_squared_deviations +
                                  right_chunk.sum_squared_deviations +
                                  cross_term;

  return sum_squared_deviations / (observation_count - 1.0);
}

/*
 * Computes the sample variance over every sliding window of the values,
 * updating in place. Returns 0.0 when the window is smaller than two or larger
 * than the input.
 */
double compute_variance_sliding_window_double(const double *values,
                                              size_t count,
                                              size_t window_size) {
  if (window_size < 2u || count < window_size) {
    return 0.0;
  }

  double mean = 0.0;
  double sum_squared_deviations = 0.0;

  for (size_t i = 0u; i < window_size; ++i) {
    double old_deviation = values[i] - mean;

    mean += old_deviation / (double)(i + 1u);
    sum_squared_deviations += old_deviation * (values[i] - mean);
  }

  double inverse_window_size = 1.0 / (double)window_size;

  for (size_t i = window_size; i < count; ++i) {
    double old_value = values[i - window_size];
    double new_value = values[i];
    double delta = new_value - old_value;
    double old_mean = mean;

    mean += delta * inverse_window_size;
    sum_squared_deviations +=
        delta * ((new_value - mean) + (old_value - old_mean));
  }

  return sum_squared_deviations / (double)(window_size - 1u);
}

/*
 * Computes the sample covariance of two series with Welford-style online
 * updates. Returns 0.0 for fewer than two pairs.
 */
double compute_covariance_welford_online_double(const double *x_values,
                                                const double *y_values,
                                                size_t count) {
  if (count < 2u) {
    return 0.0;
  }

  double x_mean = 0.0;
  double y_mean = 0.0;
  double comoment = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double observation_count = (double)(i + 1u);
    double x_deviation = x_values[i] - x_mean;

    x_mean += x_deviation / observation_count;

    double y_deviation = y_values[i] - y_mean;

    y_mean += y_deviation / observation_count;
    comoment += x_deviation * (y_values[i] - y_mean);
  }

  return comoment / (double)(count - 1u);
}

/*
 * Computes the sum of cubed deviations from the mean with Pebay's online
 * update. Returns the sum of cubed deviations.
 */
double compute_sum_cubed_deviations_pebay_online_double(const double *values,
                                                        size_t count) {
  double observation_count = 0.0;
  double mean = 0.0;
  double sum_squared_deviations = 0.0;
  double sum_cubed_deviations = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double previous_observation_count = observation_count;

    observation_count += 1.0;

    double delta = values[i] - mean;
    double delta_over_count = delta / observation_count;
    double first_term = delta * delta_over_count * previous_observation_count;

    mean += delta_over_count;
    sum_cubed_deviations +=
        first_term * delta_over_count * (observation_count - 2.0) -
        3.0 * delta_over_count * sum_squared_deviations;
    sum_squared_deviations += first_term;
  }

  return sum_cubed_deviations;
}

/*
 * Computes the exact sample variance numerator of int32 values using 64-bit
 * integer arithmetic. Returns the variance numerator over n times (n - 1),
 * truncated.
 */
uint64_t compute_variance_integer_exact_uint64(const int32_t *values,
                                               size_t count) {
  if (count < 2u) {
    return 0u;
  }

  int64_t reference_value = (int64_t)values[0];
  int64_t sum = 0;
  uint64_t sum_of_squares = 0u;

  for (size_t i = 0u; i < count; ++i) {
    int64_t deviation = (int64_t)values[i] - reference_value;

    sum += deviation;
    sum_of_squares += (uint64_t)(deviation * deviation);
  }

  uint64_t observation_count = (uint64_t)count;
  uint64_t numerator =
      observation_count * sum_of_squares - (uint64_t)(sum * sum);

  return numerator / (observation_count * (observation_count - 1u));
}

/*
 * Smooths a sample stream with an exponential moving average, weighting each
 * new sample by smoothing_factor. Returns the final average, or 0.0 for an
 * empty input.
 */
double compute_exponential_moving_average_double(const double *samples,
                                                 size_t count,
                                                 double smoothing_factor) {
  if (count == 0u) {
    return 0.0;
  }

  double moving_average = samples[0];

  for (size_t i = 1u; i < count; ++i) {
    moving_average = smoothing_factor * samples[i] +
                     (1.0 - smoothing_factor) * moving_average;
  }

  return moving_average;
}

/*
 * Runs every variance and covariance variant on values derived from the program
 * arguments. Returns an exit code derived from the bit patterns of the results.
 */
int main(int argc, char **argv) {
  double x_values[SAMPLE_COUNT];
  double y_values[SAMPLE_COUNT];
  double weights[SAMPLE_COUNT];
  int32_t integer_values[SAMPLE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < SAMPLE_COUNT; ++i) {
    int32_t generated_value =
        (int32_t)(seed * 13u + (uint32_t)i * 7u) % VALUE_MODULUS - VALUE_BIAS;

    x_values[i] = 1000.0 + (double)generated_value * 0.25;
    y_values[i] = 500.0 + (double)(generated_value * 3 - (int32_t)i) * 0.125;
    weights[i] = (double)((i % 5u) + 1u);
    integer_values[i] = 1000 + generated_value;
  }

  uint64_t mix =
      convert_double_to_bits(
          compute_variance_naive_two_pass_double(x_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(
          compute_variance_naive_one_pass_double(x_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(
          compute_variance_welford_online_double(x_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(
          compute_variance_welford_population_double(x_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(
          compute_variance_welford_compensated_double(x_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(
          compute_variance_weighted_double(x_values, weights, SAMPLE_COUNT)) ^
      convert_double_to_bits(
          compute_variance_chan_merge_double(x_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(compute_variance_sliding_window_double(
          x_values, SAMPLE_COUNT, SLIDING_WINDOW_SIZE)) ^
      convert_double_to_bits(compute_covariance_welford_online_double(
          x_values, y_values, SAMPLE_COUNT)) ^
      convert_double_to_bits(compute_sum_cubed_deviations_pebay_online_double(
          x_values, SAMPLE_COUNT)) ^
      compute_variance_integer_exact_uint64(integer_values, SAMPLE_COUNT);
  double smoothed_sample_average =
      compute_exponential_moving_average_double(x_values, SAMPLE_COUNT, 0.2);
  uint64_t mixed_with_ema =
      mix ^ convert_double_to_bits(smoothed_sample_average);

  return (int)((mixed_with_ema ^ (mixed_with_ema >> 32u)) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
