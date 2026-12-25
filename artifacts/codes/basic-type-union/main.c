// @esw loop switch signed array float enum struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define INT_VALUE_BIAS 100
#define EXIT_CODE_MASK 0x7fu

_Static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32 bits");

enum ValueTag { VALUE_I32, VALUE_U16_PAIR, VALUE_F32 };

struct TaggedValue {
  enum ValueTag tag;
  union {
    int32_t int32_value;
    uint16_t unsigned_pair[2];
    float float_value;
  } as;
};

/*
 * Reinterprets the bits of a float as an unsigned 32-bit integer, through a
 * union. Returns the bit pattern.
 */
uint32_t reinterpret_float_bits(float value) {
  union {
    float float_value;
    uint32_t bit_pattern;
  } view;

  view.float_value = value;
  return view.bit_pattern;
}

/*
 * Adds up the four bytes of a 32-bit word, read through a union.
 * Returns the byte sum.
 */
uint32_t sum_overlaid_bytes(uint32_t word) {
  union {
    uint32_t word_value;
    uint8_t bytes[sizeof(uint32_t)];
  } view;

  view.word_value = word;

  uint32_t sum = 0;

  for (size_t i = 0; i < sizeof(view.bytes); ++i) {
    sum += view.bytes[i];
  }

  return sum;
}

/*
 * Swaps the two 32-bit halves of a 64-bit word, through a union.
 * Returns the swapped word.
 */
uint64_t swap_overlaid_halves(uint64_t word) {
  union {
    uint64_t word_value;
    uint32_t halves[2];
  } view;

  view.word_value = word;

  uint32_t first_half = view.halves[0];

  view.halves[0] = view.halves[1];
  view.halves[1] = first_half;
  return view.word_value;
}

/*
 * Checks whether a float holds a finite value, meaning its exponent bits are
 * not all ones. Returns 1 if the value is finite, otherwise 0.
 */
uint32_t is_float_value_finite(float value) {
  union {
    float float_value;
    uint32_t bit_pattern;
  } view;

  view.float_value = value;
  return (view.bit_pattern & 0x7f800000u) != 0x7f800000u;
}

/*
 * Reads the payload of a tagged value as an unsigned integer, chosen by its
 * tag. Returns 0 for an unknown tag.
 */
uint32_t read_tagged_value(const struct TaggedValue *value) {
  switch (value->tag) {
  case VALUE_I32:
    return (uint32_t)value->as.int32_value;
  case VALUE_U16_PAIR:
    return (uint32_t)value->as.unsigned_pair[0] +
           (uint32_t)value->as.unsigned_pair[1];
  case VALUE_F32:
    // Callers keep the float value non-negative and within uint32_t range.
    return (uint32_t)value->as.float_value;
  }

  return 0;
}

/*
 * Builds tagged values, reads them, and mixes in the union-based conversions.
 * Returns an exit code derived from the result.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct TaggedValue values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    uint32_t mixed = (seed + (uint32_t)i) & 0xffffu;

    if (i % 3 == 0) {
      values[i].tag = VALUE_I32;
      values[i].as.int32_value = (int32_t)mixed - INT_VALUE_BIAS;
    } else if (i % 3 == 1) {
      values[i].tag = VALUE_U16_PAIR;
      values[i].as.unsigned_pair[0] = (uint16_t)mixed;
      values[i].as.unsigned_pair[1] = (uint16_t)i;
    } else {
      values[i].tag = VALUE_F32;
      values[i].as.float_value = (float)mixed;
    }
  }

  uint32_t result = 0;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    result += read_tagged_value(&values[i]);
  }

  result ^= reinterpret_float_bits((float)seed * 0.5f) >> 16;
  result += sum_overlaid_bytes(seed * 0x01030507u);
  uint64_t swapped = swap_overlaid_halves(((uint64_t)seed << 32) | result);
  result = (uint32_t)(swapped >> 32) + (uint32_t)swapped;
  result += is_float_value_finite((float)seed * 0.5f);

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
