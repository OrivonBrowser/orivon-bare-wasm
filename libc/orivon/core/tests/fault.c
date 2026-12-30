// A null pointer where the host is to read or write is EFAULT, as on Linux. A wrapper that works inside the program,
// such as the one that measures a path, has no fault to give.
// covers: f:fstat f:read f:socketpair f:stat f:uname f:write
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

static void say(const char *what, long answer) {
  printf("%s: %ld %d\n", what, answer < 0 ? -1L : answer, answer < 0 && errno == EFAULT);
  errno = 0;
}

int main(void) {
  void *volatile none = 0;
  int fds[2];
  struct stat st;
  pipe(fds);
  write(fds[1], "abc", 3);
  say("read into null", read(fds[0], none, 3));
  say("write from null", write(fds[1], none, 3));
  say("write nothing from null", write(fds[1], none, 0));
  say("stat into null", stat("/", none));
  say("fstat into null", fstat(0, none));
  say("uname", uname(none));
  say("socketpair", socketpair(AF_UNIX, SOCK_STREAM, 0, none));
  return 0;
}
