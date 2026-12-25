// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 32u
#define ALPHA_Q16 62943u
#define BETA_Q16 26072u
#define EXIT_CODE_MASK 0x7fu
#define MILLI_TENTH_DB_PER_LOG2_MAGNITUDE 60206u
#define Q16_TIMES_THOUSAND 65536000u

/*
 * Returns the absolute value of value as an unsigned 32-bit integer, without
 * branching.
 */
static uint32_t compute_absolute_value_as_u32(int32_t value) {
  uint32_t unsigned_value = (uint32_t)value;
  uint32_t sign_mask = 0u - (unsigned_value >> 31u);

  return (unsigned_value ^ sign_mask) + (unsigned_value >> 31u);
}

/*
 * Estimates the hypotenuse of (x, y) with alpha max plus beta min in Q16.16
 * fixed point. Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_basic_q16(int32_t x, int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;
  uint64_t estimate = (uint64_t)larger_absolute * ALPHA_Q16 +
                      (uint64_t)smaller_absolute * BETA_Q16;

  return (uint32_t)(estimate >> 16u);
}

/*
 * Estimates the hypotenuse of (x, y) with alpha max plus beta min approximated
 * by shifts 1/4 and 1/8. Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_with_shift_1_3_8(int32_t x,
                                                               int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;

  return larger_absolute + (smaller_absolute >> 2u) + (smaller_absolute >> 3u);
}

/*
 * Estimates the hypotenuse of (x, y) with shifted alpha and beta terms.
 * Returns the estimate.
 */
uint32_t
estimate_hypot_by_alpha_max_beta_min_with_shift_15_16_15_32(int32_t x,
                                                            int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;
  uint64_t shifted_sum =
      (uint64_t)larger_absolute - (uint64_t)(larger_absolute >> 4u) +
      ((uint64_t)smaller_absolute >> 1u) - ((uint64_t)smaller_absolute >> 5u);

  return (uint32_t)shifted_sum;
}

/*
 * Estimates the hypotenuse of (x, y) with unbiased coefficients 7/8 and 1/2.
 * Returns the estimate, never less than the larger absolute value.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_unbiased_7_8_1_2(int32_t x,
                                                               int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;
  uint64_t alternate_estimate =
      ((uint64_t)larger_absolute * 7u + (uint64_t)smaller_absolute * 4u) >> 3u;

  return alternate_estimate > (uint64_t)larger_absolute
             ? (uint32_t)alternate_estimate
             : larger_absolute;
}

/*
 * Estimates the hypotenuse of (x, y) after sorting the absolute values without
 * branching. Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_branchless_sort(int32_t x,
                                                              int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t swap_mask = 0u - (uint32_t)(absolute_x < absolute_y);
  uint32_t xor_difference = (absolute_x ^ absolute_y) & swap_mask;
  uint32_t larger_absolute = absolute_x ^ xor_difference;
  uint32_t smaller_absolute = absolute_y ^ xor_difference;
  uint64_t estimate = (uint64_t)larger_absolute * ALPHA_Q16 +
                      (uint64_t)smaller_absolute * BETA_Q16;

  return (uint32_t)(estimate >> 16u);
}

/*
 * Estimates the hypotenuse of (x, y) by taking the largest of three linear
 * candidates. Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_three_piece(int32_t x,
                                                          int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;
  uint64_t candidate_0 = (uint64_t)larger_absolute;
  uint64_t candidate_1 = ((uint64_t)larger_absolute * 61717u +
                          (uint64_t)smaller_absolute * 24445u) >>
                         16u;
  uint64_t candidate_2 = ((uint64_t)larger_absolute * 54596u +
                          (uint64_t)smaller_absolute * 38160u) >>
                         16u;
  uint64_t best_candidate =
      candidate_0 >= candidate_1 ? candidate_0 : candidate_1;

  best_candidate = best_candidate >= candidate_2 ? best_candidate : candidate_2;
  return (uint32_t)best_candidate;
}

/*
 * Estimates the hypotenuse of (x, y), choosing coefficients by whether the
 * smaller value is at most half the larger one. Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_octant_split(int32_t x,
                                                           int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;
  uint64_t estimate = (smaller_absolute <= (larger_absolute >> 1u))
                          ? (((uint64_t)larger_absolute * 64627u +
                              (uint64_t)smaller_absolute * 15994u) >>
                             16u)
                          : (((uint64_t)larger_absolute * 57644u +
                              (uint64_t)smaller_absolute * 35107u) >>
                             16u);

  return (uint32_t)estimate;
}

/*
 * Estimates the length of the 3D vector (x, y, z) by sorting the absolute
 * values and weighting them. Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_3d_sorted(int32_t x, int32_t y,
                                                        int32_t z) {
  uint32_t largest_absolute = compute_absolute_value_as_u32(x);
  uint32_t middle_absolute = compute_absolute_value_as_u32(y);
  uint32_t smallest_absolute = compute_absolute_value_as_u32(z);

  if (largest_absolute < middle_absolute) {
    uint32_t swapped_value = largest_absolute;

    largest_absolute = middle_absolute;
    middle_absolute = swapped_value;
  }

  if (middle_absolute < smallest_absolute) {
    uint32_t swapped_value = middle_absolute;

    middle_absolute = smallest_absolute;
    smallest_absolute = swapped_value;
  }

  if (largest_absolute < middle_absolute) {
    uint32_t swapped_value = largest_absolute;

    largest_absolute = middle_absolute;
    middle_absolute = swapped_value;
  }

  uint64_t estimate = (uint64_t)largest_absolute * 61591u +
                      (uint64_t)middle_absolute * 26072u +
                      (uint64_t)smallest_absolute * 15913u;

  return (uint32_t)(estimate >> 16u);
}

/*
 * Estimates the hypotenuse of (x, y) on 64-bit unsigned values with shifted
 * terms. Returns the estimate.
 */
uint64_t estimate_hypot_by_alpha_max_beta_min_u64_wide(uint64_t x, uint64_t y) {
  uint64_t larger_value = x >= y ? x : y;
  uint64_t smaller_value = x >= y ? y : x;

  return larger_value - (larger_value >> 4u) + (smaller_value >> 1u) -
         (smaller_value >> 5u);
}

/*
 * Estimates the hypotenuse of (x, y) as an upper bound on its true value.
 * Returns the estimate.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_upper_bound(int32_t x,
                                                          int32_t y) {
  uint32_t absolute_x = compute_absolute_value_as_u32(x);
  uint32_t absolute_y = compute_absolute_value_as_u32(y);
  uint32_t larger_absolute = absolute_x >= absolute_y ? absolute_x : absolute_y;
  uint32_t smaller_absolute =
      absolute_x >= absolute_y ? absolute_y : absolute_x;

  /* alpha = 1 and beta = sqrt(2) - 1 guarantee the estimate is at least
   * hypot(x, y). */
  uint64_t estimate = (uint64_t)larger_absolute +
                      (((uint64_t)smaller_absolute * 27146u + 65535u) >> 16u);

  return (uint32_t)estimate;
}

/*
 * Estimates the hypotenuse of each (x, y) pair and sums the results.
 * Returns the sum of the estimates.
 */
uint32_t estimate_hypot_by_alpha_max_beta_min_batch_struct_of_arrays(
    const int32_t *x_values, const int32_t *y_values, size_t count) {
  uint32_t total_estimate = 0u;

  for (size_t i = 0u; i < count; ++i) {
    total_estimate += estimate_hypot_by_alpha_max_beta_min_branchless_sort(
        x_values[i], y_values[i]);
  }

  return total_estimate;
}

/*
 * Returns the signal level of the I/Q sample (x, y) in tenths of a decibel
 * relative to magnitude 1. The magnitude comes from the basic Q16 estimate, and
 * log2 uses its bit position plus a linear fraction. Returns 0 for a zero
 * magnitude.
 */
uint32_t estimate_iq_signal_level_tenth_db_by_log2(int32_t x, int32_t y) {
  uint32_t magnitude = estimate_hypot_by_alpha_max_beta_min_basic_q16(x, y);
  uint32_t integer_log2 = 0u;

  if (magnitude == 0u) {
    return 0u;
  }

  while (integer_log2 < 31u && (magnitude >> (integer_log2 + 1u)) != 0u) {
    integer_log2 += 1u;
  }

  uint32_t power_of_two = 1u << integer_log2;
  uint32_t fraction_q16 =
      (uint32_t)(((uint64_t)(magnitude - power_of_two) << 16u) >> integer_log2);
  uint64_t log2_q16 = ((uint64_t)integer_log2 << 16u) + fraction_q16;

  return (uint32_t)((log2_q16 * MILLI_TENTH_DB_PER_LOG2_MAGNITUDE) /
                    Q16_TIMES_THOUSAND);
}

/*
 * Runs each alpha max plus beta min variant on generated coordinates.
 * Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  int32_t x_values[VALUE_COUNT];
  int32_t y_values[VALUE_COUNT];
  int32_t base = argc + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < VALUE_COUNT; ++i) {
    x_values[i] = (base * 17 + (int32_t)i * 29) * 13 - 2000;
    y_values[i] = (base * 11 - (int32_t)i * 41) * 19 + 1500;
  }

  int32_t x = x_values[0];
  int32_t y = y_values[0];
  int32_t z = x_values[1] ^ y_values[1];
  uint32_t mixed_value =
      estimate_hypot_by_alpha_max_beta_min_basic_q16(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_with_shift_1_3_8(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_with_shift_15_16_15_32(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_unbiased_7_8_1_2(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_branchless_sort(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_three_piece(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_octant_split(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_3d_sorted(x, y, z) ^
      (uint32_t)estimate_hypot_by_alpha_max_beta_min_u64_wide(
          (uint64_t)(uint32_t)x << 12u, (uint64_t)(uint32_t)y << 12u) ^
      estimate_hypot_by_alpha_max_beta_min_upper_bound(x, y) ^
      estimate_hypot_by_alpha_max_beta_min_batch_struct_of_arrays(
          x_values, y_values, VALUE_COUNT);

  uint32_t iq_signal_level_tenth_db =
      estimate_iq_signal_level_tenth_db_by_log2(x, y);

  return (int)((mixed_value ^ iq_signal_level_tenth_db) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
