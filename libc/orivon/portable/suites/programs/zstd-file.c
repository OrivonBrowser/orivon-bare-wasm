/* Compresses a file at several levels and reads each result back, as the zstd tool does. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zstd.h>
#include "sum.h"
#define SIZE (3u << 20)

static void save(const char *name, const void *data, size_t size) {
  FILE *file = fopen(name, "wb");
  if (file == NULL || fwrite(data, 1, size, file) != size || fclose(file) != 0) { perror(name); exit(1); }
}
static size_t load(const char *name, void *data, size_t size) {
  FILE *file = fopen(name, "rb");
  if (file == NULL) { perror(name); exit(1); }
  size_t read = fread(data, 1, size, file);
  fclose(file);
  return read;
}

int main(void) {
  unsigned char *plain = malloc(SIZE), *packed = malloc(ZSTD_compressBound(SIZE)), *again = malloc(SIZE);
  unsigned state = 12345;
  for (size_t at = 0; at < SIZE; at++) {
    state = state * 1103515245u + 12345u;
    plain[at] = (at / 512) % 3 ? "the quick brown fox jumps over the lazy dog "[(at + (state >> 28 == 0)) % 44] : state >> 24;
  }
  save("plain.bin", plain, SIZE);
  if (load("plain.bin", plain, SIZE) != SIZE) return 1;
  const int levels[] = { 1, 3, 9, 19 };
  for (int i = 0; i < 4; i++) {
    ZSTD_CCtx *context = ZSTD_createCCtx();
    ZSTD_CCtx_setParameter(context, ZSTD_c_compressionLevel, levels[i]);
    ZSTD_CCtx_setParameter(context, ZSTD_c_checksumFlag, 1);
    size_t size = ZSTD_compress2(context, packed, ZSTD_compressBound(SIZE), plain, SIZE);
    if (ZSTD_isError(size)) { puts(ZSTD_getErrorName(size)); return 1; }
    save("packed.zst", packed, size);
    if (load("packed.zst", packed, size) != size) return 1;
    size_t out = ZSTD_decompress(again, SIZE, packed, size);
    int same = out == SIZE && memcmp(plain, again, SIZE) == 0;
    printf("level %d: %zu bytes, sum %016llx, back %s\n", levels[i], size, (unsigned long long)fnv(packed, size), same ? "same" : "WRONG");
    if (!same) return 1;
    ZSTD_freeCCtx(context);
  }
#ifdef __SSE2__
  fputs("built with SSE2\n", stderr);
#endif
#ifdef __ARM_NEON
  fputs("built with NEON\n", stderr);
#endif
  return 0;
}
