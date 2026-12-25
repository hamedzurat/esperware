// @esw loop signed array static_local char struct bits
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 16
#define DEBRUIJN_MULTIPLIER 0x077cb531u
#define DEBRUIJN_SHIFT 27
#define EXIT_CODE_MASK 0x7fu

struct BinaryGcdStats {
  uint64_t value;
  uint32_t shift_count;
  uint32_t subtraction_count;
};

/*
 * Counts trailing zero bits by shifting one bit at a time.
 * Returns the count, which is undefined for 0.
 */
static unsigned count_trailing_zeros_loop(uint32_t value) {
  unsigned zero_count = 0;

  while ((value & 1u) == 0u) {
    value >>= 1;
    ++zero_count;
  }

  return zero_count;
}

/*
 * Counts trailing zero bits with a De Bruijn lookup table.
 * Returns the count, which is undefined for 0.
 */
static unsigned count_trailing_zeros_debruijn(uint32_t value) {
  static const uint8_t debruijn_table[32] = {
      0,  1,  28, 2,  29, 14, 24, 3, 30, 22, 20, 15, 25, 17, 4,  8,
      31, 27, 13, 23, 21, 19, 16, 7, 26, 12, 18, 6,  11, 5,  10, 9};
  uint32_t lowest_set_bit = value & (0u - value);

  return debruijn_table[(lowest_set_bit * DEBRUIJN_MULTIPLIER) >>
                        DEBRUIJN_SHIFT];
}

/*
 * Computes the GCD with the classic iterative binary algorithm.
 * Returns the GCD, or the other input when one input is 0.
 */
uint64_t binary_gcd_classic_iterative(uint64_t first_value,
                                      uint64_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift = 0;

  while (((first_value | second_value) & 1u) == 0u) {
    first_value >>= 1;
    second_value >>= 1;
    ++common_shift;
  }

  while ((first_value & 1u) == 0u) {
    first_value >>= 1;
  }

  do {
    while ((second_value & 1u) == 0u) {
      second_value >>= 1;
    }

    if (first_value > second_value) {
      uint64_t swapped_value = first_value;

      first_value = second_value;
      second_value = swapped_value;
    }

    second_value -= first_value;
  } while (second_value != 0u);

  return first_value << common_shift;
}

/*
 * Computes the GCD with the recursive binary algorithm.
 * Returns the GCD.
 */
uint64_t binary_gcd_recursive(uint64_t first_value, uint64_t second_value) {
  if (first_value == second_value) {
    return first_value;
  }

  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  if ((first_value & 1u) == 0u) {
    if ((second_value & 1u) != 0u) {
      return binary_gcd_recursive(first_value >> 1, second_value);
    }

    return binary_gcd_recursive(first_value >> 1, second_value >> 1) << 1;
  }

  if ((second_value & 1u) == 0u) {
    return binary_gcd_recursive(first_value, second_value >> 1);
  }

  if (first_value > second_value) {
    return binary_gcd_recursive((first_value - second_value) >> 1,
                                second_value);
  }

  return binary_gcd_recursive((second_value - first_value) >> 1, first_value);
}

/*
 * Computes the GCD with the binary algorithm, counting trailing zeros with a
 * loop. Returns the GCD, or the other input when one input is 0.
 */
uint32_t binary_gcd_trailing_zeros_loop(uint32_t first_value,
                                        uint32_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift = count_trailing_zeros_loop(first_value | second_value);

  first_value >>= count_trailing_zeros_loop(first_value);

  do {
    second_value >>= count_trailing_zeros_loop(second_value);

    if (first_value > second_value) {
      uint32_t swapped_value = first_value;

      first_value = second_value;
      second_value = swapped_value;
    }

    second_value -= first_value;
  } while (second_value != 0u);

  return first_value << common_shift;
}

/*
 * Computes the GCD with the binary algorithm, counting trailing zeros with a De
 * Bruijn table. Returns the GCD, or the other input when one input is 0.
 */
uint32_t binary_gcd_trailing_zeros_debruijn(uint32_t first_value,
                                            uint32_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift =
      count_trailing_zeros_debruijn(first_value | second_value);

  first_value >>= count_trailing_zeros_debruijn(first_value);

  do {
    second_value >>= count_trailing_zeros_debruijn(second_value);

    if (first_value > second_value) {
      uint32_t swapped_value = first_value;

      first_value = second_value;
      second_value = swapped_value;
    }

    second_value -= first_value;
  } while (second_value != 0u);

  return first_value << common_shift;
}

/*
 * Computes the GCD with the binary algorithm, swapping values with a bit mask
 * instead of a branch. Returns the GCD, or the other input when one input is 0.
 */
uint32_t binary_gcd_branchless_swap(uint32_t first_value,
                                    uint32_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift =
      count_trailing_zeros_debruijn(first_value | second_value);

  first_value >>= count_trailing_zeros_debruijn(first_value);

  do {
    second_value >>= count_trailing_zeros_debruijn(second_value);

    uint32_t swap_mask = 0u - (uint32_t)(first_value > second_value);
    uint32_t xor_difference = (first_value ^ second_value) & swap_mask;

    first_value ^= xor_difference;
    second_value ^= xor_difference;
    second_value -= first_value;
  } while (second_value != 0u);

  return first_value << common_shift;
}

/*
 * Computes the GCD with the binary algorithm, replacing the pair with its
 * minimum and difference. Returns the GCD, or the other input when one input is
 * 0.
 */
uint32_t binary_gcd_branchless_step(uint32_t first_value,
                                    uint32_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift =
      count_trailing_zeros_debruijn(first_value | second_value);

  first_value >>= count_trailing_zeros_debruijn(first_value);

  do {
    second_value >>= count_trailing_zeros_debruijn(second_value);

    uint32_t minimum_value =
        first_value < second_value ? first_value : second_value;
    uint32_t difference = first_value < second_value
                              ? (second_value - first_value)
                              : (first_value - second_value);

    first_value = minimum_value;
    second_value = difference;
  } while (second_value != 0u);

  return first_value << common_shift;
}

/*
 * Computes the GCD with the binary algorithm, counting trailing zeros 4 bits at
 * a time from a table. Returns the GCD, or the other input when one input is 0.
 */
uint32_t binary_gcd_shift_table_4bit(uint32_t first_value,
                                     uint32_t second_value) {
  static const uint8_t trailing_zeros_4bit_table[16] = {4, 0, 1, 0, 2, 0, 1, 0,
                                                        3, 0, 1, 0, 2, 0, 1, 0};

  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift = 0;

  while (((first_value | second_value) & 1u) == 0u) {
    unsigned trailing_zero_count =
        trailing_zeros_4bit_table[(first_value | second_value) & 0x0fu];

    first_value >>= trailing_zero_count;
    second_value >>= trailing_zero_count;
    common_shift += trailing_zero_count;
  }

  while ((first_value & 1u) == 0u) {
    first_value >>= trailing_zeros_4bit_table[first_value & 0x0fu];
  }

  do {
    while ((second_value & 1u) == 0u) {
      second_value >>= trailing_zeros_4bit_table[second_value & 0x0fu];
    }

    if (first_value > second_value) {
      uint32_t swapped_value = first_value;

      first_value = second_value;
      second_value = swapped_value;
    }

    second_value -= first_value;
  } while (second_value != 0u);

  return first_value << common_shift;
}

/*
 * Computes the GCD of 64-bit values with the binary algorithm using min and
 * difference steps. Returns the GCD, or the other input when one input is 0.
 */
uint64_t binary_gcd_64bit_iterative(uint64_t first_value,
                                    uint64_t second_value) {
  if (first_value == 0u) {
    return second_value;
  }

  if (second_value == 0u) {
    return first_value;
  }

  unsigned common_shift = 0;

  while (((first_value | second_value) & 1u) == 0u) {
    first_value >>= 1;
    second_value >>= 1;
    ++common_shift;
  }

  while ((first_value & 1u) == 0u) {
    first_value >>= 1;
  }

  while (second_value != 0u) {
    while ((second_value & 1u) == 0u) {
      second_value >>= 1;
    }

    uint64_t minimum_value =
        first_value < second_value ? first_value : second_value;
    uint64_t maximum_value =
        first_value < second_value ? second_value : first_value;

    first_value = minimum_value;
    second_value = maximum_value - minimum_value;
  }

  return first_value << common_shift;
}

/*
 * Computes the GCD of the absolute values of two signed inputs.
 * Returns the GCD.
 */
uint64_t binary_gcd_signed_safe(int64_t first_input, int64_t second_input) {
  uint64_t first_value =
      first_input < 0 ? (0ULL - (uint64_t)first_input) : (uint64_t)first_input;
  uint64_t second_value = second_input < 0 ? (0ULL - (uint64_t)second_input)
                                           : (uint64_t)second_input;

  return binary_gcd_classic_iterative(first_value, second_value);
}

/*
 * Folds the GCD across an array, stopping early once the running GCD reaches 1.
 * Returns the GCD of all values, or 0 for an empty array.
 */
uint64_t binary_gcd_array_fold(const uint64_t *values, size_t count) {
  if (count == 0u) {
    return 0u;
  }

  uint64_t gcd_value = values[0];

  for (size_t i = 1u; i < count && gcd_value != 1u; ++i) {
    gcd_value = binary_gcd_classic_iterative(gcd_value, values[i]);
  }

  return gcd_value;
}

/*
 * Computes the GCD with the classic binary algorithm while counting shifts and
 * subtractions. Returns the GCD in value, along with the counts.
 */
struct BinaryGcdStats
binary_gcd_count_subtractions_and_shifts(uint64_t first_value,
                                         uint64_t second_value) {
  struct BinaryGcdStats stats = {0u, 0u, 0u};

  if (first_value == 0u) {
    stats.value = second_value;
    return stats;
  }

  if (second_value == 0u) {
    stats.value = first_value;
    return stats;
  }

  unsigned common_shift = 0;

  while (((first_value | second_value) & 1u) == 0u) {
    first_value >>= 1;
    second_value >>= 1;
    ++common_shift;
    ++stats.shift_count;
  }

  while ((first_value & 1u) == 0u) {
    first_value >>= 1;
    ++stats.shift_count;
  }

  do {
    while ((second_value & 1u) == 0u) {
      second_value >>= 1;
      ++stats.shift_count;
    }

    if (first_value > second_value) {
      uint64_t swapped_value = first_value;

      first_value = second_value;
      second_value = swapped_value;
    }

    second_value -= first_value;
    ++stats.subtraction_count;
  } while (second_value != 0u);

  stats.value = first_value << common_shift;
  return stats;
}

int main(int argc, char **argv) {
  uint32_t first_input = (uint32_t)argc * 18u + (unsigned char)argv[0][0] + 6u;
  uint32_t second_input = first_input * 3u + 24u;
  uint64_t values[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = 6u * ((uint64_t)i + 1u) + ((uint64_t)(unsigned)argc & 6u);
  }

  struct BinaryGcdStats stats =
      binary_gcd_count_subtractions_and_shifts(first_input, second_input);
  uint64_t total =
      binary_gcd_classic_iterative(first_input, second_input) +
      binary_gcd_recursive(first_input, second_input) +
      binary_gcd_trailing_zeros_loop(first_input, second_input) +
      binary_gcd_trailing_zeros_debruijn(first_input, second_input) +
      binary_gcd_branchless_swap(first_input, second_input) +
      binary_gcd_branchless_step(first_input, second_input) +
      binary_gcd_shift_table_4bit(first_input, second_input) +
      binary_gcd_64bit_iterative((uint64_t)first_input << 8,
                                 (uint64_t)second_input << 8) +
      binary_gcd_signed_safe(-(int64_t)first_input, (int64_t)second_input) +
      binary_gcd_array_fold(values, VALUE_COUNT) + stats.value +
      stats.shift_count + stats.subtraction_count;

  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
