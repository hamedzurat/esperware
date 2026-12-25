// @esw loop signed libc float char bits
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define DOUBLE_MANTISSA_BITS 52
#define DOUBLE_EXPONENT_MASK 0x7ffu
#define DOUBLE_EXPONENT_BIAS 1023
#define HEX_DIGIT_MASK 0xfu
#define HEX_BASE_DOUBLE 16.0
#define SERIES_TERM_EPSILON 1e-16
#define TAIL_TERM_COUNT 12u
#define BATCH_COUNT 6u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the fractional part of x, in the range [0, 1).
 */
static double compute_bbp_fraction_part(double x) {
  uint64_t bit_pattern = 0u;

  memcpy(&bit_pattern, &x, sizeof(bit_pattern));

  int64_t binary_exponent =
      (int64_t)((bit_pattern >> DOUBLE_MANTISSA_BITS) & DOUBLE_EXPONENT_MASK) -
      DOUBLE_EXPONENT_BIAS;
  double truncated_value = x;

  if (binary_exponent < 0) {
    truncated_value = 0.0;
  } else if (binary_exponent < DOUBLE_MANTISSA_BITS) {
    uint64_t fraction_mask =
        (1ull << (unsigned)(DOUBLE_MANTISSA_BITS - binary_exponent)) - 1ull;
    uint64_t truncated_bits = bit_pattern & ~fraction_mask;

    memcpy(&truncated_value, &truncated_bits, sizeof(truncated_value));
  }

  double fraction = x - truncated_value;

  if (fraction < 0.0) {
    fraction += 1.0;
  }

  return fraction;
}

/*
 * Returns 16^exponent mod modulus, testing each exponent bit with a branch.
 * Returns 0 if modulus is 1.
 */
uint32_t compute_bbp_mod_pow16_by_branch(uint32_t exponent, uint32_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;
  uint64_t base_value = 16u % (uint64_t)modulus;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result = (result * base_value) % (uint64_t)modulus;
    }

    base_value = (base_value * base_value) % (uint64_t)modulus;
    exponent >>= 1u;
  }

  return (uint32_t)result;
}

/*
 * Returns 16^exponent mod modulus, selecting each product with a mask instead
 * of a branch. Returns 0 if modulus is 1.
 */
uint32_t compute_bbp_mod_pow16_by_branchless_select(uint32_t exponent,
                                                    uint32_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;
  uint64_t base_value = 16u % (uint64_t)modulus;

  for (unsigned i = 0u; i < 32u; ++i) {
    uint64_t product = (result * base_value) % (uint64_t)modulus;
    uint64_t select_mask = 0u - (uint64_t)((exponent >> i) & 1u);

    result = (product & select_mask) | (result & ~select_mask);
    base_value = (base_value * base_value) % (uint64_t)modulus;
  }

  return (uint32_t)result;
}

/*
 * Returns 16^exponent mod modulus, scanning exponent bits from the most
 * significant end. Returns 0 if modulus is 1.
 */
uint32_t compute_bbp_mod_pow16_by_msb_first(uint32_t exponent,
                                            uint32_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;

  for (int i = 31; i >= 0; --i) {
    result = (result * result) % (uint64_t)modulus;

    if (((exponent >> (unsigned)i) & 1u) != 0u) {
      result = (result * 16u) % (uint64_t)modulus;
    }
  }

  return (uint32_t)result;
}

/*
 * Returns the sum of the BBP series terms for digit_index, with denominators 8k
 * + offset. Returns the fractional part of the sum.
 */
double compute_bbp_series_term(uint32_t digit_index, uint32_t offset) {
  double sum = 0.0;

  for (uint32_t k = 0u; k <= digit_index; ++k) {
    uint32_t denominator = 8u * k + offset;
    uint32_t power_remainder =
        compute_bbp_mod_pow16_by_branch(digit_index - k, denominator);

    sum = compute_bbp_fraction_part(sum + (double)power_remainder /
                                              (double)denominator);
  }

  double inverse_power = 1.0 / HEX_BASE_DOUBLE;

  for (uint32_t k = digit_index + 1u; k <= digit_index + TAIL_TERM_COUNT; ++k) {
    double term = inverse_power / (double)(8u * k + offset);

    if (term < SERIES_TERM_EPSILON) {
      break;
    }

    sum = compute_bbp_fraction_part(sum + term);
    inverse_power /= HEX_BASE_DOUBLE;
  }

  return sum;
}

/*
 * Returns hexadecimal digit digit_index of pi by summing four BBP series
 * separately. Returns a value in the range [0, 15].
 */
uint32_t compute_bbp_hex_digit_by_standard_formula(uint32_t digit_index) {
  double series_one = compute_bbp_series_term(digit_index, 1u);
  double series_four = compute_bbp_series_term(digit_index, 4u);
  double series_five = compute_bbp_series_term(digit_index, 5u);
  double series_six = compute_bbp_series_term(digit_index, 6u);
  double pi_fraction = compute_bbp_fraction_part(
      4.0 * series_one - 2.0 * series_four - series_five - series_six);

  return (uint32_t)(pi_fraction * HEX_BASE_DOUBLE) & HEX_DIGIT_MASK;
}

/*
 * Returns hexadecimal digit digit_index of pi by computing the four terms in
 * one loop. Returns a value in the range [0, 15].
 */
uint32_t compute_bbp_hex_digit_by_unrolled_terms(uint32_t digit_index) {
  double sum = 0.0;

  for (uint32_t k = 0u; k <= digit_index; ++k) {
    uint32_t exponent = digit_index - k;
    uint32_t denominator_one = 8u * k + 1u;
    uint32_t denominator_four = 8u * k + 4u;
    uint32_t denominator_five = 8u * k + 5u;
    uint32_t denominator_six = 8u * k + 6u;
    double term =
        4.0 *
            (double)compute_bbp_mod_pow16_by_msb_first(exponent,
                                                       denominator_one) /
            (double)denominator_one -
        2.0 *
            (double)compute_bbp_mod_pow16_by_msb_first(exponent,
                                                       denominator_four) /
            (double)denominator_four -
        (double)compute_bbp_mod_pow16_by_msb_first(exponent, denominator_five) /
            (double)denominator_five -
        (double)compute_bbp_mod_pow16_by_msb_first(exponent, denominator_six) /
            (double)denominator_six;

    sum = compute_bbp_fraction_part(sum + term);
  }

  return (uint32_t)(compute_bbp_fraction_part(sum) * HEX_BASE_DOUBLE) &
         HEX_DIGIT_MASK;
}

/*
 * Returns 2^exponent mod modulus, testing each exponent bit with a branch.
 * Returns 0 if modulus is 1.
 */
static uint32_t compute_mod_pow2(uint32_t exponent, uint32_t modulus) {
  if (modulus == 1u) {
    return 0u;
  }

  uint64_t result = 1u;
  uint64_t base_value = 2u % (uint64_t)modulus;

  while (exponent != 0u) {
    if ((exponent & 1u) != 0u) {
      result = (result * base_value) % (uint64_t)modulus;
    }

    base_value = (base_value * base_value) % (uint64_t)modulus;
    exponent >>= 1u;
  }

  return (uint32_t)result;
}

/*
 * Returns hexadecimal digit digit_index of pi using Bellard's variant of the
 * BBP formula. Returns a value in the range [0, 15].
 */
uint32_t compute_bbp_hex_digit_by_bellard_formula(uint32_t digit_index) {
  double sum = 0.0;
  uint32_t bit_position = 4u * digit_index;

  for (uint32_t k = 0u; k <= digit_index; ++k) {
    uint32_t is_term_negative = (k & 1u) ? 1u : 0u;
    double term_sum = 0.0;
    uint32_t denominator_0 = 4u * k + 1u;
    uint32_t denominator_1 = 4u * k + 3u;
    uint32_t denominator_2 = 10u * k + 1u;
    uint32_t denominator_3 = 10u * k + 3u;
    uint32_t denominator_4 = 10u * k + 5u;
    uint32_t denominator_5 = 10u * k + 7u;
    uint32_t denominator_6 = 10u * k + 9u;
    uint32_t bit_offset = 10u * k;

    if (bit_position >= bit_offset) {
      uint32_t exponent = bit_position - bit_offset;

      term_sum -= 32.0 * (double)compute_mod_pow2(exponent, denominator_0) /
                  (double)denominator_0;
      term_sum -= 1.0 * (double)compute_mod_pow2(exponent, denominator_1) /
                  (double)denominator_1;
      term_sum += 256.0 * (double)compute_mod_pow2(exponent, denominator_2) /
                  (double)denominator_2;
      term_sum -= 64.0 * (double)compute_mod_pow2(exponent, denominator_3) /
                  (double)denominator_3;
      term_sum -= 4.0 * (double)compute_mod_pow2(exponent, denominator_4) /
                  (double)denominator_4;
      term_sum -= 4.0 * (double)compute_mod_pow2(exponent, denominator_5) /
                  (double)denominator_5;
      term_sum += 1.0 * (double)compute_mod_pow2(exponent, denominator_6) /
                  (double)denominator_6;
    }

    sum = compute_bbp_fraction_part(sum +
                                    (is_term_negative ? -term_sum : term_sum));
  }

  return (uint32_t)(compute_bbp_fraction_part(sum / 64.0) * HEX_BASE_DOUBLE) &
         HEX_DIGIT_MASK;
}

/*
 * Packs six consecutive hexadecimal digits of pi, starting at start, into one
 * 24-bit value. Returns the packed value.
 */
uint32_t pack_bbp_hex_digit_window(uint32_t start) {
  uint32_t packed = 0u;

  for (uint32_t i = 0u; i < 6u; ++i) {
    packed =
        (packed << 4u) | compute_bbp_hex_digit_by_standard_formula(start + i);
  }

  return packed;
}

/*
 * Returns binary digit digit_index of ln(2), as 0 or 1.
 */
uint32_t compute_bbp_log2_digit(uint32_t digit_index) {
  double sum = 0.0;

  for (uint32_t k = 1u; k <= digit_index; ++k) {
    uint32_t power_remainder = compute_mod_pow2(digit_index - k, k);

    sum = compute_bbp_fraction_part(sum + (double)power_remainder / (double)k);
  }

  double inverse_power = 0.5;

  for (uint32_t k = digit_index + 1u; k <= digit_index + TAIL_TERM_COUNT; ++k) {
    sum = compute_bbp_fraction_part(sum + inverse_power / (double)k);
    inverse_power *= 0.5;
  }

  return (uint32_t)(sum * 2.0) & 1u;
}

/*
 * Returns the bit pattern of the fractional part of x.
 */
uint64_t reduce_bbp_fraction_to_bit_pattern(double x) {
  double fraction = compute_bbp_fraction_part(x);
  uint64_t bit_pattern = 0u;

  memcpy(&bit_pattern, &fraction, sizeof(bit_pattern));
  return bit_pattern;
}

/*
 * Folds count hexadecimal digits of pi, starting at start, into one digest.
 * Returns the digest.
 */
uint32_t compute_bbp_hex_digit_batch(uint32_t start, size_t count) {
  uint32_t digest = 0u;

  for (size_t i = 0u; i < count; ++i) {
    digest = (digest * 33u) ^
             compute_bbp_hex_digit_by_standard_formula(start + (uint32_t)i);
  }

  return digest;
}

/*
 * Runs each BBP digit and modular exponentiation routine once on generated
 * inputs. Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t digit_index = base % 12u;
  uint32_t modulus = (base * 7u) | 3u;
  double input_value = (double)(base * 19u) / 7.0 - 5.25;
  uint64_t fraction_bits = reduce_bbp_fraction_to_bit_pattern(input_value);
  uint32_t mixed_value =
      compute_bbp_mod_pow16_by_branch(digit_index + 5u, modulus) ^
      compute_bbp_mod_pow16_by_branchless_select(digit_index + 5u, modulus) ^
      compute_bbp_mod_pow16_by_msb_first(digit_index + 5u, modulus) ^
      (uint32_t)(compute_bbp_series_term(digit_index, 1u) * 65536.0) ^
      compute_bbp_hex_digit_by_standard_formula(digit_index) ^
      compute_bbp_hex_digit_by_unrolled_terms(digit_index) ^
      compute_bbp_hex_digit_by_bellard_formula(digit_index) ^
      pack_bbp_hex_digit_window(digit_index) ^
      compute_bbp_log2_digit(digit_index + 4u) ^
      (uint32_t)(fraction_bits ^ (fraction_bits >> 32u)) ^
      compute_bbp_hex_digit_batch(digit_index, BATCH_COUNT);

  return (int)(mixed_value & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
