// @esw loop signed array libc char struct
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define CACHE_CAPACITY 4u
#define KEY_RANGE 8u
#define EMPTY_KEY UINT32_MAX
#define ACCESS_COUNT 64u

typedef struct IndexNode {
  uint32_t key;
  uint8_t previous_index;
  uint8_t next_index;
} IndexNode;

typedef struct ListNode {
  uint32_t key;
  struct ListNode *previous_node;
  struct ListNode *next_node;
} ListNode;

typedef struct {
  ListNode *head;
  ListNode *tail;
  size_t size;
} LinkedList;

/*
 * Simulates an LRU cache where each way keeps a timestamp and the oldest
 * timestamp is evicted. Returns a hash of the hit and eviction codes.
 */
uint32_t simulate_lru_with_timestamp_scan(const uint32_t *keys,
                                          size_t key_count) {
  uint32_t slots[CACHE_CAPACITY] = {0};
  size_t stamps[CACHE_CAPACITY] = {0};
  uint32_t trace = 0;
  for (size_t i = 0; i < key_count; ++i) {
    size_t victim = 0;
    size_t way = 0;
    for (; way < CACHE_CAPACITY; ++way) {
      if (stamps[way] != 0 && slots[way] == keys[i]) {
        break;
      }

      if (stamps[way] < stamps[victim]) {
        victim = way;
      }
    }

    uint32_t code = 1;
    if (way == CACHE_CAPACITY) {
      way = victim;
      code = stamps[way] != 0 ? slots[way] + 2u : 0u;
      slots[way] = keys[i];
    }

    stamps[way] = i + 1u;
    trace = trace * 31u + code;
  }

  return trace;
}

/*
 * Simulates an LRU cache where the slots are kept in recency order by shifting.
 * Returns a hash of the hit and eviction codes.
 */
uint32_t simulate_lru_with_shift_array(const uint32_t *keys, size_t key_count) {
  uint32_t slots[CACHE_CAPACITY] = {0};
  size_t used_count = 0;
  uint32_t trace = 0;
  for (size_t i = 0; i < key_count; ++i) {
    size_t position = 0;
    while (position < used_count && slots[position] != keys[i]) {
      ++position;
    }

    uint32_t code = 1;
    if (position == used_count) {
      if (used_count < CACHE_CAPACITY) {
        code = 0;
        ++used_count;
      } else {
        position = CACHE_CAPACITY - 1u;
        code = slots[position] + 2u;
      }
    }

    for (; position > 0; --position) {
      slots[position] = slots[position - 1u];
    }

    slots[0] = keys[i];
    trace = trace * 31u + code;
  }

  return trace;
}

/*
 * Resets the index ring so the sentinel node links to every node in order.
 * Returns nothing.
 */
void initialize_index_ring(IndexNode *nodes) {
  // Node CACHE_CAPACITY is the sentinel: its next index is the newest and its
  // previous index is the oldest.
  for (size_t i = 0; i <= CACHE_CAPACITY; ++i) {
    nodes[i].key = EMPTY_KEY;
    nodes[i].previous_index =
        (uint8_t)((i + CACHE_CAPACITY) % (CACHE_CAPACITY + 1u));
    nodes[i].next_index = (uint8_t)((i + 1u) % (CACHE_CAPACITY + 1u));
  }
}

/*
 * Unlinks the node at the index and relinks it right after the sentinel.
 * Returns nothing.
 */
void move_index_to_front(IndexNode *nodes, uint8_t node_index) {
  nodes[nodes[node_index].previous_index].next_index =
      nodes[node_index].next_index;
  nodes[nodes[node_index].next_index].previous_index =
      nodes[node_index].previous_index;
  nodes[node_index].previous_index = (uint8_t)CACHE_CAPACITY;
  nodes[node_index].next_index = nodes[CACHE_CAPACITY].next_index;
  nodes[nodes[node_index].next_index].previous_index = node_index;
  nodes[CACHE_CAPACITY].next_index = node_index;
}

/*
 * Simulates an LRU cache with a circular index list of nodes.
 * Returns a hash of the hit and eviction codes.
 */
uint32_t simulate_lru_with_index_list(const uint32_t *keys, size_t key_count) {
  IndexNode nodes[CACHE_CAPACITY + 1u];
  initialize_index_ring(nodes);
  uint32_t trace = 0;
  for (size_t i = 0; i < key_count; ++i) {
    uint8_t node_index = nodes[CACHE_CAPACITY].next_index;
    while (node_index != CACHE_CAPACITY && nodes[node_index].key != keys[i]) {
      node_index = nodes[node_index].next_index;
    }

    uint32_t code = 1;
    if (node_index == CACHE_CAPACITY) {
      node_index = nodes[CACHE_CAPACITY].previous_index;
      code =
          nodes[node_index].key != EMPTY_KEY ? nodes[node_index].key + 2u : 0u;
      nodes[node_index].key = keys[i];
    }

    move_index_to_front(nodes, node_index);
    trace = trace * 31u + code;
  }

  return trace;
}

/*
 * Simulates an LRU cache with a direct map from each key to its node.
 * Returns a hash of the hit and eviction codes.
 */
uint32_t simulate_lru_with_direct_map(const uint32_t *keys, size_t key_count) {
  IndexNode nodes[CACHE_CAPACITY + 1u];
  uint8_t node_of_key[KEY_RANGE];
  initialize_index_ring(nodes);
  for (size_t k = 0; k < KEY_RANGE; ++k) {
    node_of_key[k] = (uint8_t)CACHE_CAPACITY;
  }

  uint32_t trace = 0;
  for (size_t i = 0; i < key_count; ++i) {
    uint32_t key = keys[i] % KEY_RANGE;
    uint8_t node_index = node_of_key[key];
    uint32_t code = 1;
    if (node_index == CACHE_CAPACITY) {
      node_index = nodes[CACHE_CAPACITY].previous_index;
      code = 0;
      if (nodes[node_index].key != EMPTY_KEY) {
        code = nodes[node_index].key + 2u;
        node_of_key[nodes[node_index].key] = (uint8_t)CACHE_CAPACITY;
      }

      nodes[node_index].key = key;
      node_of_key[key] = node_index;
    }

    move_index_to_front(nodes, node_index);
    trace = trace * 31u + code;
  }

  return trace;
}

/*
 * Finds the first node in the list with the key.
 * Returns the node, or NULL if the key is not in the list.
 */
ListNode *find_list_node(const LinkedList *list, uint32_t key) {
  ListNode *node = list->head;
  while (node != NULL && node->key != key) {
    node = node->next_node;
  }

  return node;
}

/*
 * Removes a node from the list without freeing it.
 * Returns nothing.
 */
void unlink_list_node(LinkedList *list, ListNode *node) {
  if (node->previous_node != NULL) {
    node->previous_node->next_node = node->next_node;
  } else {
    list->head = node->next_node;
  }

  if (node->next_node != NULL) {
    node->next_node->previous_node = node->previous_node;
  } else {
    list->tail = node->previous_node;
  }

  --list->size;
}

/*
 * Inserts a node at the front of the list.
 * Returns nothing.
 */
void push_list_node_front(LinkedList *list, ListNode *node) {
  node->previous_node = NULL;
  node->next_node = list->head;
  if (list->head != NULL) {
    list->head->previous_node = node;
  } else {
    list->tail = node;
  }

  list->head = node;
  ++list->size;
}

/*
 * Frees every node remaining in the list.
 * Returns nothing.
 */
void free_list_nodes(LinkedList *list) {
  ListNode *node = list->head;
  while (node != NULL) {
    ListNode *next_node = node->next_node;
    free(node);
    node = next_node;
  }
}

/*
 * Simulates an LRU cache with a linked list of heap-allocated nodes.
 * Returns a hash of the hit and eviction codes.
 */
uint32_t simulate_lru_with_heap_list(const uint32_t *keys, size_t key_count) {
  LinkedList list = {NULL, NULL, 0};
  uint32_t trace = 0;
  for (size_t i = 0; i < key_count; ++i) {
    ListNode *node = find_list_node(&list, keys[i]);
    uint32_t code = 1;
    if (node != NULL) {
      unlink_list_node(&list, node);
    } else if (list.size == CACHE_CAPACITY) {
      node = list.tail;
      code = node->key + 2u;
      unlink_list_node(&list, node);
    } else {
      node = malloc(sizeof(*node));
      if (node == NULL) {
        break;
      }

      code = 0;
    }

    node->key = keys[i];
    push_list_node_front(&list, node);
    trace = trace * 31u + code;
  }

  free_list_nodes(&list);
  return trace;
}

/*
 * Simulates an LRU cache with an age matrix that records which way was used
 * more recently. Returns a hash of the hit and eviction codes.
 */
uint32_t simulate_lru_with_age_matrix(const uint32_t *keys, size_t key_count) {
  // Bit c of rows[r] means way r was used more recently than way c.
  uint32_t slots[CACHE_CAPACITY] = {EMPTY_KEY, EMPTY_KEY, EMPTY_KEY, EMPTY_KEY};
  uint32_t rows[CACHE_CAPACITY] = {0};
  uint32_t trace = 0;
  for (size_t i = 0; i < key_count; ++i) {
    size_t hit = CACHE_CAPACITY;
    size_t oldest = 0;
    for (size_t way_index = CACHE_CAPACITY; way_index-- > 0;) {
      hit = slots[way_index] == keys[i] ? way_index : hit;
      oldest = rows[way_index] == 0 ? way_index : oldest;
    }

    size_t way = hit < CACHE_CAPACITY ? hit : oldest;
    uint32_t evicted = slots[way] != EMPTY_KEY ? slots[way] + 2u : 0u;
    uint32_t code = hit < CACHE_CAPACITY ? 1u : evicted;
    slots[way] = keys[i];
    rows[way] = (1u << CACHE_CAPACITY) - 1u;
    for (size_t way_index = 0; way_index < CACHE_CAPACITY; ++way_index) {
      rows[way_index] &= ~(1u << way);
    }

    trace = trace * 31u + code;
  }

  return trace;
}

/*
 * Runs every LRU variant on the same generated key sequence.
 * Returns an exit code derived from the weighted traces.
 */
int main(int argc, char **argv) {
  uint32_t keys[ACCESS_COUNT];
  size_t seed = (size_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < ACCESS_COUNT; ++i) {
    keys[i] = (uint32_t)((i * 5u + i / 3u + seed) % KEY_RANGE);
  }

  uint32_t result = simulate_lru_with_timestamp_scan(keys, ACCESS_COUNT) +
                    simulate_lru_with_shift_array(keys, ACCESS_COUNT) * 3u +
                    simulate_lru_with_index_list(keys, ACCESS_COUNT) * 5u +
                    simulate_lru_with_direct_map(keys, ACCESS_COUNT) * 7u +
                    simulate_lru_with_heap_list(keys, ACCESS_COUNT) * 11u +
                    simulate_lru_with_age_matrix(keys, ACCESS_COUNT) * 13u;
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
