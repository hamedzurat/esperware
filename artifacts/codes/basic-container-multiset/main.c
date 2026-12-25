// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define MAX_VALUE_COUNT 64u
#define BUCKET_COUNT 32u
#define HASH_SLOT_COUNT 128u
#define VALUE_RANGE 23u

/*
 * Counts how many values equal the query by tallying them into buckets.
 * Returns the count for the query's bucket.
 */
uint32_t count_multiset_with_buckets(const uint32_t *values, size_t value_count,
                                     uint32_t query) {
  uint32_t buckets[BUCKET_COUNT] = {0};
  for (size_t i = 0; i < value_count; ++i) {
    buckets[values[i] & 0x1fu] += 1u;
  }

  return buckets[query & 0x1fu];
}

/*
 * Inserts a key into the sorted prefix of an array, shifting larger keys up.
 * Returns nothing.
 */
static void insert_into_sorted_values(uint32_t *sorted_values,
                                      size_t value_count, uint32_t key) {
  size_t insert_index = value_count;
  while (insert_index > 0 && sorted_values[insert_index - 1] > key) {
    sorted_values[insert_index] = sorted_values[insert_index - 1];
    --insert_index;
  }

  sorted_values[insert_index] = key;
}

/*
 * Counts how many values equal the query by binary searching a sorted copy.
 * Returns the number of matching values.
 */
uint32_t count_multiset_with_sorted_array(const uint32_t *values,
                                          size_t value_count, uint32_t query) {
  uint32_t sorted_values[MAX_VALUE_COUNT] = {0};
  if (value_count > MAX_VALUE_COUNT) {
    value_count = MAX_VALUE_COUNT;
  }

  for (size_t i = 0; i < value_count; ++i) {
    insert_into_sorted_values(sorted_values, i, values[i]);
  }

  size_t low_index = 0;
  size_t high_index = value_count;
  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2;
    if (sorted_values[middle_index] < query) {
      low_index = middle_index + 1;
    } else {
      high_index = middle_index;
    }
  }

  size_t lower_bound_index = low_index;
  high_index = value_count;
  while (low_index < high_index) {
    size_t middle_index = low_index + (high_index - low_index) / 2;
    if (sorted_values[middle_index] <= query) {
      low_index = middle_index + 1;
    } else {
      high_index = middle_index;
    }
  }

  return (uint32_t)(low_index - lower_bound_index);
}

/*
 * Counts how many values equal the query using an open addressing hash table.
 * Returns the number of matching values.
 */
uint32_t count_multiset_with_hash_table(const uint32_t *values,
                                        size_t value_count, uint32_t query) {
  uint32_t keys[HASH_SLOT_COUNT] = {0};
  uint32_t counts[HASH_SLOT_COUNT] = {0};
  if (value_count > MAX_VALUE_COUNT) {
    value_count = MAX_VALUE_COUNT;
  }

  for (size_t i = 0; i < value_count; ++i) {
    uint32_t value_slot = (values[i] * 0x9e3779b1u) >> 25;
    while (counts[value_slot] != 0 && keys[value_slot] != values[i]) {
      value_slot = (value_slot + 1u) & 0x7fu;
    }

    keys[value_slot] = values[i];
    counts[value_slot] += 1u;
  }

  uint32_t query_slot = (query * 0x9e3779b1u) >> 25;
  while (counts[query_slot] != 0) {
    if (keys[query_slot] == query) {
      return counts[query_slot];
    }

    query_slot = (query_slot + 1u) & 0x7fu;
  }

  return 0;
}

/*
 * Counts how many values equal the query by keeping a list of distinct values.
 * Returns the number of matching values.
 */
uint32_t count_multiset_with_pair_list(const uint32_t *values,
                                       size_t value_count, uint32_t query) {
  uint32_t keys[MAX_VALUE_COUNT] = {0};
  uint32_t counts[MAX_VALUE_COUNT] = {0};
  size_t distinct_count = 0;
  if (value_count > MAX_VALUE_COUNT) {
    value_count = MAX_VALUE_COUNT;
  }

  for (size_t i = 0; i < value_count; ++i) {
    size_t distinct_index = 0;
    while (distinct_index < distinct_count &&
           keys[distinct_index] != values[i]) {
      ++distinct_index;
    }

    if (distinct_index == distinct_count) {
      keys[distinct_index] = values[i];
      ++distinct_count;
    }

    counts[distinct_index] += 1u;
  }

  for (size_t distinct_index = 0; distinct_index < distinct_count;
       ++distinct_index) {
    if (keys[distinct_index] == query) {
      return counts[distinct_index];
    }
  }

  return 0;
}

/*
 * Runs every multiset count layout on generated values and a generated query.
 * Returns an exit code derived from the combined counts.
 */
int main(int argc, char **argv) {
  uint32_t values[MAX_VALUE_COUNT];
  for (size_t i = 0; i < MAX_VALUE_COUNT; ++i) {
    values[i] = (uint32_t)((i * 7u + (size_t)argc * 13u) % VALUE_RANGE);
  }

  uint32_t query = (uint32_t)argc;
  if (argv[0][0]) {
    query += (uint32_t)(unsigned char)argv[0][0];
  }

  query %= VALUE_RANGE;
  uint32_t total =
      count_multiset_with_buckets(values, MAX_VALUE_COUNT, query) +
      count_multiset_with_sorted_array(values, MAX_VALUE_COUNT, query) * 3u +
      count_multiset_with_hash_table(values, MAX_VALUE_COUNT, query) * 5u +
      count_multiset_with_pair_list(values, MAX_VALUE_COUNT, query) * 7u +
      query;
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
