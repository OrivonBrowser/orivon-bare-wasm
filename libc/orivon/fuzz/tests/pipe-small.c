// covers: f:pipe f:splice f:write
// What random calls found: nothing written to a pipe no one reads is no write, and a FIFO is a pipe to splice.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void say(const char *what, long r) {
  if (r == -1) printf("%s: -1 %s\n", what, strerror(errno));
  else printf("%s: %ld\n", what, r);
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  int p[2];
  pipe(p);
  close(p[0]);
  say("nothing to a pipe no one reads", write(p[1], "", 0));
  say("a byte to it", write(p[1], "x", 1));
  unlink("fifo");
  mkfifo("fifo", 0600);
  int both = open("fifo", O_RDWR | O_NONBLOCK), again = open("fifo", O_RDWR | O_NONBLOCK);
  write(both, "abcd", 4);
  say("splice a FIFO into itself", splice(both, 0, again, 0, 2, SPLICE_F_NONBLOCK));
  char b[8];
  say("what is left in it", read(both, b, sizeof b));
  unlink("fifo");
  return 0;
}
