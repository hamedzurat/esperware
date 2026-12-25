// @esw loop array char struct bits
#include <stddef.h>
#include <stdint.h>

#define FREE_LIST_NIL 0xffffffffu
#define FREE_LIST_CAPACITY 32u
#define INITIAL_BLOCK_COUNT 16u
#define MIN_BLOCK_SIZE 8u
#define BLOCK_SIZE_STRIDE 7u
#define BLOCK_SIZE_RANGE 48u
#define MIN_REQUEST_SIZE 12u
#define REQUEST_SIZE_RANGE 24u
#define SEGREGATED_BIN_COUNT 6u
#define EXIT_CODE_MASK 0x7fu

struct FreeListBlock {
  uint32_t offset;
  uint32_t size;
  uint32_t next_index;
  uint8_t is_free;
};

/*
 * Returns the first free block at or after head_index that holds request_size,
 * or FREE_LIST_NIL.
 */
uint32_t find_free_list_block_by_first_fit(const struct FreeListBlock *blocks,
                                           uint32_t head_index, size_t capacity,
                                           uint32_t request_size) {
  uint32_t current_index = head_index;

  while (current_index < capacity) {
    if (blocks[current_index].is_free != 0u &&
        blocks[current_index].size >= request_size) {
      return current_index;
    }

    current_index = blocks[current_index].next_index;
  }

  return FREE_LIST_NIL;
}

/*
 * Returns the next free block that holds request_size, searching from *cursor
 * and wrapping around. Moves *cursor past the returned block, or returns
 * FREE_LIST_NIL if no block fits.
 */
uint32_t find_free_list_block_by_next_fit(const struct FreeListBlock *blocks,
                                          size_t count, uint32_t *cursor,
                                          uint32_t request_size) {
  uint32_t start_index = *cursor % (uint32_t)count;

  for (size_t step = 0; step < count; ++step) {
    uint32_t block_index = (start_index + (uint32_t)step) % (uint32_t)count;

    if (blocks[block_index].is_free != 0u &&
        blocks[block_index].size >= request_size) {
      *cursor = (block_index + 1u) % (uint32_t)count;
      return block_index;
    }
  }

  return FREE_LIST_NIL;
}

/*
 * Returns the free block with the smallest size that holds request_size, or
 * FREE_LIST_NIL.
 */
uint32_t find_free_list_block_by_best_fit(const struct FreeListBlock *blocks,
                                          size_t count, uint32_t request_size) {
  uint32_t best_index = FREE_LIST_NIL;
  uint32_t best_size = UINT32_MAX;

  for (size_t i = 0; i < count; ++i) {
    if (blocks[i].is_free != 0u && blocks[i].size >= request_size &&
        blocks[i].size < best_size) {
      best_size = blocks[i].size;
      best_index = (uint32_t)i;
    }
  }

  return best_index;
}

/*
 * Returns the free block with the largest size that holds request_size, or
 * FREE_LIST_NIL.
 */
uint32_t find_free_list_block_by_worst_fit(const struct FreeListBlock *blocks,
                                           size_t count,
                                           uint32_t request_size) {
  uint32_t worst_index = FREE_LIST_NIL;
  uint32_t worst_size = 0;

  for (size_t i = 0; i < count; ++i) {
    if (blocks[i].is_free != 0u && blocks[i].size >= request_size &&
        blocks[i].size >= worst_size) {
      worst_size = blocks[i].size;
      worst_index = (uint32_t)i;
    }
  }

  return worst_index;
}

/*
 * Allocates request_size from the block at block_index, splitting off the
 * remainder into a new block. Returns the index of the block that holds the
 * remainder, or block_index if no split happened, or FREE_LIST_NIL if the block
 * cannot be used.
 */
uint32_t split_free_list_block(struct FreeListBlock *blocks, size_t *count,
                               size_t capacity, uint32_t block_index,
                               uint32_t request_size) {
  if (block_index >= *count || blocks[block_index].is_free == 0u ||
      blocks[block_index].size < request_size) {
    return FREE_LIST_NIL;
  }

  blocks[block_index].is_free = 0u;

  uint32_t remaining_size = blocks[block_index].size - request_size;

  if (remaining_size > 0u && *count < capacity) {
    uint32_t tail_index = (uint32_t)(*count);

    *count += 1u;
    blocks[tail_index].offset = blocks[block_index].offset + request_size;
    blocks[tail_index].size = remaining_size;
    blocks[tail_index].next_index = blocks[block_index].next_index;
    blocks[tail_index].is_free = 1u;
    blocks[block_index].size = request_size;
    blocks[block_index].next_index = tail_index;
    return tail_index;
  }

  return block_index;
}

/*
 * Merges the free block at block_index with the next block if it is free and
 * adjacent. Returns the merged size, or 0 if no merge happened.
 */
uint32_t coalesce_free_list_block_with_next_only(struct FreeListBlock *blocks,
                                                 size_t capacity,
                                                 uint32_t block_index) {
  if (block_index >= capacity || blocks[block_index].is_free == 0u) {
    return 0u;
  }

  uint32_t next_index = blocks[block_index].next_index;

  if (next_index < capacity && blocks[next_index].is_free != 0u &&
      blocks[block_index].offset + blocks[block_index].size ==
          blocks[next_index].offset) {
    blocks[block_index].size += blocks[next_index].size;
    blocks[block_index].next_index = blocks[next_index].next_index;
    blocks[next_index].size = 0u;
    blocks[next_index].is_free = 0u;
    return blocks[block_index].size;
  }

  return 0u;
}

/*
 * Merges the free block at block_index with the free blocks directly after and
 * before it, by position. Returns the size of the final merged block, or 0 if
 * block_index is not free.
 */
uint32_t coalesce_free_list_block_bidirectionally(struct FreeListBlock *blocks,
                                                  size_t count,
                                                  uint32_t block_index) {
  if (block_index >= count || blocks[block_index].is_free == 0u) {
    return 0u;
  }

  uint32_t merged_size = blocks[block_index].size;

  if (block_index + 1u < count && blocks[block_index + 1u].is_free != 0u) {
    merged_size += blocks[block_index + 1u].size;
    blocks[block_index].size = merged_size;
    blocks[block_index + 1u].size = 0u;
    blocks[block_index + 1u].is_free = 0u;
  }

  if (block_index > 0u && blocks[block_index - 1u].is_free != 0u) {
    blocks[block_index - 1u].size += blocks[block_index].size;
    merged_size = blocks[block_index - 1u].size;
    blocks[block_index].size = 0u;
    blocks[block_index].is_free = 0u;
  }

  return merged_size;
}

/*
 * Inserts node into the free list at its address-ordered position.
 * Returns the number of list steps taken plus one, or 0 if node is out of
 * range.
 */
uint32_t insert_free_list_block_by_address_order(struct FreeListBlock *blocks,
                                                 size_t capacity,
                                                 uint32_t *head_index,
                                                 uint32_t node_index) {
  if (node_index >= capacity) {
    return 0u;
  }

  blocks[node_index].is_free = 1u;

  uint32_t step_count = 0;

  if (*head_index == FREE_LIST_NIL ||
      blocks[node_index].offset < blocks[*head_index].offset) {
    blocks[node_index].next_index = *head_index;
    *head_index = node_index;
    return 1u;
  }

  uint32_t current_index = *head_index;

  while (blocks[current_index].next_index < capacity &&
         blocks[blocks[current_index].next_index].offset <
             blocks[node_index].offset &&
         step_count < capacity) {
    current_index = blocks[current_index].next_index;
    step_count += 1u;
  }

  blocks[node_index].next_index = blocks[current_index].next_index;
  blocks[current_index].next_index = node_index;
  return step_count + 1u;
}

/*
 * Inserts node at the head of the free list.
 * Returns the new head index, or FREE_LIST_NIL if node is out of range.
 */
uint32_t insert_free_list_block_at_lifo_head(struct FreeListBlock *blocks,
                                             size_t capacity,
                                             uint32_t *head_index,
                                             uint32_t node_index) {
  if (node_index >= capacity) {
    return FREE_LIST_NIL;
  }

  blocks[node_index].is_free = 1u;
  blocks[node_index].next_index = *head_index;
  *head_index = node_index;
  return *head_index;
}

/*
 * Returns the segregated bin for request_size, from 0 for sizes up to 8 to 5
 * for sizes above 128.
 */
uint32_t compute_free_list_segregated_bin_index(uint32_t request_size) {
  if (request_size <= 8u) {
    return 0u;
  }

  if (request_size <= 16u) {
    return 1u;
  }

  if (request_size <= 32u) {
    return 2u;
  }

  if (request_size <= 64u) {
    return 3u;
  }

  if (request_size <= 128u) {
    return 4u;
  }

  return 5u;
}

/*
 * Takes the head block of the first non-empty bin at or above the bin for
 * request_size. Returns the block index, or FREE_LIST_NIL if no such bin has a
 * block.
 */
uint32_t allocate_free_list_block_by_segregated_bins(uint32_t *bin_mask,
                                                     uint32_t *bin_heads,
                                                     uint32_t request_size) {
  uint32_t bin_index = compute_free_list_segregated_bin_index(request_size);
  uint32_t eligible_bins = *bin_mask >> bin_index;

  if (eligible_bins == 0u) {
    return FREE_LIST_NIL;
  }

  while ((eligible_bins & 1u) == 0u) {
    eligible_bins >>= 1;
    bin_index += 1u;
  }

  uint32_t allocated_index = bin_heads[bin_index];
  *bin_mask &= ~(1u << bin_index);
  return allocated_index;
}

/*
 * Returns the free space outside the largest free block.
 */
uint32_t
compute_free_list_external_fragmentation(const struct FreeListBlock *blocks,
                                         size_t count) {
  uint32_t total_free_size = 0;
  uint32_t largest_size = 0;

  for (size_t i = 0; i < count; ++i) {
    if (blocks[i].is_free != 0u) {
      total_free_size += blocks[i].size;

      if (blocks[i].size > largest_size) {
        largest_size = blocks[i].size;
      }
    }
  }

  return total_free_size - largest_size;
}

/*
 * Runs each free list allocator operation once on generated blocks.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct FreeListBlock blocks[FREE_LIST_CAPACITY];
  size_t count = INITIAL_BLOCK_COUNT;
  uint32_t offset = 0;

  for (size_t i = 0; i < count; ++i) {
    uint32_t block_size =
        MIN_BLOCK_SIZE +
        ((seed + (uint32_t)i * BLOCK_SIZE_STRIDE) % BLOCK_SIZE_RANGE);

    blocks[i].offset = offset;
    blocks[i].size = block_size;
    blocks[i].next_index =
        (i + 1u < count) ? (uint32_t)(i + 1u) : FREE_LIST_NIL;
    blocks[i].is_free = (uint8_t)(((i + seed) & 1u) == 0u);
    offset += block_size;
  }

  uint32_t request_size = MIN_REQUEST_SIZE + (seed % REQUEST_SIZE_RANGE);
  uint32_t cursor = seed % (uint32_t)count;
  uint32_t total_value = 0;
  uint32_t first_fit_index =
      find_free_list_block_by_first_fit(blocks, 0u, count, request_size);
  uint32_t next_fit_index =
      find_free_list_block_by_next_fit(blocks, count, &cursor, request_size);
  uint32_t best_fit_index =
      find_free_list_block_by_best_fit(blocks, count, request_size);
  uint32_t worst_fit_index =
      find_free_list_block_by_worst_fit(blocks, count, request_size);

  total_value += (first_fit_index == FREE_LIST_NIL ? 0u : first_fit_index) +
                 (next_fit_index == FREE_LIST_NIL ? 0u : next_fit_index);
  total_value += (best_fit_index == FREE_LIST_NIL ? 0u : best_fit_index) +
                 (worst_fit_index == FREE_LIST_NIL ? 0u : worst_fit_index);

  if (worst_fit_index != FREE_LIST_NIL) {
    total_value += split_free_list_block(blocks, &count, FREE_LIST_CAPACITY,
                                         worst_fit_index, request_size);
  }

  total_value += coalesce_free_list_block_with_next_only(blocks, count, 2u);
  total_value += coalesce_free_list_block_bidirectionally(blocks, count, 4u);

  uint32_t free_head = FREE_LIST_NIL;

  total_value +=
      insert_free_list_block_by_address_order(blocks, count, &free_head, 5u);
  total_value +=
      insert_free_list_block_by_address_order(blocks, count, &free_head, 1u);
  total_value +=
      insert_free_list_block_at_lifo_head(blocks, count, &free_head, 3u);

  uint32_t bin_mask = 0x2au;
  uint32_t bin_heads[SEGREGATED_BIN_COUNT] = {10u, 11u, 12u, 13u, 14u, 15u};

  total_value += compute_free_list_segregated_bin_index(request_size);

  uint32_t segregated_index = allocate_free_list_block_by_segregated_bins(
      &bin_mask, bin_heads, request_size);

  total_value += (segregated_index == FREE_LIST_NIL ? 0u : segregated_index);
  total_value += compute_free_list_external_fragmentation(blocks, count);

  return (int)(total_value & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
