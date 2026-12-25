// build: fork
// What every configure check for a function does: declare it with a type that is not the library's and link a call. The
// program must still build and run; only the call itself would be wrong.
#include <stdio.h>

char gettimeofday();
char fork();
char mmap();

int main(int argc, char **argv) {
  if (argc > 100) return gettimeofday() + fork() + mmap();
  puts("linked");
  return 0;
}
