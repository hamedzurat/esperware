// @esw loop signed array static_local char bits
#include <stddef.h>
#include <stdint.h>

#define PAYLOAD_DIGIT_COUNT 16
#define CHECKED_DIGIT_COUNT 17
#define MOD_N_BASE 16u

/*
 * Computes the Luhn digit sum by walking the digits from right to left.
 * Returns the sum of the digits, with every second digit doubled and folded.
 */
uint32_t luhn_sum_reverse(const uint8_t *digits, size_t digit_count) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint32_t digit = digits[digit_count];

    if (should_double != 0u) {
      digit *= 2u;

      if (digit > 9u) {
        digit -= 9u;
      }
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return digit_sum;
}

/*
 * Computes the Luhn digit sum by walking the digits from left to right.
 * Returns the sum of the digits, with every second digit doubled and folded.
 */
uint32_t luhn_sum_forward(const uint8_t *digits, size_t digit_count) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = (uint32_t)((digit_count & 1u) == 0u);

  for (size_t i = 0; i < digit_count; ++i) {
    uint32_t digit = digits[i];

    if (should_double != 0u) {
      digit *= 2u;

      if (digit > 9u) {
        digit -= 9u;
      }
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return digit_sum;
}

/*
 * Computes the Luhn digit sum by looking up each doubled digit in a table.
 * Returns the sum of the digits, with every second digit replaced by its
 * doubled value.
 */
uint32_t luhn_sum_lookup_table(const uint8_t *digits, size_t digit_count) {
  static const uint8_t double_lookup_table[10] = {0u, 2u, 4u, 6u, 8u,
                                                  1u, 3u, 5u, 7u, 9u};
  uint32_t digit_sum = 0u;
  uint32_t should_double = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint32_t digit = digits[digit_count];

    digit_sum += should_double != 0u ? double_lookup_table[digit % 10u] : digit;
    should_double ^= 1u;
  }

  return digit_sum;
}

/*
 * Computes the Luhn digit sum with a branchless select between doubled and
 * plain digits. Returns the sum of the digits, with every second digit doubled
 * and folded.
 */
uint32_t luhn_sum_branchless(const uint8_t *digits, size_t digit_count) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint32_t digit = digits[digit_count];
    uint32_t doubled_digit = digit << 1u;
    uint32_t folded_digit = doubled_digit - (uint32_t)(doubled_digit > 9u) * 9u;
    uint32_t select_mask = 0u - should_double;

    digit_sum += (folded_digit & select_mask) | (digit & ~select_mask);
    should_double ^= 1u;
  }

  return digit_sum;
}

/*
 * Computes the Luhn digit sum by splitting each doubled digit with division and
 * modulus. Returns the sum of the digits, with every second digit doubled and
 * split into its tens and ones.
 */
uint32_t luhn_sum_divmod(const uint8_t *digits, size_t digit_count) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint32_t digit = digits[digit_count];

    if (should_double != 0u) {
      digit *= 2u;
      digit = (digit / 10u) + (digit % 10u);
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return digit_sum;
}

/*
 * Checks a digit string with the Luhn algorithm.
 * Returns 1 if the digit sum is a multiple of 10, otherwise 0.
 */
uint32_t luhn_validate_digits(const uint8_t *digits, size_t digit_count) {
  return (uint32_t)((luhn_sum_reverse(digits, digit_count) % 10u) == 0u);
}

/*
 * Computes the Luhn check digit that follows a payload of digits.
 * Returns the check digit, from 0 to 9.
 */
uint8_t luhn_check_digit(const uint8_t *payload, size_t payload_digit_count) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 1u;

  while (payload_digit_count > 0u) {
    --payload_digit_count;

    uint32_t digit = payload[payload_digit_count];

    if (should_double != 0u) {
      digit *= 2u;

      if (digit > 9u) {
        digit -= 9u;
      }
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return (uint8_t)((10u - (digit_sum % 10u)) % 10u);
}

/*
 * Checks a 64-bit number with the Luhn algorithm by peeling off its decimal
 * digits. Returns 1 if the number is valid, otherwise 0.
 */
uint32_t luhn_validate_u64(uint64_t number) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 0u;

  while (number > 0u) {
    uint32_t digit = (uint32_t)(number % 10u);

    number /= 10u;

    if (should_double != 0u) {
      digit *= 2u;

      if (digit > 9u) {
        digit -= 9u;
      }
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return (uint32_t)((digit_sum % 10u) == 0u);
}

/*
 * Computes the Luhn check digit for a 64-bit payload by peeling off its decimal
 * digits. Returns the check digit, from 0 to 9.
 */
uint8_t luhn_check_digit_u64(uint64_t payload) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 1u;

  while (payload > 0u) {
    uint32_t digit = (uint32_t)(payload % 10u);

    payload /= 10u;

    if (should_double != 0u) {
      digit *= 2u;

      if (digit > 9u) {
        digit -= 9u;
      }
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return (uint8_t)((10u - (digit_sum % 10u)) % 10u);
}

/*
 * Computes the Luhn digit sum of ASCII digit characters, walking from right to
 * left. Returns the digit sum, or 0xffffffff if a character is not a decimal
 * digit.
 */
uint32_t luhn_sum_ascii(const char *text, size_t character_count) {
  uint32_t digit_sum = 0u;
  uint32_t should_double = 0u;

  while (character_count > 0u) {
    --character_count;

    uint32_t digit = (uint32_t)(unsigned char)(text[character_count] - '0');

    if (digit > 9u) {
      return 0xffffffffu;
    }

    if (should_double != 0u) {
      digit *= 2u;

      if (digit > 9u) {
        digit -= 9u;
      }
    }

    digit_sum += digit;
    should_double ^= 1u;
  }

  return digit_sum;
}

/*
 * Computes the Luhn mod-N check value, where each digit is split into quotient
 * and remainder. Returns the check value, from 0 to base - 1.
 */
uint32_t luhn_mod_n_check(const uint8_t *digits, size_t digit_count,
                          uint32_t base) {
  uint32_t digit_sum = 0u;
  uint32_t factor = 2u;

  while (digit_count > 0u) {
    --digit_count;

    uint32_t product = (uint32_t)digits[digit_count] * factor;

    digit_sum += (product / base) + (product % base);
    factor = factor == 2u ? 1u : 2u;
  }

  uint32_t remainder = digit_sum % base;

  return (base - remainder) % base;
}

/*
 * Runs every Luhn variant on generated digits and checks the result.
 * Returns an exit code derived from all the results.
 */
int main(int argc, char **argv) {
  uint8_t digits[CHECKED_DIGIT_COUNT];
  char ascii_digits[CHECKED_DIGIT_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint64_t number = 0u;

  for (size_t i = 0; i < PAYLOAD_DIGIT_COUNT; ++i) {
    uint8_t digit = (uint8_t)((seed + (uint32_t)i * 7u) % 10u);

    digits[i] = digit;
    ascii_digits[i] = (char)('0' + digit);
    number = number * 10u + digit;
  }

  uint8_t check_digit = luhn_check_digit(digits, PAYLOAD_DIGIT_COUNT);

  digits[PAYLOAD_DIGIT_COUNT] = check_digit;
  ascii_digits[PAYLOAD_DIGIT_COUNT] = (char)('0' + check_digit);

  uint8_t check_digit_u64 = luhn_check_digit_u64(number);
  uint64_t full_number = number * 10u + check_digit_u64;
  uint32_t combined_result = 0u;

  combined_result ^= luhn_sum_reverse(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_sum_forward(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_sum_lookup_table(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_sum_branchless(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_sum_divmod(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_validate_digits(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_validate_u64(full_number);
  combined_result ^= luhn_sum_ascii(ascii_digits, CHECKED_DIGIT_COUNT);
  combined_result ^= luhn_mod_n_check(digits, PAYLOAD_DIGIT_COUNT, MOD_N_BASE);
  combined_result ^= (uint32_t)(check_digit ^ check_digit_u64);

  return (int)((combined_result ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
