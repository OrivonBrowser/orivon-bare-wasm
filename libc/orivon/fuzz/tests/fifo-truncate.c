// covers: f:truncate f:mkfifo
// limit: 20
// What random calls found: a FIFO asked to change its size is refused at once, as is one asked through stat alone.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  alarm(8);
  mkfifo("fifo", 0600);
  setvbuf(stdout, 0, _IONBF, 0);
  long r = truncate("fifo", 0);
  printf("truncate: %ld %s\n", r, r ? strerror(errno) : "");
  int fd = open("fifo", O_RDWR);
  r = ftruncate(fd, 0);
  printf("ftruncate: %ld %s\n", r, r ? strerror(errno) : "");
  unlink("fifo");
  return 0;
}
