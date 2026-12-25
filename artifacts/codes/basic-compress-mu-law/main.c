// @esw loop signed array bits
#include <stddef.h>
#include <stdint.h>

#define MULAW_BIAS 0x84u
#define MULAW_CLIP_MAGNITUDE 32635u
#define MULAW_MAX_SEGMENT 7u
#define MULAW_COMPLEMENT_MASK 0xffu
#define MULAW_CODE_COUNT 256u
#define ALAW_CLIP_MAGNITUDE 32767u
#define ALAW_SIGN_BIT 0x80u
#define ALAW_TOGGLE_MASK 0x55u
#define SAMPLE_COUNT 48u
#define SAMPLE_STEP 1300u
#define SAMPLE_OFFSET 30000
#define SAMPLE_SEED_SCALE 17

/*
 * Takes the absolute value of a sample, clips it to the u-law range and reports
 * its sign. Returns the clipped magnitude.
 */
uint32_t clip_mulaw_magnitude(int32_t pcm, uint32_t *sign_out) {
  uint32_t unsigned_pcm = (uint32_t)pcm;
  uint32_t sign = (unsigned_pcm >> 31u) & 1u;
  uint32_t magnitude = sign ? (0u - unsigned_pcm) : unsigned_pcm;

  if (magnitude > MULAW_CLIP_MAGNITUDE) {
    magnitude = MULAW_CLIP_MAGNITUDE;
  }

  *sign_out = sign;
  return magnitude;
}

/*
 * Finds the u-law segment by comparing against each segment threshold in turn.
 * Returns the segment index from 0 to 7.
 */
uint32_t find_mulaw_segment_by_branch_chain(uint32_t biased_magnitude) {
  if (biased_magnitude >= 0x4000u) {
    return 7u;
  }

  if (biased_magnitude >= 0x2000u) {
    return 6u;
  }

  if (biased_magnitude >= 0x1000u) {
    return 5u;
  }

  if (biased_magnitude >= 0x0800u) {
    return 4u;
  }

  if (biased_magnitude >= 0x0400u) {
    return 3u;
  }

  if (biased_magnitude >= 0x0200u) {
    return 2u;
  }

  if (biased_magnitude >= 0x0100u) {
    return 1u;
  }

  return 0u;
}

/*
 * Finds the u-law segment by shifting a bit mask down until it hits a set bit.
 * Returns the segment index from 0 to 7.
 */
uint32_t find_mulaw_segment_by_shift_loop(uint32_t biased_magnitude) {
  uint32_t segment = 0u;
  uint32_t bit_mask = 0x4000u;

  while (segment < MULAW_MAX_SEGMENT && (biased_magnitude & bit_mask) == 0u) {
    bit_mask >>= 1u;
    segment++;
  }

  return MULAW_MAX_SEGMENT - segment;
}

/*
 * Finds the u-law segment by binary search on the high bits of the magnitude.
 * Returns the segment index from 0 to 7.
 */
uint32_t find_mulaw_segment_by_binary_search(uint32_t biased_magnitude) {
  uint32_t shifted_value = biased_magnitude >> 8u;
  uint32_t segment = 0u;

  if (shifted_value >= 16u) {
    segment += 4u;
    shifted_value >>= 4u;
  }

  if (shifted_value >= 4u) {
    segment += 2u;
    shifted_value >>= 2u;
  }

  if (shifted_value >= 2u) {
    segment += 1u;
  }

  return segment > MULAW_MAX_SEGMENT ? MULAW_MAX_SEGMENT : segment;
}

/*
 * Encodes a sample to u-law, finding the segment with a branch chain.
 * Returns the encoded byte.
 */
uint8_t encode_mulaw_with_branch_chain(int32_t pcm) {
  uint32_t sign = 0u;
  uint32_t magnitude = clip_mulaw_magnitude(pcm, &sign) + MULAW_BIAS;
  uint32_t segment = find_mulaw_segment_by_branch_chain(magnitude);
  uint32_t mantissa = (magnitude >> (segment + 3u)) & 0x0fu;
  uint32_t code = (sign << 7u) | (segment << 4u) | mantissa;

  return (uint8_t)(code ^ MULAW_COMPLEMENT_MASK);
}

/*
 * Encodes a sample to u-law, finding the segment with a shift loop.
 * Returns the encoded byte.
 */
uint8_t encode_mulaw_with_shift_loop(int32_t pcm) {
  uint32_t sign = 0u;
  uint32_t magnitude = clip_mulaw_magnitude(pcm, &sign) + MULAW_BIAS;
  uint32_t segment = find_mulaw_segment_by_shift_loop(magnitude);
  uint32_t mantissa = (magnitude >> (segment + 3u)) & 0x0fu;
  uint32_t code = (sign << 7u) | (segment << 4u) | mantissa;

  return (uint8_t)(code ^ MULAW_COMPLEMENT_MASK);
}

/*
 * Encodes a sample to u-law, finding the segment with a binary search.
 * Returns the encoded byte.
 */
uint8_t encode_mulaw_with_binary_search(int32_t pcm) {
  uint32_t sign = 0u;
  uint32_t magnitude = clip_mulaw_magnitude(pcm, &sign) + MULAW_BIAS;
  uint32_t segment = find_mulaw_segment_by_binary_search(magnitude);
  uint32_t mantissa = (magnitude >> (segment + 3u)) & 0x0fu;
  uint32_t code = (sign << 7u) | (segment << 4u) | mantissa;

  return (uint8_t)(code ^ MULAW_COMPLEMENT_MASK);
}

/*
 * Decodes a u-law byte to a sample, using a sign flip after the magnitude is
 * computed. Returns the decoded sample.
 */
int32_t decode_mulaw_with_shift_bias(uint8_t code) {
  uint32_t inverted_code = (uint32_t)(code ^ MULAW_COMPLEMENT_MASK);
  uint32_t sign = (inverted_code >> 7u) & 1u;
  uint32_t segment = (inverted_code >> 4u) & 7u;
  uint32_t mantissa = inverted_code & 0x0fu;
  uint32_t magnitude =
      (((mantissa << 3u) + MULAW_BIAS) << segment) - MULAW_BIAS;

  return sign ? -(int32_t)magnitude : (int32_t)magnitude;
}

/*
 * Decodes a u-law byte to a sample, applying the sign with a mask instead of a
 * branch. Returns the decoded sample as an unsigned bit pattern.
 */
uint32_t decode_mulaw_with_branchless_sign(uint8_t code) {
  uint32_t inverted_code = (uint32_t)(code ^ MULAW_COMPLEMENT_MASK);
  uint32_t negative_mask = 0u - ((inverted_code >> 7u) & 1u);
  uint32_t segment = (inverted_code >> 4u) & 7u;
  uint32_t mantissa = inverted_code & 0x0fu;
  uint32_t magnitude =
      (((mantissa << 3u) + MULAW_BIAS) << segment) - MULAW_BIAS;

  return (magnitude ^ negative_mask) + (negative_mask & 1u);
}

/*
 * Fills the lookup table with the decoded value of every u-law byte.
 */
void build_mulaw_decode_lut(int32_t decode_lut[MULAW_CODE_COUNT]) {
  for (uint32_t i = 0; i < MULAW_CODE_COUNT; ++i) {
    decode_lut[i] = decode_mulaw_with_shift_bias((uint8_t)i);
  }
}

/*
 * Encodes a sample to A-law.
 * Returns the encoded byte.
 */
uint8_t encode_alaw_sample(int32_t pcm) {
  uint32_t unsigned_pcm = (uint32_t)pcm;
  uint32_t sign = (unsigned_pcm >> 31u) & 1u;
  uint32_t magnitude = sign ? (0u - unsigned_pcm) : unsigned_pcm;

  if (magnitude > ALAW_CLIP_MAGNITUDE) {
    magnitude = ALAW_CLIP_MAGNITUDE;
  }

  uint32_t segment = find_mulaw_segment_by_binary_search(magnitude);
  uint32_t mantissa = segment == 0u ? ((magnitude >> 4u) & 0x0fu)
                                    : ((magnitude >> (segment + 3u)) & 0x0fu);
  uint32_t code = (sign ? 0x00u : ALAW_SIGN_BIT) | (segment << 4u) | mantissa;

  return (uint8_t)(code ^ ALAW_TOGGLE_MASK);
}

/*
 * Encodes and decodes each sample with u-law and sums the squared errors.
 * Returns the sum of squared differences.
 */
uint64_t measure_mulaw_squared_error_sum(const int32_t *samples,
                                         size_t sample_count) {
  uint64_t squared_error_sum = 0u;

  for (size_t i = 0; i < sample_count; ++i) {
    uint8_t code = encode_mulaw_with_binary_search(samples[i]);
    int32_t reconstructed_sample = decode_mulaw_with_shift_bias(code);
    int64_t difference = (int64_t)samples[i] - (int64_t)reconstructed_sample;
    uint64_t absolute_difference =
        difference < 0 ? (uint64_t)(0 - difference) : (uint64_t)difference;

    squared_error_sum += absolute_difference * absolute_difference;
  }

  return squared_error_sum;
}

/*
 * Runs every companding routine on generated samples.
 * Returns an exit code derived from the encoded values and the error sum.
 */
int main(int argc, char **argv) {
  int32_t samples[SAMPLE_COUNT];
  int32_t decode_lut[MULAW_CODE_COUNT];
  int32_t seed =
      (int32_t)((uint32_t)argc + (uint32_t)(unsigned char)argv[0][0]);

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    int32_t base_sample = (int32_t)((uint32_t)i * SAMPLE_STEP) - SAMPLE_OFFSET;

    samples[i] = base_sample + seed * SAMPLE_SEED_SCALE;
  }

  build_mulaw_decode_lut(decode_lut);

  uint32_t sum = 0u;

  for (size_t i = 0; i < SAMPLE_COUNT; ++i) {
    uint8_t branch_encoded = encode_mulaw_with_branch_chain(samples[i]);
    uint8_t loop_encoded = encode_mulaw_with_shift_loop(samples[i]);
    uint8_t binary_search_encoded = encode_mulaw_with_binary_search(samples[i]);
    uint8_t alaw_encoded = encode_alaw_sample(samples[i]);
    int32_t branch_decoded = decode_mulaw_with_shift_bias(branch_encoded);
    uint32_t branchless_decoded =
        decode_mulaw_with_branchless_sign(loop_encoded);
    int32_t lut_decoded = decode_lut[binary_search_encoded];

    sum ^=
        (uint32_t)(branch_encoded ^ loop_encoded ^ binary_search_encoded ^
                   alaw_encoded) ^
        ((uint32_t)branch_decoded + branchless_decoded + (uint32_t)lut_decoded);
  }

  uint64_t squared_error_sum =
      measure_mulaw_squared_error_sum(samples, SAMPLE_COUNT);

  sum ^= (uint32_t)(squared_error_sum ^ (squared_error_sum >> 32u)) ^
         (uint32_t)(argv[0][0] == 0);

  return (int)(sum & 0x7fu);
}
