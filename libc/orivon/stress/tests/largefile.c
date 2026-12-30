// The names of the large-file interface that programs built with _GNU_SOURCE write: record locks, fallocate64 and tmpfile64.
// build: fork
// covers: f:tmpfile f:fallocate o:F_SETLK o:F_GETLK o:F_SETLKW
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
  FILE *t = tmpfile64();
  printf("tmpfile64 %d\n", t != 0);
  int fd = open("locked", O_CREAT | O_RDWR | O_TRUNC, 0600);
  printf("open %d\n", fd >= 0);
  printf("fallocate64 %d\n", fallocate64(fd, 0, 0, 4096));
  printf("size %ld\n", (long)lseek(fd, 0, SEEK_END));
  struct flock64 f;
  memset(&f, 0, sizeof f);
  f.l_type = F_WRLCK; f.l_whence = SEEK_SET; f.l_start = 10; f.l_len = 20;
  printf("setlk %d\n", fcntl(fd, F_SETLK64, &f));
  fflush(stdout);
  if (!fork()) {
    struct flock64 g = f;
    int r = fcntl(fd, F_SETLK64, &g);
    printf("child setlk %d %s\n", r, r && (errno == EAGAIN || errno == EACCES) ? "held" : "other");
    r = fcntl(fd, F_GETLK64, &g);
    printf("child getlk %d type %d start %ld len %ld parent %d\n", r, g.l_type == F_WRLCK, (long)g.l_start, (long)g.l_len, g.l_pid == getppid());
    fflush(stdout);
    _exit(0);
  }
  wait(0);
  f.l_type = F_UNLCK;
  printf("unlock %d\n", fcntl(fd, F_SETLKW64, &f));
  unlink("locked");
  return 0;
}
