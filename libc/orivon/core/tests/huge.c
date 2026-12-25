// linux: no, this computer is 64-bit; the lines are what 32-bit Linux answers
// flags: -fno-builtin
// The largest requests: just under 2 GiB is memory a program can have, and 2 GiB or more is ENOMEM everywhere.
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile size_t most = 0x7ffff000u, past = 0x80000000u, all = (size_t)-64;

static void say(const char *what, void *made, int error) {
  printf("%s: %s\n", what, made ? "made" : error == ENOMEM ? "ENOMEM" : "another error");
}

int main(void) {
  errno = 0;
  void *past_malloc = malloc(past);
  say("malloc of 2 GiB", past_malloc, errno);
  errno = 0;
  say("malloc of nearly all", malloc(all), errno);
  errno = 0;
  say("calloc of 2 GiB", calloc(past / 16, 16), errno);
  errno = 0;
  say("calloc that overflows", calloc(past, 4), errno);
  errno = 0;
  say("aligned_alloc of 2 GiB", aligned_alloc(4096, past), errno);
  void *out = 0;
  int error = posix_memalign(&out, 4096, past);
  say("posix_memalign of 2 GiB", out, error);
  char *small = malloc(100);
  strcpy(small, "kept");
  errno = 0;
  say("realloc to 2 GiB", realloc(small, past), errno);
  printf("the old block: %s\n", small);
  errno = 0;
  unsigned char *big = malloc(most);
  say("malloc of just under 2 GiB", big, errno);
  if (big) {
    big[0] = 1;
    big[most - 1] = 2;
    printf("both ends: %d %d\n", big[0], big[most - 1]);
    free(big);
    big = malloc(most);
    say("and again after free", big, errno);
    free(big);
  }
  return 0;
}
