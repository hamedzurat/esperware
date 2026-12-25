// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define PAIR_COUNT 64
#define PICKED_PAIR_INDEX 5
#define SECOND_VALUE_MULTIPLIER 3u
#define SECOND_VALUE_INCREMENT 1u
#define SWAPPED_LOW_MULTIPLIER 3u
#define EXIT_CODE_MASK 0x7fu
#define PAIR_WIRE_SIZE 8

typedef struct {
  uint32_t low_word;
  uint32_t high_word;
} Pair32;

typedef struct {
  uint64_t first_value;
  uint64_t second_value;
  uint64_t third_value;
  uint64_t fourth_value;
} Quad64;

/*
 * Returns a copy of the pair with its low and high words exchanged.
 */
Pair32 swap_pair_by_value(Pair32 pair) {
  Pair32 swapped = {pair.high_word, pair.low_word};
  return swapped;
}

/*
 * Builds a quad from the seed, where each value depends on the values before
 * it. Returns the completed quad.
 */
Quad64 make_quad_by_value(uint64_t seed) {
  Quad64 quad;

  quad.first_value = seed;
  quad.second_value = seed * SECOND_VALUE_MULTIPLIER + SECOND_VALUE_INCREMENT;
  quad.third_value = quad.first_value ^ quad.second_value;
  quad.fourth_value = quad.second_value + quad.third_value;
  return quad;
}

/*
 * Adds the four values of a quad passed by value.
 * Returns the sum.
 */
uint64_t sum_quad_by_value(Quad64 quad) {
  return quad.first_value + quad.second_value + quad.third_value +
         quad.fourth_value;
}

/*
 * Adds the four values of a quad passed by pointer.
 * Returns the sum.
 */
uint64_t sum_quad_by_pointer(const Quad64 *quad) {
  return quad->first_value + quad->second_value + quad->third_value +
         quad->fourth_value;
}

/*
 * Adds the low and high words of every pair in the array.
 * Returns the sum as a 64-bit value.
 */
uint64_t sum_pair_array(const Pair32 *pairs, size_t pair_count) {
  uint64_t sum = 0;

  for (size_t i = 0; i < pair_count; ++i) {
    sum += (uint64_t)pairs[i].low_word + pairs[i].high_word;
  }

  return sum;
}

/*
 * Writes the pair into bytes in big-endian order, high word first.
 * Returns the number of bytes written.
 */
size_t serialize_pair32_big_endian(Pair32 pair, uint8_t *bytes) {
  uint32_t words[2] = {pair.high_word, pair.low_word};
  size_t byte_index = 0;

  for (size_t word_index = 0; word_index < 2; ++word_index) {
    for (int shift = 24; shift >= 0; shift -= 8) {
      bytes[byte_index] = (uint8_t)(words[word_index] >> shift);
      ++byte_index;
    }
  }

  return byte_index;
}

/*
 * Builds pairs and quads from the program arguments, then returns an exit code
 * from their sums.
 */
int main(int argc, char **argv) {
  uint32_t base_value = (uint32_t)(unsigned char)argv[0][0];
  uint32_t argument_count = (uint32_t)argc;
  Pair32 pairs[PAIR_COUNT];

  for (size_t i = 0; i < PAIR_COUNT; ++i) {
    pairs[i].low_word = (uint32_t)i * argument_count + base_value;
    pairs[i].high_word = (uint32_t)i ^ base_value;
  }

  Pair32 swapped = swap_pair_by_value(pairs[PICKED_PAIR_INDEX]);
  Quad64 quad = make_quad_by_value((uint64_t)argument_count + base_value);

  uint64_t total =
      (uint64_t)swapped.low_word * SWAPPED_LOW_MULTIPLIER + swapped.high_word;
  total += sum_quad_by_value(quad);
  total += sum_quad_by_pointer(&quad);
  total += sum_pair_array(pairs, PAIR_COUNT);

  uint8_t wire_bytes[PAIR_WIRE_SIZE];
  size_t wire_length = serialize_pair32_big_endian(swapped, wire_bytes);

  total += wire_length + wire_bytes[argument_count % PAIR_WIRE_SIZE];
  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
