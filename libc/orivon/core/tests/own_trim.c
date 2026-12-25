// A program that brings its own of what an allocator adds, as one that links another allocator does.
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>

int malloc_trim(size_t pad) { puts("own trim"); return 1; }
int mallopt(int parameter, int value) { puts("own option"); return 1; }

int main(void) {
  void *p = malloc(10);
  int trimmed = malloc_trim(0);
  int set = mallopt(M_ARENA_MAX, 1) != 0;
  printf("%d %d\n", trimmed, set);
  free(p);
  return 0;
}
