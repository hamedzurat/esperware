// @esw loop array
/* x86 intrinsics: AES, SHA, carry-less multiply, CRC32, half floats and GFNI.
 */
#include <immintrin.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

__m128i aes_rounds(__m128i block, const uint8_t key[16], int rounds) {
  __m128i round_key = _mm_loadu_si128((const __m128i *)key);
  block = _mm_xor_si128(block, round_key);
  for (int i = 1; i < rounds; i++) {
    block = _mm_aesenc_si128(block, round_key);
  }
  return _mm_aesenclast_si128(block, round_key);
}

__m128i sha_schedule(__m128i a, __m128i b) {
  return _mm_sha256msg2_epu32(_mm_sha256msg1_epu32(a, b), b);
}

uint64_t carryless(uint64_t a, uint64_t b) {
  __m128i product = _mm_clmulepi64_si128(_mm_cvtsi64_si128((long long)a),
                                         _mm_cvtsi64_si128((long long)b), 0);
  return (uint64_t)_mm_cvtsi128_si64(product);
}

uint32_t crc32c(const uint8_t *data, size_t length) {
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < length; i++) {
    crc = _mm_crc32_u8(crc, data[i]);
  }
  return ~crc;
}

float half_round_trip(float value) {
  __m128i half = _mm_cvtps_ph(_mm_set1_ps(value), _MM_FROUND_TO_NEAREST_INT);
  return _mm_cvtss_f32(_mm_cvtph_ps(half));
}

__m128i gf_multiply(__m128i a, __m128i b) { return _mm_gf2p8mul_epi8(a, b); }

int main(int argc, char **argv) {
  uint8_t key[16], out[16];
  const char *text = argv[0];
  for (int i = 0; i < 16; i++) {
    key[i] = (uint8_t)(i * argc + 7);
  }
  __m128i block = _mm_set1_epi8((char)argc);
  block = gf_multiply(sha_schedule(aes_rounds(block, key, 10), block), block);
  _mm_storeu_si128((__m128i *)out, block);
  printf("%u %llu %u %.3f\n", out[0],
         (unsigned long long)carryless((uint64_t)argc, 0x87),
         crc32c((const uint8_t *)text, strlen(text)),
         (double)half_round_trip((float)argc / 3));
  return 0;
}
