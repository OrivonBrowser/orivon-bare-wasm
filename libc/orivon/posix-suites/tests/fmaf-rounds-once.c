// fmaf gives x*y+z rounded once, also where the sum in double falls half way between two floats.
// covers: f:fmaf
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

static uint32_t seed = 12345;
static uint32_t next(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static float from(uint32_t bits) { float f; memcpy(&f, &bits, 4); return f; }

int main(void) {
  volatile float t[][3] = {
    { -0x1.26524ep-54f, -0x1.cb7868p+11f, 0x1.d10f5ep-29f },
    { 0x1p-12f, 0x1p-12f, 1.0f }, { 0x1.000002p0f, 0x1.000002p0f, -1.0f },
    { 0x1p-75f, 0x1p-75f, 0x1p-149f }, { 0x1.8p-75f, 0x1p-75f, 0x1p-149f },
    { 0x1.000002p-1f, 0x1p-24f, 1.0f }, { -0x1.000002p-1f, 0x1p-24f, -1.0f },
    { 1.0f, 0x1p-24f, 1.0f }, { 0x1p-60f, 0x1p-60f, 0x1.000002p0f }, { -0x1p-60f, 0x1p-60f, 0x1.000002p0f },
    { 3.0f, 0.1f, -0.3f }, { INFINITY, 1.0f, -1.0f }, { 0x1.fffffep127f, 2.0f, -0x1.fffffep127f },
  };
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) printf("%a\n", (double)fmaf(t[i][0], t[i][1], t[i][2]));
  printf("inf-inf is nan: %d\n", isnan(fmaf(INFINITY, 1.0f, -INFINITY)) != 0);
  /* Operands whose product lands half way next to z, and tiny ones that reach the subnormals. */
  uint64_t sum = 0;
  for (int i = 0; i < 300000; i++) {
    int e = (int)(next() % 60) - 30;
    /* One call a statement: the order of arguments is the compiler's own. */
    int down = i % 4 == 3 ? -130 - (int)(next() % 15) : e;
    float z = ldexpf(from((next() & 0x007fffff) | 0x3f800000), down);
    float x = from((next() & 0x007fffff) | 0x3f800000);
    float y = ldexpf(nextafterf(z, INFINITY) - z, -1) / x * (next() & 1 ? 1 : -1);
    float r = fmaf(x, y, z);
    uint32_t b; memcpy(&b, &r, 4);
    sum = sum * 31 + b;
  }
  printf("300000 triples %016llx\n", (unsigned long long)sum);
  return 0;
}
