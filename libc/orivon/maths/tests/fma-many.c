// fma and fmaf rounded once: ten million triples each, most of them where a second rounding, a lost sign or a result too
// small to hold shows, as one number for each kind; and the edges by name.
// native: -ffp-contract=off -fno-builtin
// wasm: -ffp-contract=off -fno-builtin
// limit: 120
// covers: f:fma f:fmaf
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint64_t state = 88172645463325252u, sum;
static uint64_t next(void) { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state * 2685821657736338717u; }
static double d(uint64_t i) { double f; memcpy(&f, &i, 8); return f; }
static uint64_t bits(double f) { uint64_t i; if (f != f) return 0x7ff8000000000000u; memcpy(&i, &f, 8); return i; }
static float s(uint32_t i) { float f; memcpy(&f, &i, 4); return f; }
static uint32_t bitsf(float f) { uint32_t i; if (f != f) return 0x7fc00000u; memcpy(&i, &f, 4); return i; }
static void add(uint64_t v) { sum = (sum ^ v) * 1099511628211u; sum ^= sum >> 29; }

/* A mantissa of few bits, of many, or next to a power of two; an exponent in the range given. */
static double make(int low, int high) {
  uint64_t r = next(), m = next() & 0xfffffffffffffu;
  switch (r & 7) {
    case 0: m = 0; break;
    case 1: m = 1; break;
    case 2: m = 0xfffffffffffffu; break;
    case 3: m &= m >> 1 & next() & next(); break;
    case 4: m &= 0xffffffe000000u; break;
  }
  int e = low + (int)((r >> 8) % (unsigned)(high - low + 1));
  return d((r >> 63) << 63 | (uint64_t)e << 52 | m);
}
static float makef(int low, int high) {
  uint64_t r = next();
  uint32_t m = next() & 0x7fffffu;
  switch (r & 7) {
    case 0: m = 0; break;
    case 1: m = 1; break;
    case 2: m = 0x7fffffu; break;
    case 3: m &= m >> 1 & (uint32_t)next(); break;
  }
  int e = low + (int)((r >> 8) % (unsigned)(high - low + 1));
  return s((uint32_t)(r >> 63) << 31 | (uint32_t)e << 23 | m);
}

static void kind(const char *name, int xl, int xh, int yl, int yh, int zl, int zh, int near) {
  sum = 14695981039346656037u;
  for (int i = 0; i < 2000000; i++) {
    double x = make(xl, xh), y = make(yl, yh), z = make(zl, zh);
    if (near) { z = -(x * y); z = i & 1 ? z : i & 2 ? nextafter(z, 0) : z * 0x1p-53; }
    add(bits(fma(x, y, z)));
  }
  printf("fma %s: %016llx\n", name, (unsigned long long)sum);
}
static void kindf(const char *name, int xl, int xh, int yl, int yh, int zl, int zh, int near) {
  sum = 14695981039346656037u;
  for (int i = 0; i < 2000000; i++) {
    float x = makef(xl, xh), y = makef(yl, yh), z = makef(zl, zh);
    if (near) { z = -(x * y); z = i & 1 ? z : i & 2 ? nextafterf(z, 0) : z * 0x1p-24f; }
    add(bitsf(fmaf(x, y, z)));
  }
  printf("fmaf %s: %016llx\n", name, (unsigned long long)sum);
}

int main(void) {
  kind("any", 0, 2047, 0, 2047, 0, 2047, 0);
  kind("near one", 1000, 1046, 1000, 1046, 960, 1086, 0);
  kind("cancelling", 600, 1446, 900, 1146, 0, 0, 1);
  kind("too small to hold", 440, 540, 440, 540, 0, 60, 0);
  kind("too large to hold", 1500, 1560, 1500, 1540, 2030, 2046, 0);
  kindf("any", 0, 255, 0, 255, 0, 255, 0);
  kindf("near one", 110, 144, 110, 144, 90, 160, 0);
  kindf("cancelling", 90, 164, 90, 164, 0, 0, 1);
  kindf("too small to hold", 20, 70, 40, 90, 0, 30, 0);
  kindf("too large to hold", 180, 200, 170, 200, 240, 254, 0);
  static const double v[] = {0, 0x1p-1074, 0x1p-1022, 0x1p-1000, 0x1p-54, 1, 0x1.fffffffffffffp1023, INFINITY, NAN};
  enum { N = sizeof v / sizeof *v };
  for (int i = 0; i < N; i++) for (int j = i; j < N; j++) {
    printf("%g %g:", v[i], v[j]);
    for (int k = 0; k < N; k++) for (int g = 0; g < 4; g++) {
      volatile double x = g & 1 ? -v[i] : v[i], y = v[j], z = g & 2 ? -v[k] : v[k];
      volatile float xf = x, yf = y, zf = z;
      double r = fma(x, y, z), rf = fmaf(xf, yf, zf);
      printf(" %llx/%x", (unsigned long long)bits(r), bitsf(rf));
    }
    printf("\n");
  }
  return 0;
}
