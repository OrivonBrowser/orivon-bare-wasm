// A program with a malloc_trim of its own, as HAProxy has to watch the calls: it links, and its own is the one that runs.
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
static int calls;
int malloc_trim(size_t pad) { calls++; return pad == 7; }
int main(void) {
  void *p = malloc(100);
  free(p);
  int got = malloc_trim(7);
  printf("own %d calls %d\n", got, calls);
  return 0;
}
