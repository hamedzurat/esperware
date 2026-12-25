// @esw loop array struct
#include <stddef.h>
#include <stdint.h>

#define ENTRY_CAPACITY 16u
#define KEY_RANGE 4u
#define INSERT_COUNT 12u

typedef struct {
  uint32_t key;
  uint32_t value;
} MultimapEntry;

typedef struct {
  MultimapEntry entries[ENTRY_CAPACITY];
  size_t entry_count;
} Multimap;

/*
 * Inserts a key and value, keeping the entries sorted by key.
 * Returns 1 on success, or 0 if the multimap is full.
 */
int insert_into_multimap(Multimap *multimap, uint32_t key, uint32_t value) {
  if (multimap->entry_count ==
      sizeof(multimap->entries) / sizeof(multimap->entries[0])) {
    return 0;
  }

  size_t insert_index = multimap->entry_count;
  while (insert_index > 0u && multimap->entries[insert_index - 1u].key > key) {
    multimap->entries[insert_index] = multimap->entries[insert_index - 1u];
    --insert_index;
  }

  multimap->entries[insert_index] = (MultimapEntry){key, value};
  ++multimap->entry_count;
  return 1;
}

/*
 * Counts the entries that have the given key.
 * Returns the number of matching entries.
 */
size_t count_entries_with_key(const Multimap *multimap, uint32_t key) {
  size_t matching_count = 0u;
  for (size_t i = 0u; i < multimap->entry_count; ++i) {
    matching_count += multimap->entries[i].key == key;
  }

  return matching_count;
}

/*
 * Calculates a checksum over every key and value in the multimap.
 * Returns the checksum.
 */
uint32_t calculate_multimap_checksum(const Multimap *multimap) {
  uint32_t checksum = 0u;
  for (size_t i = 0u; i < multimap->entry_count; ++i) {
    checksum += multimap->entries[i].key * 31u + multimap->entries[i].value;
  }

  return checksum;
}

/*
 * Inserts generated entries, then combines the checksum with a key count.
 * Returns an exit code derived from the combined result.
 */
int main(int argc, char **argv) {
  Multimap multimap = {0};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (uint32_t i = 0u; i < INSERT_COUNT; ++i) {
    insert_into_multimap(&multimap, (i * 5u + seed) % KEY_RANGE, i + seed);
  }

  uint32_t result =
      calculate_multimap_checksum(&multimap) +
      (uint32_t)count_entries_with_key(&multimap, seed % KEY_RANGE);
  return (int)(result & 0x7fu);
}
