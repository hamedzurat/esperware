// @esw loop switch array struct switch_const
#include <stddef.h>
#include <stdint.h>

#define NONTERMINAL_COUNT 10u
#define RULE_COUNT 11u
#define TOKEN_COUNT 11u
#define CHART_CELL_COUNT (TOKEN_COUNT * TOKEN_COUNT)
#define TRIANGULAR_CELL_COUNT (TOKEN_COUNT * (TOKEN_COUNT + 1u) / 2u)
#define PAIR_TABLE_CELL_COUNT (NONTERMINAL_COUNT * NONTERMINAL_COUNT)
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u
#define EXIT_CODE_MASK 0x7fu

struct CnfRule {
  uint8_t left_hand_side;
  uint8_t left_child;
  uint8_t right_child;
};

/*
 * Returns the bitmask of nonterminals that a single token can derive, or 0 for
 * unknown tokens.
 */
uint16_t cyk_term_mask(uint8_t token) {
  switch (token) {
  case 0:
    return (1u << 0) | (1u << 1) | (1u << 9);
  case 1:
    return 1u << 6;
  case 2:
    return 1u << 7;
  case 3:
    return 1u << 4;
  case 4:
    return 1u << 5;
  default:
    return 0u;
  }
}

/*
 * Returns the nonterminal bitmask derived from the two child masks by scanning
 * the rule array.
 */
uint16_t cyk_apply_rules_array(uint16_t left_mask, uint16_t right_mask,
                               const struct CnfRule *rules, size_t rule_count) {
  uint16_t output_mask = 0;

  for (size_t rule_index = 0; rule_index < rule_count; ++rule_index) {
    if ((left_mask & (1u << rules[rule_index].left_child)) &&
        (right_mask & (1u << rules[rule_index].right_child))) {
      output_mask =
          (uint16_t)(output_mask | (1u << rules[rule_index].left_hand_side));
    }
  }

  return output_mask;
}

/*
 * Returns the nonterminal bitmask derived from the two child masks, computed
 * without branches.
 */
uint16_t cyk_apply_rules_branchless(uint16_t left_mask, uint16_t right_mask,
                                    const struct CnfRule *rules,
                                    size_t rule_count) {
  uint32_t output_mask = 0;

  for (size_t rule_index = 0; rule_index < rule_count; ++rule_index) {
    uint32_t left_bit =
        (uint32_t)((left_mask >> rules[rule_index].left_child) & 1u);
    uint32_t right_bit =
        (uint32_t)((right_mask >> rules[rule_index].right_child) & 1u);

    output_mask |= ((left_bit & right_bit) << rules[rule_index].left_hand_side);
  }

  return (uint16_t)output_mask;
}

/*
 * Returns the nonterminal bitmask derived from the two child masks by looking
 * up a pair table.
 */
uint16_t cyk_apply_rules_matrix(uint16_t left_mask, uint16_t right_mask,
                                const uint16_t *pair_table,
                                size_t nonterminal_count) {
  uint16_t output_mask = 0;

  for (size_t left_symbol = 0; left_symbol < nonterminal_count; ++left_symbol) {
    if (!(left_mask & (1u << left_symbol))) {
      continue;
    }

    for (size_t right_symbol = 0; right_symbol < nonterminal_count;
         ++right_symbol) {
      if (right_mask & (1u << right_symbol)) {
        output_mask = (uint16_t)(output_mask |
                                 pair_table[left_symbol * nonterminal_count +
                                            right_symbol]);
      }
    }
  }

  return output_mask;
}

/*
 * Returns the nonterminal bitmask derived from the two child masks using
 * inverse requirement masks.
 */
uint16_t cyk_apply_rules_inverse(uint16_t left_mask, uint16_t right_mask,
                                 const uint16_t *left_requirements,
                                 const uint16_t *right_requirements,
                                 size_t nonterminal_count) {
  uint16_t output_mask = 0;

  for (size_t symbol = 0; symbol < nonterminal_count; ++symbol) {
    if ((left_mask & left_requirements[symbol]) &&
        (right_mask & right_requirements[symbol])) {
      output_mask = (uint16_t)(output_mask | (1u << symbol));
    }
  }

  return output_mask;
}

/*
 * Fills pair_table so that each (left, right) child pair maps to the
 * nonterminals it derives.
 */
void cyk_build_pair_table(const struct CnfRule *rules, size_t rule_count,
                          uint16_t *pair_table, size_t nonterminal_count) {
  for (size_t i = 0; i < nonterminal_count * nonterminal_count; ++i) {
    pair_table[i] = 0;
  }

  for (size_t rule_index = 0; rule_index < rule_count; ++rule_index) {
    size_t pair_index =
        (size_t)rules[rule_index].left_child * nonterminal_count +
        rules[rule_index].right_child;

    pair_table[pair_index] =
        (uint16_t)(pair_table[pair_index] |
                   (1u << rules[rule_index].left_hand_side));
  }
}

/*
 * Runs CYK on a square chart with the rule array and returns 1 if the whole
 * token string is accepted.
 */
uint8_t cyk_fill_square_array(const uint8_t *tokens, size_t token_count,
                              const struct CnfRule *rules, size_t rule_count,
                              uint16_t *chart) {
  for (size_t i = 0; i < token_count * token_count; ++i) {
    chart[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    chart[i * token_count + i] = cyk_term_mask(tokens[i]);
  }

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    for (size_t i = 0; i + span_length <= token_count; ++i) {
      size_t j = i + span_length - 1u;
      uint16_t cell_mask = 0;

      for (size_t k = i; k < j; ++k) {
        cell_mask =
            (uint16_t)(cell_mask |
                       cyk_apply_rules_array(chart[i * token_count + k],
                                             chart[(k + 1u) * token_count + j],
                                             rules, rule_count));
      }

      chart[i * token_count + j] = cell_mask;
    }
  }

  return token_count > 0 ? (uint8_t)(chart[token_count - 1u] & 1u) : 0u;
}

/*
 * Runs CYK on a square chart with the pair table and returns 1 if the whole
 * token string is accepted.
 */
uint8_t cyk_fill_square_matrix(const uint8_t *tokens, size_t token_count,
                               const uint16_t *pair_table,
                               size_t nonterminal_count, uint16_t *chart) {
  for (size_t i = 0; i < token_count * token_count; ++i) {
    chart[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    chart[i * token_count + i] = cyk_term_mask(tokens[i]);
  }

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    for (size_t i = 0; i + span_length <= token_count; ++i) {
      size_t j = i + span_length - 1u;
      uint16_t cell_mask = 0;

      for (size_t k = i; k < j; ++k) {
        cell_mask =
            (uint16_t)(cell_mask |
                       cyk_apply_rules_matrix(chart[i * token_count + k],
                                              chart[(k + 1u) * token_count + j],
                                              pair_table, nonterminal_count));
      }

      chart[i * token_count + j] = cell_mask;
    }
  }

  return token_count > 0 ? (uint8_t)(chart[token_count - 1u] & 1u) : 0u;
}

/*
 * Runs CYK on a square chart with the inverse requirement masks and returns 1
 * if the string is accepted.
 */
uint8_t cyk_fill_square_inverse(const uint8_t *tokens, size_t token_count,
                                const uint16_t *left_requirements,
                                const uint16_t *right_requirements,
                                size_t nonterminal_count, uint16_t *chart) {
  for (size_t i = 0; i < token_count * token_count; ++i) {
    chart[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    chart[i * token_count + i] = cyk_term_mask(tokens[i]);
  }

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    for (size_t i = 0; i + span_length <= token_count; ++i) {
      size_t j = i + span_length - 1u;
      uint16_t cell_mask = 0;

      for (size_t k = i; k < j; ++k) {
        cell_mask =
            (uint16_t)(cell_mask | cyk_apply_rules_inverse(
                                       chart[i * token_count + k],
                                       chart[(k + 1u) * token_count + j],
                                       left_requirements, right_requirements,
                                       nonterminal_count));
      }

      chart[i * token_count + j] = cell_mask;
    }
  }

  return token_count > 0 ? (uint8_t)(chart[token_count - 1u] & 1u) : 0u;
}

/*
 * Runs CYK on a packed triangular chart and returns 1 if the whole token string
 * is accepted.
 */
uint8_t cyk_fill_triangular(const uint8_t *tokens, size_t token_count,
                            const struct CnfRule *rules, size_t rule_count,
                            uint16_t *triangular_chart) {
  size_t total_cells = (token_count * (token_count + 1u)) / 2u;

  for (size_t i = 0; i < total_cells; ++i) {
    triangular_chart[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    triangular_chart[i] = cyk_term_mask(tokens[i]);
  }

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    size_t row = span_length - 1u;
    size_t row_offset = (row * (2u * token_count + 1u - row)) / 2u;

    for (size_t i = 0; i + span_length <= token_count; ++i) {
      uint16_t cell_mask = 0;

      for (size_t left_length = 1; left_length < span_length; ++left_length) {
        size_t right_length = span_length - left_length;
        size_t left_row = left_length - 1u;
        size_t right_row = right_length - 1u;
        size_t left_index =
            (left_row * (2u * token_count + 1u - left_row)) / 2u + i;
        size_t right_index =
            (right_row * (2u * token_count + 1u - right_row)) / 2u +
            (i + left_length);

        cell_mask = (uint16_t)(cell_mask | cyk_apply_rules_branchless(
                                               triangular_chart[left_index],
                                               triangular_chart[right_index],
                                               rules, rule_count));
      }

      triangular_chart[row_offset + i] = cell_mask;
    }
  }

  return token_count > 0 ? (uint8_t)(triangular_chart[total_cells - 1u] & 1u)
                         : 0u;
}

/*
 * Runs CYK on a square chart and skips split points where either child is
 * empty. Returns 1 if the whole token string is accepted.
 */
uint8_t cyk_fill_early_exit(const uint8_t *tokens, size_t token_count,
                            const struct CnfRule *rules, size_t rule_count,
                            uint16_t *chart) {
  for (size_t i = 0; i < token_count * token_count; ++i) {
    chart[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    chart[i * token_count + i] = cyk_term_mask(tokens[i]);
  }

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    for (size_t i = 0; i + span_length <= token_count; ++i) {
      size_t j = i + span_length - 1u;
      uint16_t cell_mask = 0;

      for (size_t k = i; k < j; ++k) {
        uint16_t left_mask = chart[i * token_count + k];
        uint16_t right_mask = chart[(k + 1u) * token_count + j];

        if (left_mask == 0u || right_mask == 0u) {
          continue;
        }

        cell_mask =
            (uint16_t)(cell_mask | cyk_apply_rules_array(left_mask, right_mask,
                                                         rules, rule_count));
      }

      chart[i * token_count + j] = cell_mask;
    }
  }

  return token_count > 0 ? (uint8_t)(chart[token_count - 1u] & 1u) : 0u;
}

/*
 * Runs CYK filling the square chart column by column and returns 1 if the whole
 * token string is accepted.
 */
uint8_t cyk_fill_col_major(const uint8_t *tokens, size_t token_count,
                           const struct CnfRule *rules, size_t rule_count,
                           uint16_t *chart) {
  for (size_t i = 0; i < token_count * token_count; ++i) {
    chart[i] = 0;
  }

  for (size_t j = 0; j < token_count; ++j) {
    chart[j * token_count + j] = cyk_term_mask(tokens[j]);

    for (size_t i = j; i > 0; --i) {
      size_t row = i - 1u;
      uint16_t cell_mask = 0;

      for (size_t k = row; k < j; ++k) {
        uint16_t left_mask = chart[row * token_count + k];
        uint16_t right_mask = chart[(k + 1u) * token_count + j];

        if (left_mask && right_mask) {
          cell_mask = (uint16_t)(cell_mask |
                                 cyk_apply_rules_branchless(
                                     left_mask, right_mask, rules, rule_count));
        }
      }

      chart[row * token_count + j] = cell_mask;
    }
  }

  return token_count > 0 ? (uint8_t)(chart[token_count - 1u] & 1u) : 0u;
}

/*
 * Counts the parses of the token string per nonterminal, modulo 2^16, and
 * returns the count for the start symbol.
 */
uint32_t cyk_count_parses_mod(const uint8_t *tokens, size_t token_count,
                              const struct CnfRule *rules, size_t rule_count,
                              uint32_t *parse_counts) {
  const size_t nonterminal_count = NONTERMINAL_COUNT;

  for (size_t i = 0; i < token_count * token_count * nonterminal_count; ++i) {
    parse_counts[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    uint16_t terminal_mask = cyk_term_mask(tokens[i]);

    for (size_t symbol = 0; symbol < nonterminal_count; ++symbol) {
      size_t cell_index = (i * token_count + i) * nonterminal_count + symbol;

      parse_counts[cell_index] = (uint32_t)((terminal_mask >> symbol) & 1u);
    }
  }

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    for (size_t i = 0; i + span_length <= token_count; ++i) {
      size_t j = i + span_length - 1u;

      for (size_t k = i; k < j; ++k) {
        for (size_t rule_index = 0; rule_index < rule_count; ++rule_index) {
          uint32_t left_ways =
              parse_counts[(i * token_count + k) * nonterminal_count +
                           rules[rule_index].left_child];
          uint32_t right_ways =
              parse_counts[((k + 1u) * token_count + j) * nonterminal_count +
                           rules[rule_index].right_child];
          size_t destination_index = (i * token_count + j) * nonterminal_count +
                                     rules[rule_index].left_hand_side;

          uint32_t product_ways = left_ways * right_ways;

          parse_counts[destination_index] =
              (parse_counts[destination_index] + product_ways) & 0xffffu;
        }
      }
    }
  }

  return token_count > 0 ? parse_counts[(token_count - 1u) * nonterminal_count]
                         : 0u;
}

/*
 * Runs CYK and records the first split point of each cell, then returns an
 * FNV-1a hash of the split points.
 */
uint32_t cyk_extract_split_hash(const uint8_t *tokens, size_t token_count,
                                const struct CnfRule *rules, size_t rule_count,
                                uint16_t *chart, uint8_t *split_points) {
  for (size_t i = 0; i < token_count * token_count; ++i) {
    chart[i] = 0;
    split_points[i] = 0;
  }

  for (size_t i = 0; i < token_count; ++i) {
    chart[i * token_count + i] = cyk_term_mask(tokens[i]);
  }

  uint32_t hash = FNV_OFFSET_BASIS;

  for (size_t span_length = 2; span_length <= token_count; ++span_length) {
    for (size_t i = 0; i + span_length <= token_count; ++i) {
      size_t j = i + span_length - 1u;
      uint16_t cell_mask = 0;

      for (size_t k = i; k < j; ++k) {
        uint16_t added_mask = cyk_apply_rules_array(
            chart[i * token_count + k], chart[(k + 1u) * token_count + j],
            rules, rule_count);

        if (added_mask && split_points[i * token_count + j] == 0u) {
          split_points[i * token_count + j] = (uint8_t)(k + 1u);
        }

        cell_mask = (uint16_t)(cell_mask | added_mask);
      }

      chart[i * token_count + j] = cell_mask;
      hash = (hash ^ split_points[i * token_count + j]) * FNV_PRIME;
    }
  }

  return hash;
}

/*
 * Runs every CYK variant on the same token string.
 * Returns an exit code derived from the combined results.
 */
int main(int argc, char **argv) {
  const struct CnfRule rules[RULE_COUNT] = {
      {0, 0, 2}, {0, 9, 3}, {0, 4, 8}, {1, 9, 3}, {1, 4, 8}, {9, 4, 8},
      {2, 6, 1}, {3, 7, 9}, {8, 0, 5}, {0, 1, 3}, {1, 1, 3}};
  uint16_t pair_table[PAIR_TABLE_CELL_COUNT];

  cyk_build_pair_table(rules, RULE_COUNT, pair_table, NONTERMINAL_COUNT);

  uint16_t left_requirements[NONTERMINAL_COUNT] = {0};
  uint16_t right_requirements[NONTERMINAL_COUNT] = {0};

  for (size_t rule_index = 0; rule_index < RULE_COUNT; ++rule_index) {
    left_requirements[rules[rule_index].left_hand_side] =
        (uint16_t)(left_requirements[rules[rule_index].left_hand_side] |
                   (1u << rules[rule_index].left_child));
    right_requirements[rules[rule_index].left_hand_side] =
        (uint16_t)(right_requirements[rules[rule_index].left_hand_side] |
                   (1u << rules[rule_index].right_child));
  }

  uint8_t tokens[TOKEN_COUNT] = {3, 0, 1, 0, 4, 2, 0, 1, 0, 2, 0};

  if ((argc & 1) == 0) {
    tokens[7] = 2;
  }

  uint16_t chart[CHART_CELL_COUNT];
  uint16_t triangular_chart[TRIANGULAR_CELL_COUNT];
  uint8_t split_points[CHART_CELL_COUNT];
  uint32_t parse_counts[CHART_CELL_COUNT * NONTERMINAL_COUNT];
  uint32_t combined_result =
      cyk_fill_square_array(tokens, TOKEN_COUNT, rules, RULE_COUNT, chart);

  combined_result += cyk_fill_square_matrix(tokens, TOKEN_COUNT, pair_table,
                                            NONTERMINAL_COUNT, chart);
  combined_result +=
      cyk_fill_square_inverse(tokens, TOKEN_COUNT, left_requirements,
                              right_requirements, NONTERMINAL_COUNT, chart);
  combined_result += cyk_fill_triangular(tokens, TOKEN_COUNT, rules, RULE_COUNT,
                                         triangular_chart);
  combined_result +=
      cyk_fill_early_exit(tokens, TOKEN_COUNT, rules, RULE_COUNT, chart);
  combined_result +=
      cyk_fill_col_major(tokens, TOKEN_COUNT, rules, RULE_COUNT, chart);
  combined_result += cyk_count_parses_mod(tokens, TOKEN_COUNT, rules,
                                          RULE_COUNT, parse_counts);
  combined_result += cyk_extract_split_hash(tokens, TOKEN_COUNT, rules,
                                            RULE_COUNT, chart, split_points);

  return (int)(combined_result & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
