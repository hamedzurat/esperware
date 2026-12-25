// @esw loop array static_local char bits
#include <stddef.h>
#include <stdint.h>

#define PAYLOAD_SIZE 64
#define GRID_ROW_COUNT 8
#define GRID_COLUMN_COUNT 8

/*
 * Computes the parity of a 32-bit value by shifting out one bit at a time.
 * Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_by_shifting(uint32_t value) {
  uint32_t parity = 0u;

  while (value != 0u) {
    parity ^= value & 1u;
    value >>= 1u;
  }

  return parity;
}

/*
 * Computes the parity of a 32-bit value by clearing its lowest set bit each
 * step. Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_by_clearing_lowest_bit(uint32_t value) {
  uint32_t parity = 0u;

  while (value != 0u) {
    parity ^= 1u;
    value &= value - 1u;
  }

  return parity;
}

/*
 * Computes the parity of a 32-bit value by folding it with XOR shifts.
 * Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_by_xor_fold_32(uint32_t value) {
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;
  value ^= value >> 2u;
  value ^= value >> 1u;

  return value & 1u;
}

/*
 * Computes the parity of a 64-bit value by folding it with XOR shifts.
 * Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_by_xor_fold_64(uint64_t value) {
  value ^= value >> 32u;
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;
  value ^= value >> 2u;
  value ^= value >> 1u;

  return (uint32_t)(value & 1u);
}

/*
 * Computes the parity of a 32-bit value by folding it to a nibble and looking
 * it up in a bit table. Returns 1 if the number of set bits is odd, otherwise
 * 0.
 */
uint32_t parity_by_nibble_lookup(uint32_t value) {
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;

  return (0x6996u >> (value & 0xfu)) & 1u;
}

/*
 * Computes the parity of a 32-bit value by folding it to a byte and looking it
 * up in a table. Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_by_byte_lookup(uint32_t value) {
  static const uint8_t parity_lookup_table[256] = {
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0};
  uint32_t folded_value = value ^ (value >> 16u);

  folded_value ^= folded_value >> 8u;

  return parity_lookup_table[folded_value & 0xffu];
}

/*
 * Computes the parity of a 32-bit value with a multiplication that sums the
 * bits. Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_by_multiplication(uint32_t value) {
  value ^= value >> 1u;
  value ^= value >> 2u;
  value = (value & 0x11111111u) * 0x11111111u;

  return (value >> 28u) & 1u;
}

/*
 * Encodes a 7-bit value with an even parity bit in the lowest position.
 * Returns the 7-bit value shifted left with the parity bit appended.
 */
uint8_t parity_byte_even_encode(uint8_t seven_bit_data) {
  uint32_t masked_value = (uint32_t)(seven_bit_data & 0x7fu);
  uint32_t parity = parity_by_nibble_lookup(masked_value);

  return (uint8_t)((masked_value << 1u) | parity);
}

/*
 * Encodes a 7-bit value with an odd parity bit in the lowest position.
 * Returns the 7-bit value shifted left with the parity bit appended.
 */
uint8_t parity_byte_odd_encode(uint8_t seven_bit_data) {
  uint32_t masked_value = (uint32_t)(seven_bit_data & 0x7fu);
  uint32_t parity = parity_by_nibble_lookup(masked_value) ^ 1u;

  return (uint8_t)((masked_value << 1u) | parity);
}

/*
 * Computes the even parity of a byte stream by XORing all bytes together.
 * Returns 1 if the number of set bits is odd, otherwise 0.
 */
uint32_t parity_stream_even(const uint8_t *data, size_t data_size) {
  uint8_t combined_byte = 0u;

  for (size_t i = 0; i < data_size; ++i) {
    combined_byte ^= data[i];
  }

  return parity_by_nibble_lookup((uint32_t)combined_byte);
}

/*
 * Computes the parity of each row and column of a grid of bits.
 * Returns a mask with the bad row bits in the low half and the bad column bits
 * in the high half.
 */
uint32_t parity_2d_check(const uint8_t *grid, size_t row_count,
                         size_t column_count) {
  uint32_t bad_row_mask = 0u;
  uint32_t bad_column_mask = 0u;

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    uint32_t row_parity = 0u;

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      row_parity ^= grid[row_index * column_count + column_index] & 1u;
    }

    bad_row_mask |= row_parity << (row_index & 0xfu);
  }

  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    uint32_t column_parity = 0u;

    for (size_t row_index = 0; row_index < row_count; ++row_index) {
      column_parity ^= grid[row_index * column_count + column_index] & 1u;
    }

    bad_column_mask |= column_parity << (column_index & 0xfu);
  }

  return bad_row_mask ^ (bad_column_mask << 16u);
}

/*
 * Runs every parity variant on generated values and data.
 * Returns an exit code derived from all the results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 17u;
  uint64_t wide_value =
      ((uint64_t)seed << 32u) ^ (uint64_t)(seed * 2654435761u);
  uint8_t payload[PAYLOAD_SIZE];

  for (size_t i = 0; i < PAYLOAD_SIZE; ++i) {
    payload[i] = (uint8_t)((seed + (uint32_t)i * 13u) & 0xffu);
  }

  uint32_t combined_result = 0u;

  combined_result ^= parity_by_shifting(seed);
  combined_result ^= parity_by_clearing_lowest_bit(seed + 1u) << 1u;
  combined_result ^= parity_by_xor_fold_32(seed + 2u) << 2u;
  combined_result ^= parity_by_xor_fold_64(wide_value) << 3u;
  combined_result ^= parity_by_nibble_lookup(seed + 3u) << 4u;
  combined_result ^= parity_by_byte_lookup(seed + 4u) << 5u;
  combined_result ^= parity_by_multiplication(seed + 5u) << 6u;
  combined_result ^= parity_byte_even_encode((uint8_t)seed);
  combined_result ^= parity_byte_odd_encode((uint8_t)(seed + 7u));
  combined_result ^= parity_stream_even(payload, PAYLOAD_SIZE);
  combined_result ^=
      parity_2d_check(payload, GRID_ROW_COUNT, GRID_COLUMN_COUNT);

  return (int)((combined_result ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
