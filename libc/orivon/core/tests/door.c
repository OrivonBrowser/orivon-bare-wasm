// Calls over the host call: musl's own Linux sources, and a number nothing answers.
#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void) {
  errno = 0;
  long answer = syscall(4242);
  printf("unknown number: %ld %s\n", answer, errno == ENOSYS ? "ENOSYS" : "another errno");
  warnx("written by warnx");
  puts("done");
  return 0;
}
