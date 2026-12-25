// @esw loop switch signed array char struct bits
#include <stddef.h>
#include <stdint.h>

#define CORDIC_ITERATION_COUNT 16u
#define POINT_COUNT 24u
#define EXIT_CODE_MASK 0x7fu

typedef struct {
  int32_t x;
  int32_t y;
} Vec2Q16;

/*
 * Shifts value right by shift_count bits with sign extension, rounding toward
 * negative infinity. Returns the shifted value.
 */
static int32_t shift_right_arithmetic_i32(int32_t value, unsigned shift_count) {
  if (shift_count == 0u) {
    return value;
  }

  if (value >= 0) {
    return (int32_t)((uint32_t)value >> shift_count);
  }

  uint32_t magnitude = 0u - (uint32_t)value;

  return (int32_t)(0u - (((magnitude - 1u) >> shift_count) + 1u));
}

/*
 * Returns the arctangent of 2^-index in Q16.16 radians.
 */
static int32_t lookup_cordic_atan_value(unsigned index) {
  const int32_t atan_table[16] = {51472, 30386, 16055, 8150, 4091, 2047,
                                  1024,  512,   256,   128,  64,   32,
                                  16,    8,     4,     2};

  return atan_table[index & 15u];
}

/*
 * Rotates the vector (x, y) by angle_q16 with a branch on each step.
 * Returns the rotated vector.
 */
Vec2Q16 rotate_vector_with_cordic_branch(int32_t x, int32_t y,
                                         int32_t angle_q16) {
  int32_t residual_angle = angle_q16;

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t delta_x = shift_right_arithmetic_i32(y, i);
    int32_t delta_y = shift_right_arithmetic_i32(x, i);
    int32_t atan_value = lookup_cordic_atan_value(i);

    if (residual_angle >= 0) {
      x -= delta_x;
      y += delta_y;
      residual_angle -= atan_value;
    } else {
      x += delta_x;
      y -= delta_y;
      residual_angle += atan_value;
    }
  }

  Vec2Q16 result = {x, y};
  return result;
}

/*
 * Rotates the vector (x, y) by angle_q16, choosing the direction with a sign
 * mask instead of a branch. Returns the rotated vector.
 */
Vec2Q16 rotate_vector_with_cordic_branchless(int32_t x, int32_t y,
                                             int32_t angle_q16) {
  int32_t residual_angle = angle_q16;

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t delta_x = shift_right_arithmetic_i32(y, i);
    int32_t delta_y = shift_right_arithmetic_i32(x, i);
    int32_t atan_value = lookup_cordic_atan_value(i);
    uint32_t sign_bit = ((uint32_t)residual_angle >> 31u);
    uint32_t negate_mask = 0u - sign_bit;
    int32_t signed_delta_x =
        (int32_t)(((uint32_t)delta_x ^ negate_mask) + sign_bit);
    int32_t signed_delta_y =
        (int32_t)(((uint32_t)delta_y ^ negate_mask) + sign_bit);
    int32_t signed_atan_value =
        (int32_t)(((uint32_t)atan_value ^ negate_mask) + sign_bit);

    x = (int32_t)((uint32_t)x - (uint32_t)signed_delta_x);
    y = (int32_t)((uint32_t)y + (uint32_t)signed_delta_y);
    residual_angle =
        (int32_t)((uint32_t)residual_angle - (uint32_t)signed_atan_value);
  }

  Vec2Q16 result = {x, y};
  return result;
}

/*
 * Rotates the vector (x, y) by angle_q16 with the loop unrolled four iterations
 * at a time. Returns the rotated vector.
 */
Vec2Q16 rotate_vector_with_cordic_unroll4(int32_t x, int32_t y,
                                          int32_t angle_q16) {
  int32_t residual_angle = angle_q16;

  for (unsigned block_start = 0u; block_start < CORDIC_ITERATION_COUNT;
       block_start += 4u) {
    for (unsigned offset_in_block = 0u; offset_in_block < 4u;
         ++offset_in_block) {
      unsigned iteration_index = block_start + offset_in_block;
      int32_t delta_x = shift_right_arithmetic_i32(y, iteration_index);
      int32_t delta_y = shift_right_arithmetic_i32(x, iteration_index);
      int32_t atan_value = lookup_cordic_atan_value(iteration_index);
      int32_t direction = residual_angle >= 0 ? 1 : -1;

      x -= direction * delta_x;
      y += direction * delta_y;
      residual_angle -= direction * atan_value;
    }
  }

  Vec2Q16 result = {x, y};
  return result;
}

/*
 * Returns the sine and cosine of angle_q16 by rotating the unit vector, with
 * the CORDIC gain removed. Returns the rotated vector, with x as cosine and y
 * as sine.
 */
Vec2Q16 compute_cordic_sin_cos_q16(int32_t angle_q16) {
  const int32_t k_inv_q16 = 39797;

  return rotate_vector_with_cordic_branchless(k_inv_q16, 0, angle_q16);
}

/*
 * Returns the magnitude of the vector (x, y) in Q16.16, with the CORDIC gain
 * removed.
 */
int32_t compute_cordic_vector_magnitude_q16(int32_t x, int32_t y) {
  const int32_t k_inv_q16 = 39797;

  if (x < 0) {
    x = -x;
    y = -y;
  }

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t delta_x = shift_right_arithmetic_i32(y, i);
    int32_t delta_y = shift_right_arithmetic_i32(x, i);

    if (y >= 0) {
      x += delta_x;
      y -= delta_y;
    } else {
      x -= delta_x;
      y += delta_y;
    }
  }

  return (int32_t)(((int64_t)x * (int64_t)k_inv_q16) >> 16u);
}

/*
 * Returns the angle of the point (x, y) in Q16.16 radians, in the range [-pi,
 * pi].
 */
int32_t compute_cordic_atan2_q16(int32_t y, int32_t x) {
  const int32_t pi_q16 = 205887;
  int32_t accumulated_angle = 0;

  if (x < 0) {
    x = -x;

    if (y >= 0) {
      y = -y;
      accumulated_angle = pi_q16;
    } else {
      y = -y;
      accumulated_angle = -pi_q16;
    }
  }

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t delta_x = shift_right_arithmetic_i32(y, i);
    int32_t delta_y = shift_right_arithmetic_i32(x, i);
    int32_t atan_value = lookup_cordic_atan_value(i);

    if (y >= 0) {
      x += delta_x;
      y -= delta_y;
      accumulated_angle += atan_value;
    } else {
      x -= delta_x;
      y += delta_y;
      accumulated_angle -= atan_value;
    }
  }

  return accumulated_angle;
}

/*
 * Rotates the hyperbolic vector for angle z_q16 over 15 iterations.
 * Returns the rotated vector.
 */
Vec2Q16 rotate_vector_with_cordic_hyperbolic_q16(int32_t z_q16) {
  /* Iterations 4 and 13 repeat so the hyperbolic rotation converges. */
  const int32_t atanh_table[16] = {0,    36000, 16739, 8235, 4101, 4101,
                                   2049, 1024,  512,   256,  128,  64,
                                   32,   16,    16,    8};
  const unsigned shift_table[16] = {1u, 1u, 2u, 3u,  4u,  4u,  5u,  6u,
                                    7u, 8u, 9u, 10u, 11u, 12u, 13u, 13u};
  int32_t x = 79134;
  int32_t y = 0;
  int32_t residual_angle = z_q16;

  for (unsigned k = 1u; k < CORDIC_ITERATION_COUNT; ++k) {
    unsigned shift_amount = shift_table[k];
    int32_t delta_x = shift_right_arithmetic_i32(y, shift_amount);
    int32_t delta_y = shift_right_arithmetic_i32(x, shift_amount);

    if (residual_angle >= 0) {
      x += delta_x;
      y += delta_y;
      residual_angle -= atanh_table[k];
    } else {
      x -= delta_x;
      y -= delta_y;
      residual_angle += atanh_table[k];
    }
  }

  Vec2Q16 result = {x, y};
  return result;
}

/*
 * Multiplies x by z_q16 in Q16.16 with the linear CORDIC mode.
 * Returns the product.
 */
int32_t multiply_with_cordic_linear_q16(int32_t x, int32_t z_q16) {
  int32_t y = 0;
  int32_t residual_value = z_q16;

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t delta_x = shift_right_arithmetic_i32(x, i);
    int32_t step_size = (int32_t)(65536u >> i);

    if (residual_value >= 0) {
      y += delta_x;
      residual_value -= step_size;
    } else {
      y -= delta_x;
      residual_value += step_size;
    }
  }

  return y;
}

/*
 * Divides y by x in Q16.16 with the linear CORDIC mode.
 * Returns the quotient, or 0 if x is 0.
 */
int32_t divide_with_cordic_linear_q16(int32_t y, int32_t x) {
  if (x == 0) {
    return 0;
  }

  int32_t quotient = 0;

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t delta_x = shift_right_arithmetic_i32(x, i);
    int32_t step_size = (int32_t)(65536u >> i);

    if (y >= 0) {
      y -= delta_x;
      quotient += step_size;
    } else {
      y += delta_x;
      quotient -= step_size;
    }
  }

  return quotient;
}

/*
 * Rotates the vector (x, y) by angle_q16, repeating each iteration twice at
 * half the angle. Returns the rotated vector.
 */
Vec2Q16 rotate_vector_with_cordic_double_iter_q16(int32_t x, int32_t y,
                                                  int32_t angle_q16) {
  int32_t residual_angle = angle_q16;

  for (unsigned i = 0u; i < CORDIC_ITERATION_COUNT; ++i) {
    int32_t atan_value = lookup_cordic_atan_value(i);

    for (unsigned repeat_index = 0u; repeat_index < 2u; ++repeat_index) {
      int32_t delta_x = shift_right_arithmetic_i32(y, i + 1u);
      int32_t delta_y = shift_right_arithmetic_i32(x, i + 1u);

      if (residual_angle >= 0) {
        x -= delta_x;
        y += delta_y;
        residual_angle -= atan_value >> 1;
      } else {
        x += delta_x;
        y -= delta_y;
        residual_angle += atan_value >> 1;
      }
    }
  }

  Vec2Q16 result = {x, y};
  return result;
}

/*
 * Rotates each point by angle_q16 and combines the results into one checksum.
 * Returns the checksum.
 */
int32_t rotate_vectors_with_cordic_batch(const Vec2Q16 *points, size_t count,
                                         int32_t angle_q16) {
  uint32_t accumulated_value = 0u;

  for (size_t i = 0u; i < count; ++i) {
    Vec2Q16 rotated = rotate_vector_with_cordic_branchless(
        points[i].x, points[i].y, angle_q16);

    accumulated_value += (uint32_t)rotated.x ^ ((uint32_t)rotated.y << 1u);
  }

  return (int32_t)accumulated_value;
}

/*
 * Removes a frequency offset from count I/Q samples, where sample i is turned
 * back by a phase of start_phase_q16 + i * step_phase_q16. Writes the corrected
 * samples to output_samples and returns a checksum of them. The phase is
 * wrapped to [-pi, pi] in Q32 and reduced by quadrant, so CORDIC only sees
 * angles within its convergence range.
 */
uint32_t derotate_iq_samples_with_frequency_ramp(const Vec2Q16 *input_samples,
                                                 Vec2Q16 *output_samples,
                                                 size_t count,
                                                 int32_t start_phase_q16,
                                                 int32_t step_phase_q16) {
  const int64_t full_turn_q32 = 26986075409;
  const int64_t half_turn_q32 = full_turn_q32 / 2;
  const int64_t quarter_turn_q32 = full_turn_q32 / 4;
  const int64_t eighth_turn_q32 = full_turn_q32 / 8;
  const int64_t gain_inverse_q16 = 39797;
  int64_t phase_q32 = (int64_t)start_phase_q16 * 65536;
  uint32_t checksum = 0u;

  for (size_t i = 0u; i < count; ++i) {
    int64_t wrapped_phase = phase_q32 % full_turn_q32;

    if (wrapped_phase > half_turn_q32) {
      wrapped_phase -= full_turn_q32;
    } else if (wrapped_phase < -half_turn_q32) {
      wrapped_phase += full_turn_q32;
    }

    int64_t angle_q32 = -wrapped_phase;
    int64_t quadrant =
        angle_q32 >= 0 ? (angle_q32 + eighth_turn_q32) / quarter_turn_q32
                       : -((-angle_q32 + eighth_turn_q32) / quarter_turn_q32);
    int64_t residual_q32 = angle_q32 - quadrant * quarter_turn_q32;
    int64_t residual_q16 = residual_q32 / 65536;
    int32_t x = input_samples[i].x;
    int32_t y = input_samples[i].y;
    int32_t quadrant_x = x;
    int32_t quadrant_y = y;

    switch (quadrant) {
    case 1:
      quadrant_x = (int32_t)(0u - (uint32_t)y);
      quadrant_y = x;
      break;
    case -1:
      quadrant_x = y;
      quadrant_y = (int32_t)(0u - (uint32_t)x);
      break;
    case 2:
    case -2:
      quadrant_x = (int32_t)(0u - (uint32_t)x);
      quadrant_y = (int32_t)(0u - (uint32_t)y);
      break;
    default:
      break;
    }

    Vec2Q16 rotated = rotate_vector_with_cordic_branchless(
        quadrant_x, quadrant_y, (int32_t)residual_q16);

    output_samples[i].x =
        (int32_t)(((int64_t)rotated.x * gain_inverse_q16) / 65536);
    output_samples[i].y =
        (int32_t)(((int64_t)rotated.y * gain_inverse_q16) / 65536);
    checksum = checksum * 31u + (uint32_t)output_samples[i].x +
               (uint32_t)output_samples[i].y;
    phase_q32 = wrapped_phase + (int64_t)step_phase_q16 * 65536;
  }

  return checksum;
}

/*
 * Runs each CORDIC routine on generated inputs.
 * Returns an exit code derived from the mixed results.
 */
int main(int argc, char **argv) {
  Vec2Q16 points[POINT_COUNT];
  int32_t base = argc + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0u; i < POINT_COUNT; ++i) {
    points[i].x = ((base + (int32_t)i * 7) & 63) * 512 + 1024;
    points[i].y = ((base - (int32_t)i * 5) & 63) * 512 - 16384;
  }

  int32_t angle = ((base * 197) & 0x7fff) - 16384;
  Vec2Q16 branch_result =
      rotate_vector_with_cordic_branch(points[0].x, points[0].y, angle);
  Vec2Q16 branchless_result =
      rotate_vector_with_cordic_branchless(points[0].x, points[0].y, angle);
  Vec2Q16 unroll4_result =
      rotate_vector_with_cordic_unroll4(points[0].x, points[0].y, angle);
  Vec2Q16 sin_cos_result = compute_cordic_sin_cos_q16(angle);
  int32_t magnitude_result =
      compute_cordic_vector_magnitude_q16(points[0].x, points[0].y);
  int32_t atan2_result = compute_cordic_atan2_q16(points[0].y, points[0].x);
  Vec2Q16 hyperbolic_result =
      rotate_vector_with_cordic_hyperbolic_q16(angle >> 1);
  int32_t linear_mul_result =
      multiply_with_cordic_linear_q16(points[0].x, angle);
  int32_t linear_div_result =
      divide_with_cordic_linear_q16(points[0].y, points[0].x);
  Vec2Q16 double_iter_result = rotate_vector_with_cordic_double_iter_q16(
      points[0].x, points[0].y, angle);
  int32_t batch_result =
      rotate_vectors_with_cordic_batch(points, POINT_COUNT, angle);
  uint32_t mixed_value =
      (uint32_t)(branch_result.x ^ branch_result.y ^ branchless_result.x ^
                 branchless_result.y ^ unroll4_result.x ^ unroll4_result.y ^
                 sin_cos_result.x ^ sin_cos_result.y ^ magnitude_result ^
                 atan2_result ^ hyperbolic_result.x ^ hyperbolic_result.y ^
                 linear_mul_result ^ linear_div_result ^ double_iter_result.x ^
                 double_iter_result.y ^ batch_result);

  Vec2Q16 derotated_samples[POINT_COUNT];
  uint32_t derotated_checksum = derotate_iq_samples_with_frequency_ramp(
      points, derotated_samples, POINT_COUNT, angle, angle >> 2);

  return (int)((mixed_value ^ derotated_checksum) & EXIT_CODE_MASK) +
         (argv[0][0] == 0);
}
