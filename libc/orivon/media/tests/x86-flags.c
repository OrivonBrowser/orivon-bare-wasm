// covers: l:1
// A file built with the -msse switches a build system passes, and the x86 headers: the same answers as on Linux.
// flags: -msse2 -mssse3 -msse4.1 -mpopcnt
// wasm: --config=%/x86.cfg
#include <smmintrin.h>
#include <stdio.h>
#include <tmmintrin.h>

static void show(const char *what, __m128i v) {
  unsigned int w[4];
  _mm_storeu_si128((__m128i *)w, v);
  printf("%s %08x %08x %08x %08x\n", what, w[0], w[1], w[2], w[3]);
}

int main(void) {
  __m128i a = _mm_setr_epi32(1, -2, 0x7fffffff, 1000000), b = _mm_setr_epi32(3, 5, 1, -1000);
  show("add", _mm_add_epi32(a, b));
  show("adds16", _mm_adds_epi16(a, b));
  show("shuffle8", _mm_shuffle_epi8(a, b));
  show("maddubs", _mm_maddubs_epi16(a, b));
  show("mullo32", _mm_mullo_epi32(a, b));
  show("min32", _mm_min_epi32(a, b));
  show("blendv", _mm_blendv_epi8(a, b, _mm_cmpgt_epi32(a, b)));
  printf("testz %d popcnt %d\n", _mm_testz_si128(a, b), __builtin_popcount(0x12345678));
  return 0;
}
