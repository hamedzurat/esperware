#include <stddef.h>
#include <stdint.h>

// A compact multimap stores repeated values under sorted integer keys.
typedef struct {
  uint32_t key;
  uint32_t value;
} multimap_entry;

typedef struct {
  multimap_entry entries[16];
  size_t len;
} multimap;

int multimap_insert(multimap *map, uint32_t key, uint32_t value) {
  if (map->len == sizeof map->entries / sizeof map->entries[0])
    return 0;
  size_t at = map->len;
  while (at > 0u && map->entries[at - 1u].key > key) {
    map->entries[at] = map->entries[at - 1u];
    --at;
  }
  map->entries[at] = (multimap_entry){key, value};
  ++map->len;
  return 1;
}

size_t multimap_count(const multimap *map, uint32_t key) {
  size_t count = 0u;
  for (size_t i = 0u; i < map->len; ++i)
    count += map->entries[i].key == key;
  return count;
}

uint32_t multimap_checksum(const multimap *map) {
  uint32_t sum = 0u;
  for (size_t i = 0u; i < map->len; ++i)
    sum += map->entries[i].key * 31u + map->entries[i].value;
  return sum;
}

int main(int argc, char **argv) {
  multimap map = {0};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (uint32_t i = 0u; i < 12u; ++i)
    multimap_insert(&map, (i * 5u + seed) % 4u, i + seed);
  uint32_t result =
      multimap_checksum(&map) + (uint32_t)multimap_count(&map, seed % 4u);
  return (int)(result & 0x7fu);
}
