/* FNV-1a, to compare what two builds computed without printing it all. */
#include <stddef.h>
#include <stdint.h>
static uint64_t fnv(const void *data, size_t size) {
  const unsigned char *byte = (const unsigned char *)data;
  uint64_t hash = 0xcbf29ce484222325u;
  while (size--) hash = (hash ^ *byte++) * 0x100000001b3u;
  return hash;
}
