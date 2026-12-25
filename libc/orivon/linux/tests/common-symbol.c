// flags: -fcommon
// A program built with -fcommon, or that marks a variable common as Redis's module header does, compiles and runs.
#include <stdio.h>
__attribute__((__common__)) int shared_name;
int counter;
int main(void) {
  shared_name += 2; counter += 3;
  printf("%d %d\n", shared_name, counter);
  return 0;
}
