// @esw loop signed array char bits
#include <stddef.h>
#include <stdint.h>

#define ELEMENT_COUNT 64
#define SEED_MULTIPLIER 53u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the sum of the values, each sign-extended from int8_t to int32_t.
 */
int32_t sum_with_sign_extension(const int8_t *values, size_t count) {
  int32_t sum = 0;

  for (size_t i = 0; i < count; ++i) {
    sum += values[i];
  }

  return sum;
}

/*
 * Returns the sum of the values, each zero-extended from uint8_t to uint32_t.
 */
uint32_t sum_with_zero_extension(const uint8_t *values, size_t count) {
  uint32_t sum = 0;

  for (size_t i = 0; i < count; ++i) {
    sum += (uint32_t)values[i];
  }

  return sum;
}

/*
 * Returns the sum of the signed values, each divided by 16 with signed
 * division.
 */
int64_t sum_with_signed_division(const int32_t *values, size_t count) {
  int64_t sum = 0;

  for (size_t i = 0; i < count; ++i) {
    sum += values[i] / 16;
  }

  return sum;
}

/*
 * Returns the sum of the unsigned values, each divided by 16 with unsigned
 * division.
 */
uint64_t sum_with_unsigned_division(const uint32_t *values, size_t count) {
  uint64_t sum = 0;

  for (size_t i = 0; i < count; ++i) {
    sum += values[i] / 16u;
  }

  return sum;
}

/*
 * Returns the sum of the raw values, each taken as a field of bit_count bits
 * and sign-extended. bit_count must be in 1..30.
 */
int64_t sum_sign_extended_fields(const uint32_t *raw_values, size_t count,
                                 unsigned bit_count) {
  int64_t sum = 0;
  uint32_t sign_bit = 1u << (bit_count - 1u);
  uint32_t field_mask = (1u << bit_count) - 1u;

  for (size_t i = 0; i < count; ++i) {
    sum +=
        (int32_t)((raw_values[i] & field_mask) ^ sign_bit) - (int32_t)sign_bit;
  }

  return sum;
}

/*
 * Returns the reflected Gray code of value, where adjacent integers differ by
 * one bit.
 */
uint32_t convert_to_gray_code(uint32_t value) { return value ^ (value >> 1); }

/*
 * Returns the integer whose reflected Gray code is value, by folding the
 * higher bits back into the lower bits.
 */
uint32_t convert_from_gray_code(uint32_t gray_code_value) {
  uint32_t result = gray_code_value;

  for (uint32_t shift = gray_code_value >> 1; shift != 0; shift >>= 1) {
    result ^= shift;
  }

  return result;
}

/*
 * Runs every sum over generated arrays. Returns an exit code derived from the
 * combined sums.
 */
int main(int argc, char **argv) {
  uint8_t byte_values[ELEMENT_COUNT];
  int32_t word_values[ELEMENT_COUNT];
  uint32_t unsigned_words[ELEMENT_COUNT];
  unsigned seed = (unsigned)argc * SEED_MULTIPLIER + (unsigned char)argv[0][0];

  for (size_t i = 0; i < ELEMENT_COUNT; ++i) {
    byte_values[i] = (uint8_t)((unsigned)i * 7u + seed + 0x80u);
    word_values[i] = ((int32_t)i - 32) * 1000 - (argc & 0xff);
    unsigned_words[i] = (uint32_t)i * 0x9e3779b1u + seed * 2654435761u;
  }

  unsigned field_bit_count = 5u + ((unsigned)argc & 0x7u);
  int32_t sign_extended_sum =
      sum_with_sign_extension((const int8_t *)byte_values, ELEMENT_COUNT);
  uint32_t zero_extended_sum =
      sum_with_zero_extension(byte_values, ELEMENT_COUNT);
  int64_t signed_quotient_sum =
      sum_with_signed_division(word_values, ELEMENT_COUNT);
  uint64_t unsigned_quotient_sum =
      sum_with_unsigned_division(unsigned_words, ELEMENT_COUNT);
  int64_t sign_extended_field_sum =
      sum_sign_extended_fields(unsigned_words, ELEMENT_COUNT, field_bit_count);
  uint64_t mixed_value = (uint64_t)sign_extended_sum +
                         (uint64_t)zero_extended_sum +
                         (uint64_t)signed_quotient_sum + unsigned_quotient_sum +
                         (uint64_t)sign_extended_field_sum;

  mixed_value += convert_to_gray_code(unsigned_words[0]) +
                 convert_from_gray_code(unsigned_words[1]);

  return (int)(mixed_value & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
