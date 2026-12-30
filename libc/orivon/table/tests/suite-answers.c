// What programs ask of these and Linux answers: a second descriptor, the working folder, the host's name, a call named by
// its number for a 64-bit time.
// covers: f:chdir f:eventfd f:fcntl f:fpathconf f:gethostname
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/eventfd.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static void cwd(const char *name, char *buffer, size_t size) {
  errno = 0;
  char *found = getcwd(buffer, size);
  printf("getcwd %s: %s\n", name, found ? (found[0] == '/' ? "a path" : "not a path") : errno == EINVAL ? "EINVAL" : errno == ERANGE ? "ERANGE" : "?");
  if (found != buffer) free(found);
}

int main(void) {
  int result = dup3(1, 9, O_CLOEXEC);
  printf("dup3 cloexec %d %d\n", result, fcntl(9, F_GETFD) & FD_CLOEXEC);
  result = dup3(1, 8, 0);
  printf("dup3 plain %d %d\n", result, fcntl(8, F_GETFD) & FD_CLOEXEC);
  result = dup3(1, 1, 0);
  printf("dup3 same %d %d\n", result, errno == EINVAL);
  result = dup3(1, 7, O_NONBLOCK);
  printf("dup3 flag %d %d\n", result, errno == EINVAL);

  int file = open("suite-answers.tmp", O_CREAT | O_RDONLY, 0600);
  result = ftruncate(file, 4);
  printf("ftruncate read-only %d %d\n", result, errno == EINVAL);
  result = linkat(AT_FDCWD, "suite-answers.tmp", AT_FDCWD, "suite-answers.link", 1);
  printf("linkat flag %d %d\n", result, errno == EINVAL);
  unlink("suite-answers.tmp");

  result = eventfd(0, EFD_CLOEXEC);
  printf("eventfd cloexec %d\n", fcntl(result, F_GETFD) & FD_CLOEXEC);
  printf("eventfd flag %d\n", eventfd(0, 0x40000) == -1 && errno == EINVAL);
  printf("fpathconf pipe %ld\n", fpathconf(1, _PC_PIPE_BUF));

  char buffer[PATH_MAX];
  if (chdir("/tmp") && chdir("/")) return 1;
  cwd("buffer", buffer, sizeof buffer);
  cwd("buffer of none", buffer, 0);
  cwd("buffer of one", buffer, 1);
  cwd("made", NULL, 0);
  cwd("made large", NULL, PATH_MAX);
  cwd("made of one", NULL, 1);

  char name[256];
  printf("gethostname %d\n", gethostname(name, sizeof name));
  result = gethostname(name, 1);
  printf("gethostname short %d %d\n", result, errno == ENAMETOOLONG);

  long long time[2] = { -1, -1 };
#ifdef __wasm__
  long number = 403;
#else
  long number = SYS_clock_gettime;
#endif
  result = syscall(number, CLOCK_MONOTONIC, time);
  printf("clock by its long number %d %d\n", result, time[0] >= 0 && time[1] >= 0 && time[1] < 1000000000);
  result = syscall(SYS_getrandom, (void *)0, 16, 0);
  printf("getrandom into nothing %d %d\n", result, errno == EFAULT);
  return 0;
}
