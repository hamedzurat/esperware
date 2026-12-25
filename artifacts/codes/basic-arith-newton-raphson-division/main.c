// @esw loop signed array libc float char bits
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define EXPONENT_BIAS 1023
#define SEED_TABLE_SIZE 16
#define NUMERATOR_COUNT 32u

/*
 * Shifts value left until its top bit is set, and stores the number of shifts
 * in shift_out. Returns the normalized value.
 */
static uint32_t normalize_u32(uint32_t value, unsigned *shift_out) {
  unsigned shift_count = 0u;
  uint32_t normalized_value = value;

  while ((normalized_value & 0x80000000u) == 0u) {
    normalized_value <<= 1u;
    ++shift_count;
  }

  *shift_out = shift_count;
  return normalized_value;
}

/*
 * Estimates the reciprocal of a Q16 divisor with six Newton-Raphson steps in
 * fixed-point arithmetic. Returns the Q16 reciprocal, or 0 when the divisor is
 * 0.
 */
uint32_t reciprocal_newton_raphson_q16_fixed(uint32_t divisor_q16) {
  if (divisor_q16 == 0u) {
    return 0u;
  }

  uint32_t estimate = 0x00008000u;
  uint64_t fixed_two = (uint64_t)2u << 16u;

  for (unsigned i = 0u; i < 6u; ++i) {
    uint64_t divisor_times_estimate =
        ((uint64_t)divisor_q16 * (uint64_t)estimate) >> 16u;
    uint64_t correction_factor = fixed_two - divisor_times_estimate;

    estimate = (uint32_t)(((uint64_t)estimate * correction_factor) >> 16u);
  }

  return estimate;
}

/*
 * Estimates the reciprocal of a Q30 divisor with six Newton-Raphson steps,
 * starting from 1.0. Returns the Q30 reciprocal, or 0 when the divisor is 0.
 */
uint32_t reciprocal_newton_raphson_q30_fixed(uint32_t divisor_q30) {
  if (divisor_q30 == 0u) {
    return 0u;
  }

  uint32_t estimate = 1u << 30u;
  uint64_t fixed_two = (uint64_t)2u << 30u;

  for (unsigned i = 0u; i < 6u; ++i) {
    uint64_t divisor_times_estimate =
        ((uint64_t)divisor_q30 * (uint64_t)estimate) >> 30u;
    uint64_t correction_factor = fixed_two - divisor_times_estimate;

    estimate = (uint32_t)(((uint64_t)estimate * correction_factor) >> 30u);
  }

  return estimate;
}

/*
 * Estimates the reciprocal of a Q30 divisor with three Newton-Raphson steps
 * from a 16-entry seed table. Returns the Q30 reciprocal.
 */
uint32_t reciprocal_newton_raphson_q30_lut_seed(uint32_t divisor_q30) {
  const uint32_t seed_table[SEED_TABLE_SIZE] = {
      2080374784u, 1953433757u, 1841100770u, 1740996401u,
      1651249828u, 1570316827u, 1496972540u, 1430164195u,
      1369062357u, 1312979541u, 1261296839u, 1213537806u,
      1169270182u, 1128120780u, 1089763195u, 1053914084u};
  unsigned table_index = (divisor_q30 >> 26u) & 0xfu;
  uint32_t estimate = seed_table[table_index];
  uint64_t fixed_two = (uint64_t)2u << 30u;

  for (unsigned i = 0u; i < 3u; ++i) {
    uint64_t divisor_times_estimate =
        ((uint64_t)divisor_q30 * (uint64_t)estimate) >> 30u;
    uint64_t correction_factor = fixed_two - divisor_times_estimate;

    estimate = (uint32_t)(((uint64_t)estimate * correction_factor) >> 30u);
  }

  return estimate;
}

/*
 * Estimates the reciprocal of a Q30 divisor with four Newton-Raphson steps from
 * a linear seed. Returns the Q30 reciprocal.
 */
uint32_t reciprocal_newton_raphson_q30_linear_seed(uint32_t divisor_q30) {
  // 48/17 - 32/17 * d for d in [0.5, 1.0) scaled to Q30.
  const uint64_t seed_intercept = 3031523834u;
  const uint64_t seed_slope = 2021015889u;
  uint32_t estimate = (uint32_t)(seed_intercept -
                                 ((seed_slope * (uint64_t)divisor_q30) >> 30u));
  uint64_t fixed_two = (uint64_t)2u << 30u;

  for (unsigned i = 0u; i < 4u; ++i) {
    uint64_t divisor_times_estimate =
        ((uint64_t)divisor_q30 * (uint64_t)estimate) >> 30u;
    uint64_t correction_factor = fixed_two - divisor_times_estimate;

    estimate = (uint32_t)(((uint64_t)estimate * correction_factor) >> 30u);
  }

  return estimate;
}

/*
 * Estimates the reciprocal of a Q30 divisor with Newton-Raphson steps, stopping
 * when the estimate stops changing. Returns the Q30 reciprocal, or 0 when the
 * divisor is 0.
 */
uint32_t reciprocal_newton_raphson_q30_early_exit(uint32_t divisor_q30) {
  if (divisor_q30 == 0u) {
    return 0u;
  }

  uint32_t estimate = 1u << 30u;
  uint64_t fixed_two = (uint64_t)2u << 30u;

  for (unsigned i = 0u; i < 12u; ++i) {
    uint64_t divisor_times_estimate =
        ((uint64_t)divisor_q30 * (uint64_t)estimate) >> 30u;
    uint64_t correction_factor = fixed_two - divisor_times_estimate;
    uint32_t next_estimate =
        (uint32_t)(((uint64_t)estimate * correction_factor) >> 30u);

    if (next_estimate == estimate) {
      break;
    }

    estimate = next_estimate;
  }

  return estimate;
}

/*
 * Divides numerator by divisor using a Q30 reciprocal, then corrects the
 * quotient by stepping up or down. Returns the quotient, or 0 when the divisor
 * is 0.
 */
uint32_t divide_u32_by_reciprocal_newton_raphson(uint32_t numerator,
                                                 uint32_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  unsigned shift = 0u;
  uint32_t normalized_divisor = normalize_u32(divisor, &shift);
  uint32_t divisor_q30 = normalized_divisor >> 2u;
  uint32_t reciprocal = reciprocal_newton_raphson_q30_linear_seed(divisor_q30);
  uint64_t quotient =
      ((uint64_t)numerator * (uint64_t)reciprocal) >> (62u - shift);
  uint64_t product = quotient * (uint64_t)divisor;

  while (product > (uint64_t)numerator) {
    --quotient;
    product -= (uint64_t)divisor;
  }

  while ((uint64_t)numerator - product >= (uint64_t)divisor) {
    ++quotient;
    product += (uint64_t)divisor;
  }

  return (uint32_t)quotient;
}

/*
 * Divides two Q30 values with Goldschmidt iteration, scaling the numerator and
 * divisor by the same factor. Returns the scaled numerator, which converges to
 * the Q30 quotient.
 */
uint32_t divide_goldschmidt_q30(uint32_t numerator_q30, uint32_t divisor_q30) {
  uint64_t scaled_numerator = (uint64_t)numerator_q30;
  uint64_t scaled_divisor = (uint64_t)divisor_q30;
  uint64_t fixed_two = (uint64_t)2u << 30u;

  for (unsigned i = 0u; i < 6u; ++i) {
    uint64_t correction_factor = fixed_two - scaled_divisor;

    scaled_numerator = (scaled_numerator * correction_factor) >> 30u;
    scaled_divisor = (scaled_divisor * correction_factor) >> 30u;
  }

  return (uint32_t)scaled_numerator;
}

/*
 * Divides two 32-bit values with a double reciprocal refined by six
 * Newton-Raphson steps. Returns the truncated quotient, or 0 when the divisor
 * is 0.
 */
uint32_t divide_double_newton_raphson_basic(uint32_t numerator,
                                            uint32_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  double numerator_double = (double)numerator;
  double divisor_double = (double)divisor;
  uint64_t divisor_bits = 0u;
  memcpy(&divisor_bits, &divisor_double, sizeof(divisor_bits));

  int64_t exponent = (int64_t)((divisor_bits >> 52u) & 0x7ffu) - EXPONENT_BIAS;
  uint64_t normalized_bits =
      (divisor_bits & 0x000fffffffffffffull) | 0x3fe0000000000000ull;
  double normalized_divisor = 0.0;
  memcpy(&normalized_divisor, &normalized_bits, sizeof(normalized_divisor));

  double estimate = 1.5;

  for (unsigned i = 0u; i < 6u; ++i) {
    estimate = estimate * (2.0 - normalized_divisor * estimate);
  }

  uint64_t estimate_bits = 0u;
  memcpy(&estimate_bits, &estimate, sizeof(estimate_bits));

  uint64_t new_exponent =
      (uint64_t)((int64_t)((estimate_bits >> 52u) & 0x7ffu) - exponent - 1);
  estimate_bits =
      (estimate_bits & 0x800fffffffffffffull) | (new_exponent << 52u);

  double reciprocal = 0.0;
  memcpy(&reciprocal, &estimate_bits, sizeof(reciprocal));
  return (uint32_t)(numerator_double * reciprocal);
}

/*
 * Divides two 32-bit values with a double reciprocal, using a linear seed and
 * four Newton-Raphson steps. Returns the truncated quotient, or 0 when the
 * divisor is 0.
 */
uint32_t divide_double_newton_raphson_linear_seed(uint32_t numerator,
                                                  uint32_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  double numerator_double = (double)numerator;
  double divisor_double = (double)divisor;
  uint64_t divisor_bits = 0u;
  memcpy(&divisor_bits, &divisor_double, sizeof(divisor_bits));

  int64_t exponent = (int64_t)((divisor_bits >> 52u) & 0x7ffu) - EXPONENT_BIAS;
  uint64_t normalized_bits =
      (divisor_bits & 0x000fffffffffffffull) | 0x3fe0000000000000ull;
  double normalized_divisor = 0.0;
  memcpy(&normalized_divisor, &normalized_bits, sizeof(normalized_divisor));

  double estimate = (48.0 / 17.0) - (32.0 / 17.0) * normalized_divisor;

  for (unsigned i = 0u; i < 4u; ++i) {
    estimate = estimate * (2.0 - normalized_divisor * estimate);
  }

  uint64_t estimate_bits = 0u;
  memcpy(&estimate_bits, &estimate, sizeof(estimate_bits));

  uint64_t new_exponent =
      (uint64_t)((int64_t)((estimate_bits >> 52u) & 0x7ffu) - exponent - 1);
  estimate_bits =
      (estimate_bits & 0x800fffffffffffffull) | (new_exponent << 52u);

  double reciprocal = 0.0;
  memcpy(&reciprocal, &estimate_bits, sizeof(reciprocal));
  return (uint32_t)(numerator_double * reciprocal);
}

/*
 * Divides two 32-bit values with a double reciprocal, using a linear seed and
 * four unrolled Newton-Raphson steps. Returns the truncated quotient, or 0 when
 * the divisor is 0.
 */
uint32_t divide_double_newton_raphson_unrolled(uint32_t numerator,
                                               uint32_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  double divisor_double = (double)divisor;
  uint64_t divisor_bits = 0u;
  memcpy(&divisor_bits, &divisor_double, sizeof(divisor_bits));

  int64_t exponent = (int64_t)((divisor_bits >> 52u) & 0x7ffu) - EXPONENT_BIAS;
  uint64_t normalized_bits =
      (divisor_bits & 0x000fffffffffffffull) | 0x3fe0000000000000ull;
  double normalized_divisor = 0.0;
  memcpy(&normalized_divisor, &normalized_bits, sizeof(normalized_divisor));

  double estimate = (48.0 / 17.0) - (32.0 / 17.0) * normalized_divisor;
  estimate *= (2.0 - normalized_divisor * estimate);
  estimate *= (2.0 - normalized_divisor * estimate);
  estimate *= (2.0 - normalized_divisor * estimate);
  estimate *= (2.0 - normalized_divisor * estimate);

  uint64_t estimate_bits = 0u;
  memcpy(&estimate_bits, &estimate, sizeof(estimate_bits));

  uint64_t new_exponent =
      (uint64_t)((int64_t)((estimate_bits >> 52u) & 0x7ffu) - exponent - 1);
  estimate_bits =
      (estimate_bits & 0x800fffffffffffffull) | (new_exponent << 52u);

  double reciprocal = 0.0;
  memcpy(&reciprocal, &estimate_bits, sizeof(reciprocal));
  return (uint32_t)((double)numerator * reciprocal);
}

/*
 * Divides each numerator by one constant divisor, sharing a single reciprocal
 * estimate. Returns the sum of the quotients, or 0 when the divisor is 0.
 */
uint32_t divide_batch_by_constant_divisor(const uint32_t *numerators,
                                          size_t count, uint32_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  unsigned shift = 0u;
  uint32_t normalized_divisor = normalize_u32(divisor, &shift);
  uint32_t reciprocal =
      reciprocal_newton_raphson_q30_linear_seed(normalized_divisor >> 2u);
  unsigned right_shift = 62u - shift;
  uint32_t quotient_sum = 0u;

  for (size_t i = 0u; i < count; ++i) {
    uint64_t quotient =
        ((uint64_t)numerators[i] * (uint64_t)reciprocal) >> right_shift;
    uint64_t product = quotient * (uint64_t)divisor;

    if (product > (uint64_t)numerators[i]) {
      --quotient;
    } else if ((uint64_t)numerators[i] - product >= (uint64_t)divisor) {
      ++quotient;
    }

    quotient_sum += (uint32_t)quotient;
  }

  return quotient_sum;
}

/*
 * Runs every reciprocal and division variant on the same generated inputs and
 * combines the results. Returns an exit code derived from the combined value
 * and the first byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t numerators[NUMERATOR_COUNT];
  uint32_t input_seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < NUMERATOR_COUNT; ++i) {
    numerators[i] = (input_seed + (uint32_t)i * 97u) * 1664525u + 1013904223u;
  }

  uint32_t divisor_q16 = 0x0000c000u + ((input_seed * 37u) & 0x3fffu);
  uint32_t divisor_q30 = (1u << 29u) + ((input_seed * 8191u) & 0x1fffffffu);
  uint32_t numerator_q30 = (1u << 28u) + ((input_seed * 4093u) & 0x0fffffffu);
  uint32_t numerator = numerators[0];
  uint32_t divisor = (input_seed * 13u) % 997u + 17u;

  uint32_t checksum =
      reciprocal_newton_raphson_q16_fixed(divisor_q16) ^
      reciprocal_newton_raphson_q30_fixed(divisor_q30) ^
      reciprocal_newton_raphson_q30_lut_seed(divisor_q30) ^
      reciprocal_newton_raphson_q30_linear_seed(divisor_q30) ^
      reciprocal_newton_raphson_q30_early_exit(divisor_q30) ^
      divide_u32_by_reciprocal_newton_raphson(numerator, divisor) ^
      divide_goldschmidt_q30(numerator_q30, divisor_q30) ^
      divide_double_newton_raphson_basic(numerator, divisor) ^
      divide_double_newton_raphson_linear_seed(numerator, divisor) ^
      divide_double_newton_raphson_unrolled(numerator, divisor) ^
      divide_batch_by_constant_divisor(numerators, NUMERATOR_COUNT, divisor);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
