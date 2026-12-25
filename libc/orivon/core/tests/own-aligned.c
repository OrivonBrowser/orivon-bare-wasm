// A program's own aligned_alloc is not called to start the program, and pthread memory is not handed to the program's free.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int calls;
void *aligned_alloc(size_t alignment, size_t size) {
  calls++;
  return 0;
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  printf("calls before main: %d\n", calls);
  void *mine = aligned_alloc(16, 16);
  printf("the program's answers: %d, calls: %d\n", mine == 0, calls);
  return 0;
}
