// @esw loop signed array
#include <stddef.h>
#include <stdint.h>

#define VALUE_COUNT 48u
#define BYTE_MASK 0xffu
#define EXIT_CODE_MASK 0x7fu

/*
 * Encodes each value as its difference from the previous value.
 * The first value is copied unchanged.
 */
void delta_encode_uint32(const uint32_t *input, size_t count,
                         uint32_t *output) {
  if (count == 0u) {
    return;
  }

  output[0] = input[0];
  for (size_t i = 1u; i < count; ++i) {
    output[i] = input[i] - input[i - 1u];
  }
}

/*
 * Decodes first-order differences by accumulating them back into values.
 */
void delta_decode_uint32(const uint32_t *input, size_t count,
                         uint32_t *output) {
  if (count == 0u) {
    return;
  }

  uint32_t running_value = input[0];
  output[0] = running_value;

  for (size_t i = 1u; i < count; ++i) {
    running_value += input[i];
    output[i] = running_value;
  }
}

/*
 * Replaces each value with its difference from the previous value, working from
 * the end backwards.
 */
void delta_encode_in_place_reverse(uint32_t *data, size_t count) {
  for (size_t i = count; i > 1u; --i) {
    data[i - 1u] -= data[i - 2u];
  }
}

/*
 * Restores first-order differences in place by adding each value to the one
 * before it.
 */
void delta_decode_in_place_forward(uint32_t *data, size_t count) {
  for (size_t i = 1u; i < count; ++i) {
    data[i] += data[i - 1u];
  }
}

/*
 * Encodes each value as the difference of consecutive first-order differences.
 * The first two values are kept as they are or as a single difference.
 */
void delta_encode_second_order(const uint32_t *input, size_t count,
                               uint32_t *output) {
  if (count == 0u) {
    return;
  }

  output[0] = input[0];
  if (count == 1u) {
    return;
  }

  output[1] = input[1] - input[0];
  for (size_t i = 2u; i < count; ++i) {
    uint32_t latest_difference = input[i] - input[i - 1u];
    uint32_t previous_difference = input[i - 1u] - input[i - 2u];

    output[i] = latest_difference - previous_difference;
  }
}

/*
 * Decodes second-order differences by accumulating the running difference and
 * the running value.
 */
void delta_decode_second_order(const uint32_t *input, size_t count,
                               uint32_t *output) {
  if (count == 0u) {
    return;
  }

  output[0] = input[0];
  if (count == 1u) {
    return;
  }

  uint32_t running_difference = input[1];
  uint32_t running_value = input[0] + running_difference;
  output[1] = running_value;

  for (size_t i = 2u; i < count; ++i) {
    running_difference += input[i];
    running_value += running_difference;
    output[i] = running_value;
  }
}

/*
 * Encodes each value as its XOR with the previous value.
 * The first value is copied unchanged.
 */
void delta_encode_xor_uint32(const uint32_t *input, size_t count,
                             uint32_t *output) {
  if (count == 0u) {
    return;
  }

  output[0] = input[0];
  for (size_t i = 1u; i < count; ++i) {
    output[i] = input[i] ^ input[i - 1u];
  }
}

/*
 * Decodes XOR deltas by XOR-ing each value into a running value.
 */
void delta_decode_xor_uint32(const uint32_t *input, size_t count,
                             uint32_t *output) {
  if (count == 0u) {
    return;
  }

  uint32_t running_value = input[0];
  output[0] = running_value;

  for (size_t i = 1u; i < count; ++i) {
    running_value ^= input[i];
    output[i] = running_value;
  }
}

/*
 * Encodes signed values as zigzag-mapped differences from the previous value.
 */
void delta_encode_zigzag(const int32_t *input, size_t count, uint32_t *output) {
  if (count == 0u) {
    return;
  }

  uint32_t previous_value = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t current_value = (uint32_t)input[i];
    uint32_t difference = current_value - previous_value;
    uint32_t sign_mask = 0u - (difference >> 31u);

    output[i] = (difference << 1u) ^ sign_mask;
    previous_value = current_value;
  }
}

/*
 * Decodes zigzag-mapped differences back into signed values.
 */
void delta_decode_zigzag(const uint32_t *input, size_t count, int32_t *output) {
  uint32_t running_value = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t zigzag_value = input[i];
    uint32_t difference = (zigzag_value >> 1u) ^ (0u - (zigzag_value & 1u));

    running_value += difference;
    output[i] = (int32_t)running_value;
  }
}

/*
 * Subtracts the smallest value from every value (frame of reference).
 * Returns the smallest value, or 0 when count is 0.
 */
uint32_t delta_encode_frame_of_reference(const uint32_t *input, size_t count,
                                         uint32_t *output) {
  if (count == 0u) {
    return 0u;
  }

  uint32_t reference_value = input[0];
  for (size_t i = 1u; i < count; ++i) {
    if (input[i] < reference_value) {
      reference_value = input[i];
    }
  }

  for (size_t i = 0; i < count; ++i) {
    output[i] = input[i] - reference_value;
  }

  return reference_value;
}

/*
 * Sends an update only when a value differs from the last sent value by more
 * than threshold. The first value is always sent. Writes each update's index
 * and value, and returns the update count.
 */
size_t delta_encode_changes_above_threshold(const uint32_t *input, size_t count,
                                            uint32_t threshold,
                                            size_t *update_indexes,
                                            uint32_t *update_values) {
  if (count == 0u) {
    return 0u;
  }

  size_t update_count = 0u;
  uint32_t last_sent_value = input[0];
  update_indexes[update_count] = 0u;
  update_values[update_count] = last_sent_value;
  ++update_count;

  for (size_t i = 1u; i < count; ++i) {
    int64_t change = (int64_t)input[i] - (int64_t)last_sent_value;
    int64_t magnitude = change < 0 ? -change : change;

    if (magnitude > (int64_t)threshold) {
      last_sent_value = input[i];
      update_indexes[update_count] = i;
      update_values[update_count] = last_sent_value;
      ++update_count;
    }
  }

  return update_count;
}

/*
 * Runs every delta codec on generated values.
 * Returns an exit code derived from the decoded and encoded values.
 */
int main(int argc, char **argv) {
  uint32_t source_values[VALUE_COUNT];
  int32_t signed_source_values[VALUE_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 5u;

  for (size_t i = 0; i < VALUE_COUNT; ++i) {
    source_values[i] = seed + (uint32_t)(i * i + i * 3u);
    signed_source_values[i] =
        (int32_t)((seed & BYTE_MASK) + (uint32_t)i * 7u) - 100;
  }

  uint32_t encoded_values[VALUE_COUNT];
  uint32_t decoded_values[VALUE_COUNT];
  int32_t signed_decoded_values[VALUE_COUNT];
  uint32_t result_digest = 0u;

  delta_encode_uint32(source_values, VALUE_COUNT, encoded_values);
  delta_decode_uint32(encoded_values, VALUE_COUNT, decoded_values);
  result_digest ^= decoded_values[VALUE_COUNT - 1u] ^ encoded_values[13];

  delta_encode_in_place_reverse(decoded_values, VALUE_COUNT);
  result_digest ^= decoded_values[19];

  delta_decode_in_place_forward(decoded_values, VALUE_COUNT);
  result_digest ^= decoded_values[VALUE_COUNT - 1u];

  delta_encode_second_order(source_values, VALUE_COUNT, encoded_values);
  delta_decode_second_order(encoded_values, VALUE_COUNT, decoded_values);
  result_digest ^= decoded_values[41] ^ encoded_values[7];

  delta_encode_xor_uint32(source_values, VALUE_COUNT, encoded_values);
  delta_decode_xor_uint32(encoded_values, VALUE_COUNT, decoded_values);
  result_digest ^= decoded_values[29] ^ encoded_values[11];

  delta_encode_zigzag(signed_source_values, VALUE_COUNT, encoded_values);
  delta_decode_zigzag(encoded_values, VALUE_COUNT, signed_decoded_values);
  result_digest ^= (uint32_t)signed_decoded_values[23] ^ encoded_values[5];

  uint32_t reference_value = delta_encode_frame_of_reference(
      source_values, VALUE_COUNT, encoded_values);
  result_digest ^= reference_value ^ encoded_values[VALUE_COUNT - 1u];

  size_t update_indexes[VALUE_COUNT];
  uint32_t update_values[VALUE_COUNT];
  size_t deadband_update_count = delta_encode_changes_above_threshold(
      source_values, VALUE_COUNT, 100u, update_indexes, update_values);

  return (int)((result_digest ^ (uint32_t)deadband_update_count ^
                (uint32_t)(argv[0][0] == 0)) &
               EXIT_CODE_MASK);
}
