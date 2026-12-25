// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define WINDOW_SIZE 9u
#define MEDIAN_INDEX 4u
#define MEDIAN_RANK 5u
#define HISTOGRAM_BUCKET_COUNT 256u
#define IMAGE_WIDTH 12
#define IMAGE_HEIGHT 12
#define PIXEL_COUNT (IMAGE_WIDTH * IMAGE_HEIGHT)
#define PIXEL_STRIDE 17u
#define SEED_STRIDE 11u
#define SPIKE_PERIOD 19u
#define SPIKE_VALUE 255u
#define SAMPLE_WINDOW_START 15u
#define BASE_VALUE_MASK 0x7fu
#define EXIT_CODE_MASK 0x7fu

/*
 * Swaps the two bytes so that the first holds the lower value.
 */
static void compare_and_swap_bytes(uint8_t *first, uint8_t *second) {
  uint8_t lower_value = *first < *second ? *first : *second;
  uint8_t higher_value = *first < *second ? *second : *first;

  *first = lower_value;
  *second = higher_value;
}

/*
 * Returns the median of nine bytes found by insertion sort on a copy.
 */
uint8_t median9_insertion(const uint8_t input[WINDOW_SIZE]) {
  uint8_t window[WINDOW_SIZE];

  for (size_t i = 0; i < WINDOW_SIZE; ++i) {
    window[i] = input[i];
  }

  for (size_t i = 1u; i < WINDOW_SIZE; ++i) {
    uint8_t key = window[i];
    size_t j = i;

    while (j > 0u && window[j - 1u] > key) {
      window[j] = window[j - 1u];
      j -= 1u;
    }

    window[j] = key;
  }

  return window[MEDIAN_INDEX];
}

/*
 * Returns the median of nine bytes found with a fixed sorting network on a
 * copy.
 */
uint8_t median9_sort_network(const uint8_t input[WINDOW_SIZE]) {
  uint8_t window[WINDOW_SIZE];

  for (size_t i = 0; i < WINDOW_SIZE; ++i) {
    window[i] = input[i];
  }

  compare_and_swap_bytes(&window[1], &window[2]);
  compare_and_swap_bytes(&window[4], &window[5]);
  compare_and_swap_bytes(&window[7], &window[8]);
  compare_and_swap_bytes(&window[0], &window[1]);
  compare_and_swap_bytes(&window[3], &window[4]);
  compare_and_swap_bytes(&window[6], &window[7]);
  compare_and_swap_bytes(&window[1], &window[2]);
  compare_and_swap_bytes(&window[4], &window[5]);
  compare_and_swap_bytes(&window[7], &window[8]);
  compare_and_swap_bytes(&window[0], &window[3]);
  compare_and_swap_bytes(&window[5], &window[8]);
  compare_and_swap_bytes(&window[4], &window[7]);
  compare_and_swap_bytes(&window[3], &window[6]);
  compare_and_swap_bytes(&window[1], &window[4]);
  compare_and_swap_bytes(&window[2], &window[5]);
  compare_and_swap_bytes(&window[4], &window[7]);
  compare_and_swap_bytes(&window[4], &window[2]);
  compare_and_swap_bytes(&window[6], &window[4]);
  compare_and_swap_bytes(&window[4], &window[2]);

  return window[MEDIAN_INDEX];
}

/*
 * Returns the median of nine bytes found by selecting the smallest values in
 * turn.
 */
uint8_t median9_partial_select(const uint8_t input[WINDOW_SIZE]) {
  uint8_t window[WINDOW_SIZE];

  for (size_t i = 0; i < WINDOW_SIZE; ++i) {
    window[i] = input[i];
  }

  for (size_t i = 0; i < MEDIAN_RANK; ++i) {
    size_t minimum_index = i;

    for (size_t j = i + 1u; j < WINDOW_SIZE; ++j) {
      if (window[j] < window[minimum_index]) {
        minimum_index = j;
      }
    }

    uint8_t swapped_value = window[i];

    window[i] = window[minimum_index];
    window[minimum_index] = swapped_value;
  }

  return window[MEDIAN_INDEX];
}

/*
 * Returns the median of nine bytes found by quickselect on a copy.
 */
uint8_t median9_quickselect(const uint8_t input[WINDOW_SIZE]) {
  uint8_t window[WINDOW_SIZE];

  for (size_t i = 0; i < WINDOW_SIZE; ++i) {
    window[i] = input[i];
  }

  size_t lower_index = 0u;
  size_t upper_index = WINDOW_SIZE - 1u;

  while (lower_index < upper_index) {
    uint8_t pivot_value = window[upper_index];
    size_t store_index = lower_index;

    for (size_t i = lower_index; i < upper_index; ++i) {
      if (window[i] < pivot_value) {
        uint8_t swapped_value = window[store_index];

        window[store_index] = window[i];
        window[i] = swapped_value;
        store_index += 1u;
      }
    }

    uint8_t pivot_swapped_value = window[store_index];

    window[store_index] = window[upper_index];
    window[upper_index] = pivot_swapped_value;

    if (store_index == MEDIAN_INDEX) {
      break;
    }

    if (store_index < MEDIAN_INDEX) {
      lower_index = store_index + 1u;
    } else {
      upper_index = store_index - 1u;
    }
  }

  return window[MEDIAN_INDEX];
}

/*
 * Returns the median of nine bytes found by counting values in a histogram.
 */
uint8_t median9_histogram(const uint8_t input[WINDOW_SIZE]) {
  uint8_t histogram[HISTOGRAM_BUCKET_COUNT];

  for (size_t i = 0; i < HISTOGRAM_BUCKET_COUNT; ++i) {
    histogram[i] = 0u;
  }

  for (size_t i = 0; i < WINDOW_SIZE; ++i) {
    histogram[input[i]] += 1u;
  }

  uint32_t cumulative_count = 0u;

  for (size_t bucket_value = 0; bucket_value < HISTOGRAM_BUCKET_COUNT;
       ++bucket_value) {
    cumulative_count += histogram[bucket_value];

    if (cumulative_count >= MEDIAN_RANK) {
      return (uint8_t)bucket_value;
    }
  }

  return 0u;
}

/*
 * Returns the median of three bytes.
 */
static uint8_t median3(uint8_t first, uint8_t second, uint8_t third) {
  compare_and_swap_bytes(&first, &second);
  compare_and_swap_bytes(&second, &third);
  compare_and_swap_bytes(&first, &second);

  return second;
}

/*
 * Returns the median of the center byte and its four neighbors in a cross
 * shape.
 */
uint8_t median5_cross(uint8_t center, uint8_t north, uint8_t south,
                      uint8_t west, uint8_t east) {
  compare_and_swap_bytes(&north, &south);
  compare_and_swap_bytes(&west, &east);
  compare_and_swap_bytes(&north, &west);
  compare_and_swap_bytes(&south, &east);

  return median3(center, south, west);
}

/*
 * Filters the image with a 3x3 median applied in two separable passes.
 * Returns the sum of the filtered pixels.
 */
uint32_t median3x3_separable(const uint8_t *source, uint8_t *destination,
                             size_t width, size_t height, uint8_t *scratch) {
  for (size_t y = 0; y < height; ++y) {
    size_t row_offset = y * width;

    for (size_t x = 0; x < width; ++x) {
      size_t left_x = x > 0u ? x - 1u : 0u;
      size_t right_x = x + 1u < width ? x + 1u : width - 1u;

      scratch[row_offset + x] =
          median3(source[row_offset + left_x], source[row_offset + x],
                  source[row_offset + right_x]);
    }
  }

  uint32_t sum = 0u;

  for (size_t y = 0; y < height; ++y) {
    size_t upper_y = y > 0u ? y - 1u : 0u;
    size_t lower_y = y + 1u < height ? y + 1u : height - 1u;

    for (size_t x = 0; x < width; ++x) {
      uint8_t median_value =
          median3(scratch[upper_y * width + x], scratch[y * width + x],
                  scratch[lower_y * width + x]);

      destination[y * width + x] = median_value;
      sum += median_value;
    }
  }

  return sum;
}

/*
 * Filters the image with a 3x3 median, clamping the window at the image border.
 * Returns the sum of the filtered pixels.
 */
uint32_t median3x3_clamp_border(const uint8_t *source, uint8_t *destination,
                                size_t width, size_t height) {
  uint32_t sum = 0u;
  uint8_t window[WINDOW_SIZE];

  for (size_t y = 0; y < height; ++y) {
    size_t upper_y = y > 0u ? y - 1u : 0u;
    size_t lower_y = y + 1u < height ? y + 1u : height - 1u;

    for (size_t x = 0; x < width; ++x) {
      size_t left_x = x > 0u ? x - 1u : 0u;
      size_t right_x = x + 1u < width ? x + 1u : width - 1u;

      window[0] = source[upper_y * width + left_x];
      window[1] = source[upper_y * width + x];
      window[2] = source[upper_y * width + right_x];
      window[3] = source[y * width + left_x];
      window[4] = source[y * width + x];
      window[5] = source[y * width + right_x];
      window[6] = source[lower_y * width + left_x];
      window[7] = source[lower_y * width + x];
      window[8] = source[lower_y * width + right_x];

      uint8_t median_value = median9_sort_network(window);

      destination[y * width + x] = median_value;
      sum += median_value;
    }
  }

  return sum;
}

/*
 * Filters the image with a 3x3 median, leaving the border pixels unchanged.
 * Returns the sum of the filtered pixels.
 */
uint32_t median3x3_interior_only(const uint8_t *source, uint8_t *destination,
                                 size_t width, size_t height) {
  for (size_t i = 0; i < width * height; ++i) {
    destination[i] = source[i];
  }

  uint32_t sum = 0u;
  uint8_t window[WINDOW_SIZE];

  for (size_t y = 1u; y + 1u < height; ++y) {
    for (size_t x = 1u; x + 1u < width; ++x) {
      window[0] = source[(y - 1u) * width + x - 1u];
      window[1] = source[(y - 1u) * width + x];
      window[2] = source[(y - 1u) * width + x + 1u];
      window[3] = source[y * width + x - 1u];
      window[4] = source[y * width + x];
      window[5] = source[y * width + x + 1u];
      window[6] = source[(y + 1u) * width + x - 1u];
      window[7] = source[(y + 1u) * width + x];
      window[8] = source[(y + 1u) * width + x + 1u];

      uint8_t median_value = median9_insertion(window);

      destination[y * width + x] = median_value;
      sum += median_value;
    }
  }

  return sum;
}

/*
 * Filters the image interior with a 3x3 median, reading each row through a
 * pointer. Returns the sum of the filtered pixels.
 */
uint32_t median3x3_row_ptrs(const uint8_t *source, uint8_t *destination,
                            size_t width, size_t height) {
  uint32_t sum = 0u;
  uint8_t window[WINDOW_SIZE];

  for (size_t y = 1u; y + 1u < height; ++y) {
    const uint8_t *top_row = source + (y - 1u) * width;
    const uint8_t *middle_row = top_row + width;
    const uint8_t *bottom_row = middle_row + width;
    uint8_t *destination_row = destination + y * width;

    for (size_t x = 1u; x + 1u < width; ++x) {
      window[0] = top_row[x - 1u];
      window[1] = top_row[x];
      window[2] = top_row[x + 1u];
      window[3] = middle_row[x - 1u];
      window[4] = middle_row[x];
      window[5] = middle_row[x + 1u];
      window[6] = bottom_row[x - 1u];
      window[7] = bottom_row[x];
      window[8] = bottom_row[x + 1u];

      uint8_t median_value = median9_sort_network(window);

      destination_row[x] = median_value;
      sum += median_value;
    }
  }

  return sum;
}

/*
 * Filters a row of bytes with a five-byte cross median, clamping at both ends.
 * Returns the sum of the filtered bytes.
 */
uint32_t median1d_window5(const uint8_t *source, uint8_t *destination,
                          size_t count) {
  uint32_t sum = 0u;

  for (size_t i = 0; i < count; ++i) {
    size_t index_two_before = i >= 2u ? i - 2u : 0u;
    size_t index_one_before = i >= 1u ? i - 1u : 0u;
    size_t index_one_after = i + 1u < count ? i + 1u : count - 1u;
    size_t index_two_after = i + 2u < count ? i + 2u : count - 1u;

    uint8_t median_value = median5_cross(
        source[index_two_before], source[index_one_before], source[i],
        source[index_one_after], source[index_two_after]);

    destination[i] = median_value;
    sum += median_value;
  }

  return sum;
}

/*
 * Returns the sum of absolute differences between the source and filtered
 * bytes.
 */
uint32_t median3x3_sad_checksum(const uint8_t *source, const uint8_t *filtered,
                                size_t count) {
  uint32_t sum_of_absolute_differences = 0u;

  for (size_t i = 0; i < count; ++i) {
    uint32_t source_value = source[i];
    uint32_t filtered_value = filtered[i];

    sum_of_absolute_differences += source_value > filtered_value
                                       ? source_value - filtered_value
                                       : filtered_value - source_value;
  }

  return sum_of_absolute_differences;
}

/*
 * Runs every median variant on a generated image and window.
 * Returns an exit code derived from the summed results.
 */
int main(int argc, char **argv) {
  uint8_t source[PIXEL_COUNT];
  uint8_t destination[PIXEL_COUNT];
  uint8_t scratch[PIXEL_COUNT];
  uint32_t seed = (uint32_t)(argc + (unsigned char)argv[0][0]);

  for (size_t i = 0; i < PIXEL_COUNT; ++i) {
    uint8_t base_value =
        (uint8_t)((i * PIXEL_STRIDE + seed * SEED_STRIDE) & BASE_VALUE_MASK);

    source[i] = (i % SPIKE_PERIOD == 0u) ? SPIKE_VALUE : base_value;
  }

  uint8_t window[WINDOW_SIZE];

  for (size_t i = 0; i < WINDOW_SIZE; ++i) {
    window[i] = source[SAMPLE_WINDOW_START + i];
  }

  uint32_t sum = 0u;

  sum += median9_insertion(window);
  sum += median9_sort_network(window);
  sum += median9_partial_select(window);
  sum += median9_quickselect(window);
  sum += median9_histogram(window);
  sum += median5_cross(window[4], window[1], window[7], window[3], window[5]);
  sum += median3x3_separable(source, destination, IMAGE_WIDTH, IMAGE_HEIGHT,
                             scratch);
  sum += median3x3_clamp_border(source, destination, IMAGE_WIDTH, IMAGE_HEIGHT);
  sum +=
      median3x3_interior_only(source, destination, IMAGE_WIDTH, IMAGE_HEIGHT);
  sum += median3x3_row_ptrs(source, destination, IMAGE_WIDTH, IMAGE_HEIGHT);
  sum += median1d_window5(source, destination, PIXEL_COUNT);
  sum += median3x3_sad_checksum(source, destination, PIXEL_COUNT);

  return (int)(sum & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
