// @esw loop signed array static_local char struct
#include <stddef.h>
#include <stdint.h>

#define MULTIPLICATION_TABLE_SIZE 100
#define PERMUTATION_TABLE_SIZE 80
#define INVERSE_TABLE_SIZE 10
#define PERMUTATION_CYCLE_LENGTH 8
#define PAYLOAD_DIGIT_COUNT 16
#define CHECKED_DIGIT_COUNT 17

typedef struct {
  uint8_t multiplication_table[MULTIPLICATION_TABLE_SIZE];
  uint8_t permutation_table[PERMUTATION_TABLE_SIZE];
  uint8_t inverse_table[INVERSE_TABLE_SIZE];
} VerhoeffTables;

/*
 * Fills the Verhoeff multiplication, permutation and inverse tables with their
 * fixed values. Writes into the tables and returns nothing.
 */
void verhoeff_tables_init(VerhoeffTables *tables) {
  static const uint8_t multiplication_values[MULTIPLICATION_TABLE_SIZE] = {
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 2, 3, 4, 0, 6, 7, 8, 9, 5,
      2, 3, 4, 0, 1, 7, 8, 9, 5, 6, 3, 4, 0, 1, 2, 8, 9, 5, 6, 7,
      4, 0, 1, 2, 3, 9, 5, 6, 7, 8, 5, 9, 8, 7, 6, 0, 4, 3, 2, 1,
      6, 5, 9, 8, 7, 1, 0, 4, 3, 2, 7, 6, 5, 9, 8, 2, 1, 0, 4, 3,
      8, 7, 6, 5, 9, 3, 2, 1, 0, 4, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0};
  static const uint8_t permutation_values[PERMUTATION_TABLE_SIZE] = {
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 5, 7, 6, 2, 8, 3, 0, 9, 4,
      5, 8, 0, 3, 7, 9, 6, 1, 4, 2, 8, 9, 1, 6, 0, 4, 3, 5, 2, 7,
      9, 4, 5, 3, 1, 2, 6, 8, 7, 0, 4, 2, 8, 6, 5, 7, 3, 9, 0, 1,
      2, 7, 9, 3, 8, 0, 6, 4, 1, 5, 7, 0, 4, 6, 9, 1, 3, 2, 5, 8};
  static const uint8_t inverse_values[INVERSE_TABLE_SIZE] = {0, 4, 3, 2, 1,
                                                             5, 6, 7, 8, 9};

  for (size_t i = 0; i < MULTIPLICATION_TABLE_SIZE; ++i) {
    tables->multiplication_table[i] = multiplication_values[i];
  }

  for (size_t i = 0; i < PERMUTATION_TABLE_SIZE; ++i) {
    tables->permutation_table[i] = permutation_values[i];
  }

  for (size_t i = 0; i < INVERSE_TABLE_SIZE; ++i) {
    tables->inverse_table[i] = inverse_values[i];
  }
}

/*
 * Computes the Verhoeff state by walking the digits from right to left with
 * table lookups. Returns the final state, which is 0 for a valid digit string.
 */
uint8_t verhoeff_state_reverse(const uint8_t *digits, size_t digit_count,
                               const VerhoeffTables *tables) {
  uint8_t state = 0u;
  size_t position = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint8_t digit = (uint8_t)(digits[digit_count] % 10u);
    uint8_t permuted_value =
        tables->permutation_table[(position % PERMUTATION_CYCLE_LENGTH) * 10u +
                                  digit];

    state = tables->multiplication_table[(size_t)state * 10u + permuted_value];
    ++position;
  }

  return state;
}

/*
 * Computes the Verhoeff state from right to left, masking the permutation
 * position instead of taking a modulus. Returns the final state, which is 0 for
 * a valid digit string.
 */
uint8_t verhoeff_state_mask_step(const uint8_t *digits, size_t digit_count,
                                 const VerhoeffTables *tables) {
  uint8_t state = 0u;
  size_t position = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint8_t digit = (uint8_t)(digits[digit_count] % 10u);

    state =
        tables->multiplication_table[(size_t)state * 10u +
                                     tables->permutation_table[position * 10u +
                                                               digit]];
    position = (position + 1u) & 0x7u;
  }

  return state;
}

/*
 * Computes the Verhoeff state from right to left with the loop unrolled four
 * digits at a time. Returns the final state, which is 0 for a valid digit
 * string.
 */
uint8_t verhoeff_state_unrolled_by_four(const uint8_t *digits,
                                        size_t digit_count,
                                        const VerhoeffTables *tables) {
  uint8_t state = 0u;
  size_t position = 0u;

  while (digit_count >= 4u) {
    --digit_count;

    uint8_t first_digit = (uint8_t)(digits[digit_count] % 10u);
    uint8_t first_permuted_value =
        tables->permutation_table[position * 10u + first_digit];

    state =
        tables
            ->multiplication_table[(size_t)state * 10u + first_permuted_value];
    position = (position + 1u) & 0x7u;

    --digit_count;

    uint8_t second_digit = (uint8_t)(digits[digit_count] % 10u);
    uint8_t second_permuted_value =
        tables->permutation_table[position * 10u + second_digit];

    state =
        tables
            ->multiplication_table[(size_t)state * 10u + second_permuted_value];
    position = (position + 1u) & 0x7u;

    --digit_count;

    uint8_t third_digit = (uint8_t)(digits[digit_count] % 10u);
    uint8_t third_permuted_value =
        tables->permutation_table[position * 10u + third_digit];

    state =
        tables
            ->multiplication_table[(size_t)state * 10u + third_permuted_value];
    position = (position + 1u) & 0x7u;

    --digit_count;

    uint8_t fourth_digit = (uint8_t)(digits[digit_count] % 10u);
    uint8_t fourth_permuted_value =
        tables->permutation_table[position * 10u + fourth_digit];

    state =
        tables
            ->multiplication_table[(size_t)state * 10u + fourth_permuted_value];
    position = (position + 1u) & 0x7u;
  }

  while (digit_count > 0u) {
    --digit_count;

    uint8_t digit = (uint8_t)(digits[digit_count] % 10u);
    uint8_t permuted_value = tables->permutation_table[position * 10u + digit];

    state = tables->multiplication_table[(size_t)state * 10u + permuted_value];
    position = (position + 1u) & 0x7u;
  }

  return state;
}

/*
 * Multiplies two elements of the dihedral group D5 using arithmetic instead of
 * a table. Returns the product, from 0 to 9.
 */
uint8_t verhoeff_multiply_d5_formula(uint8_t left_element,
                                     uint8_t right_element) {
  uint32_t left_remainder = left_element % 5u;
  uint32_t right_remainder = right_element % 5u;

  if (left_element < 5u) {
    if (right_element < 5u) {
      return (uint8_t)((left_remainder + right_remainder) % 5u);
    }

    return (uint8_t)(5u + ((left_remainder + right_remainder) % 5u));
  }

  if (right_element < 5u) {
    return (uint8_t)(5u + ((left_remainder + 5u - right_remainder) % 5u));
  }

  return (uint8_t)((left_remainder + 5u - right_remainder) % 5u);
}

/*
 * Applies the Verhoeff permutation to a digit by repeating the base permutation
 * position times. Returns the permuted digit, from 0 to 9.
 */
uint8_t verhoeff_iterate_permutation(uint8_t position, uint8_t digit) {
  static const uint8_t base_permutation[10] = {1, 5, 7, 6, 2, 8, 3, 0, 9, 4};
  uint8_t permuted_value = (uint8_t)(digit % 10u);
  uint32_t step_count = position & 0x7u;

  for (uint32_t i = 0; i < step_count; ++i) {
    permuted_value = base_permutation[permuted_value];
  }

  return permuted_value;
}

/*
 * Computes the Verhoeff state with the D5 formula and the iterated permutation,
 * from right to left. Returns the final state, which is 0 for a valid digit
 * string.
 */
uint8_t verhoeff_state_algebraic(const uint8_t *digits, size_t digit_count) {
  uint8_t state = 0u;
  uint8_t position = 0u;

  while (digit_count > 0u) {
    --digit_count;

    uint8_t permuted_value =
        verhoeff_iterate_permutation(position, digits[digit_count]);

    state = verhoeff_multiply_d5_formula(state, permuted_value);
    position = (uint8_t)((position + 1u) & 0x7u);
  }

  return state;
}

/*
 * Computes the Verhoeff check digit for a payload of digits.
 * Returns the check digit, from 0 to 9.
 */
uint8_t verhoeff_check_digit(const uint8_t *payload, size_t payload_digit_count,
                             const VerhoeffTables *tables) {
  uint8_t state = 0u;
  size_t position = 1u;

  while (payload_digit_count > 0u) {
    --payload_digit_count;

    uint8_t digit = (uint8_t)(payload[payload_digit_count] % 10u);

    state =
        tables->multiplication_table[(size_t)state * 10u +
                                     tables->permutation_table[position * 10u +
                                                               digit]];
    position = (position + 1u) & 0x7u;
  }

  return tables->inverse_table[state];
}

/*
 * Checks a digit string with the Verhoeff algorithm.
 * Returns 1 if the digit string is valid, otherwise 0.
 */
uint32_t verhoeff_validate(const uint8_t *digits, size_t digit_count,
                           const VerhoeffTables *tables) {
  return (uint32_t)(verhoeff_state_mask_step(digits, digit_count, tables) ==
                    0u);
}

/*
 * Computes the Verhoeff state of a 64-bit number by peeling off its decimal
 * digits. Returns the final state, which is 0 for a valid number.
 */
uint8_t verhoeff_state_u64(uint64_t number, const VerhoeffTables *tables) {
  uint8_t state = 0u;
  size_t position = 0u;

  do {
    uint8_t digit = (uint8_t)(number % 10u);

    number /= 10u;
    state =
        tables->multiplication_table[(size_t)state * 10u +
                                     tables->permutation_table[position * 10u +
                                                               digit]];
    position = (position + 1u) & 0x7u;
  } while (number > 0u);

  return state;
}

/*
 * Computes the Verhoeff state of ASCII digit characters, walking from right to
 * left. Returns the final state, or 255 if a character is not a decimal digit.
 */
uint8_t verhoeff_state_ascii(const char *text, size_t character_count,
                             const VerhoeffTables *tables) {
  uint8_t state = 0u;
  size_t position = 0u;

  while (character_count > 0u) {
    --character_count;

    uint32_t digit = (uint32_t)(unsigned char)(text[character_count] - '0');

    if (digit > 9u) {
      return 255u;
    }

    state =
        tables->multiplication_table[(size_t)state * 10u +
                                     tables->permutation_table[position * 10u +
                                                               digit]];
    position = (position + 1u) & 0x7u;
  }

  return state;
}

/*
 * Checks that every element times its inverse gives the identity in the
 * multiplication table. Returns 1 if the inverse table is consistent, otherwise
 * 0.
 */
uint32_t verhoeff_verify_inverse(const VerhoeffTables *tables) {
  for (size_t i = 0; i < 10u; ++i) {
    if (tables->multiplication_table[i * 10u + tables->inverse_table[i]] !=
        0u) {
      return 0u;
    }
  }

  return 1u;
}

/*
 * Runs every Verhoeff variant on generated digits and checks the result.
 * Returns an exit code derived from all the results.
 */
int main(int argc, char **argv) {
  VerhoeffTables tables;
  uint8_t digits[CHECKED_DIGIT_COUNT];
  char ascii_digits[CHECKED_DIGIT_COUNT];

  verhoeff_tables_init(&tables);

  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 7u;
  uint64_t number = 0u;

  for (size_t i = 0; i < PAYLOAD_DIGIT_COUNT; ++i) {
    uint8_t digit = (uint8_t)((seed + (uint32_t)i * 9u) % 10u);

    digits[i] = digit;
    ascii_digits[i] = (char)('0' + digit);
    number = number * 10u + digit;
  }

  uint8_t check_digit =
      verhoeff_check_digit(digits, PAYLOAD_DIGIT_COUNT, &tables);

  digits[PAYLOAD_DIGIT_COUNT] = check_digit;
  ascii_digits[PAYLOAD_DIGIT_COUNT] = (char)('0' + check_digit);

  uint32_t combined_result = 0u;

  combined_result ^=
      verhoeff_state_reverse(digits, CHECKED_DIGIT_COUNT, &tables);
  combined_result ^=
      verhoeff_state_mask_step(digits, CHECKED_DIGIT_COUNT, &tables);
  combined_result ^=
      verhoeff_state_unrolled_by_four(digits, CHECKED_DIGIT_COUNT, &tables);
  combined_result ^= verhoeff_state_algebraic(digits, CHECKED_DIGIT_COUNT);
  combined_result ^= verhoeff_validate(digits, CHECKED_DIGIT_COUNT, &tables);
  combined_result ^= verhoeff_state_u64(number * 10u + check_digit, &tables);
  combined_result ^=
      verhoeff_state_ascii(ascii_digits, CHECKED_DIGIT_COUNT, &tables);
  combined_result ^= verhoeff_verify_inverse(&tables);
  combined_result ^= (uint32_t)check_digit;

  return (int)((combined_result ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
