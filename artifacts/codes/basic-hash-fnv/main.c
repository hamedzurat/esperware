// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define INPUT_BYTE_COUNT 64u
#define WORD_COUNT 16u
#define FNV32_OFFSET_BASIS 2166136261u
#define FNV32_PRIME 16777619u
#define FNV64_OFFSET_BASIS 14695981039346656037ull
#define FNV64_PRIME 1099511628211ull

/*
 * Hashes the bytes with FNV-1 (multiply before xor), 32-bit.
 * Returns the 32-bit hash.
 */
uint32_t fnv1_hash32(const uint8_t *data, size_t size) {
  uint32_t hash = FNV32_OFFSET_BASIS;

  for (size_t i = 0; i < size; ++i) {
    hash *= FNV32_PRIME;
    hash ^= (uint32_t)data[i];
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1a (xor before multiply), 32-bit.
 * Returns the 32-bit hash.
 */
uint32_t fnv1a_hash32(const uint8_t *data, size_t size) {
  uint32_t hash = FNV32_OFFSET_BASIS;

  for (size_t i = 0; i < size; ++i) {
    hash ^= (uint32_t)data[i];
    hash *= FNV32_PRIME;
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1 (multiply before xor), 64-bit.
 * Returns the 64-bit hash.
 */
uint64_t fnv1_hash64(const uint8_t *data, size_t size) {
  uint64_t hash = FNV64_OFFSET_BASIS;

  for (size_t i = 0; i < size; ++i) {
    hash *= FNV64_PRIME;
    hash ^= (uint64_t)data[i];
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1a (xor before multiply), 64-bit.
 * Returns the 64-bit hash.
 */
uint64_t fnv1a_hash64(const uint8_t *data, size_t size) {
  uint64_t hash = FNV64_OFFSET_BASIS;

  for (size_t i = 0; i < size; ++i) {
    hash ^= (uint64_t)data[i];
    hash *= FNV64_PRIME;
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1a, replacing each multiply by shifts and adds.
 * Returns the 32-bit hash.
 */
uint32_t fnv1a_hash32_shift_add(const uint8_t *data, size_t size) {
  uint32_t hash = FNV32_OFFSET_BASIS;

  for (size_t i = 0; i < size; ++i) {
    hash ^= (uint32_t)data[i];
    hash += (hash << 1u) + (hash << 4u) + (hash << 7u) + (hash << 8u) +
            (hash << 24u);
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1a, walking the input with a pointer.
 * Returns the 32-bit hash.
 */
uint32_t fnv1a_hash32_pointer_walk(const uint8_t *data, size_t size) {
  uint32_t hash = FNV32_OFFSET_BASIS;
  const uint8_t *end_pointer = data + size;

  for (const uint8_t *byte_pointer = data; byte_pointer != end_pointer;
       ++byte_pointer) {
    hash ^= (uint32_t)(*byte_pointer);
    hash *= FNV32_PRIME;
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1a, processing four bytes per loop iteration.
 * Returns the 32-bit hash.
 */
uint32_t fnv1a_hash32_unrolled_by_four(const uint8_t *data, size_t size) {
  uint32_t hash = FNV32_OFFSET_BASIS;
  size_t i = 0;

  for (; i + 4u <= size; i += 4u) {
    hash = (hash ^ (uint32_t)data[i]) * FNV32_PRIME;
    hash = (hash ^ (uint32_t)data[i + 1u]) * FNV32_PRIME;
    hash = (hash ^ (uint32_t)data[i + 2u]) * FNV32_PRIME;
    hash = (hash ^ (uint32_t)data[i + 3u]) * FNV32_PRIME;
  }

  for (; i < size; ++i) {
    hash = (hash ^ (uint32_t)data[i]) * FNV32_PRIME;
  }

  return hash;
}

/*
 * Hashes 32-bit words with FNV-1a, feeding each word one byte at a time from
 * least significant. Returns the 32-bit hash.
 */
uint32_t fnv1a_hash32_words(const uint32_t *words, size_t count) {
  uint32_t hash = FNV32_OFFSET_BASIS;

  for (size_t i = 0; i < count; ++i) {
    uint32_t word = words[i];

    hash = (hash ^ (word & 0xffu)) * FNV32_PRIME;
    hash = (hash ^ ((word >> 8u) & 0xffu)) * FNV32_PRIME;
    hash = (hash ^ ((word >> 16u) & 0xffu)) * FNV32_PRIME;
    hash = (hash ^ (word >> 24u)) * FNV32_PRIME;
  }

  return hash;
}

/*
 * Hashes the bytes with FNV-1a, then mixes the result bits with shifts and
 * adds. Returns the mixed 32-bit hash.
 */
uint32_t fnv1a_hash32_avalanche(const uint8_t *data, size_t size) {
  uint32_t hash = fnv1a_hash32(data, size);

  hash += hash << 13u;
  hash ^= hash >> 7u;
  hash += hash << 3u;
  hash ^= hash >> 17u;
  hash += hash << 5u;

  return hash;
}

/*
 * Folds a hash down to the given number of bits by xor-ing its high part with
 * its low part. Returns the folded value.
 */
uint32_t fnv1a_fold_to_bits(uint32_t hash, uint32_t bit_count) {
  uint32_t mask = (1u << bit_count) - 1u;

  return (hash >> bit_count) ^ (hash & mask);
}

/*
 * Continues an FNV-1a hash from an existing state over the given bytes.
 * Returns the updated 32-bit state.
 */
uint32_t fnv1a_hash32_seeded(uint32_t state, const uint8_t *data, size_t size) {
  for (size_t i = 0; i < size; ++i) {
    state ^= (uint32_t)data[i];
    state *= FNV32_PRIME;
  }

  return state;
}

int main(int argc, char **argv) {
  uint8_t input_bytes[INPUT_BYTE_COUNT];
  uint32_t words[WORD_COUNT];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < INPUT_BYTE_COUNT; ++i) {
    input_bytes[i] = (uint8_t)((seed + (uint32_t)i * 13u) & 0xffu);
  }

  for (size_t i = 0; i < WORD_COUNT; ++i) {
    size_t byte_index = i * 4u;

    words[i] = (uint32_t)input_bytes[byte_index] |
               ((uint32_t)input_bytes[byte_index + 1u] << 8u) |
               ((uint32_t)input_bytes[byte_index + 2u] << 16u) |
               ((uint32_t)input_bytes[byte_index + 3u] << 24u);
  }

  uint32_t fnv1_32_hash = fnv1_hash32(input_bytes, INPUT_BYTE_COUNT);
  uint32_t fnv1a_32_hash = fnv1a_hash32(input_bytes, INPUT_BYTE_COUNT);
  uint64_t fnv1_64_hash = fnv1_hash64(input_bytes, INPUT_BYTE_COUNT);
  uint64_t fnv1a_64_hash = fnv1a_hash64(input_bytes, INPUT_BYTE_COUNT);
  uint32_t fnv1a_32_shift_add_hash =
      fnv1a_hash32_shift_add(input_bytes, INPUT_BYTE_COUNT);
  uint32_t fnv1a_32_pointer_walk_hash =
      fnv1a_hash32_pointer_walk(input_bytes, INPUT_BYTE_COUNT);
  uint32_t fnv1a_32_unrolled_hash =
      fnv1a_hash32_unrolled_by_four(input_bytes, INPUT_BYTE_COUNT);
  uint32_t fnv1a_32_words_hash = fnv1a_hash32_words(words, WORD_COUNT);
  uint32_t fnv1a_32_avalanche_hash =
      fnv1a_hash32_avalanche(input_bytes, INPUT_BYTE_COUNT);
  uint32_t folded_hash = fnv1a_fold_to_bits(fnv1a_32_hash, 12u);
  uint32_t seeded_hash = fnv1a_hash32_seeded(fnv1a_32_hash, input_bytes, 16u);
  uint32_t combined_hash =
      fnv1_32_hash ^ fnv1a_32_hash ^
      (uint32_t)(fnv1_64_hash ^ (fnv1_64_hash >> 32u)) ^
      (uint32_t)(fnv1a_64_hash ^ (fnv1a_64_hash >> 32u)) ^
      fnv1a_32_shift_add_hash ^ fnv1a_32_pointer_walk_hash ^
      fnv1a_32_unrolled_hash ^ fnv1a_32_words_hash ^ fnv1a_32_avalanche_hash ^
      folded_hash ^ seeded_hash ^ (uint32_t)(argv[0][0] == 0);

  return (int)(combined_hash & 0x7fu);
}
