// build: fork
// fcntl locks belong to the process, not to the descriptor: a second descriptor of one file in the same process takes
// the same lock again, a child is refused, and closing either descriptor gives every lock back. SQLite stands on this.
// covers: f:fork
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int lock(int fd, int type, long start, long len) {
  struct flock l = {.l_type = type, .l_whence = SEEK_SET, .l_start = start, .l_len = len};
  return fcntl(fd, F_SETLK, &l);
}

static void child_sees(const char *path, const char *when) {
  fflush(stdout);
  if (fork() == 0) {
    int fd = open(path, O_RDWR);
    printf("%s: child read %d write %d\n", when, lock(fd, F_RDLCK, 100, 1), lock(fd, F_WRLCK, 100, 1));
    fflush(stdout);
    _exit(0);
  }
  wait(0);
}

int main(void) {
  const char *path = "locked.db";
  int a = open(path, O_RDWR | O_CREAT, 0644), b = open(path, O_RDWR);
  struct stat sa, sb;
  fstat(a, &sa); fstat(b, &sb);
  printf("one file %d %d\n", sa.st_ino == sb.st_ino && sa.st_dev == sb.st_dev, sa.st_ino != 0);
  write(a, "x", 1);
  fstat(b, &sb); stat(path, &sa);
  printf("same after a write %d\n", sa.st_ino == sb.st_ino);
  printf("first %d second %d\n", lock(a, F_WRLCK, 100, 1), lock(b, F_WRLCK, 100, 1));
  child_sees(path, "held");
  printf("downgrade %d\n", lock(b, F_RDLCK, 100, 1));
  child_sees(path, "shared");
  close(b);
  child_sees(path, "after one close");
  unlink(path);
  return 0;
}
