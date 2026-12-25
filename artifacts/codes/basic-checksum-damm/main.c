// @esw loop array static_local char bits
#include <stddef.h>
#include <stdint.h>

#define DECIMAL_RADIX 10u
#define MAX_DIGIT_VALUE 9u
#define DIGIT_STATE_COUNT 10u
#define TABLE_SIZE (DIGIT_STATE_COUNT * DIGIT_STATE_COUNT)
#define MAX_WORKING_DIGITS 32u
#define MAX_UINT64_DIGIT_COUNT 20u
#define INVALID_CHARACTER_RESULT 255u
#define PAYLOAD_DIGIT_COUNT 16u
#define CHECKED_DIGIT_COUNT 17u
#define SEED_ARGV_MULTIPLIER 3u
#define SEED_DIGIT_STEP 3u
#define EXIT_CODE_MASK 0x7fu

/*
 * Fills the 10x10 Damm quasigroup table with its fixed values.
 * Returns nothing.
 */
void damm_table_init(uint8_t *table) {
  static const uint8_t initial_table_values[TABLE_SIZE] = {
      0, 3, 1, 7, 5, 9, 8, 6, 4, 2, 7, 0, 9, 2, 1, 5, 4, 8, 6, 3,
      4, 2, 0, 6, 8, 7, 1, 3, 5, 9, 1, 7, 5, 0, 9, 8, 3, 4, 2, 6,
      6, 1, 2, 3, 0, 4, 5, 9, 7, 8, 3, 6, 7, 4, 2, 0, 9, 5, 8, 1,
      5, 8, 6, 9, 7, 2, 0, 1, 3, 4, 8, 9, 4, 5, 3, 6, 2, 0, 1, 7,
      9, 4, 3, 8, 6, 1, 7, 2, 0, 5, 2, 5, 8, 1, 4, 3, 6, 7, 9, 0};

  for (size_t i = 0; i < TABLE_SIZE; ++i) {
    table[i] = initial_table_values[i];
  }
}

/*
 * Runs the Damm state machine over the digits, indexing the table one digit at
 * a time. Returns the final interim state.
 */
uint8_t damm_state_index(const uint8_t *digits, size_t length,
                         const uint8_t *table) {
  uint8_t interim_state = 0u;

  for (size_t i = 0; i < length; ++i) {
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (digits[i] % DECIMAL_RADIX)];
  }

  return interim_state;
}

/*
 * Runs the Damm state machine over the digits, walking a byte pointer from
 * start to end. Returns the final interim state.
 */
uint8_t damm_state_ptr_walk(const uint8_t *digits, size_t length,
                            const uint8_t *table) {
  uint8_t interim_state = 0u;
  const uint8_t *end_pointer = digits + length;

  for (const uint8_t *digit_pointer = digits; digit_pointer != end_pointer;
       ++digit_pointer) {
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (*digit_pointer % DECIMAL_RADIX)];
  }

  return interim_state;
}

/*
 * Runs the Damm state machine over the digits, processing four digits per loop
 * iteration. Returns the final interim state.
 */
uint8_t damm_state_unrolled_by_four(const uint8_t *digits, size_t length,
                                    const uint8_t *table) {
  uint8_t interim_state = 0u;
  size_t i = 0;

  for (; i + 4u <= length; i += 4u) {
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (digits[i] % DECIMAL_RADIX)];
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (digits[i + 1u] % DECIMAL_RADIX)];
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (digits[i + 2u] % DECIMAL_RADIX)];
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (digits[i + 3u] % DECIMAL_RADIX)];
  }

  for (; i < length; ++i) {
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          (digits[i] % DECIMAL_RADIX)];
  }

  return interim_state;
}

/*
 * Runs the Damm state machine using the table packed into ten 64-bit rows, one
 * nibble per entry. Returns the final interim state.
 */
uint8_t damm_state_packed_lookup_table(const uint8_t *digits, size_t length) {
  static const uint64_t packed_rows[DIGIT_STATE_COUNT] = {
      0x2468957130ull, 0x3684512907ull, 0x9531786024ull, 0x6243890571ull,
      0x8795403216ull, 0x1859024763ull, 0x4310279685ull, 0x7102635498ull,
      0x5027168349ull, 0x0976341852ull};
  uint32_t interim_state = 0u;

  for (size_t i = 0; i < length; ++i) {
    uint32_t digit_value = (uint32_t)(digits[i] % DECIMAL_RADIX);

    interim_state =
        (uint32_t)((packed_rows[interim_state] >> (digit_value * 4u)) & 0xfu);
  }

  return (uint8_t)interim_state;
}

/*
 * Runs the Damm state machine over the decimal digits of a 64-bit value, most
 * significant first. Returns the final interim state.
 */
uint8_t damm_state_uint64(uint64_t value, const uint8_t *table) {
  uint8_t digit_buffer[MAX_UINT64_DIGIT_COUNT];
  size_t digit_count = 0u;

  if (value == 0u) {
    digit_buffer[digit_count++] = 0u;
  }

  while (value > 0u) {
    digit_buffer[digit_count++] = (uint8_t)(value % DECIMAL_RADIX);
    value /= DECIMAL_RADIX;
  }

  uint8_t interim_state = 0u;

  while (digit_count > 0u) {
    interim_state = table[(size_t)interim_state * DECIMAL_RADIX +
                          digit_buffer[--digit_count]];
  }

  return interim_state;
}

/*
 * Computes the Damm check digit for the payload digits.
 * Returns the check digit.
 */
uint8_t damm_check_digit(const uint8_t *payload, size_t length,
                         const uint8_t *table) {
  return damm_state_index(payload, length, table);
}

/*
 * Checks whether the digits, including their check digit, produce the zero
 * state. Returns 1 if valid, otherwise 0.
 */
uint32_t damm_validate(const uint8_t *digits, size_t length,
                       const uint8_t *table) {
  return (uint32_t)(damm_state_index(digits, length, table) == 0u);
}

/*
 * Runs the Damm state machine over ASCII digit characters.
 * Returns the final interim state, or INVALID_CHARACTER_RESULT if a character
 * is not a digit.
 */
uint8_t damm_state_ascii(const char *characters, size_t length,
                         const uint8_t *table) {
  uint8_t interim_state = 0u;

  for (size_t i = 0; i < length; ++i) {
    uint32_t digit_value = (uint32_t)(unsigned char)(characters[i] - '0');

    if (digit_value > MAX_DIGIT_VALUE) {
      return INVALID_CHARACTER_RESULT;
    }

    interim_state = table[(size_t)interim_state * DECIMAL_RADIX + digit_value];
  }

  return interim_state;
}

/*
 * Checks the table's diagonal is all zero and that it is antisymmetric in the
 * Damm sense. Returns 1 if the table is valid, otherwise 0.
 */
uint32_t damm_verify_antisymmetry(const uint8_t *table) {
  for (size_t i = 0; i < DECIMAL_RADIX; ++i) {
    if (table[i * DECIMAL_RADIX + i] != 0u) {
      return 0u;
    }
  }

  for (size_t i = 0; i < DECIMAL_RADIX; ++i) {
    for (size_t j = 0; j < DECIMAL_RADIX; ++j) {
      for (size_t k = 0; k < DECIMAL_RADIX; ++k) {
        if (i != j &&
            table[table[k * DECIMAL_RADIX + i] * DECIMAL_RADIX + j] ==
                table[table[k * DECIMAL_RADIX + j] * DECIMAL_RADIX + i]) {
          return 0u;
        }
      }
    }
  }

  return 1u;
}

/*
 * Counts how many adjacent digit swaps change the Damm state of the digits.
 * Returns the number of detected swaps, checking at most MAX_WORKING_DIGITS
 * digits.
 */
uint32_t damm_count_detected_swaps(const uint8_t *digits, size_t length,
                                   const uint8_t *table) {
  uint8_t original_state = damm_state_index(digits, length, table);
  uint8_t working_digits[MAX_WORKING_DIGITS];
  size_t digit_count =
      length > MAX_WORKING_DIGITS ? MAX_WORKING_DIGITS : length;

  for (size_t i = 0; i < digit_count; ++i) {
    working_digits[i] = digits[i];
  }

  uint32_t detected_swap_count = 0u;

  for (size_t i = 0; i + 1u < digit_count; ++i) {
    if (working_digits[i] == working_digits[i + 1u]) {
      continue;
    }

    uint8_t saved_digit = working_digits[i];

    working_digits[i] = working_digits[i + 1u];
    working_digits[i + 1u] = saved_digit;

    if (damm_state_index(working_digits, digit_count, table) !=
        original_state) {
      ++detected_swap_count;
    }

    saved_digit = working_digits[i];
    working_digits[i] = working_digits[i + 1u];
    working_digits[i + 1u] = saved_digit;
  }

  return detected_swap_count;
}

int main(int argc, char **argv) {
  uint8_t table[TABLE_SIZE];
  uint8_t digits[CHECKED_DIGIT_COUNT];
  char ascii_digits[CHECKED_DIGIT_COUNT];

  damm_table_init(table);

  uint32_t seed = (uint32_t)argc +
                  (uint32_t)(unsigned char)argv[0][0] * SEED_ARGV_MULTIPLIER;
  uint64_t number_value = 0u;

  for (size_t i = 0; i < PAYLOAD_DIGIT_COUNT; ++i) {
    uint8_t digit_value =
        (uint8_t)((seed + (uint32_t)i * SEED_DIGIT_STEP) % DECIMAL_RADIX);

    digits[i] = digit_value;
    ascii_digits[i] = (char)('0' + digit_value);
    number_value = number_value * DECIMAL_RADIX + digit_value;
  }

  uint8_t check_digit = damm_check_digit(digits, PAYLOAD_DIGIT_COUNT, table);

  digits[PAYLOAD_DIGIT_COUNT] = check_digit;
  ascii_digits[PAYLOAD_DIGIT_COUNT] = (char)('0' + check_digit);

  uint32_t result_checksum = 0u;

  result_checksum ^= damm_state_index(digits, CHECKED_DIGIT_COUNT, table);
  result_checksum ^= damm_state_ptr_walk(digits, CHECKED_DIGIT_COUNT, table);
  result_checksum ^=
      damm_state_unrolled_by_four(digits, CHECKED_DIGIT_COUNT, table);
  result_checksum ^=
      damm_state_packed_lookup_table(digits, CHECKED_DIGIT_COUNT);
  result_checksum ^=
      damm_state_uint64(number_value * DECIMAL_RADIX + check_digit, table);
  result_checksum ^= damm_validate(digits, CHECKED_DIGIT_COUNT, table);
  result_checksum ^= damm_state_ascii(ascii_digits, CHECKED_DIGIT_COUNT, table);
  result_checksum ^= damm_verify_antisymmetry(table);
  result_checksum ^=
      damm_count_detected_swaps(digits, PAYLOAD_DIGIT_COUNT, table);
  result_checksum ^= (uint32_t)check_digit;

  return (int)((result_checksum ^ (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
