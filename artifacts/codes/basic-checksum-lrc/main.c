// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define PAYLOAD_SIZE 64
#define FRAME_SIZE 65
#define GRID_ROW_COUNT 8
#define GRID_COLUMN_COUNT 8

/*
 * Computes the longitudinal redundancy check by XORing every byte, using an
 * index loop. Returns the XOR of all bytes.
 */
uint8_t lrc_xor_by_index(const uint8_t *data, size_t data_size) {
  uint8_t checksum = 0u;

  for (size_t i = 0; i < data_size; ++i) {
    checksum ^= data[i];
  }

  return checksum;
}

/*
 * Computes the longitudinal redundancy check by XORing every byte, using a
 * pointer walk. Returns the XOR of all bytes.
 */
uint8_t lrc_xor_by_pointer_walk(const uint8_t *data, size_t data_size) {
  uint8_t checksum = 0u;
  const uint8_t *end_pointer = data + data_size;

  for (const uint8_t *byte_pointer = data; byte_pointer != end_pointer;
       ++byte_pointer) {
    checksum ^= *byte_pointer;
  }

  return checksum;
}

/*
 * Computes the longitudinal redundancy check with four independent XOR lanes.
 * Returns the XOR of all bytes.
 */
uint8_t lrc_xor_unrolled_by_four(const uint8_t *data, size_t data_size) {
  uint8_t first_lane = 0u;
  uint8_t second_lane = 0u;
  uint8_t third_lane = 0u;
  uint8_t fourth_lane = 0u;
  size_t i = 0;

  for (; i + 4u <= data_size; i += 4u) {
    first_lane ^= data[i];
    second_lane ^= data[i + 1u];
    third_lane ^= data[i + 2u];
    fourth_lane ^= data[i + 3u];
  }

  uint8_t checksum =
      (uint8_t)(first_lane ^ second_lane ^ third_lane ^ fourth_lane);

  for (; i < data_size; ++i) {
    checksum ^= data[i];
  }

  return checksum;
}

/*
 * Computes the longitudinal redundancy check by XORing 32-bit words packed from
 * four bytes each. Returns the XOR of all bytes.
 */
uint8_t lrc_xor_packed_words(const uint8_t *data, size_t data_size) {
  uint32_t word_xor = 0u;
  size_t i = 0;

  for (; i + 4u <= data_size; i += 4u) {
    uint32_t packed_word = (uint32_t)data[i] | ((uint32_t)data[i + 1u] << 8u) |
                           ((uint32_t)data[i + 2u] << 16u) |
                           ((uint32_t)data[i + 3u] << 24u);

    word_xor ^= packed_word;
  }

  uint8_t checksum = (uint8_t)(word_xor ^ (word_xor >> 8u) ^ (word_xor >> 16u) ^
                               (word_xor >> 24u));

  for (; i < data_size; ++i) {
    checksum ^= data[i];
  }

  return checksum;
}

/*
 * Computes the two's complement longitudinal redundancy check by summing every
 * byte with an index loop. Returns the low byte of the negated sum.
 */
uint8_t lrc_twos_complement_by_index(const uint8_t *data, size_t data_size) {
  uint32_t sum = 0u;

  for (size_t i = 0; i < data_size; ++i) {
    sum += data[i];
  }

  return (uint8_t)((0u - sum) & 0xffu);
}

/*
 * Computes the two's complement longitudinal redundancy check with four
 * independent sums. Returns the low byte of the negated sum.
 */
uint8_t lrc_twos_complement_unrolled_by_four(const uint8_t *data,
                                             size_t data_size) {
  uint32_t first_partial_sum = 0u;
  uint32_t second_partial_sum = 0u;
  uint32_t third_partial_sum = 0u;
  uint32_t fourth_partial_sum = 0u;
  size_t i = 0;

  for (; i + 4u <= data_size; i += 4u) {
    first_partial_sum += data[i];
    second_partial_sum += data[i + 1u];
    third_partial_sum += data[i + 2u];
    fourth_partial_sum += data[i + 3u];
  }

  uint32_t sum = first_partial_sum + second_partial_sum + third_partial_sum +
                 fourth_partial_sum;

  for (; i < data_size; ++i) {
    sum += data[i];
  }

  return (uint8_t)((0u - sum) & 0xffu);
}

/*
 * Computes the ones' complement longitudinal redundancy check.
 * Returns the low byte of the bitwise complement of the sum.
 */
uint8_t lrc_ones_complement(const uint8_t *data, size_t data_size) {
  uint32_t sum = 0u;

  for (size_t i = 0; i < data_size; ++i) {
    sum += data[i];
  }

  return (uint8_t)((~sum) & 0xffu);
}

/*
 * Checks a frame whose last byte is its XOR longitudinal redundancy check.
 * Returns 1 if the frame verifies, otherwise 0.
 */
uint32_t lrc_verify_xor(const uint8_t *frame, size_t frame_size) {
  return (uint32_t)(lrc_xor_by_index(frame, frame_size) == 0u);
}

/*
 * Checks a frame whose last byte is its two's complement longitudinal
 * redundancy check. Returns 1 if the frame verifies, otherwise 0.
 */
uint32_t lrc_verify_twos_complement(const uint8_t *frame, size_t frame_size) {
  uint32_t sum = 0u;

  for (size_t i = 0; i < frame_size; ++i) {
    sum += frame[i];
  }

  return (uint32_t)((sum & 0xffu) == 0u);
}

/*
 * Computes the XOR of each row of a grid of bytes.
 * Writes one result per row into output.
 */
void lrc_2d_row_xor(const uint8_t *grid, size_t row_count, size_t column_count,
                    uint8_t *output) {
  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    uint8_t row_xor = 0u;

    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      row_xor ^= grid[row_index * column_count + column_index];
    }

    output[row_index] = row_xor;
  }
}

/*
 * Computes the XOR of each column of a grid of bytes.
 * Writes one result per column into output.
 */
void lrc_2d_column_xor(const uint8_t *grid, size_t row_count,
                       size_t column_count, uint8_t *output) {
  for (size_t column_index = 0; column_index < column_count; ++column_index) {
    output[column_index] = 0u;
  }

  for (size_t row_index = 0; row_index < row_count; ++row_index) {
    for (size_t column_index = 0; column_index < column_count; ++column_index) {
      output[column_index] ^= grid[row_index * column_count + column_index];
    }
  }
}

/*
 * Runs every longitudinal redundancy check variant on generated data.
 * Returns an exit code derived from all the results.
 */
int main(int argc, char **argv) {
  uint8_t frame[FRAME_SIZE];
  uint8_t row_checks[GRID_ROW_COUNT];
  uint8_t column_checks[GRID_COLUMN_COUNT];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < PAYLOAD_SIZE; ++i) {
    frame[i] = (uint8_t)((seed + (uint32_t)i * 29u) & 0xffu);
  }

  uint8_t xor_by_index = lrc_xor_by_index(frame, PAYLOAD_SIZE);
  uint8_t xor_by_pointer_walk = lrc_xor_by_pointer_walk(frame, PAYLOAD_SIZE);
  uint8_t xor_unrolled = lrc_xor_unrolled_by_four(frame, PAYLOAD_SIZE);
  uint8_t xor_packed_words = lrc_xor_packed_words(frame, PAYLOAD_SIZE);
  uint8_t twos_complement_by_index =
      lrc_twos_complement_by_index(frame, PAYLOAD_SIZE);
  uint8_t twos_complement_unrolled =
      lrc_twos_complement_unrolled_by_four(frame, PAYLOAD_SIZE);
  uint8_t ones_complement = lrc_ones_complement(frame, PAYLOAD_SIZE);

  frame[PAYLOAD_SIZE] = xor_by_index;
  uint32_t is_xor_verified = lrc_verify_xor(frame, FRAME_SIZE);

  frame[PAYLOAD_SIZE] = twos_complement_by_index;
  uint32_t is_twos_complement_verified =
      lrc_verify_twos_complement(frame, FRAME_SIZE);

  lrc_2d_row_xor(frame, GRID_ROW_COUNT, GRID_COLUMN_COUNT, row_checks);
  lrc_2d_column_xor(frame, GRID_ROW_COUNT, GRID_COLUMN_COUNT, column_checks);

  uint32_t combined_result =
      (uint32_t)(xor_by_index ^ xor_by_pointer_walk ^ xor_unrolled ^
                 xor_packed_words ^ twos_complement_by_index ^
                 twos_complement_unrolled ^ ones_complement) ^
      is_xor_verified ^ is_twos_complement_verified;

  for (size_t i = 0; i < GRID_ROW_COUNT; ++i) {
    combined_result ^= (uint32_t)(row_checks[i] ^ column_checks[i]);
  }

  return (int)((combined_result ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
