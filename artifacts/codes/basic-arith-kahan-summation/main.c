// @esw loop signed array libc float char
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VALUE_COUNT 48u
#define MAX_PAIRWISE_BUFFER_COUNT 64u
#define PAIRWISE_LEAF_COUNT 4u
#define LARGE_VALUE 1e8
#define VALUE_STEP 0.125
#define INTEGER_STEP 125
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the absolute value of value.
 */
static double compute_absolute_value_f64(double value) {
  return value < 0.0 ? -value : value;
}

/*
 * Returns the bit pattern of value as an unsigned 64-bit integer.
 */
static uint64_t compute_bit_pattern_f64(double value) {
  uint64_t bit_pattern = 0u;

  memcpy(&bit_pattern, &value, sizeof(bit_pattern));
  return bit_pattern;
}

/*
 * Returns the sum of count values by adding them one after another.
 */
double sum_values_by_naive_loop_f64(const double *values, size_t count) {
  double sum = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    sum += values[i];
  }

  return sum;
}

/*
 * Returns the sum of count values with Kahan compensation.
 */
double sum_values_with_kahan_f64(const double *values, size_t count) {
  double sum = 0.0;
  double compensation = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double corrected_value = values[i] - compensation;
    double next_sum = sum + corrected_value;

    compensation = (next_sum - sum) - corrected_value;
    sum = next_sum;
  }

  return sum;
}

/*
 * Returns the sum of count values with Neumaier compensation.
 */
double sum_values_with_neumaier_f64(const double *values, size_t count) {
  double sum = 0.0;
  double compensation = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double value = values[i];
    double next_sum = sum + value;

    if (compute_absolute_value_f64(sum) >= compute_absolute_value_f64(value)) {
      compensation += (sum - next_sum) + value;
    } else {
      compensation += (value - next_sum) + sum;
    }

    sum = next_sum;
  }

  return sum + compensation;
}

/*
 * Returns the sum of count values with Klein's second-order compensation.
 */
double sum_values_with_klein_f64(const double *values, size_t count) {
  double sum = 0.0;
  double compensation_sum = 0.0;
  double second_compensation_sum = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double value = values[i];
    double next_sum = sum + value;
    double compensation =
        compute_absolute_value_f64(sum) >= compute_absolute_value_f64(value)
            ? ((sum - next_sum) + value)
            : ((value - next_sum) + sum);

    sum = next_sum;
    next_sum = compensation_sum + compensation;

    double second_compensation =
        compute_absolute_value_f64(compensation_sum) >=
                compute_absolute_value_f64(compensation)
            ? ((compensation_sum - next_sum) + compensation)
            : ((compensation - next_sum) + compensation_sum);

    compensation_sum = next_sum;
    second_compensation_sum += second_compensation;
  }

  return sum + compensation_sum + second_compensation_sum;
}

/*
 * Returns the sum of count values, tracking each rounding error with the
 * two-sum method.
 */
double sum_values_with_two_sum_eft_f64(const double *values, size_t count) {
  double sum = 0.0;
  double error_sum = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double addend = values[i];
    double rounded_sum = sum + addend;
    double addend_virtual = rounded_sum - sum;
    double sum_virtual = rounded_sum - addend_virtual;
    double addend_roundoff = addend - addend_virtual;
    double sum_roundoff = sum - sum_virtual;

    error_sum += sum_roundoff + addend_roundoff;
    sum = rounded_sum;
  }

  return sum + error_sum;
}

/*
 * Returns the sum of count values, tracking the rounding error with the fast
 * two-sum method.
 */
double sum_values_with_fast_two_sum_f64(const double *values, size_t count) {
  double sum = 0.0;
  double error_sum = 0.0;

  for (size_t i = 0u; i < count; ++i) {
    double larger = sum;
    double smaller = values[i];

    if (compute_absolute_value_f64(larger) <
        compute_absolute_value_f64(smaller)) {
      double swapped_value = larger;

      larger = smaller;
      smaller = swapped_value;
    }

    double rounded_sum = larger + smaller;

    error_sum += smaller - (rounded_sum - larger);
    sum = rounded_sum;
  }

  return sum + error_sum;
}

/*
 * Returns the sum of count values by pairwise reduction in a buffer, with an
 * iterative loop.
 */
double sum_values_with_pairwise_iteration_f64(const double *values,
                                              size_t count) {
  double pair_buffer[MAX_PAIRWISE_BUFFER_COUNT];
  size_t remaining_count =
      count < MAX_PAIRWISE_BUFFER_COUNT ? count : MAX_PAIRWISE_BUFFER_COUNT;

  for (size_t i = 0u; i < remaining_count; ++i) {
    pair_buffer[i] = values[i];
  }

  while (remaining_count > 1u) {
    size_t half_count = remaining_count >> 1u;

    for (size_t i = 0u; i < half_count; ++i) {
      pair_buffer[i] = pair_buffer[2u * i] + pair_buffer[2u * i + 1u];
    }

    if ((remaining_count & 1u) != 0u) {
      pair_buffer[half_count] = pair_buffer[remaining_count - 1u];
      remaining_count = half_count + 1u;
    } else {
      remaining_count = half_count;
    }
  }

  return remaining_count == 0u ? 0.0 : pair_buffer[0];
}

/*
 * Returns the sum of count values by pairwise recursion, summing small halves
 * directly.
 */
double sum_values_with_pairwise_recursion_f64(const double *values,
                                              size_t count) {
  if (count == 0u) {
    return 0.0;
  }

  if (count == 1u) {
    return values[0];
  }

  if (count <= PAIRWISE_LEAF_COUNT) {
    double partial_sum = 0.0;

    for (size_t i = 0u; i < count; ++i) {
      partial_sum += values[i];
    }

    return partial_sum;
  }

  size_t middle_index = count >> 1u;

  return sum_values_with_pairwise_recursion_f64(values, middle_index) +
         sum_values_with_pairwise_recursion_f64(values + middle_index,
                                                count - middle_index);
}

/*
 * Returns the sum of count single-precision values with Kahan compensation.
 */
float sum_values_with_compensated_f32(const float *values, size_t count) {
  float sum = 0.0f;
  float compensation = 0.0f;

  for (size_t i = 0u; i < count; ++i) {
    float corrected_value = values[i] - compensation;
    float next_sum = sum + corrected_value;

    compensation = (next_sum - sum) - corrected_value;
    sum = next_sum;
  }

  return sum;
}

/*
 * Returns the sum of count values with Kahan compensation, using two
 * independent accumulators.
 */
double sum_values_with_kahan_unrolled_by_two_f64(const double *values,
                                                 size_t count) {
  double sum_even = 0.0;
  double compensation_even = 0.0;
  double sum_odd = 0.0;
  double compensation_odd = 0.0;
  size_t i = 0u;

  for (; i + 1u < count; i += 2u) {
    double corrected_even = values[i] - compensation_even;
    double next_sum_even = sum_even + corrected_even;

    compensation_even = (next_sum_even - sum_even) - corrected_even;
    sum_even = next_sum_even;

    double corrected_odd = values[i + 1u] - compensation_odd;
    double next_sum_odd = sum_odd + corrected_odd;

    compensation_odd = (next_sum_odd - sum_odd) - corrected_odd;
    sum_odd = next_sum_odd;
  }

  double combined_sum = sum_even + sum_odd;

  if (i < count) {
    combined_sum += values[i];
  }

  return combined_sum;
}

/*
 * Returns the sum of count signed 64-bit values, added without rounding.
 */
int64_t sum_values_exactly_i64(const int64_t *values, size_t count) {
  int64_t sum = 0;

  for (size_t i = 0u; i < count; ++i) {
    sum += values[i];
  }

  return sum;
}

/*
 * Runs each summation routine on generated values.
 * Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  double values[VALUE_COUNT];
  float float_values[VALUE_COUNT];
  int64_t integer_values[VALUE_COUNT];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < VALUE_COUNT; ++i) {
    double magnitude = (i == 0u)
                           ? LARGE_VALUE
                           : ((i == VALUE_COUNT - 1u)
                                  ? -LARGE_VALUE
                                  : (double)(base + (uint32_t)i) * VALUE_STEP);

    values[i] = magnitude;
    float_values[i] = (float)magnitude;
    integer_values[i] = (int64_t)(base + (uint32_t)i) * INTEGER_STEP;
  }

  uint32_t float_bit_pattern = 0u;
  float float_sum = sum_values_with_compensated_f32(float_values, VALUE_COUNT);

  memcpy(&float_bit_pattern, &float_sum, sizeof(float_bit_pattern));

  uint64_t mixed_value =
      compute_bit_pattern_f64(
          sum_values_by_naive_loop_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(sum_values_with_kahan_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(
          sum_values_with_neumaier_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(sum_values_with_klein_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(
          sum_values_with_two_sum_eft_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(
          sum_values_with_fast_two_sum_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(
          sum_values_with_pairwise_iteration_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(
          sum_values_with_pairwise_recursion_f64(values, VALUE_COUNT)) ^
      compute_bit_pattern_f64(
          sum_values_with_kahan_unrolled_by_two_f64(values, VALUE_COUNT)) ^
      (uint64_t)float_bit_pattern ^
      (uint64_t)sum_values_exactly_i64(integer_values, VALUE_COUNT);

  return (int)((mixed_value ^ (mixed_value >> 32u)) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
