// @esw loop switch signed array static_local char enum
#include <stdint.h>

#define ITERATION_COUNT 16
#define EXIT_CODE_MASK 0x7fu

enum Color { COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_YELLOW, COLOR_COUNT };

enum Flag {
  FLAG_READ = 1u << 0,
  FLAG_WRITE = 1u << 1,
  FLAG_EXEC = 1u << 2,
  FLAG_HIDDEN = 1u << 3
};

enum BigValue { BIG_LOW = 5, BIG_HIGH = 0x7fffffff };

/*
 * Transforms value according to the color, using a switch. Returns the
 * transformed value, or -1 for an unknown color.
 */
int apply_color_with_switch(enum Color color, int value) {
  switch (color) {
  case COLOR_RED:
    return value + 11;
  case COLOR_GREEN:
    return value - 7;
  case COLOR_BLUE:
    return value * 3;
  case COLOR_YELLOW:
    return value ^ 0x55;
  default:
    return -1;
  }
}

/*
 * Returns the RGB value for color, or 0 if color is out of range.
 */
uint32_t lookup_color_with_table(enum Color color) {
  static const uint32_t rgb_values[COLOR_COUNT] = {0xff0000u, 0x00ff00u,
                                                   0x0000ffu, 0xffff00u};

  return (unsigned)color < (unsigned)COLOR_COUNT ? rgb_values[color] : 0u;
}

/*
 * Returns the color after color, wrapping from the last color back to the
 * first.
 */
enum Color next_color_with_wrap(enum Color color) {
  return (enum Color)(((unsigned)color + 1u) % (unsigned)COLOR_COUNT);
}

/*
 * Adds weights for the flags set in permissions. Returns the weighted total.
 */
uint32_t test_flags_with_mask(uint32_t permissions) {
  uint32_t result = 0;

  if (permissions & FLAG_READ) {
    result += 1u;
  }

  if (permissions & FLAG_WRITE) {
    result += 10u;
  }

  if ((permissions & (FLAG_EXEC | FLAG_HIDDEN)) == (FLAG_EXEC | FLAG_HIDDEN)) {
    result += 100u;
  }

  return result;
}

/*
 * Picks BIG_HIGH or BIG_LOW from the lowest bit of input_value, then adds
 * input_value. Returns the sum.
 */
uint32_t compute_wide_enum_value(uint32_t input_value) {
  enum BigValue selected_value = (input_value & 0x1u) ? BIG_HIGH : BIG_LOW;

  return (uint32_t)selected_value + input_value;
}

/*
 * Runs every enum helper over generated input. Returns an exit code derived
 * from the accumulated checksum.
 */
int main(int argc, char **argv) {
  unsigned seed = (unsigned)argc;

  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  uint32_t checksum = 0;
  enum Color color = (enum Color)(seed % (unsigned)COLOR_COUNT);

  for (unsigned i = 0; i < ITERATION_COUNT; ++i) {
    checksum += (uint32_t)apply_color_with_switch(color, (int)(i + seed));
    checksum += lookup_color_with_table(color) >> 8;
    color = next_color_with_wrap(color);
  }

  checksum += test_flags_with_mask(seed & 0xfu);
  checksum += compute_wide_enum_value(seed);
  return (int)(checksum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
