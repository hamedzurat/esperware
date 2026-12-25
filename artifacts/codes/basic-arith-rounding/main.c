// @esw signed libc float char
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define EXPONENT_BIAS 1023
#define Q16_ONE 65536

/*
 * Reinterprets a 64-bit pattern as a double with the same bits.
 * Returns the double.
 */
static double bits_to_double(uint64_t bit_pattern) {
  double value = 0.0;
  memcpy(&value, &bit_pattern, sizeof(value));
  return value;
}

/*
 * Reinterprets a double as a 64-bit pattern with the same bits.
 * Returns the bit pattern.
 */
static uint64_t double_to_bits(double value) {
  uint64_t bit_pattern = 0u;
  memcpy(&bit_pattern, &value, sizeof(bit_pattern));
  return bit_pattern;
}

/*
 * Rounds a double toward zero by clearing its fraction bits.
 * Returns the truncated value.
 */
double round_truncate_double(double value) {
  uint64_t bit_pattern = double_to_bits(value);
  int64_t exponent = (int64_t)((bit_pattern >> 52u) & 0x7ffu) - EXPONENT_BIAS;

  if (exponent < 0) {
    return bits_to_double(bit_pattern & 0x8000000000000000ull);
  }

  if (exponent >= 52) {
    return value;
  }

  uint64_t fraction_mask = (1ull << (unsigned)(52 - exponent)) - 1ull;
  return bits_to_double(bit_pattern & ~fraction_mask);
}

/*
 * Rounds a double toward negative infinity.
 * Returns the rounded value.
 */
double round_floor_double(double value) {
  double truncated = round_truncate_double(value);
  return (value < truncated) ? (truncated - 1.0) : truncated;
}

/*
 * Rounds a double toward positive infinity.
 * Returns the rounded value.
 */
double round_ceil_double(double value) {
  double truncated = round_truncate_double(value);
  return (value > truncated) ? (truncated + 1.0) : truncated;
}

/*
 * Rounds a double to the nearest integer, sending ties to the even neighbor.
 * Returns the rounded value.
 */
double round_nearest_even_double(double value) {
  uint64_t bit_pattern = double_to_bits(value);
  int64_t exponent = (int64_t)((bit_pattern >> 52u) & 0x7ffu) - EXPONENT_BIAS;

  if (exponent >= 52) {
    return value;
  }

  if (exponent < -1) {
    return bits_to_double(bit_pattern & 0x8000000000000000ull);
  }

  if (exponent == -1) {
    uint64_t mantissa = bit_pattern & 0x000fffffffffffffull;

    if (mantissa == 0u) {
      return bits_to_double(bit_pattern & 0x8000000000000000ull);
    }

    return bits_to_double((bit_pattern & 0x8000000000000000ull) |
                          0x3ff0000000000000ull);
  }

  uint64_t least_significant_bit = 1ull << (unsigned)(52 - exponent);
  uint64_t half_unit = least_significant_bit >> 1u;
  uint64_t fraction_mask = least_significant_bit - 1ull;
  uint64_t fraction = bit_pattern & fraction_mask;
  uint64_t rounded_bits = bit_pattern & ~fraction_mask;

  if (fraction > half_unit ||
      (fraction == half_unit && (rounded_bits & least_significant_bit) != 0u)) {
    rounded_bits += least_significant_bit;
  }

  return bits_to_double(rounded_bits);
}

/*
 * Rounds a double to the nearest integer, sending ties away from zero.
 * Returns the rounded value.
 */
double round_nearest_away_double(double value) {
  double truncated = round_truncate_double(value);
  double fraction = value >= 0.0 ? (value - truncated) : (truncated - value);

  if (fraction >= 0.5) {
    return value >= 0.0 ? (truncated + 1.0) : (truncated - 1.0);
  }

  return truncated;
}

/*
 * Rounds a double to the nearest integer, sending ties toward positive
 * infinity. Returns the rounded value.
 */
double round_nearest_up_double(double value) {
  return round_floor_double(value + 0.5);
}

/*
 * Rounds a double to the nearest integer, sending ties to the odd neighbor.
 * Returns the rounded value.
 */
double round_ties_to_odd_double(double value) {
  uint64_t bit_pattern = double_to_bits(value);
  int64_t exponent = (int64_t)((bit_pattern >> 52u) & 0x7ffu) - EXPONENT_BIAS;

  if (exponent >= 52) {
    return value;
  }

  if (exponent < -1) {
    return bits_to_double(bit_pattern & 0x8000000000000000ull);
  }

  if (exponent == -1) {
    return bits_to_double((bit_pattern & 0x8000000000000000ull) |
                          0x3ff0000000000000ull);
  }

  uint64_t least_significant_bit = 1ull << (unsigned)(52 - exponent);
  uint64_t half_unit = least_significant_bit >> 1u;
  uint64_t fraction_mask = least_significant_bit - 1ull;
  uint64_t fraction = bit_pattern & fraction_mask;
  uint64_t rounded_bits = bit_pattern & ~fraction_mask;

  if (fraction > half_unit ||
      (fraction == half_unit && (rounded_bits & least_significant_bit) == 0u)) {
    rounded_bits += least_significant_bit;
  }

  return bits_to_double(rounded_bits);
}

/*
 * Rounds a Q16 value to an integer, rounding up when its fraction exceeds a
 * threshold derived from seed. Returns the rounded integer.
 */
int32_t round_stochastic_q16(int32_t value_q16, uint32_t seed) {
  uint32_t unsigned_value = (uint32_t)value_q16;
  uint32_t fraction = unsigned_value & 0xffffu;
  uint32_t threshold = (seed * 2654435761u) & 0xffffu;
  int32_t integer_part = (int32_t)(unsigned_value >> 16u);

  if ((unsigned_value >> 31u) != 0u) {
    integer_part = (int32_t)(unsigned_value >> 16u) - Q16_ONE;
  }

  return integer_part + (fraction > threshold ? 1 : 0);
}

/*
 * Rounds a Q16 value toward negative infinity without branches.
 * Returns the integer part.
 */
int32_t round_floor_q16_branchless(int32_t value_q16) {
  uint32_t unsigned_value = (uint32_t)value_q16;
  uint32_t sign_mask = 0u - (unsigned_value >> 31u);

  return (int32_t)((unsigned_value >> 16u) | (sign_mask & 0xffff0000u));
}

/*
 * Rounds a Q16 value toward positive infinity without branches.
 * Returns the integer part.
 */
int32_t round_ceil_q16_branchless(int32_t value_q16) {
  uint32_t unsigned_value = (uint32_t)value_q16 + 0x0000ffffu;
  uint32_t sign_mask = 0u - (unsigned_value >> 31u);

  return (int32_t)((unsigned_value >> 16u) | (sign_mask & 0xffff0000u));
}

/*
 * Divides two signed 32-bit values and rounds the quotient to the nearest
 * integer, ties away from zero. Returns the rounded quotient, or 0 when the
 * denominator is 0.
 */
int32_t round_divide_nearest_i32(int32_t numerator, int32_t denominator) {
  if (denominator == 0) {
    return 0;
  }

  uint32_t is_quotient_negative =
      (uint32_t)((numerator < 0) != (denominator < 0));
  uint32_t numerator_magnitude =
      numerator < 0 ? 0u - (uint32_t)numerator : (uint32_t)numerator;
  uint32_t denominator_magnitude =
      denominator < 0 ? 0u - (uint32_t)denominator : (uint32_t)denominator;
  uint32_t quotient = (numerator_magnitude + (denominator_magnitude >> 1u)) /
                      denominator_magnitude;

  return is_quotient_negative ? (int32_t)(0u - quotient) : (int32_t)quotient;
}

/*
 * Rounds value to the nearest multiple, sending halves up.
 * Returns the rounded value, or value unchanged when multiple is 0.
 */
uint32_t round_to_multiple_u32(uint32_t value, uint32_t multiple) {
  if (multiple == 0u) {
    return value;
  }

  uint32_t remainder = value % multiple;
  uint32_t half_multiple = multiple >> 1u;

  return remainder >= half_multiple ? (value + (multiple - remainder))
                                    : (value - remainder);
}

/*
 * Runs every rounding variant on the same generated inputs and combines the
 * results. Returns an exit code derived from the combined value and the first
 * byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t input_seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  double x_value = ((double)(int32_t)(input_seed * 73u - 1000u)) / 8.0 + 0.5;
  double y_value = -((double)(int32_t)(input_seed * 37u)) / 4.0 + 0.25;
  int32_t value_q16 = (int32_t)((input_seed * 1337u) ^ 0xfff00000u);

  uint64_t float_checksum = double_to_bits(round_truncate_double(x_value)) ^
                            double_to_bits(round_floor_double(y_value)) ^
                            double_to_bits(round_ceil_double(y_value)) ^
                            double_to_bits(round_nearest_even_double(x_value)) ^
                            double_to_bits(round_nearest_away_double(x_value)) ^
                            double_to_bits(round_nearest_up_double(y_value)) ^
                            double_to_bits(round_ties_to_odd_double(x_value));

  uint32_t integer_checksum =
      (uint32_t)round_stochastic_q16(value_q16, input_seed) ^
      (uint32_t)round_floor_q16_branchless(value_q16) ^
      (uint32_t)round_ceil_q16_branchless(value_q16) ^
      (uint32_t)round_divide_nearest_i32((int32_t)input_seed * 19 - 50, 7) ^
      round_to_multiple_u32(input_seed * 41u, 16u);

  uint32_t checksum =
      (uint32_t)(float_checksum ^ (float_checksum >> 32u)) ^ integer_checksum;

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
