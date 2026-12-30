// covers: f:fcntl f:mkfifo f:pipe
// What random calls found: the size of a pipe is asked of a FIFO too.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void say(const char *what, long r) {
  if (r == -1) printf("%s: -1 %s\n", what, strerror(errno));
  else printf("%s: %ld\n", what, r);
}

int main(void) {
  unlink("fifo");
  mkfifo("fifo", 0600);
  int both = open("fifo", O_RDWR | O_NONBLOCK);
  int rd = open("fifo", O_RDONLY | O_NONBLOCK);
  int wr = open("fifo", O_WRONLY | O_NONBLOCK);
  say("size of a FIFO open both ways", fcntl(both, F_GETPIPE_SZ));
  say("size of its reading end", fcntl(rd, F_GETPIPE_SZ));
  say("size of its writing end", fcntl(wr, F_GETPIPE_SZ));
  say("asking for 4096", fcntl(wr, F_SETPIPE_SZ, 4096));
  say("size of the reading end now", fcntl(rd, F_GETPIPE_SZ));
  unlink("fifo");
  return 0;
}
