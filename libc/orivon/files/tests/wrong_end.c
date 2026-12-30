// Reading or writing a descriptor that was not opened for it answers EBADF, as for one that is closed.
// covers: f:ftruncate f:pipe f:read
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void say(const char *what, ssize_t result) {
  printf("%s: %zd %s\n", what, result, result < 0 ? (errno == EBADF ? "EBADF" : strerror(errno)) : "ok");
}

int main(void) {
  char buffer[4];
  int fd = open("f", O_CREAT | O_TRUNC | O_WRONLY, 0600);
  say("read of O_WRONLY", read(fd, buffer, 1));
  close(fd);
  fd = open("f", O_RDONLY);
  say("write to O_RDONLY", write(fd, "x", 1));
  printf("ftruncate of O_RDONLY: %s\n", ftruncate(fd, 0) < 0 && errno == EINVAL ? "EINVAL" : "no");
  close(fd);
  say("read of a closed one", read(fd, buffer, 1));
  int ends[2];
  if (pipe(ends)) return 1;
  say("read of the write end", read(ends[1], buffer, 1));
  say("write to the read end", write(ends[0], "x", 1));
  unlink("f");
  return 0;
}
