// @esw loop switch signed array static_local char struct bits
#include <stddef.h>
#include <stdint.h>

#define VECTOR_LENGTH 16u
#define EXIT_CODE_MASK 0x7fu

struct BoothStats {
  int64_t product;
  uint32_t add_count;
  uint32_t subtract_count;
};

/*
 * Shifts value right by shift_count bits, filling the top bits with the sign
 * bit. Returns the shifted value.
 */
static uint64_t shift_right_arithmetic_u64(uint64_t value,
                                           unsigned shift_count) {
  uint64_t sign_fill =
      (value >> 63) != 0u ? (0ULL - (1ULL << (64u - shift_count))) : 0u;

  return (value >> shift_count) | sign_fill;
}

/*
 * Shifts value right by shift_count bits, filling the top bits with the sign
 * bit. Returns the shifted value.
 */
static uint32_t shift_right_arithmetic_u32(uint32_t value,
                                           unsigned shift_count) {
  uint32_t sign_fill =
      (value >> 31) != 0u ? (0u - (1u << (32u - shift_count))) : 0u;

  return (value >> shift_count) | sign_fill;
}

/*
 * Multiplies two 32-bit signed values with radix-2 Booth recoding, one bit per
 * step. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix2_32(int32_t multiplicand_in,
                                      int32_t multiplier_in) {
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t current_multiplier_bit = multiplier_register & 1u;

    if (current_multiplier_bit == 1u && previous_multiplier_bit == 0u) {
      accumulator -= multiplicand;
    } else if (current_multiplier_bit == 0u && previous_multiplier_bit == 1u) {
      accumulator += multiplicand;
    }

    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((uint32_t)(accumulator & 1u) << 31) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u64(accumulator, 1u);
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Multiplies two 16-bit signed values with radix-2 Booth recoding, one bit per
 * step. Returns the 32-bit product.
 */
int32_t multiply_with_booth_radix2_16(int16_t multiplicand_in,
                                      int16_t multiplier_in) {
  uint32_t multiplicand = (uint32_t)(int32_t)multiplicand_in;
  uint32_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)(uint16_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 16u; ++i) {
    uint32_t current_multiplier_bit = multiplier_register & 1u;

    if (current_multiplier_bit == 1u && previous_multiplier_bit == 0u) {
      accumulator -= multiplicand;
    } else if (current_multiplier_bit == 0u && previous_multiplier_bit == 1u) {
      accumulator += multiplicand;
    }

    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((accumulator & 1u) << 15) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u32(accumulator, 1u);
  }

  return (int32_t)((accumulator << 16) | (multiplier_register & 0xffffu));
}

/*
 * Multiplies two 32-bit signed values with radix-2 Booth recoding, selecting
 * each addend with a mask. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix2_branchless(int32_t multiplicand_in,
                                              int32_t multiplier_in) {
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t current_multiplier_bit = multiplier_register & 1u;
    uint64_t active_mask =
        0ULL - (uint64_t)(current_multiplier_bit ^ previous_multiplier_bit);
    uint64_t delta =
        (current_multiplier_bit != 0u) ? (0ULL - multiplicand) : multiplicand;

    accumulator += delta & active_mask;
    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((uint32_t)(accumulator & 1u) << 31) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u64(accumulator, 1u);
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Multiplies two 32-bit signed values with radix-2 Booth recoding, stopping
 * once the rest is fixed. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix2_early_exit(int32_t multiplicand_in,
                                              int32_t multiplier_in) {
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;
  unsigned processed_bit_count = 0u;

  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t current_multiplier_bit = multiplier_register & 1u;

    if (current_multiplier_bit == 1u && previous_multiplier_bit == 0u) {
      accumulator -= multiplicand;
    } else if (current_multiplier_bit == 0u && previous_multiplier_bit == 1u) {
      accumulator += multiplicand;
    }

    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((uint32_t)(accumulator & 1u) << 31) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u64(accumulator, 1u);
    ++processed_bit_count;

    uint32_t remaining_bit_count = 32u - processed_bit_count;

    if (remaining_bit_count > 0u) {
      uint32_t remaining_mask = (1u << remaining_bit_count) - 1u;
      uint32_t remaining_low_bits = multiplier_register & remaining_mask;

      if ((remaining_low_bits == 0u && previous_multiplier_bit == 0u) ||
          (remaining_low_bits == remaining_mask &&
           previous_multiplier_bit == 1u)) {
        multiplier_register =
            (multiplier_register >> remaining_bit_count) |
            ((uint32_t)accumulator << (32u - remaining_bit_count));
        accumulator =
            shift_right_arithmetic_u64(accumulator, remaining_bit_count);
        break;
      }
    }
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Multiplies two 32-bit signed values with radix-2 Booth recoding, two bits per
 * loop iteration. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix2_unrolled_2x(int32_t multiplicand_in,
                                               int32_t multiplier_in) {
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 16u; ++i) {
    uint32_t current_multiplier_bit = multiplier_register & 1u;

    if (current_multiplier_bit == 1u && previous_multiplier_bit == 0u) {
      accumulator -= multiplicand;
    } else if (current_multiplier_bit == 0u && previous_multiplier_bit == 1u) {
      accumulator += multiplicand;
    }

    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((uint32_t)(accumulator & 1u) << 31) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u64(accumulator, 1u);

    current_multiplier_bit = multiplier_register & 1u;

    if (current_multiplier_bit == 1u && previous_multiplier_bit == 0u) {
      accumulator -= multiplicand;
    } else if (current_multiplier_bit == 0u && previous_multiplier_bit == 1u) {
      accumulator += multiplicand;
    }

    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((uint32_t)(accumulator & 1u) << 31) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u64(accumulator, 1u);
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Multiplies two 32-bit signed values with radix-4 modified Booth recoding, two
 * bits per step. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix4_modified(int32_t multiplicand_in,
                                            int32_t multiplier_in) {
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 16u; ++i) {
    uint32_t booth_window =
        ((multiplier_register & 3u) << 1) | previous_multiplier_bit;

    if (booth_window == 1u || booth_window == 2u) {
      accumulator += multiplicand;
    } else if (booth_window == 3u) {
      accumulator += multiplicand << 1;
    } else if (booth_window == 4u) {
      accumulator -= multiplicand << 1;
    } else if (booth_window == 5u || booth_window == 6u) {
      accumulator -= multiplicand;
    }

    previous_multiplier_bit = (multiplier_register >> 1) & 1u;
    multiplier_register =
        ((uint32_t)(accumulator & 3u) << 30) | (multiplier_register >> 2);
    accumulator = shift_right_arithmetic_u64(accumulator, 2u);
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Multiplies two 32-bit signed values with radix-4 modified Booth recoding,
 * using a switch on each window. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix4_switch(int32_t multiplicand_in,
                                          int32_t multiplier_in) {
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 16u; ++i) {
    switch (((multiplier_register & 3u) << 1) | previous_multiplier_bit) {
    case 1:
    case 2:
      accumulator += multiplicand;
      break;
    case 3:
      accumulator += multiplicand << 1;
      break;
    case 4:
      accumulator -= multiplicand << 1;
      break;
    case 5:
    case 6:
      accumulator -= multiplicand;
      break;
    default:
      break;
    }

    previous_multiplier_bit = (multiplier_register >> 1) & 1u;
    multiplier_register =
        ((uint32_t)(accumulator & 3u) << 30) | (multiplier_register >> 2);
    accumulator = shift_right_arithmetic_u64(accumulator, 2u);
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Multiplies two 32-bit signed values with radix-4 modified Booth recoding,
 * looking up each digit in a table. Returns the 64-bit product.
 */
int64_t multiply_with_booth_radix4_table(int32_t multiplicand_in,
                                         int32_t multiplier_in) {
  static const int8_t booth_recode_table[8] = {0, 1, 1, 2, -2, -1, -1, 0};
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 16u; ++i) {
    int64_t recoded_factor =
        booth_recode_table[((multiplier_register & 3u) << 1) |
                           previous_multiplier_bit];

    accumulator += (uint64_t)recoded_factor * multiplicand;
    previous_multiplier_bit = (multiplier_register >> 1) & 1u;
    multiplier_register =
        ((uint32_t)(accumulator & 3u) << 30) | (multiplier_register >> 2);
    accumulator = shift_right_arithmetic_u64(accumulator, 2u);
  }

  return (int64_t)((accumulator << 32) | multiplier_register);
}

/*
 * Counts the additions and subtractions that radix-2 Booth recoding performs.
 * Returns the product along with the two counts.
 */
struct BoothStats count_booth_operations(int32_t multiplicand_in,
                                         int32_t multiplier_in) {
  struct BoothStats stats = {0, 0u, 0u};
  uint64_t multiplicand = (uint64_t)(int64_t)multiplicand_in;
  uint64_t accumulator = 0u;
  uint32_t multiplier_register = (uint32_t)multiplier_in;
  uint32_t previous_multiplier_bit = 0u;

  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t current_multiplier_bit = multiplier_register & 1u;

    if (current_multiplier_bit == 1u && previous_multiplier_bit == 0u) {
      accumulator -= multiplicand;
      ++stats.subtract_count;
    } else if (current_multiplier_bit == 0u && previous_multiplier_bit == 1u) {
      accumulator += multiplicand;
      ++stats.add_count;
    }

    previous_multiplier_bit = current_multiplier_bit;
    multiplier_register =
        ((uint32_t)(accumulator & 1u) << 31) | (multiplier_register >> 1);
    accumulator = shift_right_arithmetic_u64(accumulator, 1u);
  }

  stats.product = (int64_t)((accumulator << 32) | multiplier_register);
  return stats;
}

/*
 * Multiplies two 32-bit signed values by shift and add on their magnitudes,
 * without Booth recoding. Returns the 64-bit product.
 */
int64_t multiply_with_booth_signed_baseline(int32_t a, int32_t b) {
  uint64_t absolute_a = a < 0 ? (0ULL - (uint64_t)(int64_t)a) : (uint64_t)a;
  uint64_t absolute_b = b < 0 ? (0ULL - (uint64_t)(int64_t)b) : (uint64_t)b;
  uint64_t result = 0u;

  while (absolute_b != 0u) {
    if ((absolute_b & 1u) != 0u) {
      result += absolute_a;
    }

    absolute_a <<= 1;
    absolute_b >>= 1;
  }

  return ((a < 0) ^ (b < 0)) ? (int64_t)(0ULL - result) : (int64_t)result;
}

/*
 * Returns the sum of the products of each pair of 16-bit values, using radix-4
 * Booth multiplication.
 */
int64_t compute_booth_array_dot_product(const int16_t *a, const int16_t *b,
                                        size_t count) {
  int64_t total = 0;

  for (size_t i = 0; i < count; ++i) {
    total += multiply_with_booth_radix4_modified(a[i], b[i]);
  }

  return total;
}

/*
 * Runs each Booth multiplication variant on generated operands.
 * Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  int32_t multiplicand = -(argc * 137 + (unsigned char)argv[0][0] + 19);
  int32_t multiplier = argc * 251 + 43;
  int16_t values_a[VECTOR_LENGTH];
  int16_t values_b[VECTOR_LENGTH];

  for (size_t i = 0; i < VECTOR_LENGTH; ++i) {
    values_a[i] = (int16_t)((int32_t)(i * 11u) - argc * 5);
    values_b[i] = (int16_t)((int32_t)(i * 7u) + argc * 3);
  }

  struct BoothStats stats = count_booth_operations(multiplicand, multiplier);
  uint64_t mixed_value =
      (uint64_t)multiply_with_booth_radix2_32(multiplicand, multiplier) ^
      (uint64_t)(int64_t)multiply_with_booth_radix2_16((int16_t)multiplicand,
                                                       (int16_t)multiplier) ^
      (uint64_t)multiply_with_booth_radix2_branchless(multiplicand,
                                                      multiplier) ^
      (uint64_t)multiply_with_booth_radix2_early_exit(multiplicand,
                                                      multiplier) ^
      (uint64_t)multiply_with_booth_radix2_unrolled_2x(multiplicand,
                                                       multiplier) ^
      (uint64_t)multiply_with_booth_radix4_modified(multiplicand, multiplier) ^
      (uint64_t)multiply_with_booth_radix4_switch(multiplicand, multiplier) ^
      (uint64_t)multiply_with_booth_radix4_table(multiplicand, multiplier) ^
      (uint64_t)stats.product ^ stats.add_count ^ stats.subtract_count ^
      (uint64_t)multiply_with_booth_signed_baseline(multiplicand, multiplier) ^
      (uint64_t)compute_booth_array_dot_product(values_a, values_b,
                                                VECTOR_LENGTH);

  return (int)(mixed_value & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
