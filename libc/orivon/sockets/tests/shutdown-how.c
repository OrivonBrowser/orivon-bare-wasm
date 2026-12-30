// shutdown() given its how as a number, as scripts and many programs give it: 0 ends reading, 1 writing, 2 both.
// covers: f:read f:shutdown
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
  int s[2];
  char c;
  printf("%d %d %d\n", SHUT_RD, SHUT_WR, SHUT_RDWR);
  socketpair(AF_UNIX, SOCK_STREAM, 0, s);
  printf("how 1: %d\n", shutdown(s[0], 1));
  printf("the peer reads %zd\n", read(s[1], &c, 1));
  write(s[1], "x", 1);
  printf("it still reads %zd\n", read(s[0], &c, 1));
  printf("how 0: %d\n", shutdown(s[0], 0));
  printf("now it reads %zd\n", read(s[0], &c, 1));
  errno = 0;
  int r = shutdown(s[0], 3);
  printf("how 3: %d %s\n", r, errno == EINVAL ? "EINVAL" : "other");
  return 0;
}
