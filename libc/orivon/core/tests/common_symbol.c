// A tentative definition marked __common__, as a module API header declares each of its function pointers.
#include <stdio.h>

__attribute__((__common__)) void *hidden_pointer;
void *hidden_pointer;
__attribute__((__common__)) int (*api)(int);

static int twice(int n) { return n * 2; }

int main(void) {
  printf("%d %d\n", hidden_pointer == 0, api == 0);
  api = twice;
  printf("%d\n", api(21));
  return 0;
}
