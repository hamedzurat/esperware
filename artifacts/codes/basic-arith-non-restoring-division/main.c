// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 32u

typedef struct {
  uint32_t quotient;
  uint32_t remainder;
} DivisionResult;

/*
 * Divides with non-restoring steps on a signed 64-bit remainder, branching on
 * its sign. Returns the quotient and remainder, both 0 when the divisor is 0.
 */
DivisionResult divide_nonrestoring_u32_branch(uint32_t dividend,
                                              uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  int64_t remainder = 0;
  int64_t divisor_wide = (int64_t)divisor;
  uint32_t quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    remainder = remainder * 2 + (int64_t)((dividend >> (unsigned)i) & 1u);
    quotient <<= 1u;

    if (remainder >= 0) {
      remainder -= divisor_wide;
    } else {
      remainder += divisor_wide;
    }

    if (remainder >= 0) {
      quotient |= 1u;
    }
  }

  if (remainder < 0) {
    remainder += divisor_wide;
  }

  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides with non-restoring steps on an unsigned 64-bit remainder, using the
 * top bit as the sign. Returns the quotient and remainder, both 0 when the
 * divisor is 0.
 */
DivisionResult divide_nonrestoring_u32_unsigned(uint32_t dividend,
                                                uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint64_t divisor_wide = (uint64_t)divisor;
  uint32_t quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    uint64_t is_negative = remainder >> 63u;

    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);

    if (is_negative == 0u) {
      remainder -= divisor_wide;
    } else {
      remainder += divisor_wide;
    }

    quotient = (quotient << 1u) | (uint32_t)((remainder >> 63u) ^ 1u);
  }

  if ((remainder >> 63u) != 0u) {
    remainder += divisor_wide;
  }

  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides with non-restoring steps, adding or subtracting the divisor through a
 * mask instead of a branch. Returns the quotient and remainder, both 0 when the
 * divisor is 0.
 */
DivisionResult divide_nonrestoring_u32_branchless(uint32_t dividend,
                                                  uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint64_t divisor_wide = (uint64_t)divisor;
  uint32_t quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    uint64_t sign_mask = 0u - (remainder >> 63u);

    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);

    uint64_t delta = (divisor_wide ^ ~sign_mask) + (sign_mask ^ 1u);

    remainder += delta;
    quotient = (quotient << 1u) | (uint32_t)((remainder >> 63u) ^ 1u);
  }

  uint64_t fix_mask = 0u - (remainder >> 63u);

  remainder += divisor_wide & fix_mask;
  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides by tracking the positive and negative quotient bits separately, then
 * subtracting them. Returns the quotient and remainder, both 0 when the divisor
 * is 0.
 */
DivisionResult divide_nonrestoring_u32_dual_accumulator(uint32_t dividend,
                                                        uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  int64_t remainder = 0;
  int64_t divisor_wide = (int64_t)divisor;
  uint32_t positive_quotient = 0u;
  uint32_t negative_quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    positive_quotient <<= 1u;
    negative_quotient <<= 1u;

    int64_t next_bit = (int64_t)((dividend >> (unsigned)i) & 1u);

    if (remainder >= 0) {
      remainder = remainder * 2 + next_bit - divisor_wide;
      positive_quotient |= 1u;
    } else {
      remainder = remainder * 2 + next_bit + divisor_wide;
      negative_quotient |= 1u;
    }
  }

  uint32_t quotient = positive_quotient - negative_quotient;

  if (remainder < 0) {
    remainder += divisor_wide;
    quotient -= 1u;
  }

  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides by shifting the dividend's bits into the remainder, with the quotient
 * kept in the same word. Returns the quotient and remainder, both 0 when the
 * divisor is 0.
 */
DivisionResult divide_nonrestoring_u32_quotient_shift(uint32_t dividend,
                                                      uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint64_t divisor_wide = (uint64_t)divisor;
  uint32_t quotient = dividend;

  for (unsigned i = 0u; i < 32u; ++i) {
    uint64_t is_negative = remainder >> 63u;
    uint64_t carry = (uint64_t)(quotient >> 31u);

    quotient <<= 1u;
    remainder = (remainder << 1u) | carry;
    remainder =
        is_negative ? (remainder + divisor_wide) : (remainder - divisor_wide);
    quotient |= (uint32_t)((remainder >> 63u) ^ 1u);
  }

  if ((remainder >> 63u) != 0u) {
    remainder += divisor_wide;
  }

  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides by keeping the dividend and remainder in 64-bit words, shifting one
 * bit per step. Returns the quotient and remainder, both 0 when the divisor is
 * 0.
 */
DivisionResult divide_nonrestoring_u32_u64_pair(uint32_t dividend,
                                                uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint64_t quotient = (uint64_t)dividend;
  uint64_t divisor_wide = (uint64_t)divisor;

  for (unsigned i = 0u; i < 32u; ++i) {
    uint64_t is_negative = remainder >> 63u;

    remainder = (remainder << 1u) | ((quotient >> 31u) & 1u);
    quotient = (quotient << 1u) & 0xffffffffu;

    if (is_negative != 0u) {
      remainder += divisor_wide;
    } else {
      remainder -= divisor_wide;
    }

    quotient |= (remainder >> 63u) ^ 1u;
  }

  remainder += divisor_wide & (0u - (remainder >> 63u));
  result.quotient = (uint32_t)quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides with non-restoring steps, unrolled as eight outer iterations of four
 * steps each. Returns the quotient and remainder, both 0 when the divisor is 0.
 */
DivisionResult divide_nonrestoring_u32_unrolled_by_four(uint32_t dividend,
                                                        uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint64_t divisor_wide = (uint64_t)divisor;
  uint32_t quotient = dividend;

  for (unsigned i = 0u; i < 8u; ++i) {
    for (unsigned j = 0u; j < 4u; ++j) {
      uint64_t is_negative = remainder >> 63u;
      uint64_t carry = (uint64_t)(quotient >> 31u);

      quotient <<= 1u;
      remainder = (remainder << 1u) | carry;
      remainder =
          is_negative ? (remainder + divisor_wide) : (remainder - divisor_wide);
      quotient |= (uint32_t)((remainder >> 63u) ^ 1u);
    }
  }

  remainder += divisor_wide & (0u - (remainder >> 63u));
  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides 16-bit values with non-restoring steps, packing the quotient and
 * remainder into one 32-bit value. Returns the packed quotient in the high half
 * and the remainder in the low half, or 0 when the divisor is 0.
 */
uint32_t divide_nonrestoring_u16_narrow(uint16_t dividend, uint16_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  int32_t remainder = 0;
  int32_t divisor_wide = (int32_t)divisor;
  uint16_t quotient = 0u;

  for (int i = 15; i >= 0; --i) {
    remainder =
        remainder * 2 + (int32_t)(((uint32_t)dividend >> (unsigned)i) & 1u);
    remainder = remainder >= 0 ? (remainder - divisor_wide)
                               : (remainder + divisor_wide);
    quotient =
        (uint16_t)((quotient << 1u) | (uint16_t)(remainder >= 0 ? 1u : 0u));
  }

  if (remainder < 0) {
    remainder += divisor_wide;
  }

  return ((uint32_t)quotient << 16u) | (uint32_t)remainder;
}

/*
 * Divides 64-bit values with restoring-style steps that track the borrow in a
 * separate flag. Returns the quotient XORed with the shifted remainder, or 0
 * when the divisor is 0.
 */
uint64_t divide_nonrestoring_u64_wide(uint64_t dividend, uint64_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  uint64_t remainder = 0u;
  uint64_t quotient = 0u;
  uint64_t is_negative = 0u;

  for (int i = 63; i >= 0; --i) {
    uint64_t carry = remainder >> 63u;

    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);

    if (is_negative == 0u) {
      uint64_t borrow = (carry == 0u && remainder < divisor) ? 1u : 0u;

      remainder -= divisor;
      is_negative = borrow;
    } else {
      uint64_t new_remainder = remainder + divisor;
      uint64_t carry_out = (new_remainder < remainder) ? 1u : 0u;

      remainder = new_remainder;
      is_negative = (carry | carry_out) ^ 1u;
    }

    quotient = (quotient << 1u) | (is_negative ^ 1u);
  }

  if (is_negative != 0u) {
    remainder += divisor;
  }

  return quotient ^ (remainder << 1u);
}

/*
 * Divides signed 32-bit values by dividing their magnitudes and then applying
 * the signs. Returns the combined quotient and remainder bits, or 0 when the
 * divisor is 0.
 */
int32_t divide_nonrestoring_signed_magnitude(int32_t dividend,
                                             int32_t divisor) {
  if (divisor == 0) {
    return 0;
  }

  uint32_t dividend_magnitude =
      dividend < 0 ? 0u - (uint32_t)dividend : (uint32_t)dividend;
  uint32_t divisor_magnitude =
      divisor < 0 ? 0u - (uint32_t)divisor : (uint32_t)divisor;
  DivisionResult division_result =
      divide_nonrestoring_u32_branchless(dividend_magnitude, divisor_magnitude);
  uint32_t is_quotient_negative = (uint32_t)((dividend < 0) != (divisor < 0));
  uint32_t is_remainder_negative = (uint32_t)(dividend < 0);
  uint32_t quotient_bits = is_quotient_negative
                               ? (0u - division_result.quotient)
                               : division_result.quotient;
  uint32_t remainder_bits = is_remainder_negative
                                ? (0u - division_result.remainder)
                                : division_result.remainder;

  return (int32_t)(quotient_bits ^ (remainder_bits * 5u));
}

/*
 * Divides each numerator by its denominator, forcing each denominator odd, and
 * sums the mixed results. Returns the accumulated value.
 */
uint32_t divide_nonrestoring_batch_array(const uint32_t *numerators,
                                         const uint32_t *denominators,
                                         size_t count) {
  uint32_t accumulator = 0u;

  for (size_t i = 0u; i < count; ++i) {
    DivisionResult division_result =
        divide_nonrestoring_u32_branchless(numerators[i], denominators[i] | 1u);

    accumulator += division_result.quotient ^ (division_result.remainder << 1u);
  }

  return accumulator;
}

/*
 * Converts a carrier frequency in hertz to the 24-bit LoRa frequency register
 * word for a 32 MHz crystal, rounding to the nearest step of 32 MHz / 2^19.
 * Returns the register word.
 */
uint32_t compute_frequency_register_word(uint32_t frequency_hertz) {
  const uint64_t crystal_hertz = 32000000u;
  uint64_t scaled_frequency = (uint64_t)frequency_hertz << 19u;
  uint64_t rounded_word =
      (scaled_frequency + crystal_hertz / 2u) / crystal_hertz;

  return (uint32_t)(rounded_word & 0xffffffu);
}

/*
 * Runs every division variant on the same generated inputs and combines the
 * results. Returns an exit code derived from the combined value and the first
 * byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t numerators[VALUE_COUNT];
  uint32_t denominators[VALUE_COUNT];
  uint32_t input_seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < VALUE_COUNT; ++i) {
    numerators[i] = (input_seed + (uint32_t)i * 61u) * 2654435761u;
    denominators[i] = ((input_seed + (uint32_t)i * 23u) & 0xfffu) + 5u;
  }

  uint32_t dividend = numerators[0];
  uint32_t divisor = denominators[0];
  DivisionResult branch_result =
      divide_nonrestoring_u32_branch(dividend, divisor);
  DivisionResult unsigned_result =
      divide_nonrestoring_u32_unsigned(dividend, divisor);
  DivisionResult branchless_result =
      divide_nonrestoring_u32_branchless(dividend, divisor);
  DivisionResult dual_accumulator_result =
      divide_nonrestoring_u32_dual_accumulator(dividend, divisor);
  DivisionResult quotient_shift_result =
      divide_nonrestoring_u32_quotient_shift(dividend, divisor);
  DivisionResult u64_pair_result =
      divide_nonrestoring_u32_u64_pair(dividend, divisor);
  DivisionResult unrolled_result =
      divide_nonrestoring_u32_unrolled_by_four(dividend, divisor);
  uint32_t narrow_result = divide_nonrestoring_u16_narrow(
      (uint16_t)dividend, (uint16_t)(divisor | 1u));
  uint64_t wide_result = divide_nonrestoring_u64_wide(
      ((uint64_t)dividend << 19u) | divisor, (uint64_t)divisor * 17u + 1u);
  int32_t signed_result = divide_nonrestoring_signed_magnitude(
      (int32_t)(dividend | 0x80000000u), (int32_t)divisor);
  uint32_t batch_result =
      divide_nonrestoring_batch_array(numerators, denominators, VALUE_COUNT);
  uint32_t frequency_register_word =
      compute_frequency_register_word(868000000u + input_seed);

  uint32_t checksum =
      (branch_result.quotient + branch_result.remainder) ^
      (unsigned_result.quotient + unsigned_result.remainder) ^
      (branchless_result.quotient + branchless_result.remainder) ^
      (dual_accumulator_result.quotient + dual_accumulator_result.remainder) ^
      (quotient_shift_result.quotient + quotient_shift_result.remainder) ^
      (u64_pair_result.quotient + u64_pair_result.remainder) ^
      (unrolled_result.quotient + unrolled_result.remainder) ^ narrow_result ^
      (uint32_t)(wide_result ^ (wide_result >> 32u)) ^ (uint32_t)signed_result ^
      batch_result;

  return (int)((checksum ^ frequency_register_word) & 0x7fu) +
         (argv[0][0] == 0);
}
