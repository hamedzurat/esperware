// @esw loop signed array struct
#include <stddef.h>
#include <stdint.h>

#define SERIES_LENGTH 20
#define VALUE_MASK 0x3f
#define VALUE_BIAS 32
#define SAKOE_CHIBA_WINDOW 4
#define LB_KEOGH_WINDOW 3
#define DIGEST_MASK 0xffffu
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  uint32_t cost;
  size_t path_length;
} DtwPath;

/*
 * Fills the cost table with the L1 distance of every pair of values, using the
 * full table. Returns the cost of aligning the last value of each series.
 */
uint32_t compute_dtw_l1_full_table(const int32_t *first_series,
                                   size_t first_length,
                                   const int32_t *second_series,
                                   size_t second_length, uint32_t *cost_table) {
  for (size_t i = 0; i < first_length; ++i) {
    for (size_t j = 0; j < second_length; ++j) {
      int32_t difference = first_series[i] - second_series[j];
      uint32_t absolute_difference = difference < 0
                                         ? (uint32_t)(-(int64_t)difference)
                                         : (uint32_t)difference;

      if (i == 0 && j == 0) {
        cost_table[0] = absolute_difference;
      } else {
        uint32_t best_cost = UINT32_MAX;

        if (i > 0 && cost_table[(i - 1) * second_length + j] < best_cost) {
          best_cost = cost_table[(i - 1) * second_length + j];
        }

        if (j > 0 && cost_table[i * second_length + (j - 1)] < best_cost) {
          best_cost = cost_table[i * second_length + (j - 1)];
        }

        if (i > 0 && j > 0 &&
            cost_table[(i - 1) * second_length + (j - 1)] < best_cost) {
          best_cost = cost_table[(i - 1) * second_length + (j - 1)];
        }

        cost_table[i * second_length + j] = best_cost + absolute_difference;
      }
    }
  }

  return cost_table[(first_length - 1) * second_length + (second_length - 1)];
}

/*
 * Fills the cost table with the squared L2 distance of every pair of values,
 * using the full table. Returns the cost of aligning the last value of each
 * series.
 */
uint64_t compute_dtw_l2_squared_full_table(const int32_t *first_series,
                                           size_t first_length,
                                           const int32_t *second_series,
                                           size_t second_length,
                                           uint64_t *cost_table) {
  for (size_t i = 0; i < first_length; ++i) {
    for (size_t j = 0; j < second_length; ++j) {
      int64_t difference = (int64_t)first_series[i] - (int64_t)second_series[j];
      uint64_t squared_difference = (uint64_t)(difference * difference);

      if (i == 0 && j == 0) {
        cost_table[0] = squared_difference;
      } else {
        uint64_t best_cost = UINT64_MAX;

        if (i > 0 && cost_table[(i - 1) * second_length + j] < best_cost) {
          best_cost = cost_table[(i - 1) * second_length + j];
        }

        if (j > 0 && cost_table[i * second_length + (j - 1)] < best_cost) {
          best_cost = cost_table[i * second_length + (j - 1)];
        }

        if (i > 0 && j > 0 &&
            cost_table[(i - 1) * second_length + (j - 1)] < best_cost) {
          best_cost = cost_table[(i - 1) * second_length + (j - 1)];
        }

        cost_table[i * second_length + j] = best_cost + squared_difference;
      }
    }
  }

  return cost_table[(first_length - 1) * second_length + (second_length - 1)];
}

/*
 * Computes the L1 cost table row by row, reading the absolute differences
 * without a branch on the minimum. Returns the cost of aligning the last value
 * of each series.
 */
uint32_t compute_dtw_l1_branchless_abs(const int32_t *first_series,
                                       size_t first_length,
                                       const int32_t *second_series,
                                       size_t second_length,
                                       uint32_t *cost_table) {
  uint32_t first_cell_difference =
      first_series[0] >= second_series[0]
          ? (uint32_t)(first_series[0] - second_series[0])
          : (uint32_t)(second_series[0] - first_series[0]);

  cost_table[0] = first_cell_difference;

  for (size_t j = 1; j < second_length; ++j) {
    uint32_t absolute_difference =
        first_series[0] >= second_series[j]
            ? (uint32_t)(first_series[0] - second_series[j])
            : (uint32_t)(second_series[j] - first_series[0]);

    cost_table[j] = cost_table[j - 1] + absolute_difference;
  }

  for (size_t i = 1; i < first_length; ++i) {
    uint32_t first_column_difference =
        first_series[i] >= second_series[0]
            ? (uint32_t)(first_series[i] - second_series[0])
            : (uint32_t)(second_series[0] - first_series[i]);

    cost_table[i * second_length] =
        cost_table[(i - 1) * second_length] + first_column_difference;

    for (size_t j = 1; j < second_length; ++j) {
      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);
      uint32_t up_cost = cost_table[(i - 1) * second_length + j];
      uint32_t left_cost = cost_table[i * second_length + (j - 1)];
      uint32_t diagonal_cost = cost_table[(i - 1) * second_length + (j - 1)];
      uint32_t min_up_left = up_cost < left_cost ? up_cost : left_cost;

      cost_table[i * second_length + j] =
          (min_up_left < diagonal_cost ? min_up_left : diagonal_cost) +
          absolute_difference;
    }
  }

  return cost_table[(first_length - 1) * second_length + (second_length - 1)];
}

/*
 * Computes the L1 costs with two rows, swapping them after each row of the
 * first series. Returns the cost of aligning the last value of each series.
 */
uint32_t compute_dtw_l1_two_rows(const int32_t *first_series,
                                 size_t first_length,
                                 const int32_t *second_series,
                                 size_t second_length, uint32_t *previous_row,
                                 uint32_t *current_row) {
  previous_row[0] = first_series[0] >= second_series[0]
                        ? (uint32_t)(first_series[0] - second_series[0])
                        : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t j = 1; j < second_length; ++j) {
    uint32_t absolute_difference =
        first_series[0] >= second_series[j]
            ? (uint32_t)(first_series[0] - second_series[j])
            : (uint32_t)(second_series[j] - first_series[0]);

    previous_row[j] = previous_row[j - 1] + absolute_difference;
  }

  for (size_t i = 1; i < first_length; ++i) {
    uint32_t first_column_difference =
        first_series[i] >= second_series[0]
            ? (uint32_t)(first_series[i] - second_series[0])
            : (uint32_t)(second_series[0] - first_series[i]);

    current_row[0] = previous_row[0] + first_column_difference;

    for (size_t j = 1; j < second_length; ++j) {
      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);
      uint32_t best_cost = previous_row[j - 1];

      if (previous_row[j] < best_cost) {
        best_cost = previous_row[j];
      }

      if (current_row[j - 1] < best_cost) {
        best_cost = current_row[j - 1];
      }

      current_row[j] = best_cost + absolute_difference;
    }

    uint32_t *swapped_row = previous_row;

    previous_row = current_row;
    current_row = swapped_row;
  }

  return previous_row[second_length - 1];
}

/*
 * Computes the L1 costs in a single row, keeping the diagonal value in a local
 * variable. Returns the cost of aligning the last value of each series.
 */
uint32_t compute_dtw_l1_single_row(const int32_t *first_series,
                                   size_t first_length,
                                   const int32_t *second_series,
                                   size_t second_length, uint32_t *row) {
  row[0] = first_series[0] >= second_series[0]
               ? (uint32_t)(first_series[0] - second_series[0])
               : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t j = 1; j < second_length; ++j) {
    uint32_t absolute_difference =
        first_series[0] >= second_series[j]
            ? (uint32_t)(first_series[0] - second_series[j])
            : (uint32_t)(second_series[j] - first_series[0]);

    row[j] = row[j - 1] + absolute_difference;
  }

  for (size_t i = 1; i < first_length; ++i) {
    uint32_t diagonal_cost = row[0];
    uint32_t first_column_difference =
        first_series[i] >= second_series[0]
            ? (uint32_t)(first_series[i] - second_series[0])
            : (uint32_t)(second_series[0] - first_series[i]);

    row[0] = diagonal_cost + first_column_difference;

    for (size_t j = 1; j < second_length; ++j) {
      uint32_t saved_cost = row[j];
      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);
      uint32_t best_cost =
          diagonal_cost < saved_cost ? diagonal_cost : saved_cost;

      best_cost = row[j - 1] < best_cost ? row[j - 1] : best_cost;
      row[j] = best_cost + absolute_difference;
      diagonal_cost = saved_cost;
    }
  }

  return row[second_length - 1];
}

/*
 * Computes the L1 costs inside a Sakoe-Chiba band of the given window around
 * the diagonal. Returns the cost of aligning the last value of each series, or
 * a large value if the band does not reach it.
 */
uint32_t compute_dtw_l1_sakoe_chiba_band(const int32_t *first_series,
                                         size_t first_length,
                                         const int32_t *second_series,
                                         size_t second_length, size_t window,
                                         uint32_t *cost_table) {
  const uint32_t infinite_cost = UINT32_MAX / 2u;

  for (size_t k = 0; k < first_length * second_length; ++k) {
    cost_table[k] = infinite_cost;
  }

  cost_table[0] = first_series[0] >= second_series[0]
                      ? (uint32_t)(first_series[0] - second_series[0])
                      : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t i = 0; i < first_length; ++i) {
    size_t low_column_index = i > window ? i - window : 0;
    size_t high_column_index =
        i + window < second_length - 1 ? i + window : second_length - 1;

    for (size_t j = low_column_index; j <= high_column_index; ++j) {
      if (i == 0 && j == 0) {
        continue;
      }

      uint32_t best_cost = infinite_cost;

      if (i > 0 && cost_table[(i - 1) * second_length + j] < best_cost) {
        best_cost = cost_table[(i - 1) * second_length + j];
      }

      if (j > 0 && cost_table[i * second_length + (j - 1)] < best_cost) {
        best_cost = cost_table[i * second_length + (j - 1)];
      }

      if (i > 0 && j > 0 &&
          cost_table[(i - 1) * second_length + (j - 1)] < best_cost) {
        best_cost = cost_table[(i - 1) * second_length + (j - 1)];
      }

      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);

      cost_table[i * second_length + j] = best_cost < infinite_cost
                                              ? best_cost + absolute_difference
                                              : infinite_cost;
    }
  }

  return cost_table[(first_length - 1) * second_length + (second_length - 1)];
}

/*
 * Computes the L1 costs inside an Itakura parallelogram band around the
 * diagonal. Returns the cost of aligning the last value of each series, or a
 * large value if the band does not reach it.
 */
uint32_t compute_dtw_l1_itakura_band(const int32_t *first_series,
                                     size_t first_length,
                                     const int32_t *second_series,
                                     size_t second_length,
                                     uint32_t *cost_table) {
  const uint32_t infinite_cost = UINT32_MAX / 2u;

  for (size_t k = 0; k < first_length * second_length; ++k) {
    cost_table[k] = infinite_cost;
  }

  cost_table[0] = first_series[0] >= second_series[0]
                      ? (uint32_t)(first_series[0] - second_series[0])
                      : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t i = 0; i < first_length; ++i) {
    for (size_t j = 0; j < second_length; ++j) {
      if (i == 0 && j == 0) {
        continue;
      }

      if (2 * i < j || 2 * j < i ||
          2 * (first_length - 1 - i) < (second_length - 1 - j) ||
          2 * (second_length - 1 - j) < (first_length - 1 - i)) {
        continue;
      }

      uint32_t best_cost = infinite_cost;

      if (i > 0 && cost_table[(i - 1) * second_length + j] < best_cost) {
        best_cost = cost_table[(i - 1) * second_length + j];
      }

      if (j > 0 && cost_table[i * second_length + (j - 1)] < best_cost) {
        best_cost = cost_table[i * second_length + (j - 1)];
      }

      if (i > 0 && j > 0 &&
          cost_table[(i - 1) * second_length + (j - 1)] < best_cost) {
        best_cost = cost_table[(i - 1) * second_length + (j - 1)];
      }

      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);

      cost_table[i * second_length + j] = best_cost < infinite_cost
                                              ? best_cost + absolute_difference
                                              : infinite_cost;
    }
  }

  return cost_table[(first_length - 1) * second_length + (second_length - 1)];
}

/*
 * Computes the L1 costs where a diagonal step costs twice the difference.
 * Returns the cost of aligning the last value of each series.
 */
uint32_t compute_dtw_l1_weighted_step(const int32_t *first_series,
                                      size_t first_length,
                                      const int32_t *second_series,
                                      size_t second_length,
                                      uint32_t *cost_table) {
  cost_table[0] = first_series[0] >= second_series[0]
                      ? (uint32_t)(first_series[0] - second_series[0])
                      : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t j = 1; j < second_length; ++j) {
    uint32_t absolute_difference =
        first_series[0] >= second_series[j]
            ? (uint32_t)(first_series[0] - second_series[j])
            : (uint32_t)(second_series[j] - first_series[0]);

    cost_table[j] = cost_table[j - 1] + absolute_difference;
  }

  for (size_t i = 1; i < first_length; ++i) {
    uint32_t first_column_difference =
        first_series[i] >= second_series[0]
            ? (uint32_t)(first_series[i] - second_series[0])
            : (uint32_t)(second_series[0] - first_series[i]);

    cost_table[i * second_length] =
        cost_table[(i - 1) * second_length] + first_column_difference;

    for (size_t j = 1; j < second_length; ++j) {
      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);
      uint32_t up_cost =
          cost_table[(i - 1) * second_length + j] + absolute_difference;
      uint32_t left_cost =
          cost_table[i * second_length + (j - 1)] + absolute_difference;
      uint32_t diagonal_cost = cost_table[(i - 1) * second_length + (j - 1)] +
                               absolute_difference * 2u;
      uint32_t best_cost = up_cost < left_cost ? up_cost : left_cost;

      cost_table[i * second_length + j] =
          diagonal_cost < best_cost ? diagonal_cost : best_cost;
    }
  }

  return cost_table[(first_length - 1) * second_length + (second_length - 1)];
}

/*
 * Computes the L1 costs one anti-diagonal at a time, rotating three diagonal
 * buffers. Returns the cost of aligning the last value of each series.
 */
uint32_t compute_dtw_l1_antidiagonal(const int32_t *first_series,
                                     size_t first_length,
                                     const int32_t *second_series,
                                     size_t second_length,
                                     uint32_t *older_diagonal,
                                     uint32_t *previous_diagonal,
                                     uint32_t *current_diagonal) {
  older_diagonal[0] = first_series[0] >= second_series[0]
                          ? (uint32_t)(first_series[0] - second_series[0])
                          : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t diagonal_index = 1;
       diagonal_index < first_length + second_length - 1; ++diagonal_index) {
    size_t first_row_index = diagonal_index >= second_length
                                 ? diagonal_index - second_length + 1
                                 : 0;
    size_t last_row_index =
        diagonal_index < first_length ? diagonal_index : first_length - 1;

    for (size_t i = first_row_index; i <= last_row_index; ++i) {
      size_t j = diagonal_index - i;
      uint32_t absolute_difference =
          first_series[i] >= second_series[j]
              ? (uint32_t)(first_series[i] - second_series[j])
              : (uint32_t)(second_series[j] - first_series[i]);
      uint32_t best_cost = UINT32_MAX;

      if (i > 0 && previous_diagonal[i - 1] < best_cost) {
        best_cost = previous_diagonal[i - 1];
      }

      if (j > 0 && previous_diagonal[i] < best_cost) {
        best_cost = previous_diagonal[i];
      }

      if (i > 0 && j > 0 && older_diagonal[i - 1] < best_cost) {
        best_cost = older_diagonal[i - 1];
      }

      current_diagonal[i] = best_cost + absolute_difference;
    }

    uint32_t *swapped_diagonal = older_diagonal;

    older_diagonal = previous_diagonal;
    previous_diagonal = current_diagonal;
    current_diagonal = swapped_diagonal;
  }

  return previous_diagonal[first_length - 1];
}

/*
 * Computes the L1 costs with a pointer to each row, advancing the pointers as
 * the rows are filled. Returns the cost of aligning the last value of each
 * series.
 */
uint32_t compute_dtw_l1_pointer_walk(const int32_t *first_series,
                                     size_t first_length,
                                     const int32_t *second_series,
                                     size_t second_length,
                                     uint32_t *cost_table) {
  uint32_t *previous_row = cost_table;
  uint32_t *current_row = cost_table + second_length;

  previous_row[0] = first_series[0] >= second_series[0]
                        ? (uint32_t)(first_series[0] - second_series[0])
                        : (uint32_t)(second_series[0] - first_series[0]);

  for (size_t j = 1; j < second_length; ++j) {
    previous_row[j] = previous_row[j - 1] +
                      (first_series[0] >= second_series[j]
                           ? (uint32_t)(first_series[0] - second_series[j])
                           : (uint32_t)(second_series[j] - first_series[0]));
  }

  for (size_t i = 1; i < first_length; ++i) {
    int32_t first_value = first_series[i];

    current_row[0] =
        previous_row[0] + (first_value >= second_series[0]
                               ? (uint32_t)(first_value - second_series[0])
                               : (uint32_t)(second_series[0] - first_value));

    for (size_t j = 1; j < second_length; ++j) {
      uint32_t absolute_difference =
          first_value >= second_series[j]
              ? (uint32_t)(first_value - second_series[j])
              : (uint32_t)(second_series[j] - first_value);
      uint32_t best_cost = previous_row[j - 1] < previous_row[j]
                               ? previous_row[j - 1]
                               : previous_row[j];

      best_cost =
          current_row[j - 1] < best_cost ? current_row[j - 1] : best_cost;
      current_row[j] = best_cost + absolute_difference;
    }

    previous_row = current_row;
    current_row += second_length;
  }

  return previous_row[second_length - 1];
}

/*
 * Walks back from the last cell to the first, choosing the cheapest previous
 * cell at each step. Returns the cost of the last cell and the number of cells
 * on the path.
 */
DtwPath trace_back_dtw_path(const uint32_t *cost_table, size_t first_length,
                            size_t second_length) {
  size_t i = first_length - 1;
  size_t j = second_length - 1;
  size_t path_length = 1;

  while (i > 0 || j > 0) {
    if (i == 0) {
      --j;
    } else if (j == 0) {
      --i;
    } else {
      uint32_t diagonal_cost = cost_table[(i - 1) * second_length + (j - 1)];
      uint32_t up_cost = cost_table[(i - 1) * second_length + j];
      uint32_t left_cost = cost_table[i * second_length + (j - 1)];

      if (diagonal_cost <= up_cost && diagonal_cost <= left_cost) {
        --i;
        --j;
      } else if (up_cost <= left_cost) {
        --i;
      } else {
        --j;
      }
    }

    ++path_length;
  }

  return (DtwPath){
      cost_table[(first_length - 1) * second_length + (second_length - 1)],
      path_length};
}

/*
 * Computes the Keogh lower bound of the candidate against the query envelope of
 * the given window. Returns the sum of how far each candidate value lies
 * outside the envelope.
 */
uint32_t compute_keogh_lower_bound(const int32_t *query,
                                   const int32_t *candidate, size_t length,
                                   size_t window) {
  uint32_t lower_bound = 0;

  for (size_t i = 0; i < length; ++i) {
    size_t window_low_index = i > window ? i - window : 0;
    size_t window_high_index =
        i + window < length - 1 ? i + window : length - 1;
    int32_t query_min = query[window_low_index];
    int32_t query_max = query[window_low_index];

    for (size_t window_index = window_low_index + 1;
         window_index <= window_high_index; ++window_index) {
      if (query[window_index] < query_min) {
        query_min = query[window_index];
      }

      if (query[window_index] > query_max) {
        query_max = query[window_index];
      }
    }

    if (candidate[i] > query_max) {
      lower_bound += (uint32_t)(candidate[i] - query_max);
    } else if (candidate[i] < query_min) {
      lower_bound += (uint32_t)(query_min - candidate[i]);
    }
  }

  return lower_bound;
}

/*
 * Computes the L1 cost one row at a time and stops once every cell in a row
 * exceeds the threshold, since no alignment can finish under it then. Returns
 * the cost, or UINT32_MAX if the search was abandoned.
 */
uint32_t compute_dtw_l1_cost_with_early_abandon(const int32_t *first_series,
                                                size_t first_length,
                                                const int32_t *second_series,
                                                size_t second_length,
                                                uint32_t abandon_threshold,
                                                uint32_t *row) {
  if (first_length == 0 || second_length == 0) {
    return 0u;
  }

  for (size_t i = 0; i < first_length; ++i) {
    uint32_t row_minimum = UINT32_MAX;
    uint32_t diagonal_cost = 0u;

    for (size_t j = 0; j < second_length; ++j) {
      int64_t difference = (int64_t)first_series[i] - (int64_t)second_series[j];
      uint32_t absolute_difference =
          (uint32_t)(difference < 0 ? -difference : difference);
      uint32_t up_cost = row[j];
      uint32_t cell_cost;

      if (i == 0 && j == 0) {
        cell_cost = absolute_difference;
      } else if (i == 0) {
        cell_cost = row[j - 1] + absolute_difference;
      } else if (j == 0) {
        cell_cost = up_cost + absolute_difference;
      } else {
        uint32_t best_cost = up_cost;

        if (row[j - 1] < best_cost) {
          best_cost = row[j - 1];
        }

        if (diagonal_cost < best_cost) {
          best_cost = diagonal_cost;
        }

        cell_cost = best_cost + absolute_difference;
      }

      diagonal_cost = up_cost;
      row[j] = cell_cost;

      if (cell_cost < row_minimum) {
        row_minimum = cell_cost;
      }
    }

    if (row_minimum > abandon_threshold) {
      return UINT32_MAX;
    }
  }

  return row[second_length - 1];
}

/*
 * Runs every DTW variant on the same generated series.
 * Returns an exit code derived from the costs and the traceback path.
 */
int main(int argc, char **argv) {
  int32_t first_series[SERIES_LENGTH];
  int32_t second_series[SERIES_LENGTH];
  uint32_t cost_table[SERIES_LENGTH * SERIES_LENGTH];
  uint64_t squared_cost_table[SERIES_LENGTH * SERIES_LENGTH];
  uint32_t scratch_buffer_zero[SERIES_LENGTH];
  uint32_t scratch_buffer_one[SERIES_LENGTH];
  uint32_t scratch_buffer_two[SERIES_LENGTH];
  int32_t seed = argc + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < SERIES_LENGTH; ++i) {
    first_series[i] = ((seed + (int32_t)i * 11) & VALUE_MASK) - VALUE_BIAS;
    second_series[i] = ((seed + (int32_t)i * 7 + 5) & VALUE_MASK) - VALUE_BIAS;
  }

  uint32_t checksum = compute_dtw_l1_full_table(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH, cost_table);

  checksum += (uint32_t)(compute_dtw_l2_squared_full_table(
                             first_series, SERIES_LENGTH, second_series,
                             SERIES_LENGTH, squared_cost_table) &
                         DIGEST_MASK);
  checksum += compute_dtw_l1_branchless_abs(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH, cost_table);
  checksum += compute_dtw_l1_two_rows(first_series, SERIES_LENGTH,
                                      second_series, SERIES_LENGTH,
                                      scratch_buffer_zero, scratch_buffer_one);
  checksum +=
      compute_dtw_l1_single_row(first_series, SERIES_LENGTH, second_series,
                                SERIES_LENGTH, scratch_buffer_zero);
  checksum += compute_dtw_l1_sakoe_chiba_band(first_series, SERIES_LENGTH,
                                              second_series, SERIES_LENGTH,
                                              SAKOE_CHIBA_WINDOW, cost_table);
  checksum += compute_dtw_l1_itakura_band(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH, cost_table);
  checksum += compute_dtw_l1_weighted_step(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH, cost_table);
  checksum += compute_dtw_l1_antidiagonal(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH,
      scratch_buffer_zero, scratch_buffer_one, scratch_buffer_two);
  checksum += compute_dtw_l1_pointer_walk(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH, cost_table);

  DtwPath traceback_path =
      trace_back_dtw_path(cost_table, SERIES_LENGTH, SERIES_LENGTH);

  checksum += traceback_path.cost ^ (uint32_t)traceback_path.path_length;
  checksum += compute_keogh_lower_bound(first_series, second_series,
                                        SERIES_LENGTH, LB_KEOGH_WINDOW);
  uint32_t abandon_threshold = 40u;
  uint32_t early_abandon_cost = compute_dtw_l1_cost_with_early_abandon(
      first_series, SERIES_LENGTH, second_series, SERIES_LENGTH,
      abandon_threshold, scratch_buffer_zero);

  return (int)(((checksum ^ early_abandon_cost) +
                (uint32_t)(unsigned char)argv[0][0]) &
               EXIT_CODE_MASK);
}
