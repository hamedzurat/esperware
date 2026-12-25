// @esw loop signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define PIECE_TYPE_COUNT 6u
#define SQUARE_COUNT 64u
#define CASTLE_KEY_COUNT 16u
#define EN_PASSANT_FILE_COUNT 8
#define EMPTY_SQUARE 255u
#define TRANSPOSITION_TABLE_SIZE 32u

typedef struct {
  uint64_t key;
  int32_t score;
  uint8_t depth;
  uint8_t flag;
} ZobristEntry;

/*
 * Advances the SplitMix64 state and returns the next 64-bit value.
 */
uint64_t zobrist_splitmix64(uint64_t *state) {
  *state += 0x9e3779b97f4a7c15ull;

  uint64_t mixed_value = *state;

  mixed_value = (mixed_value ^ (mixed_value >> 30u)) * 0xbf58476d1ce4e5b9ull;
  mixed_value = (mixed_value ^ (mixed_value >> 27u)) * 0x94d049bb133111ebull;

  return mixed_value ^ (mixed_value >> 31u);
}

/*
 * Fills the piece-square, castling, en passant and side-to-move keys from one
 * SplitMix64 stream.
 */
void zobrist_init_tables(uint64_t *piece_square_keys,
                         uint64_t castle_keys[CASTLE_KEY_COUNT],
                         uint64_t en_passant_keys[EN_PASSANT_FILE_COUNT],
                         uint64_t *side_key, uint64_t seed) {
  uint64_t state = seed;

  for (size_t i = 0; i < PIECE_TYPE_COUNT * SQUARE_COUNT; ++i) {
    piece_square_keys[i] = zobrist_splitmix64(&state);
  }

  for (size_t i = 0; i < CASTLE_KEY_COUNT; ++i) {
    castle_keys[i] = zobrist_splitmix64(&state);
  }

  for (size_t i = 0; i < EN_PASSANT_FILE_COUNT; ++i) {
    en_passant_keys[i] = zobrist_splitmix64(&state);
  }

  *side_key = zobrist_splitmix64(&state);
}

/*
 * Hashes every square of the board, scanning all 64 squares.
 * Returns the 64-bit hash, including side_key when side is 1.
 */
uint64_t zobrist_hash_board_full(const uint8_t board[SQUARE_COUNT],
                                 const uint64_t *piece_square_keys,
                                 uint32_t side, uint64_t side_key) {
  uint64_t hash = side ? side_key : 0ull;

  for (size_t square_index = 0; square_index < SQUARE_COUNT; ++square_index) {
    uint8_t piece = board[square_index];

    if (piece < PIECE_TYPE_COUNT) {
      hash ^= piece_square_keys[(size_t)piece * SQUARE_COUNT + square_index];
    }
  }

  return hash;
}

/*
 * Hashes only the occupied squares, found by peeling off the lowest set bit
 * each time. Returns the 64-bit hash of the occupied pieces.
 */
uint64_t zobrist_hash_board_occupancy(const uint8_t board[SQUARE_COUNT],
                                      uint64_t occupancy,
                                      const uint64_t *piece_square_keys) {
  uint64_t hash = 0ull;

  while (occupancy != 0ull) {
    uint64_t lowest_set_bit = occupancy & (0ull - occupancy);
    uint64_t bits_below_lowest = lowest_set_bit - 1ull;
    size_t square_index = 0;

    while (bits_below_lowest != 0ull) {
      bits_below_lowest &= bits_below_lowest - 1ull;
      square_index++;
    }

    if (board[square_index] < PIECE_TYPE_COUNT) {
      hash ^= piece_square_keys[(size_t)board[square_index] * SQUARE_COUNT +
                                square_index];
    }

    occupancy ^= lowest_set_bit;
  }

  return hash;
}

/*
 * Updates a hash for a quiet move of one piece, including the side to move.
 * Returns the updated 64-bit hash.
 */
uint64_t zobrist_move_quiet(uint64_t hash, const uint64_t *piece_square_keys,
                            uint32_t piece, size_t from, size_t to,
                            uint64_t side_key) {
  size_t piece_base_index = (size_t)piece * SQUARE_COUNT;

  return hash ^ piece_square_keys[piece_base_index + from] ^
         piece_square_keys[piece_base_index + to] ^ side_key;
}

/*
 * Updates a hash for a capture, removing the victim from the destination
 * square. Returns the updated 64-bit hash.
 */
uint64_t zobrist_move_capture(uint64_t hash, const uint64_t *piece_square_keys,
                              uint32_t attacker, uint32_t victim, size_t from,
                              size_t to, uint64_t side_key) {
  size_t attacker_base_index = (size_t)attacker * SQUARE_COUNT;
  size_t victim_base_index = (size_t)victim * SQUARE_COUNT;

  return hash ^ piece_square_keys[attacker_base_index + from] ^
         piece_square_keys[victim_base_index + to] ^
         piece_square_keys[attacker_base_index + to] ^ side_key;
}

/*
 * Updates a hash for a change of castling rights.
 * Returns the updated 64-bit hash.
 */
uint64_t zobrist_update_castle(uint64_t hash,
                               const uint64_t castle_keys[CASTLE_KEY_COUNT],
                               uint32_t old_rights, uint32_t new_rights) {
  return hash ^ castle_keys[old_rights & 0xfu] ^ castle_keys[new_rights & 0xfu];
}

/*
 * Updates a hash for a change of en passant file, where -1 means no en passant
 * file. Returns the updated 64-bit hash.
 */
uint64_t
zobrist_update_en_passant(uint64_t hash,
                          const uint64_t en_passant_keys[EN_PASSANT_FILE_COUNT],
                          int32_t old_file, int32_t new_file) {
  if (old_file >= 0 && old_file < EN_PASSANT_FILE_COUNT) {
    hash ^= en_passant_keys[old_file];
  }

  if (new_file >= 0 && new_file < EN_PASSANT_FILE_COUNT) {
    hash ^= en_passant_keys[new_file];
  }

  return hash;
}

/*
 * Maps a hash to a transposition table slot, where table_size must be a power
 * of two. Returns the slot index.
 */
size_t zobrist_transposition_table_index(uint64_t hash, size_t table_size) {
  return (size_t)(hash & (uint64_t)(table_size - 1u));
}

/*
 * Looks up a hash in the transposition table and reads its score if the depth
 * is enough. Returns 1 and writes out_score on a hit, otherwise 0.
 */
int32_t
zobrist_transposition_table_probe(const ZobristEntry *transposition_table,
                                  size_t table_size, uint64_t hash,
                                  uint8_t min_depth, int32_t *out_score) {
  const ZobristEntry *entry =
      &transposition_table[zobrist_transposition_table_index(hash, table_size)];

  if (entry->key == hash && entry->depth >= min_depth) {
    *out_score = entry->score;
    return 1;
  }

  return 0;
}

/*
 * Checks that an incrementally updated hash matches the hash computed from
 * scratch. Returns 1 if they match, otherwise 0.
 */
uint32_t zobrist_verify_incremental(uint64_t full_hash,
                                    uint64_t incremental_hash) {
  return (uint32_t)(full_hash == incremental_hash);
}

int main(int argc, char **argv) {
  uint64_t piece_square_keys[PIECE_TYPE_COUNT * SQUARE_COUNT];
  uint64_t castle_keys[CASTLE_KEY_COUNT];
  uint64_t en_passant_keys[EN_PASSANT_FILE_COUNT];
  uint64_t side_key = 0ull;
  uint8_t board[SQUARE_COUNT];
  ZobristEntry transposition_table[TRANSPOSITION_TABLE_SIZE];
  uint64_t seed =
      (uint64_t)(uint32_t)argc ^ ((uint64_t)(unsigned char)argv[0][0] << 8u);

  zobrist_init_tables(piece_square_keys, castle_keys, en_passant_keys,
                      &side_key, seed);

  uint64_t occupancy = 0ull;

  for (size_t i = 0; i < SQUARE_COUNT; ++i) {
    board[i] = (i % 7u == 0u) ? (uint8_t)(i % PIECE_TYPE_COUNT) : EMPTY_SQUARE;

    if (board[i] < PIECE_TYPE_COUNT) {
      occupancy |= (1ull << i);
    }
  }

  for (size_t i = 0; i < TRANSPOSITION_TABLE_SIZE; ++i) {
    transposition_table[i] = (ZobristEntry){0ull, 0, 0u, 0u};
  }

  uint64_t full_hash =
      zobrist_hash_board_full(board, piece_square_keys, 0u, side_key);
  uint64_t occupancy_hash =
      zobrist_hash_board_occupancy(board, occupancy, piece_square_keys);
  uint64_t quiet_move_hash =
      zobrist_move_quiet(full_hash, piece_square_keys, 0u, 0u, 8u, side_key);

  board[0] = EMPTY_SQUARE;
  board[8] = 0u;

  uint64_t reference_hash =
      zobrist_hash_board_full(board, piece_square_keys, 1u, side_key);
  uint32_t is_verified =
      zobrist_verify_incremental(reference_hash, quiet_move_hash);
  uint64_t capture_hash = zobrist_move_capture(
      quiet_move_hash, piece_square_keys, 0u, 1u, 8u, 7u, side_key);

  capture_hash = zobrist_update_castle(capture_hash, castle_keys, 15u, 3u);
  capture_hash =
      zobrist_update_en_passant(capture_hash, en_passant_keys, -1, 4);
  transposition_table[zobrist_transposition_table_index(
      capture_hash, TRANSPOSITION_TABLE_SIZE)] =
      (ZobristEntry){capture_hash, 42, 4u, 1u};

  int32_t score = 0;
  int32_t is_hit = zobrist_transposition_table_probe(
      transposition_table, TRANSPOSITION_TABLE_SIZE, capture_hash, 3u, &score);
  uint64_t mixed_hash = full_hash ^ occupancy_hash ^ quiet_move_hash ^
                        capture_hash ^ (uint64_t)is_verified ^
                        (uint64_t)(uint32_t)(score + is_hit);
  uint32_t combined_result = (uint32_t)(mixed_hash ^ (mixed_hash >> 32u)) ^
                             (uint32_t)(argv[0][0] == 0);

  return (int)(combined_result & 0x7fu);
}
