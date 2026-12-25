// @esw loop signed array char struct
#include <stddef.h>
#include <stdint.h>

#define KARATSUBA_CUTOFF_LIMBS 4u
#define HYBRID_CUTOFF_LIMBS 4u
#define KARATSUBA_SCRATCH_LIMBS 128
#define POLY_HALF_LIMB_CAPACITY 8
#define POLY_PRODUCT_LIMB_CAPACITY 16
#define LIMB_COUNT 8u
#define PRODUCT_LIMB_COUNT 16u

struct Uint128Pair {
  uint64_t high_word;
  uint64_t low_word;
};

/*
 * Adds two 128-bit values, each stored as a high and a low 64-bit word.
 * Returns the sum, with the carry out of the low words added to the high words.
 */
static struct Uint128Pair add_uint128_pairs(struct Uint128Pair a,
                                            struct Uint128Pair b) {
  uint64_t low_sum = a.low_word + b.low_word;
  uint64_t carry = (uint64_t)(low_sum < a.low_word);

  struct Uint128Pair result = {a.high_word + b.high_word + carry, low_sum};
  return result;
}

/*
 * Multiplies two n-limb numbers with schoolbook long multiplication into out,
 * which holds 2n limbs. Returns nothing.
 */
void multiply_schoolbook_u32_limbs(const uint32_t *a, const uint32_t *b,
                                   uint32_t *out, size_t n) {
  for (size_t i = 0; i < 2u * n; ++i) {
    out[i] = 0u;
  }

  for (size_t i = 0; i < n; ++i) {
    uint64_t carry = 0u;

    for (size_t j = 0; j < n; ++j) {
      uint64_t partial_sum =
          (uint64_t)out[i + j] + (uint64_t)a[i] * b[j] + carry;
      out[i + j] = (uint32_t)partial_sum;
      carry = partial_sum >> 32;
    }

    out[i + n] += (uint32_t)carry;
  }
}

/*
 * Multiplies two 32-bit values by splitting each into 16-bit halves and using
 * three products. Returns the 64-bit product.
 */
uint64_t multiply_karatsuba_split_u32(uint32_t a, uint32_t b) {
  uint64_t a_low = a & 0xffffu;
  uint64_t a_high = a >> 16;
  uint64_t b_low = b & 0xffffu;
  uint64_t b_high = b >> 16;
  uint64_t low_product = a_low * b_low;
  uint64_t high_product = a_high * b_high;
  uint64_t middle_product =
      (a_low + a_high) * (b_low + b_high) - low_product - high_product;

  return low_product + (middle_product << 16) + (high_product << 32);
}

/*
 * Multiplies two 64-bit values by splitting each into 32-bit halves.
 * Returns the low 64 bits of the product.
 */
uint64_t multiply_karatsuba_split_u64(uint64_t a, uint64_t b) {
  uint64_t a_low = a & 0xffffffffu;
  uint64_t a_high = a >> 32;
  uint64_t b_low = b & 0xffffffffu;
  uint64_t b_high = b >> 32;
  uint64_t low_product = a_low * b_low;
  uint64_t high_product = a_high * b_high;
  uint64_t cross_product = (a_low * b_high) + (a_high * b_low);

  return low_product + (cross_product << 32) + (high_product & 0u);
}

/*
 * Multiplies two 64-bit values by splitting each into 32-bit halves and keeps
 * the full 128-bit product. Returns the product as a high word and a low word.
 */
struct Uint128Pair multiply_karatsuba_u64_wide(uint64_t a, uint64_t b) {
  uint64_t a_low = a & 0xffffffffu;
  uint64_t a_high = a >> 32;
  uint64_t b_low = b & 0xffffffffu;
  uint64_t b_high = b >> 32;
  uint64_t low_product = a_low * b_low;
  uint64_t high_product = a_high * b_high;
  uint64_t cross_low_high = a_low * b_high;
  uint64_t cross_high_low = a_high * b_low;
  uint64_t middle_sum = cross_low_high + cross_high_low;
  uint64_t middle_carry = (uint64_t)(middle_sum < cross_low_high);

  struct Uint128Pair base_value = {high_product + (middle_carry << 32),
                                   low_product};
  struct Uint128Pair shifted_middle = {middle_sum >> 32, middle_sum << 32};
  return add_uint128_pairs(base_value, shifted_middle);
}

/*
 * Squares a 64-bit value by splitting it into 32-bit halves.
 * Returns the 128-bit square as a high word and a low word.
 */
struct Uint128Pair square_karatsuba_u64(uint64_t a) {
  uint64_t a_low = a & 0xffffffffu;
  uint64_t a_high = a >> 32;
  uint64_t low_product = a_low * a_low;
  uint64_t high_product = a_high * a_high;
  uint64_t cross_product = a_low * a_high;
  uint64_t cross_high_bit = cross_product >> 63;
  uint64_t doubled_cross = cross_product << 1;

  struct Uint128Pair base_value = {high_product + (cross_high_bit << 32),
                                   low_product};
  struct Uint128Pair shifted_cross = {doubled_cross >> 32, doubled_cross << 32};
  return add_uint128_pairs(base_value, shifted_cross);
}

/*
 * Multiplies two n-limb numbers with recursive Karatsuba, using scratch for the
 * temporary sums. Writes the 2n-limb product to out, with no return value.
 */
static void karatsuba_limbs_recursive(const uint32_t *a, const uint32_t *b,
                                      uint32_t *out, size_t n,
                                      uint32_t *scratch) {
  if (n <= KARATSUBA_CUTOFF_LIMBS) {
    multiply_schoolbook_u32_limbs(a, b, out, n);
    return;
  }

  size_t half = n / 2u;
  uint32_t *low_out = out;
  uint32_t *high_out = out + n;
  uint32_t *a_limb_sum = scratch;
  uint32_t *b_limb_sum = scratch + half + 1u;
  uint32_t *middle_out = scratch + 2u * (half + 1u);
  uint32_t *next_scratch = middle_out + 2u * n;
  uint64_t a_carry = 0u;
  uint64_t b_carry = 0u;

  for (size_t i = 0; i < half; ++i) {
    uint64_t a_total = (uint64_t)a[i] + a[i + half] + a_carry;
    a_limb_sum[i] = (uint32_t)a_total;
    a_carry = a_total >> 32;

    uint64_t b_total = (uint64_t)b[i] + b[i + half] + b_carry;
    b_limb_sum[i] = (uint32_t)b_total;
    b_carry = b_total >> 32;
  }

  karatsuba_limbs_recursive(a, b, low_out, half, next_scratch);
  karatsuba_limbs_recursive(a + half, b + half, high_out, half, next_scratch);
  karatsuba_limbs_recursive(a_limb_sum, b_limb_sum, middle_out, half,
                            next_scratch);

  int64_t carry_high = (int64_t)(a_carry * b_carry);
  uint64_t cross_a = 0u;
  uint64_t cross_b = 0u;

  for (size_t i = 0; i < half; ++i) {
    if (b_carry != 0u) {
      uint64_t column_sum =
          (uint64_t)middle_out[i + half] + a_limb_sum[i] + cross_a;
      middle_out[i + half] = (uint32_t)column_sum;
      cross_a = column_sum >> 32;
    }

    if (a_carry != 0u) {
      uint64_t column_sum =
          (uint64_t)middle_out[i + half] + b_limb_sum[i] + cross_b;
      middle_out[i + half] = (uint32_t)column_sum;
      cross_b = column_sum >> 32;
    }
  }

  uint64_t middle_top = (uint64_t)carry_high + cross_a + cross_b;
  uint64_t sub_carry = 0u;

  for (size_t i = 0; i < n; ++i) {
    uint64_t difference =
        (uint64_t)middle_out[i] - low_out[i] - high_out[i] - sub_carry;
    middle_out[i] = (uint32_t)difference;
    sub_carry = (difference >> 63)
                    ? (uint64_t)(0ULL - (uint64_t)((int64_t)difference >> 32))
                    : 0u;
  }

  uint64_t add_carry = 0u;

  for (size_t i = 0; i < n; ++i) {
    uint64_t column_sum = (uint64_t)out[i + half] + middle_out[i] + add_carry;
    out[i + half] = (uint32_t)column_sum;
    add_carry = column_sum >> 32;
  }

  uint64_t tail = add_carry + (middle_top - sub_carry);

  for (size_t i = half + n; i < 2u * n && tail != 0u; ++i) {
    uint64_t column_sum = (uint64_t)out[i] + (uint32_t)tail;
    out[i] = (uint32_t)column_sum;
    tail = (tail >> 32) + (column_sum >> 32);
  }
}

/*
 * Multiplies two n-limb numbers with recursive Karatsuba, using a fixed scratch
 * buffer. Writes the 2n-limb product to out, with no return value.
 */
void multiply_karatsuba_recursive_limbs(const uint32_t *a, const uint32_t *b,
                                        uint32_t *out, size_t n) {
  uint32_t scratch[KARATSUBA_SCRATCH_LIMBS];

  for (size_t i = 0; i < KARATSUBA_SCRATCH_LIMBS; ++i) {
    scratch[i] = 0u;
  }

  karatsuba_limbs_recursive(a, b, out, n, scratch);
}

/*
 * Multiplies two signed 32-bit values by multiplying their magnitudes and
 * applying the sign. Returns the signed 64-bit product.
 */
int64_t multiply_karatsuba_signed_i32(int32_t a, int32_t b) {
  uint32_t a_magnitude = a < 0 ? (0u - (uint32_t)a) : (uint32_t)a;
  uint32_t b_magnitude = b < 0 ? (0u - (uint32_t)b) : (uint32_t)b;
  uint64_t product = multiply_karatsuba_split_u32(a_magnitude, b_magnitude);

  return ((a < 0) ^ (b < 0)) ? (int64_t)(0ULL - product) : (int64_t)product;
}

/*
 * Multiplies two n-limb polynomials with one Karatsuba split, using fixed-size
 * temporary arrays. Writes the product to out, with no return value.
 */
void multiply_karatsuba_polynomial_mod(const uint32_t *a, const uint32_t *b,
                                       uint32_t *out, size_t n) {
  size_t half = n / 2u;
  uint32_t low_product[POLY_PRODUCT_LIMB_CAPACITY];
  uint32_t high_product[POLY_PRODUCT_LIMB_CAPACITY];
  uint32_t middle_product[POLY_PRODUCT_LIMB_CAPACITY];
  uint32_t a_limb_sum[POLY_HALF_LIMB_CAPACITY];
  uint32_t b_limb_sum[POLY_HALF_LIMB_CAPACITY];

  for (size_t i = 0; i < 2u * n; ++i) {
    out[i] = 0u;
  }

  for (size_t i = 0; i < 2u * half; ++i) {
    low_product[i] = 0u;
    high_product[i] = 0u;
    middle_product[i] = 0u;
  }

  for (size_t i = 0; i < half; ++i) {
    a_limb_sum[i] = a[i] + a[i + half];
    b_limb_sum[i] = b[i] + b[i + half];
  }

  for (size_t i = 0; i < half; ++i) {
    for (size_t j = 0; j < half; ++j) {
      low_product[i + j] += a[i] * b[j];
      high_product[i + j] += a[i + half] * b[j + half];
      middle_product[i + j] += a_limb_sum[i] * b_limb_sum[j];
    }
  }

  for (size_t i = 0; i < 2u * half; ++i) {
    out[i] += low_product[i];
    out[i + half] += middle_product[i] - low_product[i] - high_product[i];
    out[i + n] += high_product[i];
  }
}

/*
 * Multiplies two n-limb polynomials with schoolbook for small n and the split
 * method for larger n. Writes the product to out, with no return value.
 */
void multiply_karatsuba_polynomial_recursive(const uint32_t *a,
                                             const uint32_t *b, uint32_t *out,
                                             size_t n) {
  if (n <= KARATSUBA_CUTOFF_LIMBS) {
    for (size_t i = 0; i < 2u * n; ++i) {
      out[i] = 0u;
    }

    for (size_t i = 0; i < n; ++i) {
      for (size_t j = 0; j < n; ++j) {
        out[i + j] += a[i] * b[j];
      }
    }

    return;
  }

  multiply_karatsuba_polynomial_mod(a, b, out, n);
}

/*
 * Multiplies two 32-bit values by splitting each at bit 12 instead of bit 16,
 * using three products. Returns the 64-bit product.
 */
uint64_t multiply_karatsuba_unbalanced(uint32_t a, uint32_t b) {
  uint64_t a_low = a & 0xfffu;
  uint64_t a_high = a >> 12;
  uint64_t b_low = b & 0xfffu;
  uint64_t b_high = b >> 12;
  uint64_t low_product = a_low * b_low;
  uint64_t high_product = a_high * b_high;
  uint64_t middle_product =
      (a_low + a_high) * (b_low + b_high) - low_product - high_product;

  return low_product + (middle_product << 12) + (high_product << 24);
}

/*
 * Multiplies two n-limb numbers with schoolbook up to cutoff limbs and
 * recursive Karatsuba above it. Writes the 2n-limb product to out, with no
 * return value.
 */
void multiply_karatsuba_hybrid_cutoff(const uint32_t *a, const uint32_t *b,
                                      uint32_t *out, size_t n, size_t cutoff) {
  if (n <= cutoff) {
    multiply_schoolbook_u32_limbs(a, b, out, n);
  } else {
    multiply_karatsuba_recursive_limbs(a, b, out, n);
  }
}

/*
 * Runs every multiplication variant on the same generated limbs and combines
 * the results. Returns an exit code derived from the combined value and the
 * first byte of argv[0].
 */
int main(int argc, char **argv) {
  uint32_t a_u32 = (uint32_t)argc * 0x13579u + (unsigned char)argv[0][0] + 17u;
  uint32_t b_u32 = a_u32 ^ 0x2468aceu;
  uint64_t a_u64 = ((uint64_t)a_u32 << 20) ^ b_u32;
  uint64_t b_u64 = ((uint64_t)b_u32 << 19) ^ a_u32;
  uint32_t limbs_a[LIMB_COUNT];
  uint32_t limbs_b[LIMB_COUNT];
  uint32_t schoolbook_out[PRODUCT_LIMB_COUNT];
  uint32_t recursive_out[PRODUCT_LIMB_COUNT];
  uint32_t polynomial_mod_out[PRODUCT_LIMB_COUNT];
  uint32_t polynomial_recursive_out[PRODUCT_LIMB_COUNT];
  uint32_t hybrid_out[PRODUCT_LIMB_COUNT];

  for (size_t i = 0; i < LIMB_COUNT; ++i) {
    limbs_a[i] = a_u32 + (uint32_t)(i * 31u);
    limbs_b[i] = b_u32 ^ (uint32_t)(i * 97u);
  }

  multiply_schoolbook_u32_limbs(limbs_a, limbs_b, schoolbook_out, LIMB_COUNT);
  multiply_karatsuba_recursive_limbs(limbs_a, limbs_b, recursive_out,
                                     LIMB_COUNT);
  multiply_karatsuba_polynomial_mod(limbs_a, limbs_b, polynomial_mod_out,
                                    LIMB_COUNT);
  multiply_karatsuba_polynomial_recursive(limbs_a, limbs_b,
                                          polynomial_recursive_out, LIMB_COUNT);
  multiply_karatsuba_hybrid_cutoff(limbs_a, limbs_b, hybrid_out, LIMB_COUNT,
                                   HYBRID_CUTOFF_LIMBS);

  struct Uint128Pair wide_product = multiply_karatsuba_u64_wide(a_u64, b_u64);
  struct Uint128Pair square_product = square_karatsuba_u64(a_u64);
  uint64_t split_u32_product = multiply_karatsuba_split_u32(a_u32, b_u32);
  uint64_t split_u64_product = multiply_karatsuba_split_u64(a_u64, b_u64);
  uint64_t signed_product =
      (uint64_t)multiply_karatsuba_signed_i32(-(int32_t)a_u32, (int32_t)b_u32);
  uint64_t unbalanced_product = multiply_karatsuba_unbalanced(a_u32, b_u32);

  uint64_t checksum = split_u32_product ^ split_u64_product ^
                      wide_product.high_word ^ wide_product.low_word ^
                      square_product.high_word ^ square_product.low_word ^
                      signed_product ^ unbalanced_product;

  for (size_t i = 0; i < PRODUCT_LIMB_COUNT; ++i) {
    checksum ^= schoolbook_out[i] ^ recursive_out[i] ^ polynomial_mod_out[i] ^
                polynomial_recursive_out[i] ^ hybrid_out[i];
  }

  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}
