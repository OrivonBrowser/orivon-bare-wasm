// Times before 1970, with a part of a second: kept and read back to the nanosecond.
// covers: f:futimens f:utimensat f:utimes
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

static void show(const char *label, const char *path, int link) {
  struct stat st;
  if ((link ? lstat : stat)(path, &st)) { printf("%s: %s\n", label, errname(errno)); return; }
  printf("%s: %lld.%09ld %lld.%09ld\n", label, (long long)st.st_atim.tv_sec, st.st_atim.tv_nsec,
         (long long)st.st_mtim.tv_sec, st.st_mtim.tv_nsec);
}

int main(void) {
  const char *places[] = { "/tmp/times-before", "times-before", "/dev/shm/times-before" };
  for (int i = 0; i < 3; i++) {
    const char *path = places[i];
    unlink(path);
    int fd = open(path, O_CREAT | O_WRONLY, 0600);
    struct timespec one[2] = { { -1, 500000000 }, { -100, 1 } };
    printf("set %d\n", utimensat(AT_FDCWD, path, one, 0));
    show("by name", path, 0);
    struct timespec two[2] = { { -1, 999999999 }, { -2000000000, 250000000 } };
    printf("set %d\n", futimens(fd, two));
    show("by name", path, 0);
    struct stat st;
    fstat(fd, &st);
    printf("open: %lld.%09ld %lld.%09ld\n", (long long)st.st_atim.tv_sec, st.st_atim.tv_nsec, (long long)st.st_mtim.tv_sec, st.st_mtim.tv_nsec);
    struct timeval old[2] = { { -5, 123456 }, { -1, 1 } };
    printf("utimes %d\n", utimes(path, old));
    show("by name", path, 0);
    struct statx sx;
    statx(AT_FDCWD, path, 0, STATX_ALL, &sx);
    printf("statx: %lld.%09u %lld.%09u\n", (long long)sx.stx_atime.tv_sec, sx.stx_atime.tv_nsec, (long long)sx.stx_mtime.tv_sec, sx.stx_mtime.tv_nsec);
    close(fd);
    unlink(path);
  }
  return 0;
}
