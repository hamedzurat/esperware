// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 32u

typedef struct {
  uint32_t quotient;
  uint32_t remainder;
} DivisionResult;

/*
 * Divides two 32-bit values with restoring long division, branching to restore
 * the remainder. Returns the quotient and remainder, both 0 when the divisor is
 * 0.
 */
DivisionResult divide_restoring_u32_branch(uint32_t dividend,
                                           uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint32_t remainder = 0u;
  uint32_t quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);
    quotient <<= 1u;

    if (remainder >= divisor) {
      remainder -= divisor;
      quotient |= 1u;
    }
  }

  result.quotient = quotient;
  result.remainder = remainder;
  return result;
}

/*
 * Divides two 32-bit values by always subtracting, then adding the divisor back
 * when the result is negative. Returns the quotient and remainder, both 0 when
 * the divisor is 0.
 */
DivisionResult divide_restoring_u32_subtract_then_restore(uint32_t dividend,
                                                          uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint32_t quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);
    remainder -= (uint64_t)divisor;
    quotient <<= 1u;

    if ((remainder >> 63u) != 0u) {
      remainder += (uint64_t)divisor;
    } else {
      quotient |= 1u;
    }
  }

  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides two 32-bit values with restoring long division, selecting the kept
 * remainder with a mask. Returns the quotient and remainder, both 0 when the
 * divisor is 0.
 */
DivisionResult divide_restoring_u32_branchless(uint32_t dividend,
                                               uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint32_t quotient = 0u;

  for (int i = 31; i >= 0; --i) {
    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);

    uint64_t difference = remainder - (uint64_t)divisor;
    uint64_t borrow = difference >> 63u;
    uint64_t keep_mask = 0u - (borrow ^ 1u);

    remainder = (difference & keep_mask) | (remainder & ~keep_mask);
    quotient = (quotient << 1u) | (uint32_t)(borrow ^ 1u);
  }

  result.quotient = quotient;
  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides two 32-bit values by shifting the dividend's top bit into the
 * remainder each step. Returns the quotient and remainder, both 0 when the
 * divisor is 0.
 */
DivisionResult divide_restoring_u32_msb_shift(uint32_t dividend,
                                              uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint32_t remainder = 0u;
  uint32_t quotient = dividend;

  for (unsigned i = 0u; i < 32u; ++i) {
    uint32_t carry = quotient >> 31u;

    quotient <<= 1u;
    remainder = (remainder << 1u) | carry;

    if (remainder >= divisor) {
      remainder -= divisor;
      quotient |= 1u;
    }
  }

  result.quotient = quotient;
  result.remainder = remainder;
  return result;
}

/*
 * Divides two 32-bit values, skipping the leading zero bits of the dividend.
 * Returns the quotient and remainder, where the remainder is the dividend if
 * the divisor is 0 or too large.
 */
DivisionResult divide_restoring_u32_skip_leading_zeros(uint32_t dividend,
                                                       uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u || dividend < divisor) {
    result.remainder = dividend;
    return result;
  }

  unsigned top_bit_index = 31u;

  while (top_bit_index > 0u && ((dividend >> top_bit_index) & 1u) == 0u) {
    --top_bit_index;
  }

  uint32_t remainder = 0u;
  uint32_t quotient = 0u;

  for (unsigned step = 0u; step <= top_bit_index; ++step) {
    unsigned bit = top_bit_index - step;

    remainder = (remainder << 1u) | ((dividend >> bit) & 1u);
    quotient <<= 1u;

    if (remainder >= divisor) {
      remainder -= divisor;
      quotient |= 1u;
    }
  }

  result.quotient = quotient;
  result.remainder = remainder;
  return result;
}

/*
 * Divides two 32-bit values with the dividend and remainder packed into one
 * 64-bit word. Returns the quotient in the low half and the remainder in the
 * high half, both 0 when the divisor is 0.
 */
DivisionResult divide_restoring_u32_u64_pair(uint32_t dividend,
                                             uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t accumulator = (uint64_t)dividend;
  uint64_t shifted_divisor = (uint64_t)divisor << 32u;

  for (unsigned i = 0u; i < 32u; ++i) {
    accumulator <<= 1u;

    if (accumulator >= shifted_divisor) {
      accumulator -= shifted_divisor;
      accumulator |= 1u;
    }
  }

  result.quotient = (uint32_t)(accumulator & 0xffffffffu);
  result.remainder = (uint32_t)(accumulator >> 32u);
  return result;
}

/*
 * Divides two 32-bit values with the packed restoring steps unrolled as eight
 * groups of four. Returns the quotient and remainder, both 0 when the divisor
 * is 0.
 */
DivisionResult divide_restoring_u32_unrolled_by_four(uint32_t dividend,
                                                     uint32_t divisor) {
  DivisionResult result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t accumulator = (uint64_t)dividend;
  uint64_t shifted_divisor = (uint64_t)divisor << 32u;

  for (unsigned i = 0u; i < 8u; ++i) {
    accumulator <<= 1u;

    if (accumulator >= shifted_divisor) {
      accumulator -= shifted_divisor;
      accumulator |= 1u;
    }

    accumulator <<= 1u;

    if (accumulator >= shifted_divisor) {
      accumulator -= shifted_divisor;
      accumulator |= 1u;
    }

    accumulator <<= 1u;

    if (accumulator >= shifted_divisor) {
      accumulator -= shifted_divisor;
      accumulator |= 1u;
    }

    accumulator <<= 1u;

    if (accumulator >= shifted_divisor) {
      accumulator -= shifted_divisor;
      accumulator |= 1u;
    }
  }

  result.quotient = (uint32_t)(accumulator & 0xffffffffu);
  result.remainder = (uint32_t)(accumulator >> 32u);
  return result;
}

/*
 * Divides 16-bit values with restoring long division, packing the quotient
 * above the remainder. Returns the packed quotient and remainder, or 0 when the
 * divisor is 0.
 */
uint32_t divide_restoring_u16_narrow(uint16_t dividend, uint16_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  uint32_t remainder = 0u;
  uint16_t quotient = 0u;

  for (int i = 15; i >= 0; --i) {
    remainder = (remainder << 1u) | (((uint32_t)dividend >> (unsigned)i) & 1u);
    quotient = (uint16_t)(quotient << 1u);

    if (remainder >= (uint32_t)divisor) {
      remainder -= (uint32_t)divisor;
      quotient = (uint16_t)(quotient | 1u);
    }
  }

  return ((uint32_t)quotient << 16u) | (remainder & 0xffffu);
}

/*
 * Divides 64-bit values with restoring long division, tracking the overflow bit
 * of the remainder. Returns the quotient XORed with the shifted remainder, or 0
 * when the divisor is 0.
 */
uint64_t divide_restoring_u64_wide(uint64_t dividend, uint64_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  uint64_t remainder = 0u;
  uint64_t quotient = 0u;

  for (int i = 63; i >= 0; --i) {
    uint64_t high_bit = remainder >> 63u;

    remainder = (remainder << 1u) | ((dividend >> (unsigned)i) & 1u);
    quotient <<= 1u;

    if (high_bit != 0u || remainder >= divisor) {
      remainder -= divisor;
      quotient |= 1u;
    }
  }

  return quotient ^ (remainder << 1u);
}

/*
 * Divides signed 32-bit values by dividing their magnitudes and then applying
 * the signs. Returns the combined quotient and remainder bits, or 0 when the
 * divisor is 0.
 */
int32_t divide_restoring_signed_magnitude(int32_t dividend, int32_t divisor) {
  if (divisor == 0) {
    return 0;
  }

  uint32_t dividend_magnitude =
      dividend < 0 ? 0u - (uint32_t)dividend : (uint32_t)dividend;
  uint32_t divisor_magnitude =
      divisor < 0 ? 0u - (uint32_t)divisor : (uint32_t)divisor;
  DivisionResult division_result =
      divide_restoring_u32_branchless(dividend_magnitude, divisor_magnitude);
  uint32_t is_quotient_negative = (uint32_t)((dividend < 0) != (divisor < 0));
  uint32_t is_remainder_negative = (uint32_t)(dividend < 0);
  uint32_t quotient_bits = is_quotient_negative
                               ? (0u - division_result.quotient)
                               : division_result.quotient;
  uint32_t remainder_bits = is_remainder_negative
                                ? (0u - division_result.remainder)
                                : division_result.remainder;

  return (int32_t)(quotient_bits ^ (remainder_bits * 3u));
}

/*
 * Divides each numerator by its denominator, forcing each denominator odd, and
 * sums the mixed results. Returns the accumulated value.
 */
uint32_t divide_restoring_batch_array(const uint32_t *numerators,
                                      const uint32_t *denominators,
                                      size_t count) {
  uint32_t accumulator = 0u;

  for (size_t i = 0u; i < count; ++i) {
    uint32_t odd_denominator = denominators[i] | 1u;
    DivisionResult division_result =
        divide_restoring_u32_branchless(numerators[i], odd_denominator);

    accumulator += division_result.quotient ^ (division_result.remainder << 1u);
  }

  return accumulator;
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
    numerators[i] = (input_seed + (uint32_t)i * 73u) * 2654435761u;
    denominators[i] = ((input_seed + (uint32_t)i * 19u) & 0xfffu) + 3u;
  }

  uint32_t dividend = numerators[0];
  uint32_t divisor = denominators[0];
  DivisionResult branch_result = divide_restoring_u32_branch(dividend, divisor);
  DivisionResult subtract_restore_result =
      divide_restoring_u32_subtract_then_restore(dividend, divisor);
  DivisionResult branchless_result =
      divide_restoring_u32_branchless(dividend, divisor);
  DivisionResult msb_shift_result =
      divide_restoring_u32_msb_shift(dividend, divisor);
  DivisionResult skip_leading_result =
      divide_restoring_u32_skip_leading_zeros(dividend, divisor);
  DivisionResult u64_pair_result =
      divide_restoring_u32_u64_pair(dividend, divisor);
  DivisionResult unrolled_result =
      divide_restoring_u32_unrolled_by_four(dividend, divisor);
  uint32_t narrow_result =
      divide_restoring_u16_narrow((uint16_t)dividend, (uint16_t)(divisor | 1u));
  uint64_t wide_result = divide_restoring_u64_wide(
      ((uint64_t)dividend << 17u) | divisor, (uint64_t)divisor * 13u + 1u);
  int32_t signed_result = divide_restoring_signed_magnitude(
      (int32_t)(dividend | 0x80000000u), (int32_t)divisor);
  uint32_t batch_result =
      divide_restoring_batch_array(numerators, denominators, VALUE_COUNT);

  uint32_t checksum =
      (branch_result.quotient + branch_result.remainder) ^
      (subtract_restore_result.quotient + subtract_restore_result.remainder) ^
      (branchless_result.quotient + branchless_result.remainder) ^
      (msb_shift_result.quotient + msb_shift_result.remainder) ^
      (skip_leading_result.quotient + skip_leading_result.remainder) ^
      (u64_pair_result.quotient + u64_pair_result.remainder) ^
      (unrolled_result.quotient + unrolled_result.remainder) ^ narrow_result ^
      (uint32_t)(wide_result ^ (wide_result >> 32u)) ^ (uint32_t)signed_result ^
      batch_result;

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
