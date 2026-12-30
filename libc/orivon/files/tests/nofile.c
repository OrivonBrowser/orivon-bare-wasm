// No descriptor's number reaches the limit a program set, so a table of that size holds them all.
// covers: f:setrlimit
#include <errno.h>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  struct rlimit limit;
  getrlimit(RLIMIT_NOFILE, &limit);
  limit.rlim_cur = 42;
  printf("set: %d\n", setrlimit(RLIMIT_NOFILE, &limit));
  int fd, highest = 0;
  while ((fd = dup(1)) != -1)
    if (fd > highest) highest = fd;
  printf("refused: %d, highest number: %d\n", errno == EMFILE, highest);
  int past = dup2(1, 42);
  printf("dup2 past it: %d %d\n", past, errno == EBADF);
  return 0;
}
