// @esw loop array bits
#include <stddef.h>
#include <stdint.h>

#define SEED_MULTIPLIER 0x9e3779b1u
#define SECOND_VALUE_XOR_MASK 0x5f3759dfu
#define EXIT_CODE_MASK 0x7fu

/*
 * Swaps two values with XOR, skipping the swap when both pointers are the same.
 * Returns nothing.
 */
void xor_swap_pair(uint32_t *first, uint32_t *second) {
  if (first != second) {
    *first ^= *second;
    *second ^= *first;
    *first ^= *second;
  }
}

/*
 * Swaps two values with XOR without checking whether the pointers are the same.
 * Returns nothing.
 */
void xor_swap_unchecked(uint32_t *first, uint32_t *second) {
  *first ^= *second;
  *second ^= *first;
  *first ^= *second;
}

/*
 * Swaps two values through a temporary variable.
 * Returns nothing.
 */
void temp_swap_pair(uint32_t *first, uint32_t *second) {
  uint32_t saved_value = *first;

  *first = *second;
  *second = saved_value;
}

/*
 * Swaps two values with addition and subtraction, skipping the swap when both
 * pointers are the same. Returns nothing.
 */
void add_sub_swap_pair(uint32_t *first, uint32_t *second) {
  if (first != second) {
    *first += *second;
    *second = *first - *second;
    *first -= *second;
  }
}

/*
 * Swaps two values with XOR when condition is nonzero, using a mask instead of
 * a branch. Returns nothing.
 */
void xor_swap_branchless_cond(uint32_t *first, uint32_t *second,
                              uint32_t condition) {
  uint32_t condition_mask = 0u - (uint32_t)(condition != 0u);
  uint32_t difference_bits = (*first ^ *second) & condition_mask;

  *first ^= difference_bits;
  *second ^= difference_bits;
}

/*
 * Swaps two values with XOR when condition is nonzero and the pointers differ.
 * Returns nothing.
 */
void xor_swap_branch_cond(uint32_t *first, uint32_t *second,
                          uint32_t condition) {
  if (condition != 0u && first != second) {
    *first ^= *second;
    *second ^= *first;
    *first ^= *second;
  }
}

/*
 * Reverses an array in place by XOR-swapping mirrored indices.
 * Returns nothing.
 */
void xor_swap_array_index(uint32_t *data, size_t count) {
  for (size_t i = 0; i < count / 2u; ++i) {
    size_t j = count - 1u - i;

    data[i] ^= data[j];
    data[j] ^= data[i];
    data[i] ^= data[j];
  }
}

/*
 * Reverses an array in place by XOR-swapping two pointers that move toward each
 * other. Returns nothing.
 */
void xor_swap_array_pointer(uint32_t *data, size_t count) {
  if (count < 2u) {
    return;
  }

  uint32_t *low_pointer = data;
  uint32_t *high_pointer = data + count - 1u;

  while (low_pointer < high_pointer) {
    *low_pointer ^= *high_pointer;
    *high_pointer ^= *low_pointer;
    *low_pointer ^= *high_pointer;
    ++low_pointer;
    --high_pointer;
  }
}

/*
 * Swaps the bits selected by mask between two values with XOR.
 * Returns nothing.
 */
void xor_swap_masked_bits(uint32_t *first, uint32_t *second, uint32_t mask) {
  uint32_t difference_bits = (*first ^ *second) & mask;

  *first ^= difference_bits;
  *second ^= difference_bits;
}

/*
 * Swaps two bit fields of value that are field_width bits wide and start at
 * position_a and position_b. Returns the updated value.
 */
uint32_t xor_swap_adjacent_fields(uint32_t value, unsigned position_a,
                                  unsigned position_b, unsigned field_width) {
  uint32_t field_mask =
      (field_width >= 32u) ? 0xffffffffu : ((1u << field_width) - 1u);
  uint32_t difference_bits =
      ((value >> position_a) ^ (value >> position_b)) & field_mask;

  return value ^ (difference_bits << position_a) ^
         (difference_bits << position_b);
}

/*
 * Swaps the first and second values, then the second and third values, with
 * XOR. Returns nothing.
 */
void xor_swap_triple_cycle(uint32_t *first, uint32_t *second, uint32_t *third) {
  if (first != second) {
    *first ^= *second;
    *second ^= *first;
    *first ^= *second;
  }

  if (second != third) {
    *second ^= *third;
    *third ^= *second;
    *second ^= *third;
  }
}

/*
 * Swaps block_length elements between two arrays, element by element, with XOR.
 * Returns nothing.
 */
void xor_swap_slice_blocks(uint32_t *left, uint32_t *right,
                           size_t block_length) {
  for (size_t i = 0; i < block_length; ++i) {
    uint32_t difference_bits = left[i] ^ right[i];

    left[i] ^= difference_bits;
    right[i] ^= difference_bits;
  }
}

/*
 * XORs each byte with an 8-bit LFSR keystream (x^8 + x^6 + x^5 + x^4 + 1,
 * seeded with 0xff). Applying it twice restores the original bytes. Returns
 * nothing.
 */
void xor_whiten_payload_lfsr(uint8_t *buffer, size_t length) {
  uint8_t lfsr_state = 0xffu;

  for (size_t i = 0; i < length; ++i) {
    buffer[i] ^= lfsr_state;

    uint8_t feedback_bit = (uint8_t)((lfsr_state ^ (lfsr_state >> 2u) ^
                                      (lfsr_state >> 3u) ^ (lfsr_state >> 4u)) &
                                     1u);
    lfsr_state = (uint8_t)((lfsr_state >> 1u) | (feedback_bit << 7u));
  }
}

int main(int argc, char **argv) {
  uint32_t first_value =
      (uint32_t)argc * SEED_MULTIPLIER + (unsigned char)argv[0][0];
  uint32_t second_value = first_value ^ SECOND_VALUE_XOR_MASK;
  uint32_t third_value = (first_value << 3) | (second_value >> 5);
  uint32_t values[16];

  for (size_t i = 0; i < 16u; ++i) {
    values[i] =
        (first_value + (uint32_t)(i * 17u)) ^ (second_value >> (i & 7u));
  }

  xor_swap_pair(&first_value, &second_value);
  xor_swap_unchecked(&second_value, &third_value);
  temp_swap_pair(&first_value, &third_value);
  add_sub_swap_pair(&first_value, &second_value);
  xor_swap_branchless_cond(&first_value, &second_value, (uint32_t)argc & 1u);
  xor_swap_branch_cond(&second_value, &third_value, (uint32_t)argc & 2u);
  xor_swap_array_index(values, 16u);
  xor_swap_array_pointer(values, 16u);
  xor_swap_masked_bits(&first_value, &third_value, 0x0f0f0f0fu);

  uint32_t swapped_fields = xor_swap_adjacent_fields(first_value, 0u, 8u, 8u);

  xor_swap_triple_cycle(&first_value, &second_value, &third_value);
  xor_swap_slice_blocks(values, values + 8u, 8u);

  uint32_t result_checksum =
      first_value ^ second_value ^ third_value ^ swapped_fields;

  for (size_t i = 0; i < 16u; ++i) {
    result_checksum ^= values[i] + (uint32_t)i;
  }

  uint8_t whitening_buffer[4] = {
      (uint8_t)first_value, (uint8_t)(second_value >> 8u),
      (uint8_t)(third_value >> 16u), (uint8_t)(values[0] & 0xffu)};

  xor_whiten_payload_lfsr(whitening_buffer, 4u);

  uint32_t whitened_digest = whitening_buffer[0] ^ whitening_buffer[1] ^
                             whitening_buffer[2] ^ whitening_buffer[3];

  return (int)((result_checksum ^ whitened_digest) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
