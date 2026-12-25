// @esw loop signed array char
#include <stddef.h>
#include <stdint.h>

#define POINT_COUNT 4u
#define MAX_NODE_COUNT 8u
#define NODE_SPACING 2
#define NODE_OFFSET 1
#define VALUE_STRIDE 3
#define VALUE_WEIGHT_OFFSET 2
#define QUERY_BASE 4
#define MULTIPLY_TEST_OPERAND 512
#define DIVIDE_TEST_DIVISOR 3
#define SEED_MASK 0x7
#define QUERY_PARITY_MASK 0x1
#define EXIT_CODE_MASK 0x7fu

static const int64_t LAGRANGE_SCALE = 1024;

/*
 * Multiplies two fixed-point values with the Lagrange scale.
 * Returns the product in fixed-point form.
 */
int64_t lagrange_fixed_point_multiply(int64_t left_value, int64_t right_value) {
  return (left_value * right_value) / LAGRANGE_SCALE;
}

/*
 * Divides a fixed-point value by another value, returning 0 when the divisor is
 * 0. Returns the quotient in fixed-point form.
 */
int64_t lagrange_fixed_point_divide(int64_t numerator, int64_t denominator) {
  if (denominator == 0) {
    return 0;
  }

  return (numerator * LAGRANGE_SCALE) / denominator;
}

/*
 * Computes the Lagrange basis weight for one node at x in fixed-point form.
 * Returns 0 if the basis denominator is 0.
 */
int64_t lagrange_basis_weight(const int64_t *x_values, size_t point_count,
                              size_t basis_index, int64_t x) {
  int64_t numerator = 1;
  int64_t denominator = 1;

  for (size_t j = 0; j < point_count; ++j) {
    if (j == basis_index) {
      continue;
    }

    numerator *= (x - x_values[j]);
    denominator *= (x_values[basis_index] - x_values[j]);
  }

  if (denominator == 0) {
    return 0;
  }

  return (numerator * LAGRANGE_SCALE) / denominator;
}

/*
 * Evaluates the interpolating polynomial at x by multiplying the basis terms
 * directly. Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_naive(const int64_t *x_values, const int64_t *y_values,
                            size_t point_count, int64_t x) {
  int64_t total = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t basis = LAGRANGE_SCALE;

    for (size_t j = 0; j < point_count; ++j) {
      if (j == i) {
        continue;
      }

      int64_t difference = x_values[i] - x_values[j];

      if (difference == 0) {
        return 0;
      }

      basis = (basis * (x - x_values[j])) / difference;
    }

    total += (y_values[i] * basis) / LAGRANGE_SCALE;
  }

  return total;
}

/*
 * Evaluates the interpolating polynomial at x with separate numerator and
 * denominator products. Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_split_prod(const int64_t *x_values,
                                 const int64_t *y_values, size_t point_count,
                                 int64_t x) {
  int64_t total = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t numerator = 1;
    int64_t denominator = 1;

    for (size_t j = 0; j < point_count; ++j) {
      if (j == i) {
        continue;
      }

      numerator *= (x - x_values[j]);
      denominator *= (x_values[i] - x_values[j]);
    }

    if (denominator == 0) {
      return 0;
    }

    total += (y_values[i] * numerator) / denominator;
  }

  return total;
}

/*
 * Evaluates the interpolating polynomial at x by walking the arrays with
 * pointers. Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_pointer_walk(const int64_t *x_values,
                                   const int64_t *y_values, size_t point_count,
                                   int64_t x) {
  const int64_t *x_end = x_values + point_count;
  const int64_t *y_pointer = y_values;
  int64_t total = 0;

  for (const int64_t *x_pointer_i = x_values; x_pointer_i != x_end;
       ++x_pointer_i, ++y_pointer) {
    int64_t numerator = 1;
    int64_t denominator = 1;

    for (const int64_t *x_pointer_j = x_values; x_pointer_j != x_end;
         ++x_pointer_j) {
      if (x_pointer_j == x_pointer_i) {
        continue;
      }

      numerator *= (x - *x_pointer_j);
      denominator *= (*x_pointer_i - *x_pointer_j);
    }

    if (denominator == 0) {
      return 0;
    }

    total += (*y_pointer * numerator) / denominator;
  }

  return total;
}

/*
 * Evaluates the interpolating polynomial at x over a shared common denominator.
 * Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_common_denom(const int64_t *x_values,
                                   const int64_t *y_values, size_t point_count,
                                   int64_t x) {
  int64_t denominators[MAX_NODE_COUNT];
  int64_t common_denominator = 1;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t denominator_value = 1;

    for (size_t j = 0; j < point_count; ++j) {
      if (j != i) {
        denominator_value *= (x_values[i] - x_values[j]);
      }
    }

    if (denominator_value == 0) {
      return 0;
    }

    denominators[i] = denominator_value;

    int64_t gcd_left = common_denominator;
    int64_t gcd_right =
        (denominator_value < 0) ? -denominator_value : denominator_value;

    while (gcd_right != 0) {
      int64_t remainder_value = gcd_left % gcd_right;

      gcd_left = gcd_right;
      gcd_right = remainder_value;
    }

    int64_t absolute_denominator =
        (denominator_value < 0) ? -denominator_value : denominator_value;

    common_denominator = (common_denominator / gcd_left) * absolute_denominator;
  }

  int64_t sum = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t numerator = y_values[i];

    for (size_t j = 0; j < point_count; ++j) {
      if (j != i) {
        numerator *= (x - x_values[j]);
      }
    }

    sum += (numerator * (common_denominator / denominators[i]));
  }

  return sum / common_denominator;
}

/*
 * Evaluates the interpolating polynomial at a grid position for nodes spaced
 * one apart. Returns 0 if two node positions are equal.
 */
int64_t lagrange_eval_uniform_grid(const int64_t *y_values, size_t point_count,
                                   int64_t grid_position) {
  int64_t factorial = 1;

  for (size_t i = 2; i < point_count; ++i) {
    factorial *= (int64_t)i;
  }

  int64_t total = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t numerator = 1;
    int64_t denominator = 1;

    for (size_t j = 0; j < point_count; ++j) {
      if (j == i) {
        continue;
      }

      numerator *= (grid_position - (int64_t)j);
      denominator *= ((int64_t)i - (int64_t)j);
    }

    if (denominator == 0) {
      return 0;
    }

    int64_t scale = factorial / denominator;

    total += (y_values[i] * numerator * scale);
  }

  return total / factorial;
}

/*
 * Computes the barycentric weight of each node in fixed-point form.
 * Writes 0 as the weight of any node whose denominator is 0.
 */
void lagrange_barycentric_weights(const int64_t *x_values, size_t point_count,
                                  int64_t *weights) {
  for (size_t i = 0; i < point_count; ++i) {
    int64_t denominator = 1;

    for (size_t j = 0; j < point_count; ++j) {
      if (j != i) {
        denominator *= (x_values[i] - x_values[j]);
      }
    }

    weights[i] = (denominator == 0)
                     ? 0
                     : (LAGRANGE_SCALE * LAGRANGE_SCALE) / denominator;
  }
}

/*
 * Evaluates the interpolating polynomial at x with the first barycentric form.
 * Returns the node value if x equals a node.
 */
int64_t lagrange_eval_barycentric_first(const int64_t *x_values,
                                        const int64_t *y_values,
                                        const int64_t *weights,
                                        size_t point_count, int64_t x) {
  int64_t node_polynomial = 1;
  int64_t sum = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t difference = x - x_values[i];

    if (difference == 0) {
      return y_values[i];
    }

    node_polynomial *= difference;
  }

  for (size_t i = 0; i < point_count; ++i) {
    int64_t term = (weights[i] * y_values[i]) / (x - x_values[i]);

    sum += term;
  }

  return (node_polynomial * sum) / (LAGRANGE_SCALE * LAGRANGE_SCALE);
}

/*
 * Evaluates the interpolating polynomial at x with the second barycentric form.
 * Returns the node value if x equals a node, or 0 if the weights sum to 0.
 */
int64_t lagrange_eval_barycentric_second(const int64_t *x_values,
                                         const int64_t *y_values,
                                         const int64_t *weights,
                                         size_t point_count, int64_t x) {
  int64_t numerator = 0;
  int64_t denominator = 0;

  for (size_t i = 0; i < point_count; ++i) {
    int64_t difference = x - x_values[i];

    if (difference == 0) {
      return y_values[i];
    }

    int64_t quotient = weights[i] / difference;

    numerator += quotient * y_values[i];
    denominator += quotient;
  }

  return (denominator == 0) ? 0 : numerator / denominator;
}

/*
 * Evaluates the interpolating polynomial at x with Neville's recurrence.
 * Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_neville(const int64_t *x_values, const int64_t *y_values,
                              size_t point_count, int64_t x) {
  int64_t interpolated_values[MAX_NODE_COUNT];

  for (size_t i = 0; i < point_count; ++i) {
    interpolated_values[i] = y_values[i];
  }

  for (size_t distance = 1; distance < point_count; ++distance) {
    for (size_t i = 0; i + distance < point_count; ++i) {
      int64_t denominator = x_values[i + distance] - x_values[i];

      if (denominator == 0) {
        return 0;
      }

      interpolated_values[i] =
          ((x - x_values[i]) * interpolated_values[i + 1] -
           (x - x_values[i + distance]) * interpolated_values[i]) /
          denominator;
    }
  }

  return interpolated_values[0];
}

/*
 * Evaluates the interpolating polynomial at x for exactly three nodes.
 * Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_unrolled_deg2(const int64_t *x_values,
                                    const int64_t *y_values, int64_t x) {
  int64_t x_minus_node_0 = x - x_values[0];
  int64_t x_minus_node_1 = x - x_values[1];
  int64_t x_minus_node_2 = x - x_values[2];
  int64_t basis_denominator_0 =
      (x_values[0] - x_values[1]) * (x_values[0] - x_values[2]);
  int64_t basis_denominator_1 =
      (x_values[1] - x_values[0]) * (x_values[1] - x_values[2]);
  int64_t basis_denominator_2 =
      (x_values[2] - x_values[0]) * (x_values[2] - x_values[1]);

  if (basis_denominator_0 == 0 || basis_denominator_1 == 0 ||
      basis_denominator_2 == 0) {
    return 0;
  }

  return (y_values[0] * x_minus_node_1 * x_minus_node_2) / basis_denominator_0 +
         (y_values[1] * x_minus_node_0 * x_minus_node_2) / basis_denominator_1 +
         (y_values[2] * x_minus_node_0 * x_minus_node_1) / basis_denominator_2;
}

/*
 * Evaluates the interpolating polynomial at x for exactly four nodes.
 * Returns 0 if two x values are equal.
 */
int64_t lagrange_eval_unrolled_deg3(const int64_t *x_values,
                                    const int64_t *y_values, int64_t x) {
  int64_t x_minus_node_0 = x - x_values[0];
  int64_t x_minus_node_1 = x - x_values[1];
  int64_t x_minus_node_2 = x - x_values[2];
  int64_t x_minus_node_3 = x - x_values[3];
  int64_t basis_denominator_0 = (x_values[0] - x_values[1]) *
                                (x_values[0] - x_values[2]) *
                                (x_values[0] - x_values[3]);
  int64_t basis_denominator_1 = (x_values[1] - x_values[0]) *
                                (x_values[1] - x_values[2]) *
                                (x_values[1] - x_values[3]);
  int64_t basis_denominator_2 = (x_values[2] - x_values[0]) *
                                (x_values[2] - x_values[1]) *
                                (x_values[2] - x_values[3]);
  int64_t basis_denominator_3 = (x_values[3] - x_values[0]) *
                                (x_values[3] - x_values[1]) *
                                (x_values[3] - x_values[2]);

  if (basis_denominator_0 == 0 || basis_denominator_1 == 0 ||
      basis_denominator_2 == 0 || basis_denominator_3 == 0) {
    return 0;
  }

  return (y_values[0] * x_minus_node_1 * x_minus_node_2 * x_minus_node_3) /
             basis_denominator_0 +
         (y_values[1] * x_minus_node_0 * x_minus_node_2 * x_minus_node_3) /
             basis_denominator_1 +
         (y_values[2] * x_minus_node_0 * x_minus_node_1 * x_minus_node_3) /
             basis_denominator_2 +
         (y_values[3] * x_minus_node_0 * x_minus_node_1 * x_minus_node_2) /
             basis_denominator_3;
}

/*
 * Evaluates the interpolating polynomial at x with Newton's divided
 * differences, which suits adding one node at a time. Returns 0 if two x values
 * are equal.
 */
int64_t lagrange_eval_newton_divided_difference(const int64_t *x_values,
                                                const int64_t *y_values,
                                                size_t point_count, int64_t x) {
  int64_t coefficients[MAX_NODE_COUNT];

  if (point_count == 0u || point_count > MAX_NODE_COUNT) {
    return 0;
  }

  for (size_t i = 0; i < point_count; ++i) {
    coefficients[i] = y_values[i] * LAGRANGE_SCALE;
  }

  for (size_t level = 1; level < point_count; ++level) {
    for (size_t i = point_count - 1u; i >= level; --i) {
      int64_t span = x_values[i] - x_values[i - level];

      if (span == 0) {
        return 0;
      }

      coefficients[i] = (coefficients[i] - coefficients[i - 1u]) / span;
    }
  }

  int64_t polynomial = coefficients[point_count - 1u];

  for (size_t k = point_count - 1u; k > 0u; --k) {
    polynomial = polynomial * (x - x_values[k - 1u]) + coefficients[k - 1u];
  }

  return polynomial / LAGRANGE_SCALE;
}

/*
 * Runs every Lagrange variant on generated nodes and values.
 * Returns an exit code derived from the accumulated results.
 */
int main(int argc, char **argv) {
  int64_t x_values[POINT_COUNT];
  int64_t y_values[POINT_COUNT];
  int64_t weights[POINT_COUNT];
  int64_t base = (int64_t)(argc & SEED_MASK);

  for (size_t i = 0; i < POINT_COUNT; ++i) {
    x_values[i] = (int64_t)i * NODE_SPACING + NODE_OFFSET;
    y_values[i] =
        (base + (int64_t)i * VALUE_STRIDE) * (int64_t)(i + VALUE_WEIGHT_OFFSET);
  }

  int64_t query_x = QUERY_BASE + (base & QUERY_PARITY_MASK);

  lagrange_barycentric_weights(x_values, POINT_COUNT, weights);

  int64_t accumulated_value = 0;

  accumulated_value +=
      lagrange_fixed_point_multiply(y_values[0], MULTIPLY_TEST_OPERAND);
  accumulated_value +=
      lagrange_fixed_point_divide(y_values[1], DIVIDE_TEST_DIVISOR);
  accumulated_value +=
      lagrange_basis_weight(x_values, POINT_COUNT, 2u, query_x);
  accumulated_value +=
      lagrange_eval_naive(x_values, y_values, POINT_COUNT, query_x);
  accumulated_value +=
      lagrange_eval_split_prod(x_values, y_values, POINT_COUNT, query_x);
  accumulated_value +=
      lagrange_eval_pointer_walk(x_values, y_values, POINT_COUNT, query_x);
  accumulated_value +=
      lagrange_eval_common_denom(x_values, y_values, POINT_COUNT, query_x);
  accumulated_value +=
      lagrange_eval_uniform_grid(y_values, POINT_COUNT, query_x);
  accumulated_value += lagrange_eval_barycentric_first(
      x_values, y_values, weights, POINT_COUNT, query_x);
  accumulated_value += lagrange_eval_barycentric_second(
      x_values, y_values, weights, POINT_COUNT, query_x);
  accumulated_value +=
      lagrange_eval_neville(x_values, y_values, POINT_COUNT, query_x);
  accumulated_value += lagrange_eval_unrolled_deg2(x_values, y_values, query_x);
  accumulated_value += lagrange_eval_unrolled_deg3(x_values, y_values, query_x);

  int64_t newton_divided_difference_value =
      lagrange_eval_newton_divided_difference(x_values, y_values, POINT_COUNT,
                                              query_x);

  uint64_t mixed_value =
      (uint64_t)accumulated_value ^ (uint64_t)(argv[0][0] == 0);

  return (int)((mixed_value ^ (uint64_t)newton_divided_difference_value) &
               EXIT_CODE_MASK);
}
