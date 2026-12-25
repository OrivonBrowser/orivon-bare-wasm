// A program may define its own malloc and free, which the library's own allocations then use too.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char arena[1 << 20];
static size_t used;
static int calls;

void *malloc(size_t size) {
  calls++;
  size = (size + 31) & ~15UL;
  if (used + size > sizeof arena) return 0;
  char *at = arena + used;
  used += size;
  *(size_t *)at = size;
  return at + 16;
}

void free(void *ptr) { (void)ptr; }

void *calloc(size_t n, size_t size) {
  void *at = malloc(n * size);
  if (at) memset(at, 0, n * size);
  return at;
}

void *realloc(void *ptr, size_t size) {
  void *at = malloc(size);
  if (at && ptr) memcpy(at, ptr, size);
  return at;
}

int main(void) {
  char *copy = strdup("hello");
  printf("%s from the program's own arena: %d, calls counted: %d\n", copy, copy > arena && copy < arena + sizeof arena, calls > 0);
  return 0;
}
