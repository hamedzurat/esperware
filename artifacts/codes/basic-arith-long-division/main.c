// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define DIGIT_COUNT 8u
#define LIMB_COUNT 2u

struct DivisionU32 {
  uint32_t quotient;
  uint32_t remainder;
};

struct DivisionU64 {
  uint64_t quotient;
  uint64_t remainder;
};

struct DivisionI32 {
  int32_t quotient;
  int32_t remainder;
};

/*
 * Divides two 32-bit values with restoring long division, one bit at a time.
 * Returns the quotient and remainder, both 0 when the divisor is 0.
 */
struct DivisionU32 divide_restoring_u32(uint32_t dividend, uint32_t divisor) {
  struct DivisionU32 result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  for (int i = 31; i >= 0; --i) {
    result.remainder =
        (result.remainder << 1) | ((dividend >> (unsigned)i) & 1u);

    if (result.remainder >= divisor) {
      result.remainder -= divisor;
      result.quotient |= 1u << (unsigned)i;
    }
  }

  return result;
}

/*
 * Divides two 32-bit values with non-restoring long division, allowing negative
 * partial remainders. Returns the quotient and remainder, both 0 when the
 * divisor is 0.
 */
struct DivisionU32 divide_nonrestoring_u32(uint32_t dividend,
                                           uint32_t divisor) {
  struct DivisionU32 result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  int64_t remainder = 0;
  int64_t divisor_wide = (int64_t)divisor;

  for (int i = 31; i >= 0; --i) {
    int64_t bit = (int64_t)((dividend >> (unsigned)i) & 1u);

    remainder = remainder * 2 + bit;

    if (remainder >= 0) {
      remainder -= divisor_wide;
    } else {
      remainder += divisor_wide;
    }

    if (remainder >= 0) {
      result.quotient |= 1u << (unsigned)i;
    }
  }

  if (remainder < 0) {
    remainder += divisor_wide;
  }

  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides two 64-bit values with restoring long division, one bit at a time.
 * Returns the quotient and remainder, both 0 when the divisor is 0.
 */
struct DivisionU64 divide_shift_sub_u64(uint64_t dividend, uint64_t divisor) {
  struct DivisionU64 result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  for (int i = 63; i >= 0; --i) {
    result.remainder =
        (result.remainder << 1) | ((dividend >> (unsigned)i) & 1u);

    if (result.remainder >= divisor) {
      result.remainder -= divisor;
      result.quotient |= 1ULL << (unsigned)i;
    }
  }

  return result;
}

/*
 * Divides two 32-bit values with restoring long division, using a mask instead
 * of a branch. Returns the quotient and remainder, both 0 when the divisor is
 * 0.
 */
struct DivisionU32 divide_restoring_branchless_u32(uint32_t dividend,
                                                   uint32_t divisor) {
  struct DivisionU32 result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  for (int i = 31; i >= 0; --i) {
    result.remainder =
        (result.remainder << 1) | ((dividend >> (unsigned)i) & 1u);

    uint32_t is_at_least_divisor = (uint32_t)(result.remainder >= divisor);
    uint32_t subtract_mask = 0u - is_at_least_divisor;

    result.remainder -= divisor & subtract_mask;
    result.quotient |= is_at_least_divisor << (unsigned)i;
  }

  return result;
}

/*
 * Divides two 32-bit values by shifting the divisor up to the dividend's scale,
 * then working back down. Returns the quotient and remainder, where the
 * remainder is the dividend if the divisor is 0 or too large.
 */
struct DivisionU32 divide_early_skip_u32(uint32_t dividend, uint32_t divisor) {
  struct DivisionU32 result = {0u, dividend};

  if (divisor == 0u || dividend < divisor) {
    return result;
  }

  uint32_t shifted_divisor = divisor;
  unsigned shift_amount = 0u;

  while ((shifted_divisor >> 31) == 0u && (shifted_divisor << 1) <= dividend) {
    shifted_divisor <<= 1;
    ++shift_amount;
  }

  for (;;) {
    if (result.remainder >= shifted_divisor) {
      result.remainder -= shifted_divisor;
      result.quotient |= 1u << shift_amount;
    }

    if (shift_amount == 0u) {
      break;
    }

    shifted_divisor >>= 1;
    --shift_amount;
  }

  return result;
}

/*
 * Divides two 32-bit values by recursively doubling the divisor, then
 * subtracting back down. Returns the quotient and remainder, where the
 * remainder is the dividend if the divisor is 0 or too large.
 */
struct DivisionU32 divide_recursive_halving_u32(uint32_t dividend,
                                                uint32_t divisor) {
  struct DivisionU32 result = {0u, dividend};

  if (divisor == 0u || dividend < divisor) {
    return result;
  }

  if (divisor <= (UINT32_MAX >> 1) && (divisor << 1) <= dividend) {
    struct DivisionU32 doubled_result =
        divide_recursive_halving_u32(dividend, divisor << 1);

    result.quotient = doubled_result.quotient << 1;
    result.remainder = doubled_result.remainder;
  }

  if (result.remainder >= divisor) {
    result.remainder -= divisor;
    result.quotient |= 1u;
  }

  return result;
}

/*
 * Divides two 32-bit values two quotient bits at a time, choosing each digit
 * from 0 to 3. Returns the quotient and remainder, both 0 when the divisor is
 * 0.
 */
struct DivisionU32 divide_radix4_u32(uint32_t dividend, uint32_t divisor) {
  struct DivisionU32 result = {0u, 0u};

  if (divisor == 0u) {
    return result;
  }

  uint64_t remainder = 0u;
  uint64_t divisor_times_one = divisor;
  uint64_t divisor_times_two = divisor_times_one * 2u;
  uint64_t divisor_times_three = divisor_times_one * 3u;

  for (int i = 30; i >= 0; i -= 2) {
    remainder = (remainder << 2) | ((dividend >> (unsigned)i) & 3u);

    uint32_t digit = 0u;

    if (remainder >= divisor_times_three) {
      remainder -= divisor_times_three;
      digit = 3u;
    } else if (remainder >= divisor_times_two) {
      remainder -= divisor_times_two;
      digit = 2u;
    } else if (remainder >= divisor_times_one) {
      remainder -= divisor_times_one;
      digit = 1u;
    }

    result.quotient = (result.quotient << 2) | digit;
  }

  result.remainder = (uint32_t)remainder;
  return result;
}

/*
 * Divides a number stored as base-10 digits, most significant first, by a
 * 32-bit divisor. Writes the quotient digits to quotient_out and returns the
 * remainder.
 */
uint32_t divide_base10_digits_by_u32(const uint8_t *digits, size_t digit_count,
                                     uint32_t divisor, uint8_t *quotient_out) {
  uint32_t remainder = 0u;

  for (size_t i = 0; i < digit_count; ++i) {
    uint32_t current_value = remainder * 10u + digits[i];
    uint32_t quotient_digit = 0u;

    while (current_value >= divisor) {
      current_value -= divisor;
      ++quotient_digit;
    }

    quotient_out[i] = (uint8_t)quotient_digit;
    remainder = current_value;
  }

  return remainder;
}

/*
 * Divides two signed 32-bit values, truncating the quotient toward zero.
 * Returns the quotient and remainder, with the remainder taking the dividend's
 * sign; both 0 if the divisor is 0.
 */
struct DivisionI32 divide_signed_truncated_i32(int32_t dividend,
                                               int32_t divisor) {
  struct DivisionI32 result = {0, 0};

  if (divisor == 0) {
    return result;
  }

  uint32_t dividend_magnitude =
      dividend < 0 ? (0u - (uint32_t)dividend) : (uint32_t)dividend;
  uint32_t divisor_magnitude =
      divisor < 0 ? (0u - (uint32_t)divisor) : (uint32_t)divisor;
  struct DivisionU32 magnitude_result =
      divide_restoring_u32(dividend_magnitude, divisor_magnitude);
  int is_quotient_negative = (dividend < 0) ^ (divisor < 0);

  result.quotient = is_quotient_negative
                        ? (int32_t)(0u - magnitude_result.quotient)
                        : (int32_t)magnitude_result.quotient;
  result.remainder = (dividend < 0) ? (int32_t)(0u - magnitude_result.remainder)
                                    : (int32_t)magnitude_result.remainder;
  return result;
}

/*
 * Divides a two-limb number, stored high limb first, by a 32-bit divisor.
 * Writes the quotient limbs to quotient_out and returns the remainder.
 */
uint32_t
divide_multi_limb_by_small_u32(const uint32_t limbs_high_to_low[LIMB_COUNT],
                               uint32_t divisor,
                               uint32_t quotient_out[LIMB_COUNT]) {
  uint64_t remainder = 0u;

  for (size_t i = 0; i < LIMB_COUNT; ++i) {
    uint64_t current_value = (remainder << 32) | limbs_high_to_low[i];
    struct DivisionU64 step = divide_shift_sub_u64(current_value, divisor);

    quotient_out[i] = (uint32_t)step.quotient;
    remainder = step.remainder;
  }

  return (uint32_t)remainder;
}

/*
 * Divides two 32-bit values and rounds the quotient up.
 * Returns the rounded-up quotient, or 0 when the divisor is 0.
 */
uint32_t divide_ceiling_u32(uint32_t dividend, uint32_t divisor) {
  if (divisor == 0u) {
    return 0u;
  }

  struct DivisionU32 division_result = divide_restoring_u32(dividend, divisor);
  return division_result.quotient + (uint32_t)(division_result.remainder != 0u);
}

/*
 * Divides two 32-bit polynomials over GF(2) with carry-less long division.
 * Returns the quotient and remainder, where the remainder is the dividend if
 * the divisor is 0.
 */
struct DivisionU32 divide_polynomial_gf2_u32(uint32_t dividend,
                                             uint32_t divisor) {
  struct DivisionU32 result = {0u, dividend};

  if (divisor == 0u) {
    return result;
  }

  unsigned divisor_degree = 31u;

  while (((divisor >> divisor_degree) & 1u) == 0u) {
    --divisor_degree;
  }

  for (int bit = 31; bit >= (int)divisor_degree; --bit) {
    if (((result.remainder >> (unsigned)bit) & 1u) != 0u) {
      unsigned shift_amount = (unsigned)bit - divisor_degree;

      result.remainder ^= divisor << shift_amount;
      result.quotient |= 1u << shift_amount;
    }
  }

  return result;
}

/*
 * Runs every division variant on the same generated inputs and combines the
 * results. Returns an exit code derived from the combined value and the first
 * byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t dividend =
      (uint32_t)argc * 1009u + (unsigned char)argv[0][0] * 17u + 503u;
  uint32_t divisor = (uint32_t)((unsigned)argc & 15u) + 7u;
  uint8_t digits[DIGIT_COUNT] = {1, 2, 3, 4, 5, 6, 7, 8};
  uint8_t quotient_digits[DIGIT_COUNT];

  for (size_t i = 0; i < DIGIT_COUNT; ++i) {
    digits[i] = (uint8_t)((dividend + (uint32_t)i * 3u) % 10u);
  }

  uint32_t limbs[LIMB_COUNT] = {dividend, dividend ^ 0x12345678u};
  uint32_t limb_quotients[LIMB_COUNT];

  struct DivisionU32 restoring_result = divide_restoring_u32(dividend, divisor);
  struct DivisionU32 nonrestoring_result =
      divide_nonrestoring_u32(dividend, divisor);
  struct DivisionU64 shift_sub_result =
      divide_shift_sub_u64(((uint64_t)dividend << 16) | divisor, divisor);
  struct DivisionU32 branchless_result =
      divide_restoring_branchless_u32(dividend, divisor);
  struct DivisionU32 early_skip_result =
      divide_early_skip_u32(dividend, divisor);
  struct DivisionU32 recursive_halving_result =
      divide_recursive_halving_u32(dividend, divisor);
  struct DivisionU32 radix4_result = divide_radix4_u32(dividend, divisor);
  uint32_t base10_remainder = divide_base10_digits_by_u32(
      digits, DIGIT_COUNT, divisor, quotient_digits);
  struct DivisionI32 signed_result =
      divide_signed_truncated_i32(-(int32_t)dividend, (int32_t)divisor);
  uint32_t multi_limb_remainder =
      divide_multi_limb_by_small_u32(limbs, divisor, limb_quotients);
  uint32_t ceiling_result = divide_ceiling_u32(dividend, divisor);
  struct DivisionU32 polynomial_result =
      divide_polynomial_gf2_u32(dividend, 0x11bu);

  uint64_t checksum =
      (restoring_result.quotient ^ restoring_result.remainder) +
      (nonrestoring_result.quotient ^ nonrestoring_result.remainder) +
      (shift_sub_result.quotient ^ shift_sub_result.remainder) +
      (branchless_result.quotient ^ branchless_result.remainder) +
      (early_skip_result.quotient ^ early_skip_result.remainder) +
      (recursive_halving_result.quotient ^ recursive_halving_result.remainder) +
      (radix4_result.quotient ^ radix4_result.remainder) + base10_remainder +
      (uint32_t)(signed_result.quotient ^ signed_result.remainder) +
      (multi_limb_remainder ^ limb_quotients[0] ^ limb_quotients[1]) +
      ceiling_result +
      (polynomial_result.quotient ^ polynomial_result.remainder);

  for (size_t i = 0; i < DIGIT_COUNT; ++i) {
    checksum += quotient_digits[i];
  }

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
