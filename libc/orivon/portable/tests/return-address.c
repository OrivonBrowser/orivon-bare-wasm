// wasm: -include %/return-address.h
// Code that records where it was called from, such as an allocator's statistics: it builds, and finds no address.
#include <stdio.h>

static __attribute__((noinline)) int place(void) { void *from = __builtin_return_address(0); return from == 0 || from != (void *)1; }

int main(void) {
  printf("asked %d\n", place());
  return 0;
}
