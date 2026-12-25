// @esw loop array
#include <stddef.h>
#include <stdint.h>

#define COIN_COUNT 5u
#define BASE_AMOUNT 24u
#define AMOUNT_MASK 0xfu
#define AMOUNT_SLOT_COUNT 41u
#define ROLLING_RING_SIZE 16u
#define HASH_MULTIPLIER 31u
#define EXIT_CODE_MASK 0x7fu

/*
 * Fills the table bottom up, trying every coin at every amount.
 * Returns the fewest coins that make the amount, or amount + 1 if it cannot be
 * made.
 */
uint32_t find_min_coin_count_bottom_up(const uint32_t *coins, size_t coin_count,
                                       uint32_t amount,
                                       uint32_t *minimum_count_table) {
  uint32_t unreachable_count = amount + 1u;

  minimum_count_table[0] = 0;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    uint32_t best_count = unreachable_count;

    for (size_t i = 0; i < coin_count; ++i) {
      if (coins[i] <= current_amount) {
        uint32_t candidate_count =
            minimum_count_table[current_amount - coins[i]] + 1u;

        if (candidate_count < best_count) {
          best_count = candidate_count;
        }
      }
    }

    minimum_count_table[current_amount] = best_count;
  }

  return minimum_count_table[amount];
}

/*
 * Fills the table with one coin value at a time, in the outer loop.
 * Returns the fewest coins that make the amount, or amount + 1 if it cannot be
 * made.
 */
uint32_t
find_min_coin_count_with_coin_outer_loop(const uint32_t *coins,
                                         size_t coin_count, uint32_t amount,
                                         uint32_t *minimum_count_table) {
  uint32_t unreachable_count = amount + 1u;

  minimum_count_table[0] = 0;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    minimum_count_table[current_amount] = unreachable_count;
  }

  for (size_t i = 0; i < coin_count; ++i) {
    uint32_t coin_value = coins[i];

    for (uint32_t current_amount = coin_value; current_amount <= amount;
         ++current_amount) {
      uint32_t candidate_count =
          minimum_count_table[current_amount - coin_value] + 1u;

      if (candidate_count < minimum_count_table[current_amount]) {
        minimum_count_table[current_amount] = candidate_count;
      }
    }
  }

  return minimum_count_table[amount];
}

/*
 * Fills the table with one coin value at a time, picking the smaller count
 * without a branch. Returns the fewest coins that make the amount, or amount +
 * 1 if it cannot be made.
 */
uint32_t find_min_coin_count_branchless(const uint32_t *coins,
                                        size_t coin_count, uint32_t amount,
                                        uint32_t *minimum_count_table) {
  uint32_t unreachable_count = amount + 1u;

  minimum_count_table[0] = 0;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    minimum_count_table[current_amount] = unreachable_count;
  }

  for (size_t i = 0; i < coin_count; ++i) {
    uint32_t coin_value = coins[i];

    for (uint32_t current_amount = coin_value; current_amount <= amount;
         ++current_amount) {
      uint32_t candidate_count =
          minimum_count_table[current_amount - coin_value] + 1u;
      uint32_t existing_count = minimum_count_table[current_amount];

      minimum_count_table[current_amount] =
          candidate_count < existing_count ? candidate_count : existing_count;
    }
  }

  return minimum_count_table[amount];
}

/*
 * Finds the fewest coins for an amount by recursion, storing each result in the
 * memo table. Returns the fewest coins that make the amount, or max_amount + 1
 * if it cannot be made.
 */
uint32_t find_min_coin_count_with_memo_recursion(const uint32_t *coins,
                                                 size_t coin_count,
                                                 uint32_t amount,
                                                 uint32_t max_amount,
                                                 int32_t *memo_table) {
  if (amount == 0) {
    return 0;
  }

  if (memo_table[amount] >= 0) {
    return (uint32_t)memo_table[amount];
  }

  uint32_t best_count = max_amount + 1u;

  for (size_t i = 0; i < coin_count; ++i) {
    if (coins[i] <= amount) {
      uint32_t remaining_count = find_min_coin_count_with_memo_recursion(
          coins, coin_count, amount - coins[i], max_amount, memo_table);

      if (remaining_count + 1u < best_count) {
        best_count = remaining_count + 1u;
      }
    }
  }

  memo_table[amount] = (int32_t)best_count;
  return best_count;
}

/*
 * Searches the amounts breadth first from zero, stopping when the target amount
 * is reached. Returns the fewest coins that make the amount, or amount + 1 if
 * it cannot be made.
 */
uint32_t find_min_coin_count_with_bfs_queue(const uint32_t *coins,
                                            size_t coin_count, uint32_t amount,
                                            uint32_t *distance_table,
                                            uint32_t *amount_queue) {
  uint32_t unreachable_count = amount + 1u;

  for (uint32_t current_amount = 0; current_amount <= amount;
       ++current_amount) {
    distance_table[current_amount] = unreachable_count;
  }

  size_t queue_head = 0;
  size_t queue_tail = 0;

  distance_table[0] = 0;
  amount_queue[queue_tail++] = 0;

  while (queue_head < queue_tail) {
    uint32_t current_amount = amount_queue[queue_head++];

    if (current_amount == amount) {
      return distance_table[current_amount];
    }

    for (size_t i = 0; i < coin_count; ++i) {
      uint32_t next_amount = current_amount + coins[i];

      if (next_amount <= amount &&
          distance_table[next_amount] == unreachable_count) {
        distance_table[next_amount] = distance_table[current_amount] + 1u;
        amount_queue[queue_tail++] = next_amount;
      }
    }
  }

  return unreachable_count;
}

/*
 * Fills the table and records the chosen coin for each amount, then hashes the
 * chosen coins. Returns the hash of the chosen coins XORed with the fewest coin
 * count for the amount.
 */
uint32_t find_min_coin_count_with_reconstruction_hash(
    const uint32_t *coins, size_t coin_count, uint32_t amount,
    uint32_t *minimum_count_table, uint32_t *chosen_coin_table) {
  uint32_t unreachable_count = amount + 1u;

  minimum_count_table[0] = 0;
  chosen_coin_table[0] = 0;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    minimum_count_table[current_amount] = unreachable_count;
    chosen_coin_table[current_amount] = 0;

    for (size_t i = 0; i < coin_count; ++i) {
      if (coins[i] <= current_amount &&
          minimum_count_table[current_amount - coins[i]] + 1u <
              minimum_count_table[current_amount]) {
        minimum_count_table[current_amount] =
            minimum_count_table[current_amount - coins[i]] + 1u;
        chosen_coin_table[current_amount] = coins[i];
      }
    }
  }

  uint32_t choice_hash = 0;
  uint32_t remaining_amount = amount;

  while (remaining_amount > 0 &&
         minimum_count_table[remaining_amount] < unreachable_count &&
         chosen_coin_table[remaining_amount] > 0) {
    choice_hash =
        choice_hash * HASH_MULTIPLIER + chosen_coin_table[remaining_amount];
    remaining_amount -= chosen_coin_table[remaining_amount];
  }

  return choice_hash ^ minimum_count_table[amount];
}

/*
 * Counts the unordered ways to make the amount, modulo 1000000007.
 * Returns the number of ways.
 */
uint64_t count_coin_combinations(const uint32_t *coins, size_t coin_count,
                                 uint32_t amount, uint64_t *ways_table) {
  const uint64_t modulus = 1000000007ULL;

  for (uint32_t current_amount = 0; current_amount <= amount;
       ++current_amount) {
    ways_table[current_amount] = 0;
  }

  ways_table[0] = 1;

  for (size_t i = 0; i < coin_count; ++i) {
    uint32_t coin_value = coins[i];

    for (uint32_t current_amount = coin_value; current_amount <= amount;
         ++current_amount) {
      uint64_t combined_count =
          ways_table[current_amount] + ways_table[current_amount - coin_value];

      ways_table[current_amount] =
          combined_count >= modulus ? combined_count - modulus : combined_count;
    }
  }

  return ways_table[amount];
}

/*
 * Counts the ordered ways to make the amount, modulo 1000000007.
 * Returns the number of ways.
 */
uint64_t count_coin_permutations(const uint32_t *coins, size_t coin_count,
                                 uint32_t amount, uint64_t *ways_table) {
  const uint64_t modulus = 1000000007ULL;

  ways_table[0] = 1;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    uint64_t accumulated_count = 0;

    for (size_t i = 0; i < coin_count; ++i) {
      if (coins[i] <= current_amount) {
        accumulated_count += ways_table[current_amount - coins[i]];

        if (accumulated_count >= modulus) {
          accumulated_count -= modulus;
        }
      }
    }

    ways_table[current_amount] = accumulated_count;
  }

  return ways_table[amount];
}

/*
 * Counts the unordered ways to make the amount with a two dimensional table,
 * modulo 1000000007. Returns the number of ways.
 */
uint64_t count_coin_combinations_with_2d_table(const uint32_t *coins,
                                               size_t coin_count,
                                               uint32_t amount,
                                               uint64_t *ways_table) {
  const uint64_t modulus = 1000000007ULL;
  size_t row_width = (size_t)amount + 1u;

  for (size_t current_amount = 0; current_amount < row_width;
       ++current_amount) {
    ways_table[current_amount] = 0;
  }

  ways_table[0] = 1;

  for (size_t i = 1; i <= coin_count; ++i) {
    uint32_t coin_value = coins[i - 1];

    for (size_t current_amount = 0; current_amount < row_width;
         ++current_amount) {
      uint64_t cell_count = ways_table[(i - 1) * row_width + current_amount];

      if (coin_value <= current_amount) {
        cell_count += ways_table[i * row_width + (current_amount - coin_value)];

        if (cell_count >= modulus) {
          cell_count -= modulus;
        }
      }

      ways_table[i * row_width + current_amount] = cell_count;
    }
  }

  return ways_table[coin_count * row_width + amount];
}

/*
 * Fills the table where each coin value may be used at most its limit of times.
 * Returns the fewest coins that make the amount, or amount + 1 if it cannot be
 * made.
 */
uint32_t find_min_coin_count_with_bounded_coins(const uint32_t *coins,
                                                const uint32_t *coin_limits,
                                                size_t coin_count,
                                                uint32_t amount,
                                                uint32_t *minimum_count_table) {
  uint32_t unreachable_count = amount + 1u;

  minimum_count_table[0] = 0;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    minimum_count_table[current_amount] = unreachable_count;
  }

  for (size_t i = 0; i < coin_count; ++i) {
    uint32_t coin_value = coins[i];
    uint32_t coin_limit = coin_limits[i];

    for (uint32_t current_amount = amount; current_amount >= coin_value;
         --current_amount) {
      for (uint32_t use_count = 1;
           use_count <= coin_limit && use_count * coin_value <= current_amount;
           ++use_count) {
        uint32_t candidate_count =
            minimum_count_table[current_amount - use_count * coin_value] +
            use_count;

        if (candidate_count < minimum_count_table[current_amount]) {
          minimum_count_table[current_amount] = candidate_count;
        }
      }

      if (current_amount == coin_value) {
        break;
      }
    }
  }

  return minimum_count_table[amount];
}

/*
 * Fills a rolling table of ring_size entries, reusing each slot as the amount
 * advances. Returns the fewest coins that make the amount, or amount + 1 if it
 * cannot be made.
 */
uint32_t find_min_coin_count_with_rolling_ring(const uint32_t *coins,
                                               size_t coin_count,
                                               uint32_t amount,
                                               uint32_t *rolling_table,
                                               size_t ring_size) {
  uint32_t unreachable_count = amount + 1u;

  for (size_t i = 0; i < ring_size; ++i) {
    rolling_table[i] = unreachable_count;
  }

  rolling_table[0] = 0;

  for (uint32_t current_amount = 1; current_amount <= amount;
       ++current_amount) {
    uint32_t best_count = unreachable_count;

    for (size_t i = 0; i < coin_count; ++i) {
      if (coins[i] <= current_amount) {
        uint32_t candidate_count =
            rolling_table[(current_amount - coins[i]) % ring_size] + 1u;

        if (candidate_count < best_count) {
          best_count = candidate_count;
        }
      }
    }

    rolling_table[current_amount % ring_size] = best_count;
  }

  return rolling_table[amount % ring_size];
}

/*
 * Takes the largest coins first, without checking that this finds the fewest
 * coins. Returns the number of coins used, or amount + 1 if the amount cannot
 * be paid exactly.
 */
uint32_t find_min_coin_count_with_greedy_sorted_coins(
    const uint32_t *descending_coins, size_t coin_count, uint32_t amount) {
  uint32_t remaining_amount = amount;
  uint32_t used_coin_count = 0;

  for (size_t i = 0; i < coin_count && remaining_amount > 0; ++i) {
    uint32_t coin_use_count = remaining_amount / descending_coins[i];

    used_coin_count += coin_use_count;
    remaining_amount %= descending_coins[i];
  }

  return remaining_amount == 0 ? used_coin_count : amount + 1u;
}

/*
 * Runs every coin change variant on the same amount.
 * Returns an exit code derived from the sum of the results.
 */
int main(int argc, char **argv) {
  uint32_t coins[COIN_COUNT] = {1u, 3u, 4u, 7u, 11u};
  uint32_t descending_coins[COIN_COUNT] = {11u, 7u, 4u, 3u, 1u};
  uint32_t coin_limits[COIN_COUNT] = {3u, 2u, 3u, 2u, 2u};
  uint32_t amount = BASE_AMOUNT + ((uint32_t)argc & AMOUNT_MASK);
  uint32_t minimum_count_table[AMOUNT_SLOT_COUNT];
  uint32_t auxiliary_table[AMOUNT_SLOT_COUNT];
  uint32_t rolling_table[ROLLING_RING_SIZE];
  int32_t memo_table[AMOUNT_SLOT_COUNT];
  uint64_t ways_table[AMOUNT_SLOT_COUNT];
  uint64_t two_dimensional_table[(COIN_COUNT + 1u) * AMOUNT_SLOT_COUNT];

  for (size_t i = 0; i <= amount; ++i) {
    memo_table[i] = -1;
  }

  uint32_t checksum = find_min_coin_count_bottom_up(coins, COIN_COUNT, amount,
                                                    minimum_count_table);

  checksum += find_min_coin_count_with_coin_outer_loop(
      coins, COIN_COUNT, amount, minimum_count_table);
  checksum += find_min_coin_count_branchless(coins, COIN_COUNT, amount,
                                             minimum_count_table);
  checksum += find_min_coin_count_with_memo_recursion(coins, COIN_COUNT, amount,
                                                      amount, memo_table);
  checksum += find_min_coin_count_with_bfs_queue(
      coins, COIN_COUNT, amount, minimum_count_table, auxiliary_table);
  checksum += find_min_coin_count_with_reconstruction_hash(
      coins, COIN_COUNT, amount, minimum_count_table, auxiliary_table);
  checksum += (uint32_t)(count_coin_combinations(coins, COIN_COUNT, amount,
                                                 ways_table) &
                         0xffffu);
  checksum += (uint32_t)(count_coin_permutations(coins, COIN_COUNT, amount,
                                                 ways_table) &
                         0xffffu);
  checksum += (uint32_t)(count_coin_combinations_with_2d_table(
                             coins, COIN_COUNT, amount, two_dimensional_table) &
                         0xffffu);
  checksum += find_min_coin_count_with_bounded_coins(
      coins, coin_limits, COIN_COUNT, amount, minimum_count_table);
  checksum += find_min_coin_count_with_rolling_ring(
      coins, COIN_COUNT, amount, rolling_table, ROLLING_RING_SIZE);
  checksum += find_min_coin_count_with_greedy_sorted_coins(descending_coins,
                                                           COIN_COUNT, amount);

  return (int)((checksum + (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
