/* Checksums of many sizes, as xxhsum computes them. */
#include <stdio.h>
#define XXH_INLINE_ALL
#include <xxhash.h>

int main(void) {
  static unsigned char data[1 << 20];
  for (size_t i = 0; i < sizeof data; i++) data[i] = i * 2654435761u >> 24;
  for (size_t size = 0; size <= sizeof data; size = size * 3 + 1) {
    XXH128_hash_t wide = XXH3_128bits(data, size);
    printf("%zu: %08x %016llx %016llx %016llx%016llx\n", size, XXH32(data, size, 7), XXH64(data, size, 7),
           (unsigned long long)XXH3_64bits(data, size), (unsigned long long)wide.high64, (unsigned long long)wide.low64);
  }
  fprintf(stderr, "vector kind %d\n", XXH_VECTOR);
  return 0;
}
