// build: eh
// What a configure run asks of names that end in a slash, of pipes and of times: each answer is what Linux gives.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "errname.h"

static void said(const char *what, long r) {
  printf("%s: %s\n", what, r < 0 ? errname(errno) : "0");
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int p[2];
  struct stat st;
  char buf[8];
  close(open("f", O_CREAT | O_WRONLY, 0644));
  pipe(p);
  said("lseek on a pipe", lseek(p[0], 0, SEEK_CUR));
  said("link file/ x", link("f/", "x"));
  said("link file x/", link("f", "x/"));
  unlink("x");
  said("symlink to a name/", symlink("f", "s/"));
  unlink("s");
  said("unlink file/", unlink("f/"));
  said("stat file/", stat("f/", &st));
  said("open file/", open("f/", O_RDONLY));
  said("rename file/ y", rename("f/", "y"));
  said("rename file y/", rename("f", "y/"));
  symlink("f", "l");
  said("readlink file/", readlink("f/", buf, sizeof buf));
  said("readlink link/", readlink("l/", buf, sizeof buf));
  symlink("abcdef", "long");
  ssize_t n = readlink("long", buf, 3);
  printf("readlink cut short: %d %.3s\n", (int)n, buf);
  char *r = realpath("f/", 0);
  printf("realpath file/: %s\n", r ? "found" : errname(errno));
  r = realpath("nothing", 0);
  printf("realpath nothing: %s\n", r ? "found" : errname(errno));
  r = realpath("l", 0);
  printf("realpath link: %s\n", r ? strrchr(r, '/') : errname(errno));
  int fd = open("f", O_RDWR);
  struct timespec ts[2] = {{0, UTIME_OMIT}, {1000, 0}};
  said("futimens mtime", futimens(fd, ts));
  fstat(fd, &st);
  printf("mtime: %ld\n", (long)st.st_mtime);
  ts[0] = (struct timespec){0, UTIME_NOW};
  ts[1] = (struct timespec){0, UTIME_OMIT};
  said("futimens atime now", futimens(fd, ts));
  fstat(fd, &st);
  printf("mtime kept: %ld\n", (long)st.st_mtime);
  said("futimens closed", futimens(99, ts));
  said("fchownat of a link", fchownat(AT_FDCWD, "l", getuid(), -1, AT_SYMLINK_NOFOLLOW));
  said("linkat of a link", linkat(AT_FDCWD, "l", AT_FDCWD, "ll", 0));
  lstat("ll", &st);
  printf("the second name is a link: %d\n", S_ISLNK(st.st_mode));
  errno = 0;
  long long big = strtoll("99999999999999999999", 0, 10);
  printf("strtoll overflow: %d %s\n", big == LLONG_MAX, errname(errno));
  errno = 0;
  unsigned long long u = strtoull("99999999999999999999", 0, 10);
  printf("strtoull overflow: %d %s\n", u == ULLONG_MAX, errname(errno));
  char *end;
  long long hex = strtoll("0x", &end, 16);
  printf("strtoll 0x alone: %lld %d\n", hex, (int)strlen(end));
  return 0;
}
