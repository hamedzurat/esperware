// @esw loop libc float char
#include <math.h>
#include <stdint.h>
#include <string.h>

#define ITERATION_COUNT 16
#define EXPONENT_SHIFT 23
#define INFINITY_BITS 0x7f800000u
#define QUIET_NAN_BITS 0x7fc00000u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the IEEE 754 bit pattern of value, copied with memcpy.
 */
uint32_t float_to_bits_with_memcpy(float value) {
  uint32_t bits;

  memcpy(&bits, &value, sizeof bits);
  return bits;
}

/*
 * Returns the IEEE 754 bit pattern of value, read through a union.
 */
uint32_t float_to_bits_with_union(float value) {
  union {
    float float_value;
    uint32_t bits;
  } float_bits_union;

  float_bits_union.float_value = value;
  return float_bits_union.bits;
}

/*
 * Returns the float with the given IEEE 754 bit pattern, copied with memcpy.
 */
float float_from_bits(uint32_t bits) {
  float value;

  memcpy(&value, &bits, sizeof value);
  return value;
}

/*
 * Returns the 8-bit exponent field of value.
 */
uint32_t float_exponent_field(float value) {
  return (float_to_bits_with_memcpy(value) >> EXPONENT_SHIFT) & 0xffu;
}

/*
 * Returns the 23-bit mantissa field of value.
 */
uint32_t float_mantissa_field(float value) {
  return float_to_bits_with_memcpy(value) & 0x7fffffu;
}

/*
 * Returns the absolute value of value, computed by clearing the sign bit.
 */
float float_abs_with_bitmask(float value) {
  return float_from_bits(float_to_bits_with_memcpy(value) & 0x7fffffffu);
}

/*
 * Returns the negation of value by flipping the sign bit. Returns the negated
 * value.
 */
float float_negate_with_bitflip(float value) {
  return float_from_bits(float_to_bits_with_memcpy(value) ^ 0x80000000u);
}

/*
 * Returns 1 if value is NaN, detected by comparing it with itself, otherwise 0.
 */
int float_is_nan_self_compare(float value) { return value != value; }

/*
 * Returns 1 if value is NaN, detected from its bit pattern, otherwise 0.
 */
int float_is_nan_bits(float value) {
  uint32_t bits = float_to_bits_with_memcpy(value);

  return (bits & 0x7fffffffu) > INFINITY_BITS;
}

/*
 * Returns the next float up from value by adding one to its bit pattern.
 */
float float_add_one_ulp(float value) {
  return float_from_bits(float_to_bits_with_memcpy(value) + 1u);
}

/*
 * Converts a power level in decibel-milliwatts to milliwatts, as used for
 * radio signal strength. Returns the power in milliwatts.
 */
float convert_decibel_milliwatts_to_milliwatts(float decibel_milliwatts) {
  return (float)pow(10.0, (double)decibel_milliwatts / 10.0);
}

/*
 * Runs every float bit helper over generated values. Returns an exit code
 * derived from the checksum.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;

  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  uint32_t checksum = 0;

  for (uint32_t i = 0; i < ITERATION_COUNT; ++i) {
    float value = (float)(seed + i) * 0.375f;

    checksum +=
        float_to_bits_with_memcpy(value) ^ float_to_bits_with_union(value);
    checksum += float_exponent_field(value) + float_mantissa_field(value);
    checksum += float_to_bits_with_memcpy(float_abs_with_bitmask(-value));
    checksum += float_to_bits_with_memcpy(float_negate_with_bitflip(value));
    checksum += (uint32_t)float_is_nan_self_compare(value);
    checksum += (uint32_t)float_is_nan_bits(value);
    checksum += float_to_bits_with_memcpy(float_add_one_ulp(value));
  }

  float nan_value = float_from_bits(QUIET_NAN_BITS + (seed & 0xffu));

  checksum += (uint32_t)float_is_nan_self_compare(nan_value);
  checksum += (uint32_t)float_is_nan_bits(nan_value);

  float received_decibel_milliwatts = -(float)(seed & 0x3fu);

  checksum += (uint32_t)(convert_decibel_milliwatts_to_milliwatts(
                             received_decibel_milliwatts) *
                         1000.0f);

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
