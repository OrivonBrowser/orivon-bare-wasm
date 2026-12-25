// Compresses and decompresses a buffer a few times, and checks what comes back: memory traffic through pointers zstd
// was given, which is what the check of a shared program costs most on.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zstd.h>
int main(void) {
  size_t size = 8 << 20;
  unsigned char *in = malloc(size), *back = malloc(size), *out = malloc(ZSTD_compressBound(size));
  unsigned seed = 1;
  for (size_t i = 0; i < size; i++) {
    seed = seed * 1103515245 + 12345;
    in[i] = i % 97 < 60 ? "a line of text, much like the last one\n"[i % 39] : seed >> 24;
  }
  size_t got = 0;
  for (int round = 0; round < 4; round++) {
    got = ZSTD_compress(out, ZSTD_compressBound(size), in, size, 3);
    if (ZSTD_isError(got) || ZSTD_decompress(back, size, out, got) != size || memcmp(in, back, size)) return 1;
  }
  printf("TOTAL %zu bytes to %zu\n", size, got);
  return 0;
}
