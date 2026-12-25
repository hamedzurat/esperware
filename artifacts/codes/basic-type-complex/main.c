// @esw float char struct
#include <complex.h>
#include <stdint.h>

#define HASH_MULTIPLIER 31u
#define ROUNDING_OFFSET 0.5
#define EXIT_CODE_MASK 0x7fu

typedef struct ManualComplex {
  double real_part;
  double imaginary_part;
} ManualComplex;

/*
 * Multiplies two builtin complex numbers and hashes the rounded-down real and
 * imaginary parts. Returns the hash.
 */
uint32_t multiply_with_builtin_complex(double _Complex left,
                                       double _Complex right) {
  double _Complex product = left * right;

  return (uint32_t)(int32_t)creal(product) * HASH_MULTIPLIER +
         (uint32_t)(int32_t)cimag(product);
}

/*
 * Multiplies two complex numbers written out by hand and hashes the truncated
 * parts. Returns the hash.
 */
uint32_t multiply_with_manual_complex(ManualComplex left, ManualComplex right) {
  ManualComplex product;

  product.real_part = left.real_part * right.real_part -
                      left.imaginary_part * right.imaginary_part;
  product.imaginary_part = left.real_part * right.imaginary_part +
                           left.imaginary_part * right.real_part;
  return (uint32_t)(int32_t)product.real_part * HASH_MULTIPLIER +
         (uint32_t)(int32_t)product.imaginary_part;
}

/*
 * Divides two builtin complex numbers and hashes the rounded parts of the
 * quotient. Returns the hash.
 */
uint32_t divide_with_builtin_complex(double _Complex dividend,
                                     double _Complex divisor) {
  double _Complex quotient = dividend / divisor;

  // Inputs are positive, so adding 0.5 before the cast rounds correctly.
  return (uint32_t)(int32_t)(creal(quotient) + ROUNDING_OFFSET) *
             HASH_MULTIPLIER +
         (uint32_t)(int32_t)(cimag(quotient) + ROUNDING_OFFSET);
}

/*
 * Divides two complex numbers by hand, multiplying by the conjugate of the
 * divisor, and hashes the rounded parts of the quotient. Returns the hash.
 */
uint32_t divide_with_conjugate_manual_complex(ManualComplex dividend,
                                              ManualComplex divisor) {
  double denominator = divisor.real_part * divisor.real_part +
                       divisor.imaginary_part * divisor.imaginary_part;
  double real_numerator = dividend.real_part * divisor.real_part +
                          dividend.imaginary_part * divisor.imaginary_part;
  double imaginary_numerator = dividend.imaginary_part * divisor.real_part -
                               dividend.real_part * divisor.imaginary_part;
  ManualComplex quotient;

  quotient.real_part = real_numerator / denominator;
  quotient.imaginary_part = imaginary_numerator / denominator;
  return (uint32_t)(int32_t)(quotient.real_part + ROUNDING_OFFSET) *
             HASH_MULTIPLIER +
         (uint32_t)(int32_t)(quotient.imaginary_part + ROUNDING_OFFSET);
}

/*
 * Runs every multiply and divide variant on operands generated from the
 * arguments. Returns an exit code derived from the combined hashes.
 */
int main(int argc, char **argv) {
  unsigned seed = (unsigned)argc;

  if (argv[0][0]) {
    seed += (unsigned char)argv[0][0];
  }

  double a_real_part = (double)(seed & 0x7u) + 1.0;
  double a_imaginary_part = (double)((seed >> 3) & 0x7u) + 1.0;
  double b_real_part = (double)((seed >> 6) & 0x3u) + 2.0;
  double b_imaginary_part = (double)((seed >> 8) & 0x3u) + 1.0;
  double quotient_real_part = (double)(seed & 0x3u) + 1.0;
  double quotient_imaginary_part = (double)((seed >> 2) & 0x3u) + 1.0;

  double _Complex complex_a = CMPLX(a_real_part, a_imaginary_part);
  double _Complex complex_b = CMPLX(b_real_part, b_imaginary_part);
  ManualComplex manual_a = {a_real_part, a_imaginary_part};
  ManualComplex manual_b = {b_real_part, b_imaginary_part};

  // Dividend is built as b * q so the exact quotient is q.
  double _Complex complex_dividend =
      complex_b * CMPLX(quotient_real_part, quotient_imaginary_part);
  ManualComplex manual_dividend;

  manual_dividend.real_part = b_real_part * quotient_real_part -
                              b_imaginary_part * quotient_imaginary_part;
  manual_dividend.imaginary_part = b_real_part * quotient_imaginary_part +
                                   b_imaginary_part * quotient_real_part;

  uint32_t total =
      multiply_with_builtin_complex(complex_a, complex_b) +
      multiply_with_manual_complex(manual_a, manual_b) +
      divide_with_builtin_complex(complex_dividend, complex_b) +
      divide_with_conjugate_manual_complex(manual_dividend, manual_b);

  return (int)(total & EXIT_CODE_MASK) + (argv[0][0] == 0);
}
