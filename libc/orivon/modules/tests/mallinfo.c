// glibc's calls about the allocator: what it counts moves with what is allocated, and the settings are taken.
#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  struct mallinfo2 before = mallinfo2();
  void *held[64];
  for (int i = 0; i < 64; i++) memset(held[i] = malloc(4096), 1, 4096);
  struct mallinfo2 during = mallinfo2();
  printf("in use grows: %d\n", during.uordblks >= before.uordblks + 64 * 4096);
  printf("the old one agrees: %d\n", mallinfo().uordblks >= 64 * 4096);
  for (int i = 0; i < 64; i++) free(held[i]);
  printf("and falls: %d\n", mallinfo2().uordblks < during.uordblks);
  printf("mallopt: %d %d\n", mallopt(M_ARENA_MAX, 2), mallopt(M_MMAP_THRESHOLD, 1 << 20));
  int trimmed = malloc_trim(0);
  printf("trim answers 0 or 1: %d\n", trimmed == 0 || trimmed == 1);
  char *text = 0;
  size_t size = 0;
  FILE *out = open_memstream(&text, &size);
  int done = malloc_info(0, out);
  fclose(out);
  printf("malloc_info: %d, xml %d\n", done, strstr(text, "<malloc version=") != 0 && strstr(text, "</malloc>") != 0);
  done = malloc_info(1, stdout);
  printf("malloc_info with options: %d %d\n", done == EINVAL || done == -1, errno == EINVAL || done == EINVAL);
  malloc_stats();
  return 0;
}
