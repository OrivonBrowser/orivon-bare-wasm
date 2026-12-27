// flags: -O2 -ffast-math
// a * b + c, where the compiler may make one instruction of it: in vectors written out, and in a loop it makes vectors of.
#include <stdio.h>
typedef float v4 __attribute__((vector_size(16)));
typedef double v2 __attribute__((vector_size(16)));
__attribute__((noinline)) static v4 add4(v4 a, v4 b, v4 c) { return a * b + c; }
__attribute__((noinline)) static v4 take4(v4 a, v4 b, v4 c) { return c - a * b; }
__attribute__((noinline)) static v2 add2(v2 a, v2 b, v2 c) { return a * b + c; }
__attribute__((noinline)) static void loop(float *restrict out, const float *a, const float *b, const float *c, int n) {
  for (int i = 0; i < n; i++) out[i] = a[i] * b[i] + c[i];
}
int main(void) {
  volatile float x = 2;
  v4 a = {x, 3, 4, 5}, b = {10, 10, 10, 10}, c = {1, 2, 3, 4}, r = add4(a, b, c), s = take4(a, b, c);
  v2 d = add2((v2){x, 3}, (v2){10, 10}, (v2){1, 2});
  float out[9], in[3][9];
  for (int i = 0; i < 9; i++) in[0][i] = x + i, in[1][i] = 10, in[2][i] = i + 1;
  loop(out, in[0], in[1], in[2], 9);
  printf("%g %g %g %g\n%g %g %g %g\n%g %g\n", r[0], r[1], r[2], r[3], s[0], s[1], s[2], s[3], d[0], d[1]);
  for (int i = 0; i < 9; i++) printf("%g%c", out[i], i < 8 ? ' ' : '\n');
  return 0;
}
