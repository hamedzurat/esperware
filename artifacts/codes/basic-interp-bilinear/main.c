// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define Q8_ONE 256
#define Q8_ONE_SQUARED 65536ll
#define Q8_FRACTION_MASK 0xffu
#define BYTE_MASK 0xffu
#define SEED_MASK 0x1f
#define GRID_WIDTH 8u
#define GRID_HEIGHT 8u
#define GRID_SIZE 64u
#define GRID_STRIDE 7u
#define GRID_VALUE_STEP 4
#define RED_STRIDE 5u
#define GREEN_STRIDE 11u
#define BLUE_STRIDE 13u
#define FRACTION_X_BASE 64
#define FRACTION_X_SEED_STRIDE 3
#define FRACTION_Y_BASE 96
#define FRACTION_Y_SEED_STRIDE 2

typedef struct {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
} PixelRgb;

typedef struct {
  int32_t delta_x;
  int32_t delta_y;
} BilinearGradient;

/*
 * Interpolates along x in the top and bottom rows, then along y between them.
 * Returns the interpolated value in the same Q8 scale as the inputs.
 */
int32_t bilinear_eval_separable(int32_t top_left, int32_t top_right,
                                int32_t bottom_left, int32_t bottom_right,
                                int32_t fraction_x, int32_t fraction_y) {
  int32_t top_value = top_left + ((top_right - top_left) * fraction_x) / Q8_ONE;
  int32_t bottom_value =
      bottom_left + ((bottom_right - bottom_left) * fraction_x) / Q8_ONE;

  return top_value + ((bottom_value - top_value) * fraction_y) / Q8_ONE;
}

/*
 * Interpolates the four corners with 64-bit corner weights.
 * Returns the interpolated value in the same Q8 scale as the inputs.
 */
int32_t bilinear_eval_weighted_sum(int32_t top_left, int32_t top_right,
                                   int32_t bottom_left, int32_t bottom_right,
                                   int32_t fraction_x, int32_t fraction_y) {
  int32_t inverse_fraction_x = Q8_ONE - fraction_x;
  int32_t inverse_fraction_y = Q8_ONE - fraction_y;
  int64_t weight_top_left = (int64_t)inverse_fraction_x * inverse_fraction_y;
  int64_t weight_top_right = (int64_t)fraction_x * inverse_fraction_y;
  int64_t weight_bottom_left = (int64_t)inverse_fraction_x * fraction_y;
  int64_t weight_bottom_right = (int64_t)fraction_x * fraction_y;
  int64_t weighted_sum =
      top_left * weight_top_left + top_right * weight_top_right +
      bottom_left * weight_bottom_left + bottom_right * weight_bottom_right;

  return (int32_t)(weighted_sum / Q8_ONE_SQUARED);
}

/*
 * Interpolates the four corners with a Horner-style polynomial in the
 * fractions. Returns the interpolated value in the same Q8 scale as the inputs.
 */
int32_t bilinear_eval_horner(int32_t top_left, int32_t top_right,
                             int32_t bottom_left, int32_t bottom_right,
                             int32_t fraction_x, int32_t fraction_y) {
  int32_t slope_x = top_right - top_left;
  int32_t slope_y = bottom_left - top_left;
  int32_t mixed_coefficient = top_left - top_right - bottom_left + bottom_right;
  int64_t scaled_term =
      ((int64_t)slope_x * fraction_x + (int64_t)slope_y * fraction_y) * Q8_ONE +
      (int64_t)mixed_coefficient * fraction_x * fraction_y;

  return top_left + (int32_t)(scaled_term / Q8_ONE_SQUARED);
}

/*
 * Clamps the index into the range [0, limit - 1].
 * Returns the clamped index.
 */
size_t bilinear_clamp_index(int32_t index, size_t limit) {
  if (index <= 0) {
    return 0u;
  }

  if ((size_t)index >= limit) {
    return limit - 1u;
  }

  return (size_t)index;
}

/*
 * Mirrors the index back into the range [0, limit - 1], repeating with period 2
 * * limit. Returns the mirrored index.
 */
size_t bilinear_mirror_index(int32_t index, size_t limit) {
  int32_t signed_limit = (int32_t)limit;
  int32_t period = 2 * signed_limit;
  int32_t wrapped_index = index % period;

  if (wrapped_index < 0) {
    wrapped_index += period;
  }

  return (size_t)(wrapped_index < signed_limit ? wrapped_index
                                               : (period - 1 - wrapped_index));
}

/*
 * Samples the grid at a Q8 position, clamping indices at the edges.
 * Returns the interpolated value.
 */
int32_t bilinear_sample_clamp(const int32_t *grid, size_t width, size_t height,
                              int32_t x_q8, int32_t y_q8) {
  int32_t x_index = x_q8 / Q8_ONE;
  int32_t y_index = y_q8 / Q8_ONE;
  int32_t fraction_x = x_q8 - x_index * Q8_ONE;
  int32_t fraction_y = y_q8 - y_index * Q8_ONE;
  size_t left_x = bilinear_clamp_index(x_index, width);
  size_t right_x = bilinear_clamp_index(x_index + 1, width);
  size_t top_y = bilinear_clamp_index(y_index, height);
  size_t bottom_y = bilinear_clamp_index(y_index + 1, height);

  return bilinear_eval_separable(
      grid[top_y * width + left_x], grid[top_y * width + right_x],
      grid[bottom_y * width + left_x], grid[bottom_y * width + right_x],
      fraction_x, fraction_y);
}

/*
 * Samples the grid at a Q8 position on a power-of-two grid, wrapping indices
 * with a mask. Returns the interpolated value.
 */
int32_t bilinear_sample_wrap_pow2(const int32_t *grid, size_t width_pow2,
                                  size_t height_pow2, uint32_t x_q8,
                                  uint32_t y_q8) {
  uint32_t width_mask = (uint32_t)(width_pow2 - 1u);
  uint32_t height_mask = (uint32_t)(height_pow2 - 1u);
  uint32_t x_index = x_q8 >> 8u;
  uint32_t y_index = y_q8 >> 8u;
  int32_t fraction_x = (int32_t)(x_q8 & Q8_FRACTION_MASK);
  int32_t fraction_y = (int32_t)(y_q8 & Q8_FRACTION_MASK);
  size_t left_x = (size_t)(x_index & width_mask);
  size_t right_x = (size_t)((x_index + 1u) & width_mask);
  size_t top_y = (size_t)(y_index & height_mask);
  size_t bottom_y = (size_t)((y_index + 1u) & height_mask);

  return bilinear_eval_weighted_sum(
      grid[top_y * width_pow2 + left_x], grid[top_y * width_pow2 + right_x],
      grid[bottom_y * width_pow2 + left_x],
      grid[bottom_y * width_pow2 + right_x], fraction_x, fraction_y);
}

/*
 * Samples the grid at a Q8 position, mirroring indices at the edges.
 * Returns the interpolated value.
 */
int32_t bilinear_sample_mirror(const int32_t *grid, size_t width, size_t height,
                               int32_t x_q8, int32_t y_q8) {
  int32_t x_index = x_q8 / Q8_ONE;
  int32_t y_index = y_q8 / Q8_ONE;
  int32_t fraction_x = x_q8 - x_index * Q8_ONE;
  int32_t fraction_y = y_q8 - y_index * Q8_ONE;
  size_t left_x = bilinear_mirror_index(x_index, width);
  size_t right_x = bilinear_mirror_index(x_index + 1, width);
  size_t top_y = bilinear_mirror_index(y_index, height);
  size_t bottom_y = bilinear_mirror_index(y_index + 1, height);

  return bilinear_eval_horner(
      grid[top_y * width + left_x], grid[top_y * width + right_x],
      grid[bottom_y * width + left_x], grid[bottom_y * width + right_x],
      fraction_x, fraction_y);
}

/*
 * Samples an 8-bit image at a position with fixed-point fractions.
 * Returns the interpolated byte.
 */
uint8_t bilinear_sample_u8_fixed(const uint8_t *image, size_t width, size_t x,
                                 size_t y, uint32_t fraction_x,
                                 uint32_t fraction_y) {
  uint32_t inverse_fraction_x = Q8_ONE - fraction_x;
  uint32_t inverse_fraction_y = Q8_ONE - fraction_y;
  const uint8_t *top_row = image + y * width + x;
  const uint8_t *bottom_row = top_row + width;
  uint32_t top_value = (uint32_t)top_row[0] * inverse_fraction_x +
                       (uint32_t)top_row[1] * fraction_x;
  uint32_t bottom_value = (uint32_t)bottom_row[0] * inverse_fraction_x +
                          (uint32_t)bottom_row[1] * fraction_x;

  return (
      uint8_t)((top_value * inverse_fraction_y + bottom_value * fraction_y) >>
               16u);
}

/*
 * Samples the grid at a position by reading two rows directly.
 * Returns the interpolated value.
 */
int32_t bilinear_sample_row_cached(const int32_t *grid, size_t width, size_t x,
                                   size_t y, int32_t fraction_x,
                                   int32_t fraction_y) {
  const int32_t *top_row = grid + y * width;
  const int32_t *bottom_row = top_row + width;
  int32_t top_value =
      top_row[x] + ((top_row[x + 1u] - top_row[x]) * fraction_x) / Q8_ONE;
  int32_t bottom_value =
      bottom_row[x] +
      ((bottom_row[x + 1u] - bottom_row[x]) * fraction_x) / Q8_ONE;

  return top_value + ((bottom_value - top_value) * fraction_y) / Q8_ONE;
}

/*
 * Interpolates an array of RGB pixels at a position.
 * Returns the interpolated pixel.
 */
PixelRgb bilinear_sample_aos_rgb(const PixelRgb *pixels, size_t width, size_t x,
                                 size_t y, uint32_t fraction_x,
                                 uint32_t fraction_y) {
  const PixelRgb *top_left_pixel = &pixels[y * width + x];
  const PixelRgb *top_right_pixel = top_left_pixel + 1;
  const PixelRgb *bottom_left_pixel = top_left_pixel + width;
  const PixelRgb *bottom_right_pixel = bottom_left_pixel + 1;
  uint32_t inverse_fraction_x = Q8_ONE - fraction_x;
  uint32_t inverse_fraction_y = Q8_ONE - fraction_y;
  uint32_t weight_top_left = inverse_fraction_x * inverse_fraction_y;
  uint32_t weight_top_right = fraction_x * inverse_fraction_y;
  uint32_t weight_bottom_left = inverse_fraction_x * fraction_y;
  uint32_t weight_bottom_right = fraction_x * fraction_y;
  uint32_t red_sum = top_left_pixel->red * weight_top_left +
                     top_right_pixel->red * weight_top_right +
                     bottom_left_pixel->red * weight_bottom_left +
                     bottom_right_pixel->red * weight_bottom_right;
  uint32_t green_sum = top_left_pixel->green * weight_top_left +
                       top_right_pixel->green * weight_top_right +
                       bottom_left_pixel->green * weight_bottom_left +
                       bottom_right_pixel->green * weight_bottom_right;
  uint32_t blue_sum = top_left_pixel->blue * weight_top_left +
                      top_right_pixel->blue * weight_top_right +
                      bottom_left_pixel->blue * weight_bottom_left +
                      bottom_right_pixel->blue * weight_bottom_right;
  PixelRgb interpolated_pixel;

  interpolated_pixel.red = (uint8_t)(red_sum >> 16u);
  interpolated_pixel.green = (uint8_t)(green_sum >> 16u);
  interpolated_pixel.blue = (uint8_t)(blue_sum >> 16u);

  return interpolated_pixel;
}

/*
 * Interpolates three separate colour channel images at a position.
 * Returns the interpolated pixel.
 */
PixelRgb bilinear_sample_soa_rgb(const uint8_t *red_channel,
                                 const uint8_t *green_channel,
                                 const uint8_t *blue_channel, size_t width,
                                 size_t x, size_t y, uint32_t fraction_x,
                                 uint32_t fraction_y) {
  PixelRgb interpolated_pixel;

  interpolated_pixel.red = bilinear_sample_u8_fixed(red_channel, width, x, y,
                                                    fraction_x, fraction_y);
  interpolated_pixel.green = bilinear_sample_u8_fixed(
      green_channel, width, x, y, fraction_x, fraction_y);
  interpolated_pixel.blue = bilinear_sample_u8_fixed(blue_channel, width, x, y,
                                                     fraction_x, fraction_y);

  return interpolated_pixel;
}

/*
 * Computes the partial derivatives of the bilinear surface at a position.
 * Returns the gradient in x and y.
 */
BilinearGradient bilinear_gradient_xy(int32_t top_left, int32_t top_right,
                                      int32_t bottom_left, int32_t bottom_right,
                                      int32_t fraction_x, int32_t fraction_y) {
  BilinearGradient gradient;

  gradient.delta_x = ((top_right - top_left) * (Q8_ONE - fraction_y) +
                      (bottom_right - bottom_left) * fraction_y) /
                     Q8_ONE;
  gradient.delta_y = ((bottom_left - top_left) * (Q8_ONE - fraction_x) +
                      (bottom_right - top_right) * fraction_x) /
                     Q8_ONE;

  return gradient;
}

/*
 * Runs every bilinear variant on a generated grid and pixel set.
 * Returns an exit code derived from the accumulated values.
 */
int main(int argc, char **argv) {
  int32_t grid[GRID_SIZE];
  uint8_t red_channel[GRID_SIZE];
  uint8_t green_channel[GRID_SIZE];
  uint8_t blue_channel[GRID_SIZE];
  PixelRgb pixels[GRID_SIZE];
  int32_t seed = argc & SEED_MASK;

  for (size_t i = 0; i < GRID_SIZE; ++i) {
    grid[i] = (int32_t)((i * GRID_STRIDE + (size_t)seed) & BYTE_MASK) *
              GRID_VALUE_STEP;
    red_channel[i] = (uint8_t)((i * RED_STRIDE + (size_t)seed) & BYTE_MASK);
    green_channel[i] = (uint8_t)((i * GREEN_STRIDE + (size_t)seed) & BYTE_MASK);
    blue_channel[i] = (uint8_t)((i * BLUE_STRIDE + (size_t)seed) & BYTE_MASK);
    pixels[i] = (PixelRgb){red_channel[i], green_channel[i], blue_channel[i]};
  }

  int32_t fraction_x = FRACTION_X_BASE + (seed * FRACTION_X_SEED_STRIDE);
  int32_t fraction_y = FRACTION_Y_BASE + (seed * FRACTION_Y_SEED_STRIDE);
  int32_t accumulated_value = 0;

  accumulated_value += bilinear_eval_separable(
      grid[9], grid[10], grid[17], grid[18], fraction_x, fraction_y);
  accumulated_value += bilinear_eval_weighted_sum(
      grid[9], grid[10], grid[17], grid[18], fraction_x, fraction_y);
  accumulated_value += bilinear_eval_horner(grid[9], grid[10], grid[17],
                                            grid[18], fraction_x, fraction_y);
  accumulated_value +=
      bilinear_sample_clamp(grid, GRID_WIDTH, GRID_HEIGHT,
                            3 * Q8_ONE + fraction_x, 2 * Q8_ONE + fraction_y);
  accumulated_value += bilinear_sample_wrap_pow2(
      grid, GRID_WIDTH, GRID_HEIGHT, (uint32_t)(7 * Q8_ONE + fraction_x),
      (uint32_t)(7 * Q8_ONE + fraction_y));
  accumulated_value +=
      bilinear_sample_mirror(grid, GRID_WIDTH, GRID_HEIGHT,
                             7 * Q8_ONE + fraction_x, 1 * Q8_ONE + fraction_y);
  accumulated_value += (int32_t)bilinear_sample_u8_fixed(
      red_channel, GRID_WIDTH, 2u, 3u, (uint32_t)fraction_x,
      (uint32_t)fraction_y);
  accumulated_value += bilinear_sample_row_cached(grid, GRID_WIDTH, 2u, 3u,
                                                  fraction_x, fraction_y);
  PixelRgb aos_pixel = bilinear_sample_aos_rgb(
      pixels, GRID_WIDTH, 2u, 3u, (uint32_t)fraction_x, (uint32_t)fraction_y);
  PixelRgb soa_pixel = bilinear_sample_soa_rgb(
      red_channel, green_channel, blue_channel, GRID_WIDTH, 2u, 3u,
      (uint32_t)fraction_x, (uint32_t)fraction_y);
  BilinearGradient gradient = bilinear_gradient_xy(
      grid[9], grid[10], grid[17], grid[18], fraction_x, fraction_y);

  accumulated_value +=
      (int32_t)(aos_pixel.red + aos_pixel.green + aos_pixel.blue);
  accumulated_value +=
      (int32_t)(soa_pixel.red + soa_pixel.green + soa_pixel.blue);
  accumulated_value += gradient.delta_x + gradient.delta_y;

  uint32_t mixed_value =
      (uint32_t)accumulated_value ^ (uint32_t)(argv[0][0] == 0);

  return (int)(mixed_value & 0x7fu);
}
