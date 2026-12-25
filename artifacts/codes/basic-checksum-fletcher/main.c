// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define FLETCHER16_MODULUS 255u
#define FLETCHER16_CHUNK_SIZE 20u
#define FLETCHER32_MODULUS 65535u
#define FLETCHER32_CHUNK_SIZE 359u
#define FLETCHER64_MODULUS 0xffffffffull
#define PAYLOAD_SIZE 64
#define FRAME_SIZE 66
#define SIXTEEN_BIT_WORD_COUNT 32
#define THIRTY_TWO_BIT_WORD_COUNT 16

/*
 * Computes Fletcher-16 by taking the modulus after every byte.
 * Returns the second sum in the high byte and the first sum in the low byte.
 */
uint16_t fletcher16_naive(const uint8_t *data, size_t data_size) {
  uint32_t first_sum = 0u;
  uint32_t second_sum = 0u;

  for (size_t i = 0; i < data_size; ++i) {
    first_sum = (first_sum + data[i]) % FLETCHER16_MODULUS;
    second_sum = (second_sum + first_sum) % FLETCHER16_MODULUS;
  }

  return (uint16_t)((second_sum << 8u) | first_sum);
}

/*
 * Computes Fletcher-16 by walking a byte pointer and taking the modulus after
 * every byte. Returns the second sum in the high byte and the first sum in the
 * low byte.
 */
uint16_t fletcher16_pointer_walk(const uint8_t *data, size_t data_size) {
  uint32_t first_sum = 0u;
  uint32_t second_sum = 0u;
  const uint8_t *end_pointer = data + data_size;

  for (const uint8_t *byte_pointer = data; byte_pointer != end_pointer;
       ++byte_pointer) {
    first_sum = (first_sum + *byte_pointer) % FLETCHER16_MODULUS;
    second_sum = (second_sum + first_sum) % FLETCHER16_MODULUS;
  }

  return (uint16_t)((second_sum << 8u) | first_sum);
}

/*
 * Computes Fletcher-16 by taking the modulus once per chunk of bytes.
 * Returns the second sum in the high byte and the first sum in the low byte.
 */
uint16_t fletcher16_deferred_modulus(const uint8_t *data, size_t data_size) {
  uint32_t first_sum = 0u;
  uint32_t second_sum = 0u;

  while (data_size > 0u) {
    size_t chunk_size =
        data_size > FLETCHER16_CHUNK_SIZE ? FLETCHER16_CHUNK_SIZE : data_size;

    data_size -= chunk_size;

    for (size_t i = 0; i < chunk_size; ++i) {
      first_sum += data[i];
      second_sum += first_sum;
    }

    data += chunk_size;
    first_sum %= FLETCHER16_MODULUS;
    second_sum %= FLETCHER16_MODULUS;
  }

  return (uint16_t)((second_sum << 8u) | first_sum);
}

/*
 * Computes Fletcher-16 with end-around carry folding instead of modulus.
 * Returns the second sum in the high byte and the first sum in the low byte.
 */
uint16_t fletcher16_end_around_carry(const uint8_t *data, size_t data_size) {
  uint32_t first_sum = 0xffu;
  uint32_t second_sum = 0xffu;

  while (data_size > 0u) {
    size_t chunk_size =
        data_size > FLETCHER16_CHUNK_SIZE ? FLETCHER16_CHUNK_SIZE : data_size;

    data_size -= chunk_size;

    for (size_t i = 0; i < chunk_size; ++i) {
      first_sum += data[i];
      second_sum += first_sum;
    }

    data += chunk_size;
    first_sum = (first_sum & 0xffu) + (first_sum >> 8u);
    second_sum = (second_sum & 0xffu) + (second_sum >> 8u);
  }

  first_sum = (first_sum & 0xffu) + (first_sum >> 8u);
  second_sum = (second_sum & 0xffu) + (second_sum >> 8u);

  if (first_sum == FLETCHER16_MODULUS) {
    first_sum = 0u;
  }

  if (second_sum == FLETCHER16_MODULUS) {
    second_sum = 0u;
  }

  return (uint16_t)((second_sum << 8u) | first_sum);
}

/*
 * Computes Fletcher-16 with the byte loop unrolled four bytes at a time.
 * Returns the second sum in the high byte and the first sum in the low byte.
 */
uint16_t fletcher16_unrolled_by_four(const uint8_t *data, size_t data_size) {
  uint32_t first_sum = 0u;
  uint32_t second_sum = 0u;
  size_t i = 0;

  for (; i + 4u <= data_size; i += 4u) {
    uint32_t first_byte = data[i];
    uint32_t second_byte = data[i + 1u];
    uint32_t third_byte = data[i + 2u];
    uint32_t fourth_byte = data[i + 3u];

    uint32_t weighted_sum = 4u * first_sum + 4u * first_byte +
                            3u * second_byte + 2u * third_byte + fourth_byte;

    second_sum = (second_sum + weighted_sum) % FLETCHER16_MODULUS;
    first_sum =
        (first_sum + first_byte + second_byte + third_byte + fourth_byte) %
        FLETCHER16_MODULUS;
  }

  for (; i < data_size; ++i) {
    first_sum = (first_sum + data[i]) % FLETCHER16_MODULUS;
    second_sum = (second_sum + first_sum) % FLETCHER16_MODULUS;
  }

  return (uint16_t)((second_sum << 8u) | first_sum);
}

/*
 * Computes the two Fletcher-16 check bytes for a 16-bit sum.
 * Returns the second check byte in the high byte and the first check byte in
 * the low byte.
 */
uint16_t fletcher16_check_bytes(uint16_t sum) {
  uint32_t first_sum = sum & 0xffu;
  uint32_t second_sum = (sum >> 8u) & 0xffu;
  uint32_t first_check_byte =
      FLETCHER16_MODULUS - ((first_sum + second_sum) % FLETCHER16_MODULUS);
  uint32_t second_check_byte =
      FLETCHER16_MODULUS -
      ((first_sum + first_check_byte) % FLETCHER16_MODULUS);

  return (uint16_t)(((second_check_byte % FLETCHER16_MODULUS) << 8u) |
                    (first_check_byte % FLETCHER16_MODULUS));
}

/*
 * Checks a frame whose last two bytes are its Fletcher-16 check bytes.
 * Returns 1 if the frame verifies, otherwise 0.
 */
uint32_t fletcher16_verify(const uint8_t *frame, size_t frame_size) {
  return (uint32_t)(fletcher16_naive(frame, frame_size) == 0u);
}

/*
 * Combines the Fletcher-16 checksums of two consecutive blocks into the
 * checksum of their concatenation. Returns the combined checksum, with the
 * second sum in the high byte and the first sum in the low byte.
 */
uint16_t fletcher16_combine_checksums(uint16_t first_checksum,
                                      uint16_t second_checksum,
                                      size_t second_size) {
  uint32_t first_block_sum_one = first_checksum & 0xffu;
  uint32_t first_block_sum_two = (first_checksum >> 8u) & 0xffu;
  uint32_t second_block_sum_one = second_checksum & 0xffu;
  uint32_t second_block_sum_two = (second_checksum >> 8u) & 0xffu;
  uint32_t second_block_size_modulo =
      (uint32_t)(second_size % FLETCHER16_MODULUS);
  uint32_t combined_sum_one =
      (first_block_sum_one + second_block_sum_one) % FLETCHER16_MODULUS;
  uint32_t carried_sum_one =
      (second_block_size_modulo * first_block_sum_one) % FLETCHER16_MODULUS;
  uint32_t combined_sum_two =
      (first_block_sum_two + second_block_sum_two + carried_sum_one) %
      FLETCHER16_MODULUS;

  return (uint16_t)((combined_sum_two << 8u) | combined_sum_one);
}

/*
 * Computes Fletcher-32 over 16-bit words by taking the modulus after every
 * word. Returns the second sum in the high half and the first sum in the low
 * half.
 */
uint32_t fletcher32_naive(const uint16_t *words, size_t word_count) {
  uint32_t first_sum = 0u;
  uint32_t second_sum = 0u;

  for (size_t i = 0; i < word_count; ++i) {
    first_sum = (first_sum + words[i]) % FLETCHER32_MODULUS;
    second_sum = (second_sum + first_sum) % FLETCHER32_MODULUS;
  }

  return (second_sum << 16u) | first_sum;
}

/*
 * Computes Fletcher-32 over 16-bit words with end-around carry folding instead
 * of modulus. Returns the second sum in the high half and the first sum in the
 * low half.
 */
uint32_t fletcher32_end_around_carry(const uint16_t *words, size_t word_count) {
  uint32_t first_sum = 0xffffu;
  uint32_t second_sum = 0xffffu;

  while (word_count > 0u) {
    size_t chunk_size =
        word_count > FLETCHER32_CHUNK_SIZE ? FLETCHER32_CHUNK_SIZE : word_count;

    word_count -= chunk_size;

    for (size_t i = 0; i < chunk_size; ++i) {
      first_sum += words[i];
      second_sum += first_sum;
    }

    words += chunk_size;
    first_sum = (first_sum & 0xffffu) + (first_sum >> 16u);
    second_sum = (second_sum & 0xffffu) + (second_sum >> 16u);
  }

  first_sum = (first_sum & 0xffffu) + (first_sum >> 16u);
  second_sum = (second_sum & 0xffffu) + (second_sum >> 16u);

  if (first_sum == FLETCHER32_MODULUS) {
    first_sum = 0u;
  }

  if (second_sum == FLETCHER32_MODULUS) {
    second_sum = 0u;
  }

  return (second_sum << 16u) | first_sum;
}

/*
 * Computes Fletcher-32 over 16-bit words by taking the modulus once per chunk
 * of words. Returns the second sum in the high half and the first sum in the
 * low half.
 */
uint32_t fletcher32_deferred_modulus(const uint16_t *words, size_t word_count) {
  uint32_t first_sum = 0u;
  uint32_t second_sum = 0u;

  while (word_count > 0u) {
    size_t chunk_size =
        word_count > FLETCHER32_CHUNK_SIZE ? FLETCHER32_CHUNK_SIZE : word_count;

    word_count -= chunk_size;

    for (size_t i = 0; i < chunk_size; ++i) {
      first_sum += words[i];
      second_sum += first_sum;
    }

    words += chunk_size;
    first_sum %= FLETCHER32_MODULUS;
    second_sum %= FLETCHER32_MODULUS;
  }

  return (second_sum << 16u) | first_sum;
}

/*
 * Computes Fletcher-64 over 32-bit words by taking the modulus after every
 * word. Returns the second sum in the high half and the first sum in the low
 * half.
 */
uint64_t fletcher64_naive(const uint32_t *words, size_t word_count) {
  uint64_t first_sum = 0u;
  uint64_t second_sum = 0u;

  for (size_t i = 0; i < word_count; ++i) {
    first_sum = (first_sum + words[i]) % FLETCHER64_MODULUS;
    second_sum = (second_sum + first_sum) % FLETCHER64_MODULUS;
  }

  return (second_sum << 32u) | first_sum;
}

/*
 * Runs every Fletcher variant on generated data and checks a frame with its
 * check bytes. Returns an exit code derived from all the checksums.
 */
int main(int argc, char **argv) {
  uint8_t frame[FRAME_SIZE];
  uint16_t sixteen_bit_words[SIXTEEN_BIT_WORD_COUNT];
  uint32_t thirty_two_bit_words[THIRTY_TWO_BIT_WORD_COUNT];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 5u;

  for (size_t i = 0; i < PAYLOAD_SIZE; ++i) {
    frame[i] = (uint8_t)((seed + (uint32_t)i * 31u) & 0xffu);
  }

  for (size_t i = 0; i < SIXTEEN_BIT_WORD_COUNT; ++i) {
    sixteen_bit_words[i] =
        (uint16_t)((seed * 13u + (uint32_t)i * 257u) & 0xffffu);
  }

  for (size_t i = 0; i < THIRTY_TWO_BIT_WORD_COUNT; ++i) {
    thirty_two_bit_words[i] = seed * 97u + (uint32_t)i * 65537u;
  }

  uint16_t naive_checksum = fletcher16_naive(frame, PAYLOAD_SIZE);
  uint16_t pointer_walk_checksum = fletcher16_pointer_walk(frame, PAYLOAD_SIZE);
  uint16_t deferred_checksum = fletcher16_deferred_modulus(frame, PAYLOAD_SIZE);
  uint16_t end_around_checksum =
      fletcher16_end_around_carry(frame, PAYLOAD_SIZE);
  uint16_t unrolled_checksum = fletcher16_unrolled_by_four(frame, PAYLOAD_SIZE);
  uint16_t check_bytes = fletcher16_check_bytes(naive_checksum);

  frame[PAYLOAD_SIZE] = (uint8_t)(check_bytes & 0xffu);
  frame[PAYLOAD_SIZE + 1] = (uint8_t)((check_bytes >> 8u) & 0xffu);

  uint32_t is_verified = fletcher16_verify(frame, FRAME_SIZE);
  uint32_t naive_checksum32 =
      fletcher32_naive(sixteen_bit_words, SIXTEEN_BIT_WORD_COUNT);
  uint32_t end_around_checksum32 =
      fletcher32_end_around_carry(sixteen_bit_words, SIXTEEN_BIT_WORD_COUNT);
  uint32_t deferred_checksum32 =
      fletcher32_deferred_modulus(sixteen_bit_words, SIXTEEN_BIT_WORD_COUNT);
  uint64_t checksum64 =
      fletcher64_naive(thirty_two_bit_words, THIRTY_TWO_BIT_WORD_COUNT);
  uint16_t fletcher16_xor = naive_checksum ^ pointer_walk_checksum ^
                            deferred_checksum ^ end_around_checksum ^
                            unrolled_checksum;
  uint32_t fletcher16_mix = (uint32_t)fletcher16_xor;
  uint32_t fletcher32_mix =
      naive_checksum32 ^ end_around_checksum32 ^ deferred_checksum32;
  uint32_t checksum64_mix = (uint32_t)(checksum64 ^ (checksum64 >> 32u));
  uint32_t combined_result =
      fletcher16_mix ^ is_verified ^ fletcher32_mix ^ checksum64_mix;

  uint16_t first_fragment_checksum = fletcher16_naive(frame, 32u);
  uint16_t second_fragment_checksum = fletcher16_naive(frame + 32, 32u);
  uint16_t combined_fragment_checksum = fletcher16_combine_checksums(
      first_fragment_checksum, second_fragment_checksum, 32u);

  return (int)((combined_result ^ combined_fragment_checksum ^
                (uint32_t)(argv[0][0] == 0)) &
               0x7fu);
}
