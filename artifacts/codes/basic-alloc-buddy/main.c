// @esw loop array char bits
#include <stddef.h>
#include <stdint.h>

#define BUDDY_MAX_ORDER 6u
#define BUDDY_LEVELS 7u
#define BUDDY_LEAVES 64u
#define BUDDY_TREE_LEN 127u
#define BUDDY_NIL 0xffffffffu

/* Tree node states: free, split (partly used), used. */
#define BUDDY_TREE_FREE 0u
#define BUDDY_TREE_SPLIT 1u
#define BUDDY_TREE_USED 2u

#define REQUEST_COUNT 12u
#define REQUEST_SIZE_STRIDE 5u
#define REQUEST_SIZE_MODULUS 24u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the smallest order whose block size holds request_size, by counting
 * doublings.
 */
uint32_t compute_buddy_order_for_size_by_loop(uint32_t request_size) {
  uint32_t order = 0;
  uint32_t block_size = 1u;

  while (block_size < request_size && order < BUDDY_MAX_ORDER) {
    block_size <<= 1;
    order += 1u;
  }

  return order;
}

/*
 * Returns the smallest order whose block size holds request_size, using bit
 * operations.
 */
uint32_t compute_buddy_order_for_size_by_bit_hack(uint32_t request_size) {
  if (request_size <= 1u) {
    return 0u;
  }

  uint32_t smeared_value = request_size - 1u;

  /* Copy the highest set bit into every lower bit, then count the bits. */
  smeared_value |= smeared_value >> 1;
  smeared_value |= smeared_value >> 2;
  smeared_value |= smeared_value >> 4;
  smeared_value |= smeared_value >> 8;
  smeared_value |= smeared_value >> 16;

  uint32_t order = 0;

  while (smeared_value > 0u) {
    smeared_value >>= 1;
    order += 1u;
  }

  return order > BUDDY_MAX_ORDER ? BUDDY_MAX_ORDER : order;
}

/*
 * Returns the index of the buddy block at the given order, found by flipping
 * one bit.
 */
uint32_t find_buddy_index_by_xor(uint32_t block_index, uint32_t order) {
  return block_index ^ (1u << order);
}

/*
 * Returns 1 if block_index is aligned to its order, otherwise 0.
 */
uint32_t is_buddy_block_aligned_by_mask(uint32_t block_index, uint32_t order) {
  uint32_t alignment_mask = (1u << order) - 1u;

  return (uint32_t)((block_index & alignment_mask) == 0u);
}

/*
 * Returns the position of the lowest set bit in free_mask, or BUDDY_NIL if no
 * bit is set.
 */
uint32_t find_buddy_free_slot_by_bitset_scan(uint64_t free_mask) {
  if (free_mask == 0ull) {
    return BUDDY_NIL;
  }

  uint32_t bit_index = 0;

  while (((free_mask >> bit_index) & 1ull) == 0ull) {
    bit_index += 1u;
  }

  return bit_index;
}

/*
 * Allocates a block of request_order from the bitset levels, splitting a larger
 * block if needed. Returns the block index, or BUDDY_NIL if no block is
 * available.
 */
uint32_t split_buddy_block_by_bitset(uint64_t *levels, uint32_t request_order) {
  if (request_order > BUDDY_MAX_ORDER) {
    return BUDDY_NIL;
  }

  uint32_t order = request_order;

  while (order <= BUDDY_MAX_ORDER && levels[order] == 0ull) {
    order += 1u;
  }

  if (order > BUDDY_MAX_ORDER) {
    return BUDDY_NIL;
  }

  uint32_t slot = find_buddy_free_slot_by_bitset_scan(levels[order]);
  levels[order] &= ~(1ull << slot);

  while (order > request_order) {
    order -= 1u;
    slot <<= 1;
    levels[order] |= (1ull << (slot + 1u));
  }

  return slot << request_order;
}

/*
 * Allocates a block of request_order from the per-order free lists, splitting
 * larger blocks if needed. Returns the block index, or BUDDY_NIL if no block is
 * available.
 */
uint32_t allocate_buddy_block_by_split_list(uint32_t *free_head,
                                            uint32_t *next_node,
                                            uint32_t request_order) {
  uint32_t order = request_order;

  while (order <= BUDDY_MAX_ORDER && free_head[order] == BUDDY_NIL) {
    order += 1u;
  }

  if (order > BUDDY_MAX_ORDER) {
    return BUDDY_NIL;
  }

  uint32_t block_index = free_head[order];
  free_head[order] = next_node[block_index];

  while (order > request_order) {
    order -= 1u;
    uint32_t buddy_index = block_index + (1u << order);
    next_node[buddy_index] = free_head[order];
    free_head[order] = buddy_index;
  }

  return block_index;
}

/*
 * Frees a block and merges it with its free buddies, one level at a time.
 * Returns the order of the merged block.
 */
uint32_t free_buddy_block_by_iterative_coalesce(uint64_t *levels,
                                                uint32_t block_index,
                                                uint32_t order) {
  uint32_t slot = block_index >> order;

  while (order < BUDDY_MAX_ORDER) {
    uint32_t buddy_slot = slot ^ 1u;
    uint64_t buddy_bit = 1ull << buddy_slot;

    if ((levels[order] & buddy_bit) == 0ull) {
      break;
    }

    levels[order] &= ~buddy_bit;
    slot >>= 1;
    order += 1u;
  }

  levels[order] |= (1ull << slot);
  return order;
}

/*
 * Frees a block and merges it with its free buddies, recursing one level at a
 * time. Returns the order of the merged block.
 */
uint32_t free_buddy_block_by_recursive_coalesce(uint64_t *levels, uint32_t slot,
                                                uint32_t order) {
  if (order >= BUDDY_MAX_ORDER) {
    levels[order] |= (1ull << slot);
    return order;
  }

  uint32_t buddy_slot = slot ^ 1u;
  uint64_t buddy_bit = 1ull << buddy_slot;

  if ((levels[order] & buddy_bit) == 0ull) {
    levels[order] |= (1ull << slot);
    return order;
  }

  levels[order] &= ~buddy_bit;
  return free_buddy_block_by_recursive_coalesce(levels, slot >> 1, order + 1u);
}

/*
 * Allocates the first free tree node at request_order whose ancestors are all
 * unused. Returns the block index, or BUDDY_NIL if no node is free.
 */
uint32_t allocate_buddy_block_by_tree_walk(uint8_t *tree,
                                           uint32_t request_order) {
  uint32_t target_level = BUDDY_MAX_ORDER - request_order;
  uint32_t level_start = (1u << target_level) - 1u;
  uint32_t level_count = 1u << target_level;

  for (uint32_t i = 0; i < level_count; ++i) {
    uint32_t node = level_start + i;

    if (tree[node] != BUDDY_TREE_FREE) {
      continue;
    }

    uint32_t is_ancestor_chain_free = 1u;
    uint32_t ancestor_index = node;

    while (ancestor_index > 0u) {
      ancestor_index = (ancestor_index - 1u) >> 1;

      if (tree[ancestor_index] == BUDDY_TREE_USED) {
        is_ancestor_chain_free = 0u;
        break;
      }
    }

    if (is_ancestor_chain_free) {
      tree[node] = BUDDY_TREE_USED;
      ancestor_index = node;

      while (ancestor_index > 0u) {
        ancestor_index = (ancestor_index - 1u) >> 1;
        tree[ancestor_index] = BUDDY_TREE_SPLIT;
      }

      return i << request_order;
    }
  }

  return BUDDY_NIL;
}

/*
 * Recomputes the state of each ancestor of node from its two children.
 * Returns the number of ancestors that became free.
 */
uint32_t update_buddy_tree_parents(uint8_t *tree, uint32_t node) {
  uint32_t merged_count = 0;

  while (node > 0u) {
    uint32_t parent_index = (node - 1u) >> 1;
    uint32_t left_index = parent_index * 2u + 1u;
    uint32_t right_index = left_index + 1u;

    if (tree[left_index] == BUDDY_TREE_FREE &&
        tree[right_index] == BUDDY_TREE_FREE) {
      tree[parent_index] = BUDDY_TREE_FREE;
      merged_count += 1u;
    } else if (tree[left_index] == BUDDY_TREE_USED &&
               tree[right_index] == BUDDY_TREE_USED) {
      tree[parent_index] = BUDDY_TREE_USED;
    } else {
      tree[parent_index] = BUDDY_TREE_SPLIT;
    }

    node = parent_index;
  }

  return merged_count;
}

/*
 * Sums the space lost when each request is rounded up to its buddy block size.
 * Returns the total wasted size.
 */
uint32_t measure_buddy_internal_fragmentation(const uint32_t *request_sizes,
                                              size_t request_count) {
  uint32_t wasted_size = 0;

  for (size_t i = 0; i < request_count; ++i) {
    uint32_t order = compute_buddy_order_for_size_by_bit_hack(request_sizes[i]);
    uint32_t granted_size = 1u << order;

    wasted_size +=
        granted_size > request_sizes[i] ? granted_size - request_sizes[i] : 0u;
  }

  return wasted_size;
}

/*
 * Runs each buddy allocator operation once on generated requests.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint64_t levels[BUDDY_LEVELS];
  uint32_t free_head[BUDDY_LEVELS];
  uint32_t next_node[BUDDY_LEAVES];
  uint8_t tree[BUDDY_TREE_LEN];
  uint32_t request_sizes[REQUEST_COUNT];

  for (size_t i = 0; i < BUDDY_LEVELS; ++i) {
    levels[i] = 0ull;
    free_head[i] = BUDDY_NIL;
  }

  levels[BUDDY_MAX_ORDER] = 1ull;
  free_head[BUDDY_MAX_ORDER] = 0u;

  for (size_t i = 0; i < BUDDY_LEAVES; ++i) {
    next_node[i] = BUDDY_NIL;
  }

  for (size_t i = 0; i < BUDDY_TREE_LEN; ++i) {
    tree[i] = BUDDY_TREE_FREE;
  }

  for (size_t i = 0; i < REQUEST_COUNT; ++i) {
    request_sizes[i] = 1u + ((seed + (uint32_t)i * REQUEST_SIZE_STRIDE) %
                             REQUEST_SIZE_MODULUS);
  }

  uint32_t total_value = 0;
  uint32_t loop_order = compute_buddy_order_for_size_by_loop(request_sizes[0]);
  uint32_t bit_hack_order =
      compute_buddy_order_for_size_by_bit_hack(request_sizes[1]);
  total_value += loop_order + bit_hack_order;

  uint32_t first_split_index = split_buddy_block_by_bitset(levels, 2u);
  uint32_t second_split_index = split_buddy_block_by_bitset(levels, 3u);
  total_value += (first_split_index == BUDDY_NIL ? 0u : first_split_index) +
                 (second_split_index == BUDDY_NIL ? 0u : second_split_index);
  total_value += find_buddy_index_by_xor(
      first_split_index == BUDDY_NIL ? 0u : first_split_index, 2u);
  total_value += is_buddy_block_aligned_by_mask(
      second_split_index == BUDDY_NIL ? 0u : second_split_index, 3u);
  total_value += find_buddy_free_slot_by_bitset_scan(levels[2]);

  if (first_split_index != BUDDY_NIL) {
    total_value +=
        free_buddy_block_by_iterative_coalesce(levels, first_split_index, 2u);
  }

  if (second_split_index != BUDDY_NIL) {
    total_value += free_buddy_block_by_recursive_coalesce(
        levels, second_split_index >> 3, 3u);
  }

  uint32_t first_list_index =
      allocate_buddy_block_by_split_list(free_head, next_node, 1u);
  uint32_t second_list_index =
      allocate_buddy_block_by_split_list(free_head, next_node, 2u);
  total_value += (first_list_index == BUDDY_NIL ? 0u : first_list_index) +
                 (second_list_index == BUDDY_NIL ? 0u : second_list_index);

  uint32_t tree_index = allocate_buddy_block_by_tree_walk(tree, 2u);
  total_value += (tree_index == BUDDY_NIL ? 0u : tree_index);

  uint32_t leaf = (1u << (BUDDY_MAX_ORDER - 2u)) - 1u;
  tree[leaf] = BUDDY_TREE_FREE;
  total_value += update_buddy_tree_parents(tree, leaf);
  total_value +=
      measure_buddy_internal_fragmentation(request_sizes, REQUEST_COUNT);

  return (int)(total_value & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
