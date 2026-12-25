// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define PEARSON_TABLE_SIZE 256
#define DATA_SIZE 64u
#define LCG_MULTIPLIER 1664525u
#define LCG_INCREMENT 1013904223u

/*
 * Fills the table with a permutation of 0 to 255, shuffled with a linear
 * congruential generator. Writes the table in place and returns nothing.
 */
void pearson_init_table(uint8_t table[PEARSON_TABLE_SIZE], uint32_t seed) {
  for (size_t i = 0; i < PEARSON_TABLE_SIZE; ++i) {
    table[i] = (uint8_t)i;
  }

  uint32_t state = seed | 1u;

  for (size_t i = PEARSON_TABLE_SIZE - 1u; i > 0u; --i) {
    state = state * LCG_MULTIPLIER + LCG_INCREMENT;

    size_t swap_index = (size_t)(state >> 16u) % (i + 1u);
    uint8_t swapped_value = table[i];

    table[i] = table[swap_index];
    table[swap_index] = swapped_value;
  }
}

/*
 * Computes an 8-bit Pearson hash by indexing the table with each byte.
 * Returns the 8-bit hash.
 */
uint8_t pearson_hash8_index(const uint8_t *data, size_t size,
                            const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint8_t hash = 0u;

  for (size_t i = 0; i < size; ++i) {
    hash = table[hash ^ data[i]];
  }

  return hash;
}

/*
 * Computes an 8-bit Pearson hash by walking the input with a pointer.
 * Returns the 8-bit hash.
 */
uint8_t pearson_hash8_pointer_walk(const uint8_t *data, size_t size,
                                   const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint8_t hash = 0u;
  const uint8_t *end_pointer = data + size;

  for (const uint8_t *byte_pointer = data; byte_pointer != end_pointer;
       ++byte_pointer) {
    hash = table[hash ^ *byte_pointer];
  }

  return hash;
}

/*
 * Computes an 8-bit Pearson hash, processing four bytes per loop iteration.
 * Returns the 8-bit hash.
 */
uint8_t
pearson_hash8_unrolled_by_four(const uint8_t *data, size_t size,
                               const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint8_t hash = 0u;
  size_t i = 0;

  for (; i + 4u <= size; i += 4u) {
    hash = table[hash ^ data[i]];
    hash = table[hash ^ data[i + 1u]];
    hash = table[hash ^ data[i + 2u]];
    hash = table[hash ^ data[i + 3u]];
  }

  for (; i < size; ++i) {
    hash = table[hash ^ data[i]];
  }

  return hash;
}

/*
 * Computes two 8-bit Pearson hashes in parallel and packs them into one 16-bit
 * value. Returns 0 for empty input, otherwise the packed hash.
 */
uint16_t pearson_hash16_dual(const uint8_t *data, size_t size,
                             const uint8_t table[PEARSON_TABLE_SIZE]) {
  if (size == 0u) {
    return 0u;
  }

  uint8_t first_hash = table[data[0]];
  uint8_t second_hash = table[(data[0] + 1u) & 0xffu];

  for (size_t i = 1u; i < size; ++i) {
    first_hash = table[first_hash ^ data[i]];
    second_hash = table[second_hash ^ data[i]];
  }

  return (uint16_t)(((uint16_t)first_hash << 8u) | (uint16_t)second_hash);
}

/*
 * Computes a 32-bit hash from four 8-bit Pearson lanes with different starting
 * bytes. Returns 0 for empty input, otherwise the packed 32-bit hash.
 */
uint32_t pearson_hash32_lanes(const uint8_t *data, size_t size,
                              const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint32_t output = 0u;

  if (size == 0u) {
    return 0u;
  }

  for (uint32_t lane = 0u; lane < 4u; ++lane) {
    uint8_t hash = table[(data[0] + lane) & 0xffu];

    for (size_t i = 1u; i < size; ++i) {
      hash = table[hash ^ data[i]];
    }

    output = (output << 8u) | (uint32_t)hash;
  }

  return output;
}

/*
 * Computes a 64-bit hash from eight 8-bit Pearson lanes with different starting
 * bytes. Returns 0 for empty input, otherwise the packed 64-bit hash.
 */
uint64_t pearson_hash64_lanes(const uint8_t *data, size_t size,
                              const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint64_t output = 0u;

  if (size == 0u) {
    return 0u;
  }

  for (uint32_t lane = 0u; lane < 8u; ++lane) {
    uint8_t hash = table[(data[0] + lane) & 0xffu];

    for (size_t i = 1u; i < size; ++i) {
      hash = table[hash ^ data[i]];
    }

    output = (output << 8u) | (uint64_t)hash;
  }

  return output;
}

/*
 * Continues an 8-bit Pearson hash from a previous hash over the given bytes.
 * Returns the updated 8-bit hash.
 */
uint8_t pearson_hash8_chained(uint8_t previous_hash, const uint8_t *data,
                              size_t size,
                              const uint8_t table[PEARSON_TABLE_SIZE]) {
  for (size_t i = 0; i < size; ++i) {
    previous_hash = table[previous_hash ^ data[i]];
  }

  return previous_hash;
}

/*
 * Computes an 8-bit Pearson hash with ASCII letters folded to lowercase.
 * Returns the 8-bit hash.
 */
uint8_t pearson_hash8_casefold(const uint8_t *data, size_t size,
                               const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint8_t hash = 0u;

  for (size_t i = 0; i < size; ++i) {
    uint8_t character = data[i];
    uint8_t is_upper = (uint8_t)(character >= 'A' && character <= 'Z');

    character = (uint8_t)(character | (is_upper << 5u));
    hash = table[hash ^ character];
  }

  return hash;
}

/*
 * Computes an 8-bit Pearson hash over the bytes in reverse order.
 * Returns the 8-bit hash.
 */
uint8_t pearson_hash8_reverse(const uint8_t *data, size_t size,
                              const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint8_t hash = 0u;

  while (size > 0u) {
    hash = table[hash ^ data[--size]];
  }

  return hash;
}

/*
 * Checks that every byte value 0 to 255 appears exactly once in the table.
 * Returns 1 if the table is a permutation, otherwise 0.
 */
uint32_t pearson_table_is_bijective(const uint8_t table[PEARSON_TABLE_SIZE]) {
  uint64_t seen_bits[4] = {0u, 0u, 0u, 0u};

  for (size_t i = 0; i < PEARSON_TABLE_SIZE; ++i) {
    uint32_t table_value = table[i];
    uint64_t value_bit = 1ull << (table_value & 0x3fu);

    if ((seen_bits[table_value >> 6u] & value_bit) != 0u) {
      return 0u;
    }

    seen_bits[table_value >> 6u] |= value_bit;
  }

  return 1u;
}

int main(int argc, char **argv) {
  uint8_t table[PEARSON_TABLE_SIZE];
  uint8_t data[DATA_SIZE];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];

  pearson_init_table(table, seed);

  for (size_t i = 0; i < DATA_SIZE; ++i) {
    data[i] = (uint8_t)((seed + (uint32_t)i * 7u) & 0x7fu);
  }

  uint8_t index_hash = pearson_hash8_index(data, DATA_SIZE, table);
  uint8_t pointer_walk_hash =
      pearson_hash8_pointer_walk(data, DATA_SIZE, table);
  uint8_t unrolled_hash =
      pearson_hash8_unrolled_by_four(data, DATA_SIZE, table);
  uint16_t dual_hash = pearson_hash16_dual(data, DATA_SIZE, table);
  uint32_t lanes32_hash = pearson_hash32_lanes(data, DATA_SIZE, table);
  uint64_t lanes64_hash = pearson_hash64_lanes(data, DATA_SIZE, table);
  uint8_t chained_hash = pearson_hash8_chained(index_hash, data, 16u, table);
  uint8_t casefold_hash = pearson_hash8_casefold(data, DATA_SIZE, table);
  uint8_t reverse_hash = pearson_hash8_reverse(data, DATA_SIZE, table);
  uint32_t is_bijective = pearson_table_is_bijective(table);
  uint32_t combined_result =
      (uint32_t)(index_hash ^ pointer_walk_hash ^ unrolled_hash ^ chained_hash ^
                 casefold_hash ^ reverse_hash) ^
      (uint32_t)dual_hash ^ lanes32_hash ^
      (uint32_t)(lanes64_hash ^ (lanes64_hash >> 32u)) ^ is_bijective ^
      (uint32_t)(argv[0][0] == 0);

  return (int)(combined_result & 0x7fu);
}
