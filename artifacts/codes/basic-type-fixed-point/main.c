// @esw loop array char
#include <stdint.h>

#define FRACTION_BITS 16
#define ROUNDING_HALF 0x8000u
#define VALUE_COUNT 16
#define SEED_MULTIPLIER 977u
#define EXIT_CODE_MASK 0x7fu

/*
 * Multiplies two fixed-point values by widening to 64 bits. Returns the
 * truncated product.
 */
uint32_t fixed_point_multiply_widening(uint32_t left, uint32_t right) {
  uint64_t wide_product = (uint64_t)left * (uint64_t)right;

  return (uint32_t)(wide_product >> FRACTION_BITS);
}

/*
 * Multiplies two fixed-point values by widening to 64 bits. Returns the product
 * rounded to nearest.
 */
uint32_t fixed_point_multiply_rounded(uint32_t left, uint32_t right) {
  uint64_t wide_product = (uint64_t)left * (uint64_t)right;

  return (uint32_t)((wide_product + ROUNDING_HALF) >> FRACTION_BITS);
}

/*
 * Divides two fixed-point values by widening the dividend. Returns the
 * truncated quotient.
 */
uint32_t fixed_point_divide_widening(uint32_t dividend, uint32_t divisor) {
  uint64_t wide_dividend = (uint64_t)dividend << FRACTION_BITS;

  // Setting the low bit keeps the divisor nonzero.
  return (uint32_t)(wide_dividend / (uint64_t)(divisor | 1u));
}

/*
 * Multiplies two fixed-point values by splitting each into 16-bit halves.
 * Returns the truncated product.
 */
uint32_t fixed_point_multiply_split_halves(uint32_t left, uint32_t right) {
  uint32_t left_high = left >> FRACTION_BITS;
  uint32_t left_low = left & 0xffffu;
  uint32_t right_high = right >> FRACTION_BITS;
  uint32_t right_low = right & 0xffffu;
  uint32_t high_product = (left_high * right_high) << FRACTION_BITS;
  uint32_t middle_product = left_high * right_low + left_low * right_high;
  uint32_t low_product = (left_low * right_low) >> FRACTION_BITS;

  return high_product + middle_product + low_product;
}

/*
 * Multiplies value by three quarters using shifts. Returns the truncated
 * product.
 */
uint32_t fixed_point_multiply_by_three_quarters(uint32_t value) {
  return (value >> 1) + (value >> 2);
}

/*
 * Converts an integer to fixed point. Returns the fixed-point value.
 */
uint32_t fixed_point_from_int(uint32_t value) { return value << FRACTION_BITS; }

/*
 * Converts a fixed-point value to an integer, rounded to nearest. Returns the
 * integer.
 */
uint32_t fixed_point_to_int_rounded(uint32_t value) {
  return (value + ROUNDING_HALF) >> FRACTION_BITS;
}

/*
 * Adds two fixed-point values, clamping the sum to UINT32_MAX instead of
 * wrapping around. Returns the clamped sum.
 */
uint32_t fixed_point_saturating_add(uint32_t left, uint32_t right) {
  uint64_t wide_sum = (uint64_t)left + (uint64_t)right;

  if (wide_sum > UINT32_MAX) {
    return UINT32_MAX;
  }

  return (uint32_t)wide_sum;
}

/*
 * Runs every fixed-point operation over generated values. Returns an exit code
 * derived from the checksum.
 */
int main(int argc, char **argv) {
  uint32_t argument_count = (uint32_t)argc;
  uint32_t seed = (uint32_t)(unsigned char)argv[0][0];
  uint32_t values[VALUE_COUNT];

  for (uint32_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = fixed_point_from_int(i + argument_count) +
                ((seed + i * SEED_MULTIPLIER) & 0xffffu);
  }

  uint32_t checksum = 0;

  for (uint32_t i = 0; i < VALUE_COUNT - 1; ++i) {
    uint32_t current_value = values[i];
    uint32_t next_value = values[i + 1];

    checksum += fixed_point_multiply_widening(current_value, next_value);
    checksum ^= fixed_point_multiply_rounded(current_value, next_value);
    checksum += fixed_point_divide_widening(current_value, next_value);
    checksum ^= fixed_point_multiply_split_halves(current_value & 0x00ffffffu,
                                                  next_value & 0x00ffffffu);
    checksum += fixed_point_multiply_by_three_quarters(current_value);
    checksum += fixed_point_to_int_rounded(current_value);
  }

  checksum = fixed_point_saturating_add(checksum, values[0]);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
