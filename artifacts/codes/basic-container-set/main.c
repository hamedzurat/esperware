// @esw loop array char
#include <stddef.h>
#include <stdint.h>

enum { KEY_COUNT = 32, TABLE_SIZE = 128, PROBE_COUNT = 64 };

#define EMPTY_SLOT 0xffffffffu
#define HASH_MULTIPLIER 2654435761u
#define HASH_SHIFT 25u

/*
 * Counts the probe keys that are set in a bit array.
 * Returns the number of hits.
 */
uint32_t bitset_hit_count(const uint64_t *bit_words, const uint32_t *probe_keys,
                          size_t probe_count) {
  uint32_t hit_count = 0;

  for (size_t i = 0; i < probe_count; ++i) {
    uint32_t key = probe_keys[i];

    hit_count += (uint32_t)((bit_words[key >> 6] >> (key & 0x3fu)) & 1u);
  }

  return hit_count;
}

/*
 * Counts the probe keys found in a sorted key array using binary search.
 * Returns the number of hits.
 */
uint32_t sorted_hit_count(const uint32_t *sorted_keys, size_t key_count,
                          const uint32_t *probe_keys, size_t probe_count) {
  uint32_t hit_count = 0;

  for (size_t i = 0; i < probe_count; ++i) {
    size_t low_index = 0;
    size_t high_index = key_count;

    while (low_index < high_index) {
      size_t middle_index = low_index + (high_index - low_index) / 2;

      if (sorted_keys[middle_index] < probe_keys[i]) {
        low_index = middle_index + 1;
      } else {
        high_index = middle_index;
      }
    }

    hit_count += (uint32_t)(low_index < key_count &&
                            sorted_keys[low_index] == probe_keys[i]);
  }

  return hit_count;
}

/*
 * Counts the probe keys found in an unsorted key array by scanning it linearly.
 * Returns the number of hits.
 */
uint32_t linear_hit_count(const uint32_t *keys, size_t key_count,
                          const uint32_t *probe_keys, size_t probe_count) {
  uint32_t hit_count = 0;

  for (size_t i = 0; i < probe_count; ++i) {
    for (size_t j = 0; j < key_count; ++j) {
      if (keys[j] == probe_keys[i]) {
        ++hit_count;
        break;
      }
    }
  }

  return hit_count;
}

/*
 * Inserts a key into an open-addressing hash table with linear probing.
 * The table always keeps at least one empty slot, so probing terminates.
 */
void hash_insert(uint32_t *hash_table, uint32_t key) {
  uint32_t slot_index = (key * HASH_MULTIPLIER) >> HASH_SHIFT;

  while (hash_table[slot_index] != EMPTY_SLOT &&
         hash_table[slot_index] != key) {
    slot_index = (slot_index + 1u) & (TABLE_SIZE - 1u);
  }

  hash_table[slot_index] = key;
}

/*
 * Counts the probe keys found in an open-addressing hash table.
 * Returns the number of hits.
 */
uint32_t hash_hit_count(const uint32_t *hash_table, const uint32_t *probe_keys,
                        size_t probe_count) {
  uint32_t hit_count = 0;

  for (size_t i = 0; i < probe_count; ++i) {
    uint32_t slot_index = (probe_keys[i] * HASH_MULTIPLIER) >> HASH_SHIFT;

    while (hash_table[slot_index] != EMPTY_SLOT) {
      if (hash_table[slot_index] == probe_keys[i]) {
        ++hit_count;
        break;
      }

      slot_index = (slot_index + 1u) & (TABLE_SIZE - 1u);
    }
  }

  return hit_count;
}

/*
 * Builds the key sets, probes them with all four lookups, and returns an exit
 * code.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t key_offset = (uint32_t)argc & 0x3u;

  uint32_t keys[KEY_COUNT];
  uint64_t bit_words[4] = {0u, 0u, 0u, 0u};
  uint32_t hash_table[TABLE_SIZE];
  uint32_t probe_keys[PROBE_COUNT];

  for (size_t i = 0; i < TABLE_SIZE; ++i) {
    hash_table[i] = EMPTY_SLOT;
  }

  for (size_t i = 0; i < KEY_COUNT; ++i) {
    keys[i] = (uint32_t)i * 7u + 3u + key_offset;
    bit_words[keys[i] >> 6] |= (uint64_t)1 << (keys[i] & 0x3fu);
    hash_insert(hash_table, keys[i]);
  }

  for (size_t i = 0; i < PROBE_COUNT; ++i) {
    probe_keys[i] = ((uint32_t)i * 5u + seed) & 0xffu;
  }

  uint32_t weighted_hit_total =
      bitset_hit_count(bit_words, probe_keys, PROBE_COUNT) +
      sorted_hit_count(keys, KEY_COUNT, probe_keys, PROBE_COUNT) * 3u +
      linear_hit_count(keys, KEY_COUNT, probe_keys, PROBE_COUNT) * 5u +
      hash_hit_count(hash_table, probe_keys, PROBE_COUNT) * 7u;

  return (int)(weighted_hit_total & 0x7fu) + (argv[0][0] == 0);
}
