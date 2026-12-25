// A program that notes who called it, as HAProxy and allocators with statistics do, builds and runs.
#include <stdio.h>

static __attribute__((noinline)) int noted(void) {
  void *caller = __builtin_return_address(0);
  return caller == 0 || caller != 0;
}

int main(void) {
  printf("noted %d\n", noted());
  return 0;
}
