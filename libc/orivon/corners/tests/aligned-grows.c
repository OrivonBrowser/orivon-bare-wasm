// build: eh
// realloc of a large aligned block gives all of what was asked for, and leaves what lies behind it alone.
// covers: f:realloc f:posix_memalign f:aligned_alloc f:malloc_usable_size
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
  int shorter = 0, moved = 0;
  for (size_t align = 64; align <= 65536; align *= 4)
    for (size_t size = 1500000; size < 1570000; size += 997) {
      void *block;
      if (posix_memalign(&block, align, 2000000)) return 1;
      memset(block, 'a', 1500000);
      char *resized = realloc(block, size);
      size_t usable = malloc_usable_size(resized);
      shorter += usable < size || usable > 2 * size;
      moved += resized[0] != 'a' || resized[1499999] != 'a';
      memset(resized, 'b', size);
      free(resized);
    }
  char *block = aligned_alloc(4096, 1 << 20), *behind = malloc(3 << 20);
  memset(behind, 'c', 3 << 20);
  block = realloc(block, (1 << 20) + 60000);
  memset(block, 'b', (1 << 20) + 60000);
  size_t kept = 0;
  for (int i = 0; i < 3 << 20; i++) kept += behind[i] == 'c';
  printf("shorter %d changed %d behind %d\n", shorter, moved, kept == 3 << 20);
}
