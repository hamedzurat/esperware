// @esw loop array char struct
#include <stddef.h>
#include <stdint.h>

#define TEA_ROUND_COUNT 32u
#define TEA_BLOCK_COUNT 8u

typedef struct {
  uint32_t first_word;
  uint32_t second_word;
} TeaBlock;

/*
 * Encrypts one block with 32 rounds of TEA.
 * Returns the encrypted block.
 */
TeaBlock tea_encrypt_loop(TeaBlock block, const uint32_t key[4]) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;

  for (uint32_t i = 0u; i < TEA_ROUND_COUNT; ++i) {
    sum += delta;
    block.first_word += ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    block.second_word += ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
  }

  return block;
}

/*
 * Decrypts one block with 32 rounds of TEA.
 * Returns the decrypted block.
 */
TeaBlock tea_decrypt_loop(TeaBlock block, const uint32_t key[4]) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = delta << 5u;

  for (uint32_t i = 0u; i < TEA_ROUND_COUNT; ++i) {
    block.second_word -= ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
    block.first_word -= ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    sum -= delta;
  }

  return block;
}

/*
 * Encrypts one block with TEA, unrolling each loop iteration into four rounds.
 * Returns the encrypted block.
 */
TeaBlock tea_encrypt_unrolled_by_four(TeaBlock block, const uint32_t key[4]) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;

  for (uint32_t i = 0u; i < 8u; ++i) {
    sum += delta;
    block.first_word += ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    block.second_word += ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
    sum += delta;
    block.first_word += ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    block.second_word += ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
    sum += delta;
    block.first_word += ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    block.second_word += ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
    sum += delta;
    block.first_word += ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    block.second_word += ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
  }

  return block;
}

/*
 * Encrypts one block with TEA using the given number of rounds.
 * Returns the encrypted block.
 */
TeaBlock tea_encrypt_rounds(TeaBlock block, const uint32_t key[4],
                            uint32_t round_count) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;

  for (uint32_t i = 0u; i < round_count; ++i) {
    sum += delta;
    block.first_word += ((block.second_word << 4u) + key[0]) ^
                        (block.second_word + sum) ^
                        ((block.second_word >> 5u) + key[1]);
    block.second_word += ((block.first_word << 4u) + key[2]) ^
                         (block.first_word + sum) ^
                         ((block.first_word >> 5u) + key[3]);
  }

  return block;
}

/*
 * Encrypts one block with XTEA using the given number of rounds.
 * Returns the encrypted block.
 */
TeaBlock xtea_encrypt_loop(TeaBlock block, const uint32_t key[4],
                           uint32_t round_count) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;

  for (uint32_t i = 0u; i < round_count; ++i) {
    block.first_word +=
        (((block.second_word << 4u) ^ (block.second_word >> 5u)) +
         block.second_word) ^
        (sum + key[sum & 0x3u]);
    sum += delta;
    block.second_word +=
        (((block.first_word << 4u) ^ (block.first_word >> 5u)) +
         block.first_word) ^
        (sum + key[(sum >> 11u) & 0x3u]);
  }

  return block;
}

/*
 * Decrypts one block with XTEA using the given number of rounds.
 * Returns the decrypted block.
 */
TeaBlock xtea_decrypt_loop(TeaBlock block, const uint32_t key[4],
                           uint32_t round_count) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = delta * round_count;

  for (uint32_t i = 0u; i < round_count; ++i) {
    block.second_word -=
        (((block.first_word << 4u) ^ (block.first_word >> 5u)) +
         block.first_word) ^
        (sum + key[(sum >> 11u) & 0x3u]);
    sum -= delta;
    block.first_word -=
        (((block.second_word << 4u) ^ (block.second_word >> 5u)) +
         block.second_word) ^
        (sum + key[sum & 0x3u]);
  }

  return block;
}

/*
 * Computes the XXTEA mixing function for one word position.
 * Returns the mixed word.
 */
uint32_t xxtea_mx_mix(uint32_t first_word, uint32_t second_word, uint32_t sum,
                      uint32_t block_position, uint32_t key_selector,
                      const uint32_t key[4]) {
  uint32_t mix_shift_term = ((second_word >> 5u) ^ (first_word << 2u)) +
                            ((first_word >> 3u) ^ (second_word << 4u));
  uint32_t mix_key_term =
      (sum ^ first_word) +
      (key[(block_position & 0x3u) ^ key_selector] ^ second_word);

  return mix_shift_term ^ mix_key_term;
}

/*
 * Encrypts blocks in CBC mode, chaining each block to the previous ciphertext.
 */
void tea_cbc_encrypt(const TeaBlock *input_blocks, TeaBlock *output_blocks,
                     size_t block_count, const uint32_t key[4],
                     TeaBlock initial_vector) {
  TeaBlock previous_block = initial_vector;

  for (size_t i = 0; i < block_count; ++i) {
    TeaBlock chained_block = {
        input_blocks[i].first_word ^ previous_block.first_word,
        input_blocks[i].second_word ^ previous_block.second_word,
    };

    previous_block = tea_encrypt_loop(chained_block, key);
    output_blocks[i] = previous_block;
  }
}

/*
 * Encrypts or decrypts blocks in CTR mode by XORing them with encrypted counter
 * blocks.
 */
void tea_ctr_crypt(const TeaBlock *input_blocks, TeaBlock *output_blocks,
                   size_t block_count, const uint32_t key[4], uint32_t nonce,
                   uint32_t counter) {
  for (size_t i = 0; i < block_count; ++i) {
    TeaBlock keystream_block =
        tea_encrypt_loop((TeaBlock){nonce, counter + (uint32_t)i}, key);

    output_blocks[i] = (TeaBlock){
        input_blocks[i].first_word ^ keystream_block.first_word,
        input_blocks[i].second_word ^ keystream_block.second_word,
    };
  }
}

/*
 * Encrypts a pair of words in place through a pointer-based block.
 */
void tea_encrypt_word_pair_by_pointer(uint32_t words[2],
                                      const uint32_t key[4]) {
  TeaBlock encrypted_block =
      tea_encrypt_loop((TeaBlock){words[0], words[1]}, key);

  words[0] = encrypted_block.first_word;
  words[1] = encrypted_block.second_word;
}

/*
 * Encrypts and then decrypts a block with the same key.
 * Returns 1 if the result matches the original block, otherwise 0.
 */
uint32_t tea_roundtrip_match(TeaBlock plain_block, const uint32_t key[4]) {
  TeaBlock cipher_block = tea_encrypt_loop(plain_block, key);
  TeaBlock decrypted_block = tea_decrypt_loop(cipher_block, key);

  return (uint32_t)(decrypted_block.first_word == plain_block.first_word &&
                    decrypted_block.second_word == plain_block.second_word);
}

/*
 * Runs every TEA variant on generated blocks and returns an exit code from
 * their results.
 */
int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t key[4] = {0x01234567u + seed, 0x89abcdefu ^ seed, 0xfedcba98u + seed,
                     0x76543210u ^ (seed << 4u)};
  TeaBlock plain_blocks[TEA_BLOCK_COUNT];
  TeaBlock cbc_blocks[TEA_BLOCK_COUNT];
  TeaBlock ctr_blocks[TEA_BLOCK_COUNT];

  for (size_t i = 0; i < TEA_BLOCK_COUNT; ++i) {
    plain_blocks[i] =
        (TeaBlock){seed + (uint32_t)i * 19u, seed ^ (uint32_t)i * 37u};
  }

  TeaBlock loop_encrypted = tea_encrypt_loop(plain_blocks[0], key);
  TeaBlock unrolled_encrypted =
      tea_encrypt_unrolled_by_four(plain_blocks[0], key);
  TeaBlock loop_decrypted = tea_decrypt_loop(loop_encrypted, key);
  TeaBlock rounds_encrypted = tea_encrypt_rounds(plain_blocks[1], key, 16u);
  TeaBlock xtea_encrypted =
      xtea_encrypt_loop(plain_blocks[2], key, TEA_ROUND_COUNT);
  TeaBlock xtea_decrypted =
      xtea_decrypt_loop(xtea_encrypted, key, TEA_ROUND_COUNT);
  uint32_t xxtea_mix_value =
      xxtea_mx_mix(plain_blocks[0].first_word, plain_blocks[0].second_word,
                   0x9e3779b9u, 1u, 2u, key);

  tea_cbc_encrypt(plain_blocks, cbc_blocks, TEA_BLOCK_COUNT, key,
                  plain_blocks[7]);
  tea_ctr_crypt(plain_blocks, ctr_blocks, TEA_BLOCK_COUNT, key, seed, 0u);

  uint32_t pointer_word_pair[2] = {plain_blocks[3].first_word,
                                   plain_blocks[3].second_word};

  tea_encrypt_word_pair_by_pointer(pointer_word_pair, key);

  uint32_t is_round_trip_ok = tea_roundtrip_match(plain_blocks[4], key);
  uint32_t checksum =
      loop_encrypted.first_word ^ unrolled_encrypted.second_word ^
      loop_decrypted.first_word ^ rounds_encrypted.second_word ^
      xtea_encrypted.first_word ^ xtea_decrypted.second_word ^ xxtea_mix_value ^
      cbc_blocks[7].first_word ^ ctr_blocks[7].second_word ^
      pointer_word_pair[0] ^ pointer_word_pair[1] ^ is_round_trip_ok ^
      (uint32_t)(argv[0][0] == 0);

  return (int)(checksum & 0x7fu);
}
