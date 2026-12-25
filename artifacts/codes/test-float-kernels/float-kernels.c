// @esw loop array float
/* Float and double kernels over arrays, for the SIMD width options. */
#include <stdio.h>
#include <stdlib.h>

#define N 1024

static float fx[N], fy[N];
static double dx[N], dy[N];

void scale_add(float *restrict y, const float *restrict x, float a, int n) {
  for (int i = 0; i < n; i++) {
    y[i] = a * x[i] + y[i];
  }
}

double dot(const double *x, const double *y, int n) {
  double sum = 0;
  for (int i = 0; i < n; i++) {
    sum += x[i] * y[i];
  }
  return sum;
}

void clamp(float *x, float low, float high, int n) {
  for (int i = 0; i < n; i++) {
    x[i] = x[i] < low ? low : x[i] > high ? high : x[i];
  }
}

void smooth(double *restrict out, const double *restrict in, int n) {
  for (int i = 1; i + 1 < n; i++) {
    out[i] = 0.25 * in[i - 1] + 0.5 * in[i] + 0.25 * in[i + 1];
  }
}

int main(int argc, char **argv) {
  int n = argc > 1 ? atoi(argv[1]) % N : N;
  for (int i = 0; i < N; i++) {
    fx[i] = (float)i / (float)(argc + 1);
    fy[i] = (float)(i % 17);
    dx[i] = i * 0.5;
  }
  scale_add(fy, fx, 1.5f, n);
  clamp(fy, 2.0f, 100.0f, n);
  smooth(dy, dx, n);
  printf("%.3f %.3f\n", dot(dx, dy, n), (double)fy[n / 2]);
  return 0;
}
