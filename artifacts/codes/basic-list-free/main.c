// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define SLOT_CAPACITY 64u
#define NIL_INDEX UINT32_MAX
#define TAKEN_COUNT 32u
#define ALLOCATION_COUNT 16u
#define FIFO_PUSH_COUNT 16u
#define SPAN_COUNT 8u
#define EXIT_CODE_MASK 0x7fu

union Block {
  union Block *next;
  uint32_t value;
};

struct IndexList {
  uint32_t next[SLOT_CAPACITY];
  uint32_t head;
};

struct LazyPool {
  union Block blocks[SLOT_CAPACITY];
  union Block *free_head;
  size_t used;
};

struct FifoList {
  uint32_t next[SLOT_CAPACITY];
  uint32_t head;
  uint32_t tail;
};

struct Span {
  uint32_t offset;
  uint32_t size;
  struct Span *next;
};

/*
 * Links an array of blocks into a singly linked free list in array order.
 * Returns the first block, or NULL if count is 0.
 */
union Block *pointer_list_link(union Block *blocks, size_t count) {
  union Block *head = NULL;

  while (count > 0) {
    --count;
    blocks[count].next = head;
    head = &blocks[count];
  }

  return head;
}

/*
 * Removes the first block from a pointer free list.
 * Returns the removed block, or NULL if the list is empty.
 */
union Block *pointer_list_pop(union Block **head) {
  union Block *block = *head;

  if (block != NULL) {
    *head = block->next;
  }

  return block;
}

/*
 * Pushes a block onto the front of a pointer free list.
 */
void pointer_list_push(union Block **head, union Block *block) {
  block->next = *head;
  *head = block;
}

/*
 * Links an index list so each slot points to the next, ending with NIL_INDEX.
 */
void index_list_link(struct IndexList *list) {
  for (uint32_t i = 0; i < SLOT_CAPACITY; ++i) {
    list->next[i] = i + 1u < SLOT_CAPACITY ? i + 1u : NIL_INDEX;
  }

  list->head = 0;
}

/*
 * Removes the first slot from an index list.
 * Returns the slot, or NIL_INDEX if the list is empty.
 */
uint32_t index_list_pop(struct IndexList *list) {
  uint32_t slot = list->head;

  if (slot != NIL_INDEX) {
    list->head = list->next[slot];
  }

  return slot;
}

/*
 * Pushes a slot onto the front of an index list.
 */
void index_list_push(struct IndexList *list, uint32_t slot) {
  list->next[slot] = list->head;
  list->head = slot;
}

/*
 * Allocates a block from the pool, reusing freed blocks before taking fresh
 * ones. Returns the block, or NULL if the pool is exhausted.
 */
union Block *lazy_pool_alloc(struct LazyPool *pool) {
  if (pool->free_head != NULL) {
    return pointer_list_pop(&pool->free_head);
  }

  if (pool->used < SLOT_CAPACITY) {
    return &pool->blocks[pool->used++];
  }

  return NULL;
}

/*
 * Appends a slot to the back of a FIFO list.
 */
void fifo_list_push(struct FifoList *list, uint32_t slot) {
  list->next[slot] = NIL_INDEX;

  if (list->tail == NIL_INDEX) {
    list->head = slot;
  } else {
    list->next[list->tail] = slot;
  }

  list->tail = slot;
}

/*
 * Removes the first slot from a FIFO list.
 * Returns the slot, or NIL_INDEX if the list is empty.
 */
uint32_t fifo_list_pop(struct FifoList *list) {
  uint32_t slot = list->head;

  if (slot != NIL_INDEX) {
    list->head = list->next[slot];

    if (list->head == NIL_INDEX) {
      list->tail = NIL_INDEX;
    }
  }

  return slot;
}

/*
 * Inserts a span into an address-ordered free list, merging it with touching
 * neighbours.
 */
void address_ordered_coalescing_insert(struct Span **head, struct Span *span) {
  struct Span *previous_span = NULL;
  struct Span *next_span = *head;

  while (next_span != NULL && next_span->offset < span->offset) {
    previous_span = next_span;
    next_span = next_span->next;
  }

  span->next = next_span;

  if (next_span != NULL && span->offset + span->size == next_span->offset) {
    span->size += next_span->size;
    span->next = next_span->next;
  }

  if (previous_span != NULL &&
      previous_span->offset + previous_span->size == span->offset) {
    previous_span->size += span->size;
    previous_span->next = span->next;
  } else if (previous_span != NULL) {
    previous_span->next = span;
  } else {
    *head = span;
  }
}

/*
 * Takes size bytes from the front of the span at link.
 * Returns the offset of the taken bytes, and unlinks the span if it becomes
 * empty.
 */
uint32_t span_carve_front(struct Span **link, uint32_t size) {
  struct Span *span = *link;
  uint32_t offset = span->offset;

  span->offset += size;
  span->size -= size;

  if (span->size == 0) {
    *link = span->next;
  }

  return offset;
}

/*
 * Takes size bytes from the first span large enough.
 * Returns the offset of the taken bytes, or NIL_INDEX if no span fits.
 */
uint32_t first_fit_take(struct Span **head, uint32_t size) {
  for (struct Span **link = head; *link != NULL; link = &(*link)->next) {
    if ((*link)->size >= size) {
      return span_carve_front(link, size);
    }
  }

  return NIL_INDEX;
}

/*
 * Takes size bytes from the smallest span large enough.
 * Returns the offset of the taken bytes, or NIL_INDEX if no span fits.
 */
uint32_t best_fit_take(struct Span **head, uint32_t size) {
  struct Span **best = NULL;

  for (struct Span **link = head; *link != NULL; link = &(*link)->next) {
    if ((*link)->size >= size &&
        (best == NULL || (*link)->size < (*best)->size)) {
      best = link;
    }
  }

  return best != NULL ? span_carve_front(best, size) : NIL_INDEX;
}

/*
 * Runs every free list variant on the same generated values.
 * Returns an exit code derived from the allocation results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t result = 0;

  union Block blocks[SLOT_CAPACITY];
  union Block *free_block_head = pointer_list_link(blocks, SLOT_CAPACITY);
  union Block *live_blocks[SLOT_CAPACITY];

  for (uint32_t i = 0; i < SLOT_CAPACITY; ++i) {
    live_blocks[i] = pointer_list_pop(&free_block_head);

    if (live_blocks[i] != NULL) {
      live_blocks[i]->value = seed + i;
    }
  }

  for (uint32_t i = seed % 3u; i < SLOT_CAPACITY; i += 3u) {
    if (live_blocks[i] != NULL) {
      result += live_blocks[i]->value;
      pointer_list_push(&free_block_head, live_blocks[i]);
    }
  }

  union Block *reused = pointer_list_pop(&free_block_head);

  if (reused != NULL) {
    result += (uint32_t)(reused - blocks);
  }

  struct IndexList index_list;

  index_list_link(&index_list);

  uint32_t taken_slots[TAKEN_COUNT];

  for (uint32_t i = 0; i < TAKEN_COUNT; ++i) {
    taken_slots[i] = index_list_pop(&index_list);
  }

  for (uint32_t i = 0; i < TAKEN_COUNT; i += seed % 5u + 2u) {
    index_list_push(&index_list, taken_slots[i]);
  }

  result += index_list_pop(&index_list);

  struct LazyPool pool;

  pool.free_head = NULL;
  pool.used = 0;

  union Block *lazy_blocks[ALLOCATION_COUNT];

  for (uint32_t i = 0; i < ALLOCATION_COUNT; ++i) {
    lazy_blocks[i] = lazy_pool_alloc(&pool);
  }

  if (lazy_blocks[seed % ALLOCATION_COUNT] != NULL) {
    pointer_list_push(&pool.free_head, lazy_blocks[seed % ALLOCATION_COUNT]);
  }

  union Block *recycled = lazy_pool_alloc(&pool);
  union Block *fresh = lazy_pool_alloc(&pool);

  if (recycled != NULL && fresh != NULL) {
    result +=
        (uint32_t)(recycled - pool.blocks) + (uint32_t)(fresh - pool.blocks);
  }

  struct FifoList fifo_list;

  fifo_list.head = NIL_INDEX;
  fifo_list.tail = NIL_INDEX;

  for (uint32_t i = 0; i < FIFO_PUSH_COUNT; ++i) {
    fifo_list_push(&fifo_list, (i * 7u + seed) % SLOT_CAPACITY);
  }

  result += fifo_list_pop(&fifo_list);
  result += fifo_list_pop(&fifo_list);

  struct Span span_pool[SPAN_COUNT];
  struct Span *free_spans = NULL;

  for (uint32_t i = 0; i < SPAN_COUNT; ++i) {
    uint32_t slot = (i * 3u) % SPAN_COUNT;

    span_pool[slot].offset = slot * 16u;
    span_pool[slot].size =
        (slot + seed) % 3u == 0 ? 16u : 4u + (seed + slot * 5u) % 8u;
    address_ordered_coalescing_insert(&free_spans, &span_pool[slot]);
  }

  result += first_fit_take(&free_spans, 3u + seed % 6u);
  result += best_fit_take(&free_spans, 2u + seed % 5u);

  for (const struct Span *span = free_spans; span != NULL; span = span->next) {
    result += span->offset ^ span->size;
  }

  return (int)(result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
