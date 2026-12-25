// @esw loop array char enum
#include <stddef.h>
#include <stdint.h>

#define BIN_COUNT 256u
#define MAX_PIXEL_VALUE 255u
#define UNROLL_STEP 4u
#define CLIP_LIMIT 6u
#define TILE_SIZE 8u
#define EXIT_CODE_MASK 0x7fu

/*
 * Counts the bytes in the source into the histogram, one byte at a time.
 */
void build_histogram_direct(const uint8_t *source, size_t count,
                            uint32_t histogram[BIN_COUNT]) {
  for (size_t i = 0; i < BIN_COUNT; ++i) {
    histogram[i] = 0u;
  }

  for (size_t i = 0; i < count; ++i) {
    histogram[source[i]] += 1u;
  }
}

/*
 * Counts the bytes in the source into the histogram, four bytes per loop step.
 */
void build_histogram_unrolled_four(const uint8_t *source, size_t count,
                                   uint32_t histogram[BIN_COUNT]) {
  for (size_t i = 0; i < BIN_COUNT; ++i) {
    histogram[i] = 0u;
  }

  size_t i = 0;

  for (; i + UNROLL_STEP <= count; i += UNROLL_STEP) {
    histogram[source[i]] += 1u;
    histogram[source[i + 1u]] += 1u;
    histogram[source[i + 2u]] += 1u;
    histogram[source[i + 3u]] += 1u;
  }

  for (; i < count; ++i) {
    histogram[source[i]] += 1u;
  }
}

/*
 * Counts the bytes in the source using four private histograms, then merges
 * them.
 */
void build_histogram_privatized_four(const uint8_t *source, size_t count,
                                     uint32_t histogram[BIN_COUNT]) {
  uint32_t first_histogram[BIN_COUNT];
  uint32_t second_histogram[BIN_COUNT];
  uint32_t third_histogram[BIN_COUNT];
  uint32_t fourth_histogram[BIN_COUNT];

  for (size_t i = 0; i < BIN_COUNT; ++i) {
    first_histogram[i] = 0u;
    second_histogram[i] = 0u;
    third_histogram[i] = 0u;
    fourth_histogram[i] = 0u;
  }

  size_t i = 0;

  for (; i + UNROLL_STEP <= count; i += UNROLL_STEP) {
    first_histogram[source[i]] += 1u;
    second_histogram[source[i + 1u]] += 1u;
    third_histogram[source[i + 2u]] += 1u;
    fourth_histogram[source[i + 3u]] += 1u;
  }

  for (; i < count; ++i) {
    first_histogram[source[i]] += 1u;
  }

  for (size_t bin = 0; bin < BIN_COUNT; ++bin) {
    histogram[bin] = first_histogram[bin] + second_histogram[bin] +
                     third_histogram[bin] + fourth_histogram[bin];
  }
}

/*
 * Counts the bytes in the source by walking a pointer from start to end.
 */
void build_histogram_pointer_walk(const uint8_t *source, size_t count,
                                  uint32_t histogram[BIN_COUNT]) {
  for (size_t i = 0; i < BIN_COUNT; ++i) {
    histogram[i] = 0u;
  }

  const uint8_t *end_pointer = source + count;

  for (const uint8_t *pointer = source; pointer != end_pointer; ++pointer) {
    histogram[*pointer] += 1u;
  }
}

/*
 * Turns the histogram into an inclusive cumulative distribution.
 */
void build_inclusive_cdf(const uint32_t histogram[BIN_COUNT],
                         uint32_t cdf[BIN_COUNT]) {
  uint32_t running_total = 0u;

  for (size_t i = 0; i < BIN_COUNT; ++i) {
    running_total += histogram[i];
    cdf[i] = running_total;
  }
}

/*
 * Returns the first nonzero value in the CDF, or 0 if every value is zero.
 */
uint32_t find_min_nonzero_cdf(const uint32_t cdf[BIN_COUNT]) {
  uint32_t has_found_nonzero = 0u;
  uint32_t minimum_value = 0u;

  for (size_t i = 0; i < BIN_COUNT; ++i) {
    uint32_t is_new_minimum =
        (has_found_nonzero == 0u && cdf[i] != 0u) ? 1u : 0u;

    minimum_value = is_new_minimum != 0u ? cdf[i] : minimum_value;
    has_found_nonzero |= is_new_minimum;
  }

  return minimum_value;
}

/*
 * Builds the global lookup table that stretches the CDF over the full byte
 * range.
 */
void build_global_lut(const uint32_t cdf[BIN_COUNT], size_t total,
                      uint8_t lookup_table[BIN_COUNT]) {
  uint32_t cdf_minimum = find_min_nonzero_cdf(cdf);

  if (total <= cdf_minimum) {
    for (size_t i = 0; i < BIN_COUNT; ++i) {
      lookup_table[i] = (uint8_t)i;
    }

    return;
  }

  uint64_t denominator = (uint64_t)(total - cdf_minimum);

  for (size_t i = 0; i < BIN_COUNT; ++i) {
    uint64_t numerator =
        cdf[i] > cdf_minimum ? (uint64_t)(cdf[i] - cdf_minimum) : 0u;
    uint64_t mapped_value =
        (numerator * MAX_PIXEL_VALUE + denominator / 2u) / denominator;

    lookup_table[i] = mapped_value > MAX_PIXEL_VALUE ? MAX_PIXEL_VALUE
                                                     : (uint8_t)mapped_value;
  }
}

/*
 * Clips bins above the limit, spreads the excess evenly, then builds the global
 * lookup table.
 */
void build_clipped_lut(const uint32_t histogram[BIN_COUNT], size_t total,
                       uint32_t clip_limit, uint8_t lookup_table[BIN_COUNT]) {
  uint32_t clipped[BIN_COUNT];
  uint32_t excess = 0u;

  for (size_t i = 0; i < BIN_COUNT; ++i) {
    if (histogram[i] > clip_limit) {
      excess += histogram[i] - clip_limit;
      clipped[i] = clip_limit;
    } else {
      clipped[i] = histogram[i];
    }
  }

  uint32_t share_per_bin = excess / BIN_COUNT;
  uint32_t remainder = excess % BIN_COUNT;

  for (size_t i = 0; i < BIN_COUNT; ++i) {
    clipped[i] += share_per_bin + (i < remainder ? 1u : 0u);
  }

  uint32_t cdf[BIN_COUNT];

  build_inclusive_cdf(clipped, cdf);
  build_global_lut(cdf, total, lookup_table);
}

/*
 * Maps each source byte through the lookup table into the destination. Returns
 * the sum of mapped bytes.
 */
uint32_t apply_lut_by_index(const uint8_t *source, uint8_t *destination,
                            size_t count,
                            const uint8_t lookup_table[BIN_COUNT]) {
  uint32_t value_sum = 0u;

  for (size_t i = 0; i < count; ++i) {
    uint8_t value = lookup_table[source[i]];

    destination[i] = value;
    value_sum += value;
  }

  return value_sum;
}

/*
 * Maps each source byte through the lookup table, four bytes per loop step.
 * Returns the sum of mapped bytes.
 */
uint32_t apply_lut_unrolled_four(const uint8_t *source, uint8_t *destination,
                                 size_t count,
                                 const uint8_t lookup_table[BIN_COUNT]) {
  uint32_t value_sum = 0u;
  size_t i = 0;

  for (; i + UNROLL_STEP <= count; i += UNROLL_STEP) {
    uint8_t value_0 = lookup_table[source[i]];
    uint8_t value_1 = lookup_table[source[i + 1u]];
    uint8_t value_2 = lookup_table[source[i + 2u]];
    uint8_t value_3 = lookup_table[source[i + 3u]];

    destination[i] = value_0;
    destination[i + 1u] = value_1;
    destination[i + 2u] = value_2;
    destination[i + 3u] = value_3;
    value_sum += (uint32_t)value_0 + value_1 + value_2 + value_3;
  }

  for (; i < count; ++i) {
    uint8_t value = lookup_table[source[i]];

    destination[i] = value;
    value_sum += value;
  }

  return value_sum;
}

/*
 * Equalizes each tile of the image with its own lookup table. Returns the sum
 * of output bytes.
 */
uint32_t equalize_tiled_histogram(const uint8_t *source, uint8_t *destination,
                                  size_t width, size_t height,
                                  size_t tile_width, size_t tile_height) {
  uint32_t histogram[BIN_COUNT];
  uint32_t cdf[BIN_COUNT];
  uint8_t lookup_table[BIN_COUNT];
  uint32_t value_sum = 0u;

  for (size_t tile_y = 0; tile_y < height; tile_y += tile_height) {
    size_t tile_y_end =
        tile_y + tile_height < height ? tile_y + tile_height : height;

    for (size_t tile_x = 0; tile_x < width; tile_x += tile_width) {
      size_t tile_x_end =
          tile_x + tile_width < width ? tile_x + tile_width : width;

      for (size_t bin = 0; bin < BIN_COUNT; ++bin) {
        histogram[bin] = 0u;
      }

      size_t tile_area = 0;

      for (size_t y = tile_y; y < tile_y_end; ++y) {
        for (size_t x = tile_x; x < tile_x_end; ++x) {
          histogram[source[y * width + x]] += 1u;
          tile_area += 1u;
        }
      }

      build_inclusive_cdf(histogram, cdf);
      build_global_lut(cdf, tile_area, lookup_table);

      for (size_t y = tile_y; y < tile_y_end; ++y) {
        for (size_t x = tile_x; x < tile_x_end; ++x) {
          uint8_t value = lookup_table[source[y * width + x]];

          destination[y * width + x] = value;
          value_sum += value;
        }
      }
    }
  }

  return value_sum;
}

/*
 * Linearly stretches the byte range to 0 through 255. Returns the sum of output
 * bytes.
 */
uint32_t stretch_contrast(const uint8_t *source, uint8_t *destination,
                          size_t count) {
  if (count == 0u) {
    return 0u;
  }

  uint8_t minimum_value = MAX_PIXEL_VALUE;
  uint8_t maximum_value = 0u;

  for (size_t i = 0; i < count; ++i) {
    if (source[i] < minimum_value) {
      minimum_value = source[i];
    }

    if (source[i] > maximum_value) {
      maximum_value = source[i];
    }
  }

  uint32_t span = (uint32_t)(maximum_value - minimum_value);
  uint32_t value_sum = 0u;

  for (size_t i = 0; i < count; ++i) {
    uint8_t stretched_value =
        span == 0u ? source[i]
                   : (uint8_t)(((uint32_t)(source[i] - minimum_value) *
                                MAX_PIXEL_VALUE) /
                               span);

    destination[i] = stretched_value;
    value_sum += stretched_value;
  }

  return value_sum;
}

/*
 * Returns the smallest intensity whose cumulative count reaches the given whole
 * percent of the total, found by binary search over the CDF. The percent is
 * expected to be from 0 to 100.
 */
uint32_t find_intensity_at_percentile(const uint32_t cdf[BIN_COUNT],
                                      uint32_t percent) {
  uint64_t target_count = ((uint64_t)cdf[BIN_COUNT - 1] * percent + 99u) / 100u;
  size_t low_intensity = 0;
  size_t high_intensity = BIN_COUNT - 1u;

  while (low_intensity < high_intensity) {
    size_t middle_intensity =
        low_intensity + (high_intensity - low_intensity) / 2u;

    if (cdf[middle_intensity] >= target_count) {
      high_intensity = middle_intensity;
    } else {
      low_intensity = middle_intensity + 1u;
    }
  }

  return (uint32_t)low_intensity;
}

/*
 * Runs every histogram and equalization function on the same generated image
 * and returns an exit code.
 */
int main(int argc, char **argv) {
  enum {
    IMAGE_WIDTH = 16,
    IMAGE_HEIGHT = 16,
    PIXEL_COUNT = IMAGE_WIDTH * IMAGE_HEIGHT
  };

  uint8_t source[PIXEL_COUNT];
  uint8_t destination[PIXEL_COUNT];
  uint32_t histogram[BIN_COUNT];
  uint32_t cdf[BIN_COUNT];
  uint8_t lookup_table[BIN_COUNT];
  uint32_t seed = (uint32_t)(argc + (unsigned char)argv[0][0]);

  for (size_t i = 0; i < PIXEL_COUNT; ++i) {
    source[i] = (uint8_t)(40u + ((i * 13u + seed * 7u) & 63u));
  }

  uint32_t sum = 0u;

  build_histogram_direct(source, PIXEL_COUNT, histogram);
  sum += histogram[64];
  build_histogram_unrolled_four(source, PIXEL_COUNT, histogram);
  sum += histogram[72];
  build_histogram_privatized_four(source, PIXEL_COUNT, histogram);
  sum += histogram[80];
  build_histogram_pointer_walk(source, PIXEL_COUNT, histogram);
  build_inclusive_cdf(histogram, cdf);
  sum += find_min_nonzero_cdf(cdf);
  build_global_lut(cdf, PIXEL_COUNT, lookup_table);
  sum += apply_lut_by_index(source, destination, PIXEL_COUNT, lookup_table);
  build_clipped_lut(histogram, PIXEL_COUNT, CLIP_LIMIT, lookup_table);
  sum +=
      apply_lut_unrolled_four(source, destination, PIXEL_COUNT, lookup_table);
  sum += equalize_tiled_histogram(source, destination, IMAGE_WIDTH,
                                  IMAGE_HEIGHT, TILE_SIZE, TILE_SIZE);
  sum += stretch_contrast(source, destination, PIXEL_COUNT);

  uint32_t clip_percentile_intensity = find_intensity_at_percentile(cdf, 98u);

  return (int)((sum ^ clip_percentile_intensity) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
