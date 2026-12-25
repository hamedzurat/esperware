// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define MAX_QUOTIENT_COUNT 128
#define VALUE_COUNT 12
#define EXIT_CODE_MASK 0x7fu

struct ExtendedGcdResult {
  int64_t gcd_value;
  int64_t x_coefficient;
  int64_t y_coefficient;
};

struct DiophantineResult {
  uint32_t solvable;
  int64_t x_solution;
  int64_t y_solution;
};

/*
 * Computes the GCD and Bezout coefficients with the iterative extended
 * Euclidean algorithm. Returns the GCD and the coefficients x and y with a * x
 * + b * y = gcd.
 */
struct ExtendedGcdResult extended_gcd_iterative(int64_t first_input,
                                                int64_t second_input) {
  int64_t old_remainder = first_input;
  int64_t remainder = second_input;
  int64_t old_s_coefficient = 1;
  int64_t s_coefficient = 0;
  int64_t old_t_coefficient = 0;
  int64_t t_coefficient = 1;

  while (remainder != 0) {
    int64_t quotient = old_remainder / remainder;
    int64_t next_remainder = old_remainder - quotient * remainder;
    int64_t next_s_coefficient = old_s_coefficient - quotient * s_coefficient;
    int64_t next_t_coefficient = old_t_coefficient - quotient * t_coefficient;

    old_remainder = remainder;
    remainder = next_remainder;
    old_s_coefficient = s_coefficient;
    s_coefficient = next_s_coefficient;
    old_t_coefficient = t_coefficient;
    t_coefficient = next_t_coefficient;
  }

  struct ExtendedGcdResult result = {old_remainder, old_s_coefficient,
                                     old_t_coefficient};

  return result;
}

/*
 * Computes the GCD and Bezout coefficients with the recursive extended
 * Euclidean algorithm. Returns the GCD and the coefficients x and y with a * x
 * + b * y = gcd.
 */
struct ExtendedGcdResult extended_gcd_recursive(int64_t first_input,
                                                int64_t second_input) {
  if (second_input == 0) {
    struct ExtendedGcdResult base_result = {first_input, 1, 0};

    return base_result;
  }

  struct ExtendedGcdResult sub_result =
      extended_gcd_recursive(second_input, first_input % second_input);
  int64_t quotient = first_input / second_input;
  struct ExtendedGcdResult result = {
      sub_result.gcd_value, sub_result.y_coefficient,
      sub_result.x_coefficient - quotient * sub_result.y_coefficient};

  return result;
}

/*
 * Computes the GCD and Bezout coefficients by storing the quotients on an
 * explicit stack. Returns the GCD and the coefficients x and y with a * x + b *
 * y = gcd.
 */
struct ExtendedGcdResult extended_gcd_explicit_stack(int64_t first_input,
                                                     int64_t second_input) {
  int64_t quotients[MAX_QUOTIENT_COUNT];
  size_t quotient_count = 0;

  while (second_input != 0 && quotient_count < MAX_QUOTIENT_COUNT) {
    quotients[quotient_count++] = first_input / second_input;

    int64_t remainder = first_input % second_input;

    first_input = second_input;
    second_input = remainder;
  }

  int64_t x_coefficient = 1;
  int64_t y_coefficient = 0;

  while (quotient_count > 0u) {
    int64_t quotient = quotients[--quotient_count];
    int64_t next_x_coefficient = y_coefficient;
    int64_t next_y_coefficient = x_coefficient - quotient * y_coefficient;

    x_coefficient = next_x_coefficient;
    y_coefficient = next_y_coefficient;
  }

  struct ExtendedGcdResult result = {first_input, x_coefficient, y_coefficient};

  return result;
}

/*
 * Computes the GCD and the x coefficient, then recovers y from the original
 * inputs. Returns the GCD and the coefficients x and y, with y set to 0 when
 * the second input is 0.
 */
struct ExtendedGcdResult extended_gcd_half_bezout(int64_t first_input,
                                                  int64_t second_input) {
  int64_t original_first_input = first_input;
  int64_t original_second_input = second_input;
  int64_t old_remainder = first_input;
  int64_t remainder = second_input;
  int64_t old_s_coefficient = 1;
  int64_t s_coefficient = 0;

  while (remainder != 0) {
    int64_t quotient = old_remainder / remainder;
    int64_t next_remainder = old_remainder - quotient * remainder;
    int64_t next_s_coefficient = old_s_coefficient - quotient * s_coefficient;

    old_remainder = remainder;
    remainder = next_remainder;
    old_s_coefficient = s_coefficient;
    s_coefficient = next_s_coefficient;
  }

  int64_t y_coefficient =
      original_second_input == 0
          ? 0
          : (old_remainder - original_first_input * old_s_coefficient) /
                original_second_input;
  struct ExtendedGcdResult result = {old_remainder, old_s_coefficient,
                                     y_coefficient};

  return result;
}

/*
 * Computes the GCD and Bezout coefficients on unsigned values, flipping signs
 * by iteration parity. Returns the GCD and the coefficients x and y with a * x
 * + b * y = gcd.
 */
struct ExtendedGcdResult extended_gcd_unsigned_track(uint64_t first_input,
                                                     uint64_t second_input) {
  uint64_t old_remainder = first_input;
  uint64_t remainder = second_input;
  uint64_t old_s_coefficient = 1u;
  uint64_t s_coefficient = 0u;
  uint64_t old_t_coefficient = 0u;
  uint64_t t_coefficient = 1u;
  uint32_t iteration_parity = 0u;

  while (remainder != 0u) {
    uint64_t quotient = old_remainder / remainder;
    uint64_t next_remainder = old_remainder - quotient * remainder;
    uint64_t next_s_coefficient = old_s_coefficient + quotient * s_coefficient;
    uint64_t next_t_coefficient = old_t_coefficient + quotient * t_coefficient;

    old_remainder = remainder;
    remainder = next_remainder;
    old_s_coefficient = s_coefficient;
    s_coefficient = next_s_coefficient;
    old_t_coefficient = t_coefficient;
    t_coefficient = next_t_coefficient;
    iteration_parity ^= 1u;
  }

  int64_t x_coefficient = iteration_parity != 0u ? -(int64_t)old_s_coefficient
                                                 : (int64_t)old_s_coefficient;
  int64_t y_coefficient = iteration_parity != 0u ? (int64_t)old_t_coefficient
                                                 : -(int64_t)old_t_coefficient;
  struct ExtendedGcdResult result = {(int64_t)old_remainder, x_coefficient,
                                     y_coefficient};

  return result;
}

/*
 * Computes the modular inverse of value modulo modulus.
 * Returns the inverse in [0, modulus), or 0 if none exists.
 */
uint64_t extended_gcd_mod_inverse(uint64_t value, uint64_t modulus) {
  if (modulus <= 1u) {
    return 0u;
  }

  struct ExtendedGcdResult result =
      extended_gcd_iterative((int64_t)(value % modulus), (int64_t)modulus);

  if (result.gcd_value != 1) {
    return 0u;
  }

  int64_t inverse = result.x_coefficient % (int64_t)modulus;

  if (inverse < 0) {
    inverse += (int64_t)modulus;
  }

  return (uint64_t)inverse;
}

/*
 * Computes the modular inverse of value modulo modulus, adjusting negative
 * results with a mask. Returns the inverse in [0, modulus), or 0 if none
 * exists.
 */
uint64_t extended_gcd_mod_inverse_branchless(uint64_t value, uint64_t modulus) {
  if (modulus <= 1u) {
    return 0u;
  }

  struct ExtendedGcdResult result =
      extended_gcd_iterative((int64_t)(value % modulus), (int64_t)modulus);
  int64_t signed_modulus = (int64_t)modulus;
  int64_t x_remainder = result.x_coefficient % signed_modulus;
  uint64_t negative_mask = 0ULL - (uint64_t)(x_remainder < 0);
  uint64_t adjusted = ((uint64_t)x_remainder + (negative_mask & modulus));
  uint64_t valid_mask = 0ULL - (uint64_t)(result.gcd_value == 1);

  return adjusted & valid_mask;
}

/*
 * Solves a * x + b * y = c for integer x and y.
 * Returns solvable = 1 with one solution when a solution exists, otherwise
 * solvable = 0.
 */
struct DiophantineResult
extended_gcd_diophantine_solve(int64_t first_coefficient,
                               int64_t second_coefficient,
                               int64_t constant_term) {
  struct DiophantineResult result = {0u, 0, 0};

  if (first_coefficient == 0 && second_coefficient == 0) {
    result.solvable = (uint32_t)(constant_term == 0);
    return result;
  }

  struct ExtendedGcdResult gcd_result =
      extended_gcd_iterative(first_coefficient, second_coefficient);

  if (constant_term % gcd_result.gcd_value != 0) {
    return result;
  }

  int64_t scale = constant_term / gcd_result.gcd_value;

  result.solvable = 1u;
  result.x_solution = gcd_result.x_coefficient * scale;
  result.y_solution = gcd_result.y_coefficient * scale;

  return result;
}

/*
 * Combines two congruences x = r1 mod m1 and x = r2 mod m2 with the Chinese
 * remainder theorem. Returns the combined residue, or 0 if the moduli are not
 * coprime.
 */
uint64_t extended_gcd_crt_pair(uint64_t first_remainder, uint64_t first_modulus,
                               uint64_t second_remainder,
                               uint64_t second_modulus) {
  uint64_t inverse = extended_gcd_mod_inverse(first_modulus, second_modulus);

  if (inverse == 0u) {
    return 0u;
  }

  uint64_t difference = (second_remainder % second_modulus + second_modulus -
                         (first_remainder % second_modulus)) %
                        second_modulus;
  uint64_t lift_multiplier = (difference * inverse) % second_modulus;

  return (first_remainder % first_modulus) + first_modulus * lift_multiplier;
}

/*
 * Computes the GCD and Bezout coefficients with the binary extended Euclidean
 * algorithm. Returns the GCD and the coefficients x and y with a * x + b * y =
 * gcd.
 */
struct ExtendedGcdResult extended_gcd_binary(uint64_t first_input,
                                             uint64_t second_input) {
  uint64_t common_factor = 1u;

  while (((first_input | second_input) & 1u) == 0u && first_input != 0u &&
         second_input != 0u) {
    first_input >>= 1;
    second_input >>= 1;
    common_factor <<= 1;
  }

  int64_t left_value = (int64_t)first_input;
  int64_t right_value = (int64_t)second_input;
  int64_t left_x_coefficient = 1;
  int64_t left_y_coefficient = 0;
  int64_t right_x_coefficient = 0;
  int64_t right_y_coefficient = 1;

  while (left_value != 0) {
    while ((left_value & 1) == 0) {
      left_value /= 2;

      if (((left_x_coefficient | left_y_coefficient) & 1) != 0) {
        left_x_coefficient += (int64_t)second_input;
        left_y_coefficient -= (int64_t)first_input;
      }

      left_x_coefficient /= 2;
      left_y_coefficient /= 2;
    }

    while ((right_value & 1) == 0) {
      right_value /= 2;

      if (((right_x_coefficient | right_y_coefficient) & 1) != 0) {
        right_x_coefficient += (int64_t)second_input;
        right_y_coefficient -= (int64_t)first_input;
      }

      right_x_coefficient /= 2;
      right_y_coefficient /= 2;
    }

    if (left_value >= right_value) {
      left_value -= right_value;
      left_x_coefficient -= right_x_coefficient;
      left_y_coefficient -= right_y_coefficient;
    } else {
      right_value -= left_value;
      right_x_coefficient -= left_x_coefficient;
      right_y_coefficient -= left_y_coefficient;
    }
  }

  struct ExtendedGcdResult result = {(int64_t)common_factor * right_value,
                                     right_x_coefficient, right_y_coefficient};

  return result;
}

/*
 * Stores the modular inverse of each value in inverses.
 * Returns nothing.
 */
void extended_gcd_batch_inverses(const uint64_t *values, uint64_t *inverses,
                                 size_t count, uint64_t modulus) {
  for (size_t i = 0; i < count; ++i) {
    inverses[i] = extended_gcd_mod_inverse(values[i], modulus);
  }
}

int main(int argc, char **argv) {
  uint64_t first_input =
      (uint64_t)(unsigned)argc * 7u + (unsigned char)argv[0][0] + 19u;
  uint64_t second_input = 101u + ((uint64_t)(unsigned)argc & 15u) * 2u;
  uint64_t values[VALUE_COUNT];
  uint64_t inverses[VALUE_COUNT];

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    values[i] = first_input + (uint64_t)(i * 3u + 1u);
  }

  struct ExtendedGcdResult iterative_result =
      extended_gcd_iterative((int64_t)first_input, (int64_t)second_input);
  struct ExtendedGcdResult recursive_result =
      extended_gcd_recursive((int64_t)first_input, (int64_t)second_input);
  struct ExtendedGcdResult explicit_stack_result =
      extended_gcd_explicit_stack((int64_t)first_input, (int64_t)second_input);
  struct ExtendedGcdResult half_bezout_result =
      extended_gcd_half_bezout((int64_t)first_input, (int64_t)second_input);
  struct ExtendedGcdResult unsigned_track_result =
      extended_gcd_unsigned_track(first_input, second_input);
  uint64_t mod_inverse_result =
      extended_gcd_mod_inverse(first_input, second_input);
  uint64_t branchless_mod_inverse_result =
      extended_gcd_mod_inverse_branchless(first_input, second_input);
  struct DiophantineResult diophantine_result = extended_gcd_diophantine_solve(
      (int64_t)first_input, (int64_t)second_input,
      (int64_t)(first_input + second_input));
  uint64_t crt_result =
      extended_gcd_crt_pair(first_input % 13u, 13u, second_input % 17u, 17u);
  struct ExtendedGcdResult binary_result =
      extended_gcd_binary(first_input, second_input);

  extended_gcd_batch_inverses(values, inverses, VALUE_COUNT, second_input);

  uint64_t checksum =
      (uint64_t)(iterative_result.gcd_value + iterative_result.x_coefficient +
                 iterative_result.y_coefficient +
                 recursive_result.x_coefficient +
                 explicit_stack_result.y_coefficient +
                 half_bezout_result.y_coefficient +
                 unsigned_track_result.x_coefficient) +
      mod_inverse_result + branchless_mod_inverse_result +
      diophantine_result.solvable +
      (uint64_t)(diophantine_result.x_solution +
                 diophantine_result.y_solution) +
      crt_result +
      (uint64_t)(binary_result.gcd_value + binary_result.x_coefficient +
                 binary_result.y_coefficient);

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    checksum ^= inverses[i];
  }

  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
