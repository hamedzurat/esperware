// @esw loop signed array char enum struct
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SLOT_CAPACITY 64u
#define SLOT_MASK (SLOT_CAPACITY - 1u)
#define HASH_MULTIPLIER UINT32_C(0x9E3779B9)

typedef enum { SLOT_EMPTY, SLOT_FULL, SLOT_DELETED } SlotState;

typedef struct {
  uint32_t keys[SLOT_CAPACITY];
  uint8_t states[SLOT_CAPACITY];
} HashTable;

/*
 * Calculates the slot a key hashes to by taking the top six bits of its
 * product. Returns the slot index.
 */
static uint32_t calculate_home_slot(uint32_t key) {
  return (key * HASH_MULTIPLIER) >> 26;
}

/*
 * Calculates how far a key sits from its home slot, wrapping around the table.
 * Returns the number of slots between the home slot and the given slot.
 */
static uint32_t calculate_probe_distance(uint32_t key, uint32_t slot) {
  return (slot - calculate_home_slot(key)) & SLOT_MASK;
}

/*
 * Inserts a key by probing linearly, or returns the slot of an existing copy.
 * Returns the slot plus one, or 0 if the table has no room.
 */
uint32_t insert_into_hash_table_with_linear_probe(HashTable *table,
                                                  uint32_t key) {
  uint32_t slot = calculate_home_slot(key);
  uint32_t target = SLOT_CAPACITY;
  for (uint32_t probe = 0; probe < SLOT_CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_FULL && table->keys[slot] == key) {
      return slot + 1u;
    }

    if (table->states[slot] != SLOT_FULL && target == SLOT_CAPACITY) {
      target = slot;
    }

    if (table->states[slot] == SLOT_EMPTY) {
      break;
    }

    slot = (slot + 1u) & SLOT_MASK;
  }

  if (target == SLOT_CAPACITY) {
    return 0;
  }

  table->keys[target] = key;
  table->states[target] = SLOT_FULL;
  return target + 1u;
}

/*
 * Finds a key by probing linearly until an empty slot.
 * Returns the slot plus one, or 0 if the key is not present.
 */
uint32_t find_in_hash_table_with_linear_probe(const HashTable *table,
                                              uint32_t key) {
  uint32_t slot = calculate_home_slot(key);
  for (uint32_t probe = 0; probe < SLOT_CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_EMPTY) {
      break;
    }

    if (table->states[slot] == SLOT_FULL && table->keys[slot] == key) {
      return slot + 1u;
    }

    slot = (slot + 1u) & SLOT_MASK;
  }

  return 0;
}

/*
 * Inserts a key by probing with triangular steps.
 * Returns the number of probe steps used, or 0 if no slot was found.
 */
uint32_t insert_into_hash_table_with_quadratic_probe(HashTable *table,
                                                     uint32_t key) {
  uint32_t slot = calculate_home_slot(key);
  // Triangular steps visit every slot when capacity is a power of two.
  for (uint32_t step = 1; step <= SLOT_CAPACITY; ++step) {
    if (table->states[slot] == SLOT_EMPTY) {
      table->keys[slot] = key;
      table->states[slot] = SLOT_FULL;
      return step;
    }

    if (table->keys[slot] == key) {
      return step;
    }

    slot = (slot + step) & SLOT_MASK;
  }

  return 0;
}

/*
 * Inserts a key by probing with a stride derived from the key.
 * Returns the number of probes used, or 0 if no slot was found.
 */
uint32_t insert_into_hash_table_with_double_hash(HashTable *table,
                                                 uint32_t key) {
  uint32_t slot = calculate_home_slot(key);
  // An odd stride is coprime with the power-of-two capacity.
  uint32_t stride = ((key ^ (key >> 16)) & SLOT_MASK) | 1u;
  for (uint32_t probe = 1; probe <= SLOT_CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_EMPTY) {
      table->keys[slot] = key;
      table->states[slot] = SLOT_FULL;
      return probe;
    }

    if (table->keys[slot] == key) {
      return probe;
    }

    slot = (slot + stride) & SLOT_MASK;
  }

  return 0;
}

/*
 * Inserts a key, swapping with residents that are closer to their home slot.
 * Returns true if the key is in the table, or false if the table is full.
 */
bool insert_into_hash_table_with_robin_hood(HashTable *table, uint32_t key) {
  uint32_t slot = calculate_home_slot(key);
  uint32_t distance = 0;
  for (uint32_t probe = 0; probe < SLOT_CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_EMPTY) {
      table->keys[slot] = key;
      table->states[slot] = SLOT_FULL;
      return true;
    }

    if (table->keys[slot] == key) {
      return true;
    }

    uint32_t resident_distance =
        calculate_probe_distance(table->keys[slot], slot);
    if (resident_distance < distance) {
      uint32_t evicted_key = table->keys[slot];
      table->keys[slot] = key;
      key = evicted_key;
      distance = resident_distance;
    }

    slot = (slot + 1u) & SLOT_MASK;
    ++distance;
  }

  return false;
}

/*
 * Finds a key by stopping early once the residents are closer to home than the
 * key would be. Returns the slot plus one, or 0 if the key is not present.
 */
uint32_t find_in_hash_table_with_robin_hood(const HashTable *table,
                                            uint32_t key) {
  uint32_t slot = calculate_home_slot(key);
  for (uint32_t distance = 0; distance < SLOT_CAPACITY; ++distance) {
    if (table->states[slot] == SLOT_EMPTY ||
        calculate_probe_distance(table->keys[slot], slot) < distance) {
      break;
    }

    if (table->keys[slot] == key) {
      return slot + 1u;
    }

    slot = (slot + 1u) & SLOT_MASK;
  }

  return 0;
}

/*
 * Erases a key by marking its slot as deleted, which keeps later probes
 * working. Returns true if the key was erased, or false if it is not present.
 */
bool erase_from_hash_table_with_tombstone(HashTable *table, uint32_t key) {
  uint32_t found = find_in_hash_table_with_linear_probe(table, key);
  if (found == 0) {
    return false;
  }

  table->states[found - 1u] = SLOT_DELETED;
  return true;
}

/*
 * Erases a key by shifting later residents back into the hole.
 * Returns true if the key was erased, or false if it is not present.
 */
bool erase_from_hash_table_with_backward_shift(HashTable *table, uint32_t key) {
  uint32_t found = find_in_hash_table_with_robin_hood(table, key);
  if (found == 0) {
    return false;
  }

  uint32_t hole = found - 1u;
  for (uint32_t probe = 1; probe < SLOT_CAPACITY; ++probe) {
    uint32_t next_slot = (hole + 1u) & SLOT_MASK;
    if (table->states[next_slot] == SLOT_EMPTY ||
        calculate_probe_distance(table->keys[next_slot], next_slot) == 0) {
      break;
    }

    table->keys[hole] = table->keys[next_slot];
    hole = next_slot;
  }

  table->states[hole] = SLOT_EMPTY;
  return true;
}

/*
 * Runs every open addressing variant on generated keys.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  HashTable linear_table = {{0}, {0}};
  HashTable quadratic_table = {{0}, {0}};
  HashTable double_hash_table = {{0}, {0}};
  HashTable robin_hood_table = {{0}, {0}};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t total = 0;

  for (uint32_t i = 0; i < 48u; ++i) {
    uint32_t key = seed + i * 37u;
    total += insert_into_hash_table_with_linear_probe(&linear_table, key);
    total += insert_into_hash_table_with_quadratic_probe(&quadratic_table, key);
    total += insert_into_hash_table_with_double_hash(&double_hash_table, key);
    total += insert_into_hash_table_with_robin_hood(&robin_hood_table, key);
  }

  for (uint32_t i = 0; i < 48u; i += 3u) {
    uint32_t key = seed + i * 37u;
    total += erase_from_hash_table_with_tombstone(&linear_table, key);
    total += erase_from_hash_table_with_backward_shift(&robin_hood_table, key);
  }

  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t key = seed + i * 37u;
    total += find_in_hash_table_with_linear_probe(&linear_table, key);
    total += find_in_hash_table_with_robin_hood(&robin_hood_table, key);
  }

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
