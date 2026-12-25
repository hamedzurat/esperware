// @esw loop array static_local char bits
#include <stddef.h>
#include <stdint.h>

#define NIBBLE_COUNT 16u
#define HAMMING74_CODEWORD_BIT_COUNT 7u
#define SECDED_CODEWORD_BIT_COUNT 8u
#define SECDED_OVERALL_PARITY_POSITION 7u
#define HAMMING1511_CODEWORD_BIT_COUNT 15u
#define HAMMING1511_PARITY_BIT_LIMIT 8u
#define HAMMING1511_DATA_SEED_MULTIPLIER 37u
#define HAMMING1511_DATA_STRIDE 131u
#define HAMMING1511_DATA_MASK 0x7ffu

/*
 * Encodes a 4-bit nibble as a Hamming(7,4) codeword using shift operations.
 * Returns the 7-bit codeword with the parity bits in their standard positions.
 */
uint8_t encode_hamming74_with_shift_operations(uint8_t data_nibble) {
  uint8_t data_bit_0 = (uint8_t)((data_nibble >> 0u) & 1u);
  uint8_t data_bit_1 = (uint8_t)((data_nibble >> 1u) & 1u);
  uint8_t data_bit_2 = (uint8_t)((data_nibble >> 2u) & 1u);
  uint8_t data_bit_3 = (uint8_t)((data_nibble >> 3u) & 1u);
  uint8_t parity_bit_1 = (uint8_t)(data_bit_0 ^ data_bit_1 ^ data_bit_3);
  uint8_t parity_bit_2 = (uint8_t)(data_bit_0 ^ data_bit_2 ^ data_bit_3);
  uint8_t parity_bit_4 = (uint8_t)(data_bit_1 ^ data_bit_2 ^ data_bit_3);

  return (uint8_t)(parity_bit_1 | (parity_bit_2 << 1u) | (data_bit_0 << 2u) |
                   (parity_bit_4 << 3u) | (data_bit_1 << 4u) |
                   (data_bit_2 << 5u) | (data_bit_3 << 6u));
}

/*
 * Encodes a 4-bit nibble as a Hamming(7,4) codeword by XOR-ing generator rows.
 * Returns the 7-bit codeword.
 */
uint8_t encode_hamming74_with_generator_matrix(uint8_t data_nibble) {
  static const uint8_t generator_rows[4] = {0x07u, 0x19u, 0x2au, 0x4bu};
  uint8_t codeword = 0u;

  for (uint32_t i = 0; i < 4u; ++i) {
    if (((data_nibble >> i) & 1u) != 0u) {
      codeword ^= generator_rows[i];
    }
  }

  return codeword;
}

/*
 * Encodes a 4-bit nibble as a Hamming(7,4) codeword using a lookup table.
 * Returns the 7-bit codeword.
 */
uint8_t encode_hamming74_with_lookup_table(uint8_t data_nibble) {
  static const uint8_t codeword_lookup[NIBBLE_COUNT] = {
      0x00u, 0x07u, 0x19u, 0x1eu, 0x2au, 0x2du, 0x33u, 0x34u,
      0x4bu, 0x4cu, 0x52u, 0x55u, 0x61u, 0x66u, 0x78u, 0x7fu};

  return codeword_lookup[data_nibble & 0xfu];
}

/*
 * Computes the Hamming(7,4) syndrome of a codeword.
 * Returns the syndrome, which is the 1-based position of a single-bit error or
 * 0 if none.
 */
uint8_t compute_hamming74_syndrome(uint8_t codeword) {
  uint8_t syndrome_bit_1 = (uint8_t)(((codeword >> 0u) ^ (codeword >> 2u) ^
                                      (codeword >> 4u) ^ (codeword >> 6u)) &
                                     1u);
  uint8_t syndrome_bit_2 = (uint8_t)(((codeword >> 1u) ^ (codeword >> 2u) ^
                                      (codeword >> 5u) ^ (codeword >> 6u)) &
                                     1u);
  uint8_t syndrome_bit_4 = (uint8_t)(((codeword >> 3u) ^ (codeword >> 4u) ^
                                      (codeword >> 5u) ^ (codeword >> 6u)) &
                                     1u);

  return (uint8_t)(syndrome_bit_1 | (syndrome_bit_2 << 1u) |
                   (syndrome_bit_4 << 2u));
}

/*
 * Corrects a single-bit error in a Hamming(7,4) codeword using a branch.
 * Returns the corrected 7-bit codeword.
 */
uint8_t correct_hamming74_with_branch(uint8_t codeword) {
  uint8_t syndrome = compute_hamming74_syndrome(codeword);

  if (syndrome != 0u) {
    codeword ^= (uint8_t)(1u << (syndrome - 1u));
  }

  return codeword & 0x7fu;
}

/*
 * Corrects a single-bit error in a Hamming(7,4) codeword without a branch.
 * Returns the corrected 7-bit codeword.
 */
uint8_t correct_hamming74_branchless(uint8_t codeword) {
  uint32_t syndrome = compute_hamming74_syndrome(codeword);
  uint32_t correction_active_mask = (uint32_t)(0u - (uint32_t)(syndrome != 0u));
  uint32_t correction_shift = (syndrome - 1u) & 7u;

  return (uint8_t)((codeword ^
                    ((1u << correction_shift) & correction_active_mask)) &
                   0x7fu);
}

/*
 * Decodes a Hamming(7,4) codeword back to its 4-bit nibble after correcting
 * errors. Returns the decoded nibble.
 */
uint8_t decode_hamming74(uint8_t codeword) {
  uint8_t corrected_codeword = correct_hamming74_branchless(codeword);
  uint8_t data_bit_0 = (uint8_t)((corrected_codeword >> 2u) & 1u);
  uint8_t data_bit_1 = (uint8_t)((corrected_codeword >> 4u) & 1u);
  uint8_t data_bit_2 = (uint8_t)((corrected_codeword >> 5u) & 1u);
  uint8_t data_bit_3 = (uint8_t)((corrected_codeword >> 6u) & 1u);

  return (uint8_t)(data_bit_0 | (data_bit_1 << 1u) | (data_bit_2 << 2u) |
                   (data_bit_3 << 3u));
}

/*
 * Encodes a 4-bit nibble with one even parity bit above it, a detect-only 5-bit
 * code. Returns the 5-bit codeword, with the parity bit in bit 4.
 */
uint8_t encode_nibble_with_even_parity_bit(uint8_t data_nibble) {
  uint8_t even_parity = 0u;

  for (uint32_t bit_index = 0u; bit_index < 4u; ++bit_index) {
    even_parity ^= (uint8_t)((data_nibble >> bit_index) & 1u);
  }

  return (uint8_t)((data_nibble & 0xfu) | ((even_parity & 1u) << 4u));
}

/*
 * Encodes a 4-bit nibble as a SECDED Hamming(8,4) codeword with an overall
 * parity bit. Returns the 8-bit codeword.
 */
uint8_t encode_hamming84_secded(uint8_t data_nibble) {
  uint8_t codeword = encode_hamming74_with_shift_operations(data_nibble);
  uint8_t overall_parity = (uint8_t)(codeword ^ (codeword >> 4u));

  overall_parity = (uint8_t)(overall_parity ^ (overall_parity >> 2u));
  overall_parity = (uint8_t)(overall_parity ^ (overall_parity >> 1u));

  return (uint8_t)(codeword |
                   ((overall_parity & 1u) << SECDED_OVERALL_PARITY_POSITION));
}

/*
 * Checks a SECDED Hamming(8,4) codeword and corrects a single-bit error when
 * one is found. Returns 0 if no error, 1 if a single error was corrected, or 2
 * if a double error was detected.
 */
uint32_t check_hamming84_secded(uint8_t codeword, uint8_t *out_fixed) {
  uint8_t syndrome = compute_hamming74_syndrome(codeword);
  uint8_t overall_parity = (uint8_t)(codeword ^ (codeword >> 4u));

  overall_parity = (uint8_t)(overall_parity ^ (overall_parity >> 2u));
  overall_parity = (uint8_t)((overall_parity ^ (overall_parity >> 1u)) & 1u);

  if (syndrome == 0u && overall_parity == 0u) {
    *out_fixed = codeword;
    return 0u;
  }

  if (overall_parity == 1u) {
    uint8_t error_bit_position = syndrome == 0u ? SECDED_OVERALL_PARITY_POSITION
                                                : (uint8_t)(syndrome - 1u);

    *out_fixed = (uint8_t)(codeword ^ (1u << error_bit_position));
    return 1u;
  }

  *out_fixed = codeword;
  return 2u;
}

/*
 * Encodes 11 data bits as a Hamming(15,11) codeword.
 * Returns the 15-bit codeword.
 */
uint16_t encode_hamming1511(uint16_t data_bits) {
  uint16_t codeword = 0u;
  uint32_t data_index = 0u;

  for (uint32_t bit_position = 1u;
       bit_position <= HAMMING1511_CODEWORD_BIT_COUNT; ++bit_position) {
    if ((bit_position & (bit_position - 1u)) != 0u) {
      uint16_t data_bit = (uint16_t)((data_bits >> data_index) & 1u);

      codeword |= (uint16_t)(data_bit << (bit_position - 1u));
      ++data_index;
    }
  }

  for (uint32_t parity_mask = 1u; parity_mask <= HAMMING1511_PARITY_BIT_LIMIT;
       parity_mask <<= 1u) {
    uint16_t parity_bit = 0u;

    for (uint32_t bit_position = 1u;
         bit_position <= HAMMING1511_CODEWORD_BIT_COUNT; ++bit_position) {
      if ((bit_position & parity_mask) != 0u) {
        parity_bit ^= (uint16_t)((codeword >> (bit_position - 1u)) & 1u);
      }
    }

    codeword |= (uint16_t)(parity_bit << (parity_mask - 1u));
  }

  return codeword;
}

/*
 * Corrects a single-bit error in a Hamming(15,11) codeword.
 * Returns the corrected 15-bit codeword.
 */
uint16_t correct_hamming1511(uint16_t codeword) {
  uint32_t syndrome = 0u;

  for (uint32_t parity_mask = 1u; parity_mask <= HAMMING1511_PARITY_BIT_LIMIT;
       parity_mask <<= 1u) {
    uint32_t parity_bit = 0u;

    for (uint32_t bit_position = 1u;
         bit_position <= HAMMING1511_CODEWORD_BIT_COUNT; ++bit_position) {
      if ((bit_position & parity_mask) != 0u) {
        parity_bit ^= (uint32_t)((codeword >> (bit_position - 1u)) & 1u);
      }
    }

    if (parity_bit != 0u) {
      syndrome |= parity_mask;
    }
  }

  if (syndrome != 0u && syndrome <= HAMMING1511_CODEWORD_BIT_COUNT) {
    codeword ^= (uint16_t)(1u << (syndrome - 1u));
  }

  return codeword & 0x7fffu;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t total = 0u;
  uint32_t even_parity_total = 0u;

  for (uint32_t i = 0; i < NIBBLE_COUNT; ++i) {
    uint8_t nibble = (uint8_t)((seed + i) & 0xfu);
    even_parity_total ^= (uint32_t)encode_nibble_with_even_parity_bit(nibble);
    uint8_t codeword_shift = encode_hamming74_with_shift_operations(nibble);
    uint8_t codeword_matrix = encode_hamming74_with_generator_matrix(nibble);
    uint8_t codeword_lookup = encode_hamming74_with_lookup_table(nibble);
    uint8_t noisy_codeword =
        (uint8_t)(codeword_shift ^ (1u << (i % HAMMING74_CODEWORD_BIT_COUNT)));
    uint8_t syndrome = compute_hamming74_syndrome(noisy_codeword);
    uint8_t corrected_branch = correct_hamming74_with_branch(noisy_codeword);
    uint8_t corrected_branchless = correct_hamming74_branchless(noisy_codeword);
    uint8_t decoded_nibble = decode_hamming74(noisy_codeword);
    uint8_t secded_codeword = encode_hamming84_secded(nibble);
    uint8_t secded_fixed = 0u;
    uint32_t secded_status = check_hamming84_secded(
        (uint8_t)(secded_codeword ^
                  ((i & 1u) << (i % SECDED_CODEWORD_BIT_COUNT))),
        &secded_fixed);
    uint16_t data_word = (uint16_t)((seed * HAMMING1511_DATA_SEED_MULTIPLIER +
                                     i * HAMMING1511_DATA_STRIDE) &
                                    HAMMING1511_DATA_MASK);
    uint16_t codeword_1511 = encode_hamming1511(data_word);
    uint16_t corrected_1511 = correct_hamming1511(
        (uint16_t)(codeword_1511 ^
                   (1u << (i % HAMMING1511_CODEWORD_BIT_COUNT))));

    total ^= (uint32_t)(codeword_shift ^ codeword_matrix ^ codeword_lookup ^
                        syndrome ^ corrected_branch ^ corrected_branchless ^
                        decoded_nibble ^ secded_fixed);
    total ^= secded_status ^ (uint32_t)corrected_1511;
  }

  return (int)((total ^ even_parity_total ^ (uint32_t)(argv[0][0] == 0)) &
               0x7fu);
}
