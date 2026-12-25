// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define TABLE_SIZE 128u
#define HASH_SLOT(key) ((uint32_t)(((key) * 0x9E3779B1u) >> 25))
#define ENTRY_COUNT 64u

typedef struct {
  uint32_t key;
  uint32_t value;
  uint8_t is_used;
} Slot;

/*
 * Gets the value for a key by scanning every key in order.
 * Returns the matching value, or fallback if the key is not present.
 */
uint32_t get_value_with_linear_scan(const uint32_t *keys,
                                    const uint32_t *values, size_t count,
                                    uint32_t key, uint32_t fallback) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == key) {
      return values[i];
    }
  }

  return fallback;
}

/*
 * Gets the value for a key by binary search over sorted keys.
 * Returns the matching value, or fallback if the key is not present.
 */
uint32_t get_value_with_binary_search(const uint32_t *keys,
                                      const uint32_t *values, size_t count,
                                      uint32_t key, uint32_t fallback) {
  size_t low_index = 0;
  size_t high_index = count;
  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2;
    if (keys[middle_index] < key) {
      low_index = middle_index + 1;
    } else {
      high_index = middle_index;
    }
  }

  if (low_index < count && keys[low_index] == key) {
    return values[low_index];
  }

  return fallback;
}

/*
 * Gets the value for a key by using the key as an index into the table.
 * Returns the table entry, or fallback if the key is outside the table.
 */
uint32_t get_value_with_direct_index(const uint32_t *table, size_t count,
                                     uint32_t key, uint32_t fallback) {
  return key < count ? table[key] : fallback;
}

/*
 * Stores a key and value using open addressing.
 * The caller keeps the table below full so the probe loop always finds a free
 * slot.
 */
void put_value_with_open_addressing(Slot *slots, uint32_t key, uint32_t value) {
  uint32_t slot_index = HASH_SLOT(key);
  while (slots[slot_index].is_used && slots[slot_index].key != key) {
    slot_index = (slot_index + 1u) & (TABLE_SIZE - 1u);
  }

  slots[slot_index].key = key;
  slots[slot_index].value = value;
  slots[slot_index].is_used = 1;
}

/*
 * Gets the value for a key from an open addressing table.
 * Returns the stored value, or fallback if the key is not present.
 */
uint32_t get_value_with_open_addressing(const Slot *slots, uint32_t key,
                                        uint32_t fallback) {
  uint32_t slot_index = HASH_SLOT(key);
  while (slots[slot_index].is_used) {
    if (slots[slot_index].key == key) {
      return slots[slot_index].value;
    }

    slot_index = (slot_index + 1u) & (TABLE_SIZE - 1u);
  }

  return fallback;
}

/*
 * Runs every lookup layout on generated keys and queries.
 * Returns an exit code derived from the accumulated checksum.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t keys[ENTRY_COUNT];
  uint32_t values[ENTRY_COUNT];
  uint32_t direct_table[ENTRY_COUNT];
  Slot slots[TABLE_SIZE];

  for (size_t i = 0; i < TABLE_SIZE; ++i) {
    slots[i].key = 0;
    slots[i].value = 0;
    slots[i].is_used = 0;
  }

  for (size_t i = 0; i < ENTRY_COUNT; ++i) {
    keys[i] = (uint32_t)i * 7u + (seed & 0x3u);
    values[i] = (keys[i] * 31u) ^ seed;
    direct_table[i] = (uint32_t)i * seed;
    put_value_with_open_addressing(slots, keys[i], values[i]);
  }

  uint32_t checksum = 0;
  for (size_t query_index = 0; query_index < ENTRY_COUNT; ++query_index) {
    uint32_t probe = (uint32_t)query_index * 3u + seed;
    checksum +=
        get_value_with_linear_scan(keys, values, ENTRY_COUNT, probe, 1u);
    checksum +=
        get_value_with_binary_search(keys, values, ENTRY_COUNT, probe, 2u);
    checksum += get_value_with_direct_index(direct_table, ENTRY_COUNT,
                                            probe & 0x7fu, 3u);
    checksum += get_value_with_open_addressing(slots, probe, 4u);
  }

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
