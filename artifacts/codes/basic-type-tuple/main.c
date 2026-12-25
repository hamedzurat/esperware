// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 64
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t quotient;
  uint32_t remainder;
} DivMod;

typedef struct {
  uint64_t minimum_value;
  uint64_t maximum_value;
  uint64_t sum;
  uint64_t count;
} Stats;

/*
 * Divides the dividend by the divisor and returns both results in a struct.
 * Returns the quotient and remainder.
 */
DivMod divide_returning_struct(uint32_t dividend, uint32_t divisor) {
  DivMod result = {dividend / divisor, dividend % divisor};
  return result;
}

/*
 * Divides the dividend by the divisor, storing the remainder through
 * remainder_out. Returns the quotient.
 */
uint32_t divide_with_out_parameter(uint32_t dividend, uint32_t divisor,
                                   uint32_t *remainder_out) {
  *remainder_out = dividend % divisor;
  return dividend / divisor;
}

/*
 * Divides the dividend by the divisor and packs the remainder and quotient into
 * one integer. Returns the remainder in the high 32 bits and the quotient in
 * the low 32 bits.
 */
uint64_t divide_packed_into_integer(uint32_t dividend, uint32_t divisor) {
  return ((uint64_t)(dividend % divisor) << 32) |
         (uint64_t)(dividend / divisor);
}

/*
 * Computes the minimum, maximum, sum and count of the values.
 * Returns the statistics in a struct.
 */
Stats compute_statistics_returning_struct(const uint32_t *values,
                                          size_t value_count) {
  Stats statistics = {UINT64_MAX, 0, 0, 0};

  for (size_t i = 0; i < value_count; ++i) {
    uint64_t value = values[i];

    if (value < statistics.minimum_value) {
      statistics.minimum_value = value;
    }

    if (value > statistics.maximum_value) {
      statistics.maximum_value = value;
    }

    statistics.sum += value;
    statistics.count += 1;
  }

  return statistics;
}

/*
 * Runs every division and statistics helper on generated values.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  uint32_t values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = (uint32_t)i * 7u + (uint32_t)argc;
  }

  uint32_t dividend =
      1000003u * (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t divisor = (uint32_t)argc | 1u;

  DivMod division = divide_returning_struct(dividend, divisor);
  uint32_t remainder = 0;
  uint32_t quotient = divide_with_out_parameter(dividend, divisor, &remainder);
  uint64_t packed_result = divide_packed_into_integer(dividend, divisor);
  Stats statistics = compute_statistics_returning_struct(values, VALUE_COUNT);

  uint64_t total = (uint64_t)division.quotient + division.remainder + quotient +
                   remainder + packed_result + statistics.minimum_value +
                   statistics.maximum_value + statistics.sum + statistics.count;
  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
