// @esw loop array char
#include <stddef.h>
#include <stdint.h>

#define SEQUENCE_LENGTH 36u
#define MAX_TABLE_DIMENSION 49
#define MAX_RECONSTRUCTION_LENGTH 96
#define BAND_WIDTH 8u
#define HASH_MULTIPLIER 31u
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define LCG_MULTIPLIER 1103515245u
#define LCG_INCREMENT 12345u
#define ARGUMENT_COUNT_SEED_MULTIPLIER 53u
#define SYMBOL_MASK 0x3u
#define EXIT_CODE_MASK 0x7fu

/*
 * Returns the smaller of two 32-bit values.
 */
static uint32_t choose_minimum_u32(uint32_t first_value,
                                   uint32_t second_value) {
  return first_value < second_value ? first_value : second_value;
}

/*
 * Returns the smaller of two 32-bit values without a branch.
 */
static uint32_t choose_minimum_u32_branchless(uint32_t first_value,
                                              uint32_t second_value) {
  uint32_t less_mask = 0u - (uint32_t)(second_value < first_value);

  return first_value ^ ((first_value ^ second_value) & less_mask);
}

/*
 * Finds the shortest common supersequence length using a full two-dimensional
 * table. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_two_dimensional_table(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_table[MAX_TABLE_DIMENSION * MAX_TABLE_DIMENSION];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    length_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    length_table[i * row_stride] = (uint32_t)i;
    uint8_t symbol_a = sequence_a[i - 1u];

    for (size_t j = 1u; j <= b_length; ++j) {
      if (symbol_a == sequence_b[j - 1u]) {
        length_table[i * row_stride + j] =
            length_table[(i - 1u) * row_stride + (j - 1u)] + 1u;
      } else {
        uint32_t upper_length = length_table[(i - 1u) * row_stride + j];
        uint32_t left_length = length_table[i * row_stride + (j - 1u)];

        length_table[i * row_stride + j] =
            choose_minimum_u32(upper_length, left_length) + 1u;
      }
    }
  }

  return length_table[a_length * row_stride + b_length];
}

/*
 * Finds the shortest common supersequence length, walking the table rows with
 * pointers. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_pointer_walk(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_table[MAX_TABLE_DIMENSION * MAX_TABLE_DIMENSION];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    length_table[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    const uint32_t *previous_row = length_table + i * row_stride;
    uint32_t *current_row = length_table + (i + 1u) * row_stride;
    *current_row = (uint32_t)(i + 1u);
    uint8_t symbol_a = sequence_a[i];
    const uint8_t *b_ptr = sequence_b;

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t diagonal_length = previous_row[j];
      uint32_t upper_length = previous_row[j + 1u];
      uint32_t left_length = current_row[j];
      uint32_t minimum_length = choose_minimum_u32(upper_length, left_length);
      uint32_t best_length =
          (symbol_a == *b_ptr++) ? diagonal_length : minimum_length;

      current_row[j + 1u] = best_length + 1u;
    }
  }

  return length_table[a_length * row_stride + b_length];
}

/*
 * Finds the shortest common supersequence length, keeping only two rows of the
 * table. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_two_row_rolling(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t first_row[MAX_TABLE_DIMENSION];
  uint32_t second_row[MAX_TABLE_DIMENSION];
  uint32_t *previous_row = first_row;
  uint32_t *current_row = second_row;

  for (size_t j = 0; j <= b_length; ++j) {
    previous_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    current_row[0] = (uint32_t)(i + 1u);
    uint8_t symbol_a = sequence_a[i];

    for (size_t j = 0; j < b_length; ++j) {
      if (symbol_a == sequence_b[j]) {
        current_row[j + 1u] = previous_row[j] + 1u;
      } else {
        current_row[j + 1u] =
            choose_minimum_u32(previous_row[j + 1u], current_row[j]) + 1u;
      }
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[b_length];
}

/*
 * Finds the shortest common supersequence length, keeping a single row and a
 * saved diagonal. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_single_row_diagonal(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_row[MAX_TABLE_DIMENSION];

  for (size_t j = 0; j <= b_length; ++j) {
    length_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t diagonal_length = length_row[0];

    length_row[0] = (uint32_t)(i + 1u);
    uint8_t symbol_a = sequence_a[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t upper_length = length_row[j + 1u];
      uint32_t next_length;

      if (symbol_a == sequence_b[j]) {
        next_length = diagonal_length + 1u;
      } else {
        next_length = choose_minimum_u32(upper_length, length_row[j]) + 1u;
      }

      diagonal_length = upper_length;
      length_row[j + 1u] = next_length;
    }
  }

  return length_row[b_length];
}

/*
 * Finds the shortest common supersequence length, choosing minimums with
 * branchless masks. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_branchless_minimum_update(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_row[MAX_TABLE_DIMENSION];

  for (size_t j = 0; j <= b_length; ++j) {
    length_row[j] = (uint32_t)j;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t diagonal_length = length_row[0];

    length_row[0] = (uint32_t)(i + 1u);
    uint8_t symbol_a = sequence_a[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t upper_length = length_row[j + 1u];
      uint32_t minimum_length =
          choose_minimum_u32_branchless(upper_length, length_row[j]);
      uint32_t equal_mask = 0u - (uint32_t)(symbol_a == sequence_b[j]);
      uint32_t next_length =
          (minimum_length ^ ((minimum_length ^ diagonal_length) & equal_mask)) +
          1u;

      diagonal_length = upper_length;
      length_row[j + 1u] = next_length;
    }
  }

  return length_row[b_length];
}

/*
 * Finds the shortest common supersequence length using the longest common
 * subsequence identity. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_via_lcs_identity(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_row[MAX_TABLE_DIMENSION];

  for (size_t j = 0; j <= b_length; ++j) {
    length_row[j] = 0u;
  }

  for (size_t i = 0; i < a_length; ++i) {
    uint32_t diagonal_length = 0u;
    uint8_t symbol_a = sequence_a[i];

    for (size_t j = 0; j < b_length; ++j) {
      uint32_t upper_length = length_row[j + 1u];
      uint32_t best_length =
          upper_length > length_row[j] ? upper_length : length_row[j];

      if (symbol_a == sequence_b[j]) {
        best_length = diagonal_length + 1u;
      }

      diagonal_length = upper_length;
      length_row[j + 1u] = best_length;
    }
  }

  return (uint32_t)(a_length + b_length) - length_row[b_length];
}

/*
 * Finds the shortest common supersequence length, filling the table one column
 * at a time. Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_column_major_outer_loop(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_column[MAX_TABLE_DIMENSION];

  for (size_t i = 0; i <= a_length; ++i) {
    length_column[i] = (uint32_t)i;
  }

  for (size_t j = 0; j < b_length; ++j) {
    uint32_t diagonal_length = length_column[0];

    length_column[0] = (uint32_t)(j + 1u);
    uint8_t symbol_b = sequence_b[j];

    for (size_t i = 0; i < a_length; ++i) {
      uint32_t left_length = length_column[i + 1u];
      uint32_t next_length;

      if (sequence_a[i] == symbol_b) {
        next_length = diagonal_length + 1u;
      } else {
        next_length = choose_minimum_u32(left_length, length_column[i]) + 1u;
      }

      diagonal_length = left_length;
      length_column[i + 1u] = next_length;
    }
  }

  return length_column[a_length];
}

/*
 * Finds the shortest common supersequence length, only filling cells within a
 * band around the diagonal. Returns the length of the supersequence, or a very
 * large value if the band misses the corner.
 */
uint32_t find_shortest_common_supersequence_with_banded_window(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length, size_t band_width) {
  const uint32_t infinite_length = 1000000u;
  uint32_t length_table[MAX_TABLE_DIMENSION * MAX_TABLE_DIMENSION];
  size_t row_stride = b_length + 1u;

  for (size_t i = 0; i <= a_length; ++i) {
    for (size_t j = 0; j <= b_length; ++j) {
      length_table[i * row_stride + j] = infinite_length;
    }
  }

  length_table[0] = 0u;

  for (size_t j = 1u; j <= b_length && j <= band_width; ++j) {
    length_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    if (i <= band_width) {
      length_table[i * row_stride] = (uint32_t)i;
    }

    size_t low_column = i > band_width ? i - band_width : 1u;
    size_t high_column = i + band_width < b_length ? i + band_width : b_length;
    uint8_t symbol_a = sequence_a[i - 1u];

    for (size_t j = low_column; j <= high_column; ++j) {
      if (symbol_a == sequence_b[j - 1u]) {
        length_table[i * row_stride + j] =
            length_table[(i - 1u) * row_stride + (j - 1u)] + 1u;
      } else {
        length_table[i * row_stride + j] =
            choose_minimum_u32(length_table[(i - 1u) * row_stride + j],
                               length_table[i * row_stride + (j - 1u)]) +
            1u;
      }
    }
  }

  return length_table[a_length * row_stride + b_length];
}

/*
 * Reconstructs one shortest common supersequence and returns an FNV-style hash
 * of it. Returns the hash of the reconstructed supersequence.
 */
uint32_t find_shortest_common_supersequence_reconstruction_hash(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_table[MAX_TABLE_DIMENSION * MAX_TABLE_DIMENSION];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    length_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    length_table[i * row_stride] = (uint32_t)i;

    for (size_t j = 1u; j <= b_length; ++j) {
      if (sequence_a[i - 1u] == sequence_b[j - 1u]) {
        length_table[i * row_stride + j] =
            length_table[(i - 1u) * row_stride + (j - 1u)] + 1u;
      } else {
        length_table[i * row_stride + j] =
            choose_minimum_u32(length_table[(i - 1u) * row_stride + j],
                               length_table[i * row_stride + (j - 1u)]) +
            1u;
      }
    }
  }

  uint8_t reversed_symbols[MAX_RECONSTRUCTION_LENGTH];
  size_t reversed_count = 0u;
  size_t a_index = a_length;
  size_t b_index = b_length;

  while (a_index > 0u && b_index > 0u) {
    uint8_t symbol_a = sequence_a[a_index - 1u];
    uint8_t symbol_b = sequence_b[b_index - 1u];

    if (symbol_a == symbol_b) {
      reversed_symbols[reversed_count++] = symbol_a;
      --a_index;
      --b_index;
    } else if (length_table[(a_index - 1u) * row_stride + b_index] <=
               length_table[a_index * row_stride + (b_index - 1u)]) {
      reversed_symbols[reversed_count++] = symbol_a;
      --a_index;
    } else {
      reversed_symbols[reversed_count++] = symbol_b;
      --b_index;
    }
  }

  while (a_index > 0u) {
    reversed_symbols[reversed_count++] = sequence_a[--a_index];
  }

  while (b_index > 0u) {
    reversed_symbols[reversed_count++] = sequence_b[--b_index];
  }

  uint32_t hash = (uint32_t)reversed_count;

  for (size_t k = reversed_count; k > 0u; --k) {
    hash = hash * HASH_MULTIPLIER + reversed_symbols[k - 1u];
  }

  return hash;
}

/*
 * Computes one memoized cell of the shortest common supersequence length table.
 * Returns the length of the supersequence for the two prefixes.
 */
static uint32_t find_shortest_common_supersequence_memo_step(
    const uint8_t *sequence_a, const uint8_t *sequence_b, size_t a_index,
    size_t b_index, size_t row_stride, uint32_t *memo) {
  if (a_index == 0u) {
    return (uint32_t)b_index;
  }

  if (b_index == 0u) {
    return (uint32_t)a_index;
  }

  uint32_t *memo_cell = &memo[a_index * row_stride + b_index];

  if (*memo_cell != UINT32_MAX) {
    return *memo_cell;
  }

  if (sequence_a[a_index - 1u] == sequence_b[b_index - 1u]) {
    *memo_cell = find_shortest_common_supersequence_memo_step(
                     sequence_a, sequence_b, a_index - 1u, b_index - 1u,
                     row_stride, memo) +
                 1u;
  } else {
    uint32_t take_a_length = find_shortest_common_supersequence_memo_step(
        sequence_a, sequence_b, a_index - 1u, b_index, row_stride, memo);
    uint32_t take_b_length = find_shortest_common_supersequence_memo_step(
        sequence_a, sequence_b, a_index, b_index - 1u, row_stride, memo);

    *memo_cell = choose_minimum_u32(take_a_length, take_b_length) + 1u;
  }

  return *memo_cell;
}

/*
 * Finds the shortest common supersequence length with a memoized recursion.
 * Returns the length of the supersequence.
 */
uint32_t find_shortest_common_supersequence_with_memo_recursion(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t memo_table[MAX_TABLE_DIMENSION * MAX_TABLE_DIMENSION];
  size_t row_stride = b_length + 1u;

  for (size_t k = 0; k < (a_length + 1u) * row_stride; ++k) {
    memo_table[k] = UINT32_MAX;
  }

  return find_shortest_common_supersequence_memo_step(
      sequence_a, sequence_b, a_length, b_length, row_stride, memo_table);
}

/*
 * Reconstructs the lexicographically smallest shortest common supersequence and
 * returns an FNV-1a hash of it. Returns the hash of the reconstructed
 * supersequence.
 */
uint32_t
find_shortest_common_supersequence_lexicographic_minimum_reconstruction_hash(
    const uint8_t *sequence_a, size_t a_length, const uint8_t *sequence_b,
    size_t b_length) {
  uint32_t length_table[MAX_TABLE_DIMENSION * MAX_TABLE_DIMENSION];
  size_t row_stride = b_length + 1u;

  for (size_t j = 0; j <= b_length; ++j) {
    length_table[j] = (uint32_t)j;
  }

  for (size_t i = 1u; i <= a_length; ++i) {
    length_table[i * row_stride] = (uint32_t)i;

    for (size_t j = 1u; j <= b_length; ++j) {
      if (sequence_a[i - 1u] == sequence_b[j - 1u]) {
        length_table[i * row_stride + j] =
            length_table[(i - 1u) * row_stride + (j - 1u)] + 1u;
      } else {
        length_table[i * row_stride + j] =
            choose_minimum_u32(length_table[(i - 1u) * row_stride + j],
                               length_table[i * row_stride + (j - 1u)]) +
            1u;
      }
    }
  }

  uint8_t reversed_symbols[MAX_RECONSTRUCTION_LENGTH];
  size_t reversed_count = 0u;
  size_t a_index = a_length;
  size_t b_index = b_length;

  while (a_index > 0u && b_index > 0u) {
    uint8_t symbol_a = sequence_a[a_index - 1u];
    uint8_t symbol_b = sequence_b[b_index - 1u];

    if (symbol_a == symbol_b) {
      reversed_symbols[reversed_count++] = sequence_a[--a_index];
      --b_index;
    } else {
      uint32_t upper_length =
          length_table[(a_index - 1u) * row_stride + b_index];
      uint32_t left_length =
          length_table[a_index * row_stride + (b_index - 1u)];

      if (upper_length < left_length ||
          (upper_length == left_length && symbol_a <= symbol_b)) {
        reversed_symbols[reversed_count++] = sequence_a[--a_index];
      } else {
        reversed_symbols[reversed_count++] = sequence_b[--b_index];
      }
    }
  }

  while (a_index > 0u) {
    reversed_symbols[reversed_count++] = sequence_a[--a_index];
  }

  while (b_index > 0u) {
    reversed_symbols[reversed_count++] = sequence_b[--b_index];
  }

  uint32_t hash = FNV_OFFSET_BASIS;

  for (size_t k = reversed_count; k > 0u; --k) {
    hash ^= reversed_symbols[k - 1u];
    hash *= FNV_PRIME;
  }

  return hash;
}

int main(int argc, char **argv) {
  uint8_t sequence_a[SEQUENCE_LENGTH];
  uint8_t sequence_b[SEQUENCE_LENGTH];
  uint32_t seed = (uint32_t)argc * ARGUMENT_COUNT_SEED_MULTIPLIER +
                  (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SEQUENCE_LENGTH; ++i) {
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    sequence_a[i] = (uint8_t)((seed >> 16u) & SYMBOL_MASK);
    seed = seed * LCG_MULTIPLIER + LCG_INCREMENT;
    sequence_b[i] = (uint8_t)((seed >> 16u) & SYMBOL_MASK);
  }

  uint32_t total_length = 0u;

  total_length += find_shortest_common_supersequence_with_two_dimensional_table(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length += find_shortest_common_supersequence_with_pointer_walk(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length += find_shortest_common_supersequence_with_two_row_rolling(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length += find_shortest_common_supersequence_with_single_row_diagonal(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length +=
      find_shortest_common_supersequence_with_branchless_minimum_update(
          sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length += find_shortest_common_supersequence_via_lcs_identity(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length +=
      find_shortest_common_supersequence_with_column_major_outer_loop(
          sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length += find_shortest_common_supersequence_with_banded_window(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH, BAND_WIDTH);
  total_length += find_shortest_common_supersequence_reconstruction_hash(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length += find_shortest_common_supersequence_with_memo_recursion(
      sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);
  total_length +=
      find_shortest_common_supersequence_lexicographic_minimum_reconstruction_hash(
          sequence_a, SEQUENCE_LENGTH, sequence_b, SEQUENCE_LENGTH);

  return (int)((total_length + (uint32_t)(argv[0][0] == 0)) & EXIT_CODE_MASK);
}
