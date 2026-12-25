// @esw loop signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define MIN_LATITUDE -90000
#define MAX_LATITUDE 90000
#define MIN_LONGITUDE -180000
#define MAX_LONGITUDE 180000
#define COORDINATE_BIT_COUNT 16u
#define HASH_BIT_COUNT 30u
#define BASE32_ALPHABET_SIZE 32
#define BASE32_BITS_PER_CHARACTER 5u
#define BASE32_TEXT_BUFFER_SIZE 8

typedef struct {
  int32_t min_latitude;
  int32_t max_latitude;
  int32_t min_longitude;
  int32_t max_longitude;
} GeoBox;

/*
 * Interleaves longitude and latitude bits by bisecting the coordinate ranges
 * one bit at a time. Returns the interleaved hash of the given number of bits.
 */
uint32_t geohash_bisect_interleave(int32_t latitude, int32_t longitude,
                                   uint32_t bits) {
  int32_t latitude_low = MIN_LATITUDE;
  int32_t latitude_high = MAX_LATITUDE;
  int32_t longitude_low = MIN_LONGITUDE;
  int32_t longitude_high = MAX_LONGITUDE;
  uint32_t hash = 0u;
  uint32_t is_even = 1u;

  for (uint32_t i = 0u; i < bits; ++i) {
    hash <<= 1u;

    if (is_even) {
      int32_t midpoint =
          longitude_low + ((longitude_high - longitude_low) >> 1u);

      if (longitude >= midpoint) {
        hash |= 1u;
        longitude_low = midpoint;
      } else {
        longitude_high = midpoint;
      }
    } else {
      int32_t midpoint = latitude_low + ((latitude_high - latitude_low) >> 1u);

      if (latitude >= midpoint) {
        hash |= 1u;
        latitude_low = midpoint;
      } else {
        latitude_high = midpoint;
      }
    }

    is_even ^= 1u;
  }

  return hash;
}

/*
 * Interleaves 16-bit longitude and latitude values one bit at a time into a
 * Morton code. Returns the interleaved 32-bit code.
 */
uint32_t geohash_interleave_bit_loop(uint16_t longitude_quantized,
                                     uint16_t latitude_quantized) {
  uint32_t morton_code = 0u;

  for (uint32_t i = 0u; i < COORDINATE_BIT_COUNT; ++i) {
    morton_code |= ((uint32_t)(latitude_quantized >> i) & 0x1u) << (2u * i);
    morton_code |= ((uint32_t)(longitude_quantized >> i) & 0x1u)
                   << (2u * i + 1u);
  }

  return morton_code;
}

/*
 * Spreads the low 16 bits of a value apart so that each bit sits in an even
 * position. Returns the spread 32-bit value.
 */
static uint32_t geohash_spread_16_bits(uint32_t value) {
  value &= 0xffffu;
  value = (value | (value << 8u)) & 0x00ff00ffu;
  value = (value | (value << 4u)) & 0x0f0f0f0fu;
  value = (value | (value << 2u)) & 0x33333333u;
  value = (value | (value << 1u)) & 0x55555555u;

  return value;
}

/*
 * Interleaves 16-bit longitude and latitude values into a Morton code with
 * magic masks. Returns the interleaved 32-bit code.
 */
uint32_t geohash_interleave_with_magic_masks(uint16_t longitude_quantized,
                                             uint16_t latitude_quantized) {
  return (geohash_spread_16_bits(longitude_quantized) << 1u) |
         geohash_spread_16_bits(latitude_quantized);
}

/*
 * Gathers every other bit of a value back into the low 16 bits.
 * Returns the compacted 16-bit value.
 */
static uint16_t geohash_compact_16_bits(uint32_t value) {
  value &= 0x55555555u;
  value = (value | (value >> 1u)) & 0x33333333u;
  value = (value | (value >> 2u)) & 0x0f0f0f0fu;
  value = (value | (value >> 4u)) & 0x00ff00ffu;
  value = (value | (value >> 8u)) & 0x0000ffffu;

  return (uint16_t)value;
}

/*
 * Splits a Morton code into longitude and latitude values with magic masks.
 * Returns the xor of the decoded longitude and latitude.
 */
uint32_t geohash_deinterleave_with_magic_masks(uint32_t morton_code,
                                               uint16_t *longitude_quantized,
                                               uint16_t *latitude_quantized) {
  *latitude_quantized = geohash_compact_16_bits(morton_code);
  *longitude_quantized = geohash_compact_16_bits(morton_code >> 1u);

  return (uint32_t)(*longitude_quantized) ^ (uint32_t)(*latitude_quantized);
}

/*
 * Encodes the top bits of a hash as base32 text, written to output with a
 * terminating NUL. Returns the number of characters written.
 */
size_t geohash_encode_base32(uint32_t hash, uint32_t bits, char *output) {
  const char alphabet[BASE32_ALPHABET_SIZE + 1] =
      "0123456789bcdefghjkmnpqrstuvwxyz";
  size_t character_count = (size_t)(bits / BASE32_BITS_PER_CHARACTER);

  for (size_t i = 0; i < character_count; ++i) {
    uint32_t shift =
        (uint32_t)(character_count - 1u - i) * BASE32_BITS_PER_CHARACTER;

    output[i] = alphabet[(hash >> shift) & 0x1fu];
  }

  output[character_count] = '\0';

  return character_count;
}

/*
 * Converts one base32 character back to its 5-bit value.
 * Returns the value, or -1 if the character is not in the alphabet.
 */
int32_t geohash_decode_base32_character(char character) {
  const char alphabet[BASE32_ALPHABET_SIZE + 1] =
      "0123456789bcdefghjkmnpqrstuvwxyz";

  for (int32_t i = 0; i < BASE32_ALPHABET_SIZE; ++i) {
    if (alphabet[i] == character) {
      return i;
    }
  }

  return -1;
}

/*
 * Parses base32 geohash text into a hash value, five bits per character.
 * Returns 1 on success, or 0 if any character is not in the alphabet.
 */
int geohash_decode_base32_text(const char *text, size_t character_count,
                               uint32_t *out_hash) {
  uint32_t hash = 0u;

  for (size_t i = 0; i < character_count; ++i) {
    int32_t value = geohash_decode_base32_character(text[i]);

    if (value < 0) {
      return 0;
    }

    hash = (hash << BASE32_BITS_PER_CHARACTER) | (uint32_t)value;
  }

  *out_hash = hash;
  return 1;
}

/*
 * Rebuilds the coordinate box that a hash of the given number of bits covers.
 * Returns the bounding box.
 */
GeoBox geohash_decode_bounds(uint32_t hash, uint32_t bits) {
  GeoBox bounds = {MIN_LATITUDE, MAX_LATITUDE, MIN_LONGITUDE, MAX_LONGITUDE};
  uint32_t is_even = 1u;

  for (uint32_t i = bits; i > 0u; --i) {
    uint32_t bit = (hash >> (i - 1u)) & 0x1u;

    if (is_even) {
      int32_t midpoint = bounds.min_longitude +
                         ((bounds.max_longitude - bounds.min_longitude) >> 1u);

      if (bit) {
        bounds.min_longitude = midpoint;
      } else {
        bounds.max_longitude = midpoint;
      }
    } else {
      int32_t midpoint = bounds.min_latitude +
                         ((bounds.max_latitude - bounds.min_latitude) >> 1u);

      if (bit) {
        bounds.min_latitude = midpoint;
      } else {
        bounds.max_latitude = midpoint;
      }
    }

    is_even ^= 1u;
  }

  return bounds;
}

/*
 * Moves a Morton code to a neighboring cell by shifting its quantized
 * coordinates. Returns the Morton code of the neighboring cell, with 16-bit
 * wraparound.
 */
uint32_t geohash_neighbor_shift(uint32_t morton_code, int32_t longitude_delta,
                                int32_t latitude_delta) {
  uint16_t longitude_quantized = 0u;
  uint16_t latitude_quantized = 0u;

  (void)geohash_deinterleave_with_magic_masks(morton_code, &longitude_quantized,
                                              &latitude_quantized);

  uint16_t neighbor_longitude =
      (uint16_t)((uint32_t)longitude_quantized + (uint32_t)longitude_delta);
  uint16_t neighbor_latitude =
      (uint16_t)((uint32_t)latitude_quantized + (uint32_t)latitude_delta);

  return geohash_interleave_with_magic_masks(neighbor_longitude,
                                             neighbor_latitude);
}

/*
 * Counts the leading bits that two hashes share, within the given width.
 * Returns the shared prefix length in bits.
 */
uint32_t geohash_common_prefix_bits(uint32_t first_hash, uint32_t second_hash,
                                    uint32_t width) {
  uint32_t difference = first_hash ^ second_hash;
  uint32_t prefix = 0u;

  for (uint32_t i = width; i > 0u; --i) {
    if ((difference & (1u << (i - 1u))) != 0u) {
      break;
    }

    prefix++;
  }

  return prefix;
}

/*
 * Checks whether a point lies inside a bounding box, edges included.
 * Returns 1 if inside, otherwise 0.
 */
uint32_t geohash_bbox_contains(GeoBox bounds, int32_t latitude,
                               int32_t longitude) {
  return (uint32_t)(latitude >= bounds.min_latitude &&
                    latitude <= bounds.max_latitude &&
                    longitude >= bounds.min_longitude &&
                    longitude <= bounds.max_longitude);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t combined_result = 0u;

  for (uint32_t i = 0u; i < 8u; ++i) {
    int32_t latitude = -45000 + (int32_t)((seed + i * 7331u) % 90000u);
    int32_t longitude = -90000 + (int32_t)((seed + i * 19381u) % 180000u);
    uint16_t longitude_quantized = (uint16_t)((seed + i * 409u) & 0xffffu);
    uint16_t latitude_quantized = (uint16_t)((seed + i * 911u) & 0xffffu);
    uint32_t geohash =
        geohash_bisect_interleave(latitude, longitude, HASH_BIT_COUNT);
    uint32_t bit_loop_code =
        geohash_interleave_bit_loop(longitude_quantized, latitude_quantized);
    uint32_t magic_code = geohash_interleave_with_magic_masks(
        longitude_quantized, latitude_quantized);
    uint16_t decoded_longitude = 0u;
    uint16_t decoded_latitude = 0u;
    uint32_t deinterleave_result = geohash_deinterleave_with_magic_masks(
        magic_code, &decoded_longitude, &decoded_latitude);
    char base32_text[BASE32_TEXT_BUFFER_SIZE];
    size_t character_length =
        geohash_encode_base32(geohash, HASH_BIT_COUNT, base32_text);
    int32_t decoded_character = geohash_decode_base32_character(base32_text[0]);
    uint32_t parsed_hash = 0u;
    int is_parsed_successfully =
        geohash_decode_base32_text(base32_text, character_length, &parsed_hash);
    GeoBox bounds = geohash_decode_bounds(geohash, HASH_BIT_COUNT);
    uint32_t neighbor_code = geohash_neighbor_shift(magic_code, 1, -1);
    uint32_t common_prefix =
        geohash_common_prefix_bits(bit_loop_code, neighbor_code, 32u);
    uint32_t is_inside = geohash_bbox_contains(bounds, latitude, longitude);

    combined_result ^= geohash ^ bit_loop_code ^ magic_code ^
                       deinterleave_result ^ (uint32_t)character_length ^
                       (uint32_t)(decoded_character + 1) ^ neighbor_code ^
                       common_prefix ^ is_inside;
    combined_result ^= parsed_hash ^ (uint32_t)is_parsed_successfully;
  }

  combined_result ^= (uint32_t)(argv[0][0] == 0);

  return (int)(combined_result & 0x7fu);
}
