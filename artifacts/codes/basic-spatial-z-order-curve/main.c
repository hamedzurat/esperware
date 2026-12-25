// @esw loop signed array static_local char enum bits
#include <stddef.h>
#include <stdint.h>

/*
 * Encodes the low 16 bits of x and y into a 2D Morton code, one bit at a time
 * in a loop. Returns the Morton code.
 */
uint32_t morton2d_encode_loop(uint16_t x, uint16_t y) {
  uint32_t code = 0u;

  for (uint32_t i = 0u; i < 16u; ++i) {
    code |= (((uint32_t)x >> i) & 0x1u) << (2u * i);
    code |= (((uint32_t)y >> i) & 0x1u) << (2u * i + 1u);
  }

  return code;
}

/*
 * Encodes the low 16 bits of x and y into a 2D Morton code with magic bit
 * masks. Returns the Morton code.
 */
uint32_t morton2d_encode_magic_bits(uint16_t x, uint16_t y) {
  uint32_t spread_x = x;
  uint32_t spread_y = y;

  spread_x = (spread_x | (spread_x << 8u)) & 0x00ff00ffu;
  spread_x = (spread_x | (spread_x << 4u)) & 0x0f0f0f0fu;
  spread_x = (spread_x | (spread_x << 2u)) & 0x33333333u;
  spread_x = (spread_x | (spread_x << 1u)) & 0x55555555u;
  spread_y = (spread_y | (spread_y << 8u)) & 0x00ff00ffu;
  spread_y = (spread_y | (spread_y << 4u)) & 0x0f0f0f0fu;
  spread_y = (spread_y | (spread_y << 2u)) & 0x33333333u;
  spread_y = (spread_y | (spread_y << 1u)) & 0x55555555u;

  return spread_x | (spread_y << 1u);
}

/*
 * Encodes the low 16 bits of x and y into a 2D Morton code with a nibble lookup
 * table. Returns the Morton code.
 */
uint32_t morton2d_encode_nibble_lookup_table(uint16_t x, uint16_t y) {
  static const uint16_t nibble_spread_table[16] = {
      0x00u, 0x01u, 0x04u, 0x05u, 0x10u, 0x11u, 0x14u, 0x15u,
      0x40u, 0x41u, 0x44u, 0x45u, 0x50u, 0x51u, 0x54u, 0x55u};
  uint32_t spread_x = (uint32_t)nibble_spread_table[x & 0xfu] |
                      ((uint32_t)nibble_spread_table[(x >> 4u) & 0xfu] << 8u) |
                      ((uint32_t)nibble_spread_table[(x >> 8u) & 0xfu] << 16u) |
                      ((uint32_t)nibble_spread_table[(x >> 12u) & 0xfu] << 24u);
  uint32_t spread_y = (uint32_t)nibble_spread_table[y & 0xfu] |
                      ((uint32_t)nibble_spread_table[(y >> 4u) & 0xfu] << 8u) |
                      ((uint32_t)nibble_spread_table[(y >> 8u) & 0xfu] << 16u) |
                      ((uint32_t)nibble_spread_table[(y >> 12u) & 0xfu] << 24u);

  return spread_x | (spread_y << 1u);
}

/*
 * Encodes the low 16 bits of x and y into a 2D Morton code, four bit positions
 * per loop step. Returns the Morton code.
 */
uint32_t morton2d_encode_unrolled(uint16_t x, uint16_t y) {
  uint32_t code = 0u;

  for (uint32_t i = 0u; i < 16u; i += 4u) {
    code |= (((uint32_t)x >> i) & 0x1u) << (2u * i);
    code |= (((uint32_t)y >> i) & 0x1u) << (2u * i + 1u);
    code |= (((uint32_t)x >> (i + 1u)) & 0x1u) << (2u * (i + 1u));
    code |= (((uint32_t)y >> (i + 1u)) & 0x1u) << (2u * (i + 1u) + 1u);
    code |= (((uint32_t)x >> (i + 2u)) & 0x1u) << (2u * (i + 2u));
    code |= (((uint32_t)y >> (i + 2u)) & 0x1u) << (2u * (i + 2u) + 1u);
    code |= (((uint32_t)x >> (i + 3u)) & 0x1u) << (2u * (i + 3u));
    code |= (((uint32_t)y >> (i + 3u)) & 0x1u) << (2u * (i + 3u) + 1u);
  }

  return code;
}

/*
 * Splits a 2D Morton code back into x and y, one bit at a time in a loop.
 * Writes the coordinates to out_x and out_y.
 */
void morton2d_decode_loop(uint32_t code, uint16_t *out_x, uint16_t *out_y) {
  uint32_t x = 0u;
  uint32_t y = 0u;

  for (uint32_t i = 0u; i < 16u; ++i) {
    x |= ((code >> (2u * i)) & 0x1u) << i;
    y |= ((code >> (2u * i + 1u)) & 0x1u) << i;
  }

  *out_x = (uint16_t)x;
  *out_y = (uint16_t)y;
}

/*
 * Splits a 2D Morton code back into x and y with magic bit masks.
 * Writes the coordinates to out_x and out_y.
 */
void morton2d_decode_magic_bits(uint32_t code, uint16_t *out_x,
                                uint16_t *out_y) {
  uint32_t x = code & 0x55555555u;
  uint32_t y = (code >> 1u) & 0x55555555u;

  x = (x | (x >> 1u)) & 0x33333333u;
  x = (x | (x >> 2u)) & 0x0f0f0f0fu;
  x = (x | (x >> 4u)) & 0x00ff00ffu;
  x = (x | (x >> 8u)) & 0x0000ffffu;
  y = (y | (y >> 1u)) & 0x33333333u;
  y = (y | (y >> 2u)) & 0x0f0f0f0fu;
  y = (y | (y >> 4u)) & 0x00ff00ffu;
  y = (y | (y >> 8u)) & 0x0000ffffu;

  *out_x = (uint16_t)x;
  *out_y = (uint16_t)y;
}

/*
 * Encodes the low 10 bits of x, y and z into a 3D Morton code, one bit at a
 * time in a loop. Returns the Morton code.
 */
uint32_t morton3d_encode_loop(uint16_t x, uint16_t y, uint16_t z) {
  uint32_t code = 0u;

  for (uint32_t i = 0u; i < 10u; ++i) {
    code |= (((uint32_t)x >> i) & 0x1u) << (3u * i);
    code |= (((uint32_t)y >> i) & 0x1u) << (3u * i + 1u);
    code |= (((uint32_t)z >> i) & 0x1u) << (3u * i + 2u);
  }

  return code;
}

/*
 * Encodes the low 10 bits of x, y and z into a 3D Morton code with magic bit
 * masks. Returns the Morton code.
 */
uint32_t morton3d_encode_magic_bits(uint16_t x, uint16_t y, uint16_t z) {
  uint32_t coordinates[3] = {(uint32_t)x & 0x3ffu, (uint32_t)y & 0x3ffu,
                             (uint32_t)z & 0x3ffu};

  for (size_t i = 0u; i < 3u; ++i) {
    uint32_t value = coordinates[i];

    value = (value | (value << 16u)) & 0x030000ffu;
    value = (value | (value << 8u)) & 0x0300f00fu;
    value = (value | (value << 4u)) & 0x030c30c3u;
    value = (value | (value << 2u)) & 0x09249249u;
    coordinates[i] = value;
  }

  return coordinates[0] | (coordinates[1] << 1u) | (coordinates[2] << 2u);
}

/*
 * Splits a 3D Morton code back into x, y and z with magic bit masks.
 * Writes the coordinates to out_x, out_y and out_z.
 */
void morton3d_decode_magic_bits(uint32_t code, uint16_t *out_x, uint16_t *out_y,
                                uint16_t *out_z) {
  uint32_t out[3];

  for (uint32_t i = 0u; i < 3u; ++i) {
    uint32_t value = (code >> i) & 0x09249249u;

    value = (value | (value >> 2u)) & 0x030c30c3u;
    value = (value | (value >> 4u)) & 0x0300f00fu;
    value = (value | (value >> 8u)) & 0x030000ffu;
    value = (value | (value >> 16u)) & 0x000003ffu;
    out[i] = value;
  }

  *out_x = (uint16_t)out[0];
  *out_y = (uint16_t)out[1];
  *out_z = (uint16_t)out[2];
}

/*
 * Adds two 2D Morton codes component by component, so the carries stay within
 * each axis. Returns the sum code.
 */
uint32_t morton2d_add_dilated(uint32_t first_code, uint32_t second_code) {
  uint32_t x_mask = 0x55555555u;
  uint32_t y_mask = 0xaaaaaaaau;
  uint32_t sum_x = ((first_code | y_mask) + (second_code & x_mask)) & x_mask;
  uint32_t sum_y = ((first_code | x_mask) + (second_code & y_mask)) & y_mask;

  return sum_x | sum_y;
}

/*
 * Subtracts two 2D Morton codes component by component, so the borrows stay
 * within each axis. Returns the difference code.
 */
uint32_t morton2d_sub_dilated(uint32_t first_code, uint32_t second_code) {
  uint32_t x_mask = 0x55555555u;
  uint32_t y_mask = 0xaaaaaaaau;
  uint32_t difference_x =
      ((first_code & x_mask) - (second_code & x_mask)) & x_mask;
  uint32_t difference_y =
      ((first_code & y_mask) - (second_code & y_mask)) & y_mask;

  return difference_x | difference_y;
}

/*
 * Compares two points in Z-order, starting from the most significant bit.
 * Returns -1, 0 or 1 for less, equal or greater.
 */
int morton2d_compare_most_significant_first(uint16_t first_x, uint16_t first_y,
                                            uint16_t second_x,
                                            uint16_t second_y) {
  uint32_t differing_bits_x = (uint32_t)first_x ^ (uint32_t)second_x;
  uint32_t differing_bits_y = (uint32_t)first_y ^ (uint32_t)second_y;

  if (differing_bits_x == 0u && differing_bits_y == 0u) {
    return 0;
  }

  // In Z-order, y occupies the higher bit within each equal bit-plane.
  if (differing_bits_y >= differing_bits_x &&
      (differing_bits_y > differing_bits_x ||
       (differing_bits_y & (differing_bits_x >> 1u)) != 0u)) {
    uint32_t highest_bit = differing_bits_y;

    highest_bit |= highest_bit >> 1u;
    highest_bit |= highest_bit >> 2u;
    highest_bit |= highest_bit >> 4u;
    highest_bit |= highest_bit >> 8u;
    highest_bit = highest_bit - (highest_bit >> 1u);

    if ((highest_bit & differing_bits_x) == 0u) {
      return first_y < second_y ? -1 : 1;
    }
  }

  if (differing_bits_x >= differing_bits_y) {
    uint32_t highest_bit = differing_bits_x;

    highest_bit |= highest_bit >> 1u;
    highest_bit |= highest_bit >> 2u;
    highest_bit |= highest_bit >> 4u;
    highest_bit |= highest_bit >> 8u;
    highest_bit = highest_bit - (highest_bit >> 1u);

    if ((highest_bit & differing_bits_y) == 0u) {
      return first_x < second_x ? -1 : 1;
    }
  }

  return first_y < second_y ? -1 : 1;
}

/*
 * Returns the number of leading 2D Morton levels that two codes share.
 * Returns 16 if the codes are equal.
 */
uint32_t morton2d_common_prefix_depth(uint32_t first_code,
                                      uint32_t second_code) {
  uint32_t difference = first_code ^ second_code;

  if (difference == 0u) {
    return 16u;
  }

  uint32_t leading_zero_count = 0u;

  while ((difference & 0x80000000u) == 0u) {
    difference <<= 1u;
    ++leading_zero_count;
  }

  return leading_zero_count >> 1u;
}

/*
 * Counts the codes that lie between min_code and max_code, inclusive.
 * Returns the count.
 */
uint32_t morton2d_range_count(const uint32_t *codes, size_t code_count,
                              uint32_t min_code, uint32_t max_code) {
  uint32_t hit_count = 0u;

  for (size_t i = 0u; i < code_count; ++i) {
    if (codes[i] >= min_code && codes[i] <= max_code) {
      ++hit_count;
    }
  }

  return hit_count;
}

/*
 * Returns the position of the 16-bit grid cell (x, y) along the 2D Hilbert
 * curve. The result ranges from 0 to 2^32 - 1.
 */
uint32_t hilbert2d_encode_curve_index(uint16_t x, uint16_t y) {
  const uint32_t grid_side = 65536u;
  uint32_t curve_index = 0u;
  uint32_t current_x = x;
  uint32_t current_y = y;

  for (uint32_t half_side = grid_side / 2u; half_side > 0u; half_side /= 2u) {
    uint32_t quadrant_x = (current_x & half_side) != 0u ? 1u : 0u;
    uint32_t quadrant_y = (current_y & half_side) != 0u ? 1u : 0u;

    curve_index += half_side * half_side * ((3u * quadrant_x) ^ quadrant_y);

    if (quadrant_y == 0u) {
      if (quadrant_x == 1u) {
        current_x = grid_side - 1u - current_x;
        current_y = grid_side - 1u - current_y;
      }

      uint32_t swapped_value = current_x;

      current_x = current_y;
      current_y = swapped_value;
    }
  }

  return curve_index;
}

/*
 * Runs every Morton encoder, decoder and helper on generated coordinates, and
 * returns an exit code derived from the checksum.
 */
int main(int argc, char **argv) {
  enum { SAMPLE_COUNT = 48 };

  uint16_t x_coordinates[SAMPLE_COUNT];
  uint16_t y_coordinates[SAMPLE_COUNT];
  uint16_t z_coordinates[SAMPLE_COUNT];
  uint32_t codes[SAMPLE_COUNT];
  uint32_t seed =
      (uint32_t)argc * 0x85ebca6bu + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < SAMPLE_COUNT; ++i) {
    seed = seed * 1664525u + 1013904223u;
    x_coordinates[i] = (uint16_t)(seed & 0xffffu);
    seed = seed * 1664525u + 1013904223u;
    y_coordinates[i] = (uint16_t)(seed & 0xffffu);
    seed = seed * 1664525u + 1013904223u;
    z_coordinates[i] = (uint16_t)(seed & 0x3ffu);
    codes[i] = morton2d_encode_magic_bits(x_coordinates[i], y_coordinates[i]);
  }

  uint32_t checksum = 0u;
  uint16_t decoded_x = 0u;
  uint16_t decoded_y = 0u;
  uint16_t decoded_z = 0u;

  for (size_t i = 0u; i < 8u; ++i) {
    checksum ^= morton2d_encode_loop(x_coordinates[i], y_coordinates[i]);
    checksum ^=
        morton2d_encode_nibble_lookup_table(x_coordinates[i], y_coordinates[i]);
    checksum ^= morton2d_encode_unrolled(x_coordinates[i], y_coordinates[i]);
    morton2d_decode_loop(codes[i], &decoded_x, &decoded_y);
    checksum += (uint32_t)decoded_x + (uint32_t)decoded_y;
    morton2d_decode_magic_bits(codes[i + 8u], &decoded_x, &decoded_y);
    checksum += (uint32_t)decoded_x + (uint32_t)decoded_y;
  }

  uint32_t code_3d_first = morton3d_encode_loop(
      x_coordinates[0], y_coordinates[0], z_coordinates[0]);
  uint32_t code_3d_second = morton3d_encode_magic_bits(
      x_coordinates[1], y_coordinates[1], z_coordinates[1]);

  morton3d_decode_magic_bits(code_3d_first ^ code_3d_second, &decoded_x,
                             &decoded_y, &decoded_z);
  checksum += (uint32_t)decoded_x + (uint32_t)decoded_y + (uint32_t)decoded_z;
  checksum ^= morton2d_add_dilated(codes[0], codes[1]);
  checksum ^= morton2d_sub_dilated(codes[2], codes[3]);
  checksum += (uint32_t)(morton2d_compare_most_significant_first(
                             x_coordinates[4], y_coordinates[4],
                             x_coordinates[5], y_coordinates[5]) +
                         1);
  checksum += morton2d_common_prefix_depth(codes[6], codes[7]);
  checksum += morton2d_range_count(codes, SAMPLE_COUNT, codes[8] & 0x0fffffffu,
                                   codes[9] | 0xf0000000u);
  checksum +=
      hilbert2d_encode_curve_index(x_coordinates[10], y_coordinates[10]);

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
