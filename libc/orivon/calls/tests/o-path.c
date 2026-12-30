// A descriptor opened with O_PATH only names: the calls that would use it answer EBADF. And the entropy count of /dev/urandom.
// covers: f:accept f:ioctl f:open
#include <errno.h>
#include <fcntl.h>
#include <linux/random.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

static void say(const char *what, long r) { printf("%s: %ld %s\n", what, r, r >= 0 ? "" : errno == EBADF ? "EBADF" : errno == ENOTSOCK ? "ENOTSOCK" : "other"); }

int main(void) {
  close(open("file", O_CREAT | O_WRONLY, 0600));
  int fd = open("file", O_PATH);
  int n;
  say("ioctl", ioctl(fd, FIONREAD, &n));
  say("accept", accept(fd, 0, 0));
  say("getsockname", getsockname(fd, 0, 0));
  say("listen", listen(fd, 1));
  say("mmap", mmap(0, 4096, PROT_READ, MAP_PRIVATE, fd, 0) == MAP_FAILED ? -1 : 0);
  say("accept on a plain file", accept(open("file", O_RDONLY), 0, 0));
  int count = 0;
  long r = ioctl(open("/dev/urandom", O_RDONLY), RNDGETENTCNT, &count);
  say("entropy", r);
  printf("count %d\n", count);
  return 0;
}
