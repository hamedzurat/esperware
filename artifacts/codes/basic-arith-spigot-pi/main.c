// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define MAX_RABINOWITZ_WAGON_DIGITS 20u
#define RABINOWITZ_WAGON_CELL_CAPACITY 72
#define DIGIT_HASH_MULTIPLIER 31u
#define MAX_XOR_PACK_DIGITS 16u
#define XOR_PACK_CELL_CAPACITY 60
#define MAX_HEXADECIMAL_DIGITS 16u
#define HEXADECIMAL_CELL_CAPACITY 80
#define HEXADECIMAL_BASE 16u
#define HEXADECIMAL_HASH_MULTIPLIER 17u
#define HEXADECIMAL_DIGIT_MASK 0xfu
#define BITS_PER_HEXADECIMAL_DIGIT 4u
#define MAX_CHUNK_COUNT 6u
#define BASE_10000_CELL_CAPACITY 96
#define CELLS_PER_CHUNK 14u
#define BASE_10000_INITIAL_CELL_VALUE 2000u
#define CHUNK_BASE 10000u
#define CHUNK_HASH_MULTIPLIER 131u
#define FIXED_POINT_SHIFT 32u
#define EXIT_CODE_MASK 0x7fu

/*
 * Computes pi digits with the Rabinowitz-Wagon spigot and hashes them in order.
 * Returns the digit hash.
 */
uint32_t compute_spigot_pi_rabinowitz_wagon_basic(unsigned digit_count) {
  if (digit_count > MAX_RABINOWITZ_WAGON_DIGITS) {
    digit_count = MAX_RABINOWITZ_WAGON_DIGITS;
  }

  uint32_t remainder_cells[RABINOWITZ_WAGON_CELL_CAPACITY];
  unsigned cell_count = (10u * digit_count) / 3u + 1u;

  for (unsigned i = 0u; i < cell_count; ++i) {
    remainder_cells[i] = 2u;
  }

  uint32_t pending_nine_count = 0u;
  uint32_t previous_digit = 0u;
  uint32_t digit_hash = 0u;

  for (unsigned j = 0u; j < digit_count; ++j) {
    uint32_t quotient = 0u;

    for (unsigned i = cell_count; i > 0u; --i) {
      uint32_t cell_index = i - 1u;
      uint32_t dividend = 10u * remainder_cells[cell_index] + quotient * i;
      uint32_t denominator = 2u * i - 1u;

      remainder_cells[cell_index] = dividend % denominator;
      quotient = dividend / denominator;
    }

    remainder_cells[0] = quotient % 10u;
    quotient /= 10u;

    if (quotient == 9u) {
      ++pending_nine_count;
    } else if (quotient == 10u) {
      digit_hash = digit_hash * DIGIT_HASH_MULTIPLIER + (previous_digit + 1u);
      previous_digit = 0u;
      pending_nine_count = 0u;
    } else {
      digit_hash = digit_hash * DIGIT_HASH_MULTIPLIER + previous_digit;
      previous_digit = quotient;

      for (unsigned k = 0u; k < pending_nine_count; ++k) {
        digit_hash = digit_hash * DIGIT_HASH_MULTIPLIER + 9u;
      }

      pending_nine_count = 0u;
    }
  }

  return digit_hash * DIGIT_HASH_MULTIPLIER + previous_digit;
}

/*
 * Computes pi in base 10000 with the spigot, one chunk of 14 cells at a time.
 * Returns a hash of the chunk values.
 */
uint32_t compute_spigot_pi_base_10000(unsigned chunk_count) {
  if (chunk_count > MAX_CHUNK_COUNT) {
    chunk_count = MAX_CHUNK_COUNT;
  }

  uint32_t remainder_cells[BASE_10000_CELL_CAPACITY];
  unsigned cell_count = chunk_count * CELLS_PER_CHUNK;

  for (unsigned i = 0u; i < cell_count; ++i) {
    remainder_cells[i] = BASE_10000_INITIAL_CELL_VALUE;
  }

  uint32_t carry = 0u;
  uint32_t accumulator = 0u;

  for (unsigned remaining_cells = cell_count; remaining_cells > 0u;
       remaining_cells -= CELLS_PER_CHUNK) {
    uint32_t running_value = 0u;

    for (unsigned i = remaining_cells; i > 0u; --i) {
      running_value += remainder_cells[i - 1u] * CHUNK_BASE;

      uint32_t denominator = 2u * i - 1u;

      remainder_cells[i - 1u] = running_value % denominator;
      running_value /= denominator;

      if (i > 1u) {
        running_value *= i - 1u;
      }
    }

    accumulator = accumulator * CHUNK_HASH_MULTIPLIER +
                  (carry + running_value / CHUNK_BASE);
    carry = running_value % CHUNK_BASE;
  }

  return accumulator;
}

/*
 * Computes pi digits with the Rabinowitz-Wagon spigot and sums them.
 * Returns the digit sum.
 */
uint32_t compute_spigot_pi_rabinowitz_wagon_digit_sum(unsigned digit_count) {
  if (digit_count > MAX_RABINOWITZ_WAGON_DIGITS) {
    digit_count = MAX_RABINOWITZ_WAGON_DIGITS;
  }

  uint32_t remainder_cells[RABINOWITZ_WAGON_CELL_CAPACITY];
  unsigned cell_count = (10u * digit_count) / 3u + 1u;

  for (unsigned i = 0u; i < cell_count; ++i) {
    remainder_cells[i] = 2u;
  }

  uint32_t digit_sum = 0u;
  uint32_t pending_nine_count = 0u;
  uint32_t previous_digit = 0u;

  for (unsigned j = 0u; j < digit_count; ++j) {
    uint32_t quotient = 0u;

    for (unsigned i = cell_count; i > 0u; --i) {
      uint32_t dividend = 10u * remainder_cells[i - 1u] + quotient * i;
      uint32_t denominator = 2u * i - 1u;

      remainder_cells[i - 1u] = dividend % denominator;
      quotient = dividend / denominator;
    }

    remainder_cells[0] = quotient % 10u;
    quotient /= 10u;

    if (quotient == 9u) {
      ++pending_nine_count;
    } else if (quotient == 10u) {
      digit_sum += previous_digit + 1u;
      previous_digit = 0u;
      pending_nine_count = 0u;
    } else {
      digit_sum += previous_digit + 9u * pending_nine_count;
      previous_digit = quotient;
      pending_nine_count = 0u;
    }
  }

  return digit_sum + previous_digit;
}

/*
 * Computes pi digits with the Rabinowitz-Wagon spigot and folds each digit into
 * a rotating XOR hash. Returns the rotating XOR hash.
 */
uint32_t compute_spigot_pi_rabinowitz_wagon_xor_pack(unsigned digit_count) {
  if (digit_count > MAX_XOR_PACK_DIGITS) {
    digit_count = MAX_XOR_PACK_DIGITS;
  }

  uint32_t remainder_cells[XOR_PACK_CELL_CAPACITY];
  unsigned cell_count = (10u * digit_count) / 3u + 1u;

  for (unsigned i = 0u; i < cell_count; ++i) {
    remainder_cells[i] = 2u;
  }

  uint32_t rotating_xor_hash = 0u;

  for (unsigned j = 0u; j < digit_count; ++j) {
    uint32_t quotient = 0u;

    for (unsigned i = cell_count; i > 0u; --i) {
      uint32_t dividend = 10u * remainder_cells[i - 1u] + quotient * i;
      uint32_t denominator = 2u * i - 1u;

      remainder_cells[i - 1u] = dividend % denominator;
      quotient = dividend / denominator;
    }

    remainder_cells[0] = quotient % 10u;
    rotating_xor_hash =
        ((rotating_xor_hash << 4u) | (rotating_xor_hash >> 28u)) ^
        (quotient / 10u);
  }

  return rotating_xor_hash;
}

/*
 * Computes pi digits with the Rabinowitz-Wagon spigot in base 16 and hashes
 * them. Returns the hexadecimal digit hash.
 */
uint32_t compute_spigot_pi_rabinowitz_wagon_hexadecimal(unsigned digit_count) {
  if (digit_count > MAX_HEXADECIMAL_DIGITS) {
    digit_count = MAX_HEXADECIMAL_DIGITS;
  }

  uint32_t remainder_cells[HEXADECIMAL_CELL_CAPACITY];
  unsigned cell_count = BITS_PER_HEXADECIMAL_DIGIT * digit_count + 1u;

  for (unsigned i = 0u; i < cell_count; ++i) {
    remainder_cells[i] = 2u;
  }

  uint32_t digit_hash = 0u;

  for (unsigned j = 0u; j < digit_count; ++j) {
    uint32_t quotient = 0u;

    for (unsigned i = cell_count; i > 0u; --i) {
      uint32_t dividend =
          HEXADECIMAL_BASE * remainder_cells[i - 1u] + quotient * i;
      uint32_t denominator = 2u * i - 1u;

      remainder_cells[i - 1u] = dividend % denominator;
      quotient = dividend / denominator;
    }

    remainder_cells[0] = quotient & HEXADECIMAL_DIGIT_MASK;
    digit_hash = (digit_hash * HEXADECIMAL_HASH_MULTIPLIER) ^
                 (quotient >> BITS_PER_HEXADECIMAL_DIGIT);
  }

  return digit_hash;
}

/*
 * Computes arctan(1 / inverse_x) in 32-bit fixed point with the first
 * term_count series terms. Returns the scaled sum.
 */
static uint64_t compute_arctan_of_inverse_fixed_point_32(uint64_t inverse_x,
                                                         unsigned term_count) {
  uint64_t inverse_x_squared = inverse_x * inverse_x;
  uint64_t term = (1ull << FIXED_POINT_SHIFT) / inverse_x;
  uint64_t sum = term;

  for (unsigned k = 1u; k < term_count; ++k) {
    term /= inverse_x_squared;

    if (term == 0u) {
      break;
    }

    uint64_t contribution = term / (uint64_t)(2u * k + 1u);

    sum = (k & 1u) ? (sum - contribution) : (sum + contribution);
  }

  return sum;
}

/*
 * Computes pi with Machin's arctan formula in 32-bit fixed point.
 * Returns the scaled value of pi.
 */
uint64_t compute_spigot_pi_arctan_machin(unsigned term_count) {
  uint64_t arctan_of_five =
      compute_arctan_of_inverse_fixed_point_32(5u, term_count);
  uint64_t arctan_of_239 =
      compute_arctan_of_inverse_fixed_point_32(239u, term_count);

  return 16u * arctan_of_five - 4u * arctan_of_239;
}

/*
 * Computes pi with Stormer's four-term arctan formula in 32-bit fixed point.
 * Returns the scaled value of pi.
 */
uint64_t compute_spigot_pi_arctan_stormer(unsigned term_count) {
  uint64_t arctan_of_57 =
      compute_arctan_of_inverse_fixed_point_32(57u, term_count);
  uint64_t arctan_of_239 =
      compute_arctan_of_inverse_fixed_point_32(239u, term_count);
  uint64_t arctan_of_682 =
      compute_arctan_of_inverse_fixed_point_32(682u, term_count);
  uint64_t arctan_of_12943 =
      compute_arctan_of_inverse_fixed_point_32(12943u, term_count);

  return 44u * arctan_of_57 + 7u * arctan_of_239 - 12u * arctan_of_682 +
         24u * arctan_of_12943;
}

/*
 * Computes pi with Euler's arctan formula in 32-bit fixed point.
 * Returns the scaled value of pi.
 */
uint64_t compute_spigot_pi_arctan_euler(unsigned term_count) {
  return 4u * (compute_arctan_of_inverse_fixed_point_32(2u, term_count) +
               compute_arctan_of_inverse_fixed_point_32(3u, term_count));
}

/*
 * Computes pi with the Leibniz series, pairing each positive and negative term.
 * Returns the scaled sum in 32-bit fixed point.
 */
uint64_t compute_spigot_pi_leibniz_paired(unsigned term_count) {
  uint64_t sum = 0u;

  for (unsigned k = 0u; k < term_count; ++k) {
    uint64_t first_factor = (uint64_t)(4u * k + 1u);
    uint64_t second_factor = (uint64_t)(4u * k + 3u);

    sum += (8ull << FIXED_POINT_SHIFT) / (first_factor * second_factor);
  }

  return sum;
}

/*
 * Computes pi with the Nilakantha series in 32-bit fixed point.
 * Returns the scaled value of pi.
 */
uint64_t compute_spigot_pi_nilakantha_fixed_point_32(unsigned term_count) {
  uint64_t sum = 3ull << FIXED_POINT_SHIFT;

  for (unsigned k = 1u; k <= term_count; ++k) {
    uint64_t even_number = (uint64_t)(2u * k);
    uint64_t denominator =
        even_number * (even_number + 1u) * (even_number + 2u);
    uint64_t contribution = (4ull << FIXED_POINT_SHIFT) / denominator;

    sum = (k & 1u) ? (sum + contribution) : (sum - contribution);
  }

  return sum;
}

/*
 * Computes pi with the Wallis product in 32-bit fixed point.
 * Returns the scaled value of pi.
 */
uint64_t compute_spigot_pi_wallis_fixed_point_32(unsigned pair_count) {
  uint64_t product = 2ull << FIXED_POINT_SHIFT;

  for (unsigned k = 1u; k <= pair_count; ++k) {
    uint64_t numerator = 4ull * (uint64_t)k * (uint64_t)k;
    uint64_t denominator = numerator - 1ull;

    product = (product * numerator) / denominator;
  }

  return product;
}

/*
 * Runs every spigot and series variant on values derived from the program
 * arguments. Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  unsigned digit_count = 8u + (seed % 10u);
  unsigned chunk_count = 2u + (seed % 4u);
  unsigned term_count = 12u + (seed % 16u);
  uint64_t mix =
      (uint64_t)compute_spigot_pi_rabinowitz_wagon_basic(digit_count) ^
      (uint64_t)compute_spigot_pi_base_10000(chunk_count) ^
      (uint64_t)compute_spigot_pi_rabinowitz_wagon_digit_sum(digit_count) ^
      (uint64_t)compute_spigot_pi_rabinowitz_wagon_xor_pack(digit_count) ^
      (uint64_t)compute_spigot_pi_rabinowitz_wagon_hexadecimal(digit_count) ^
      compute_spigot_pi_arctan_machin(term_count) ^
      compute_spigot_pi_arctan_stormer(term_count) ^
      compute_spigot_pi_arctan_euler(term_count) ^
      compute_spigot_pi_leibniz_paired(term_count) ^
      compute_spigot_pi_nilakantha_fixed_point_32(term_count) ^
      compute_spigot_pi_wallis_fixed_point_32(term_count);

  return (int)((mix ^ (mix >> 32u)) & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
