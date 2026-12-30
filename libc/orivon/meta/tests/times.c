// Times set on a file are read back to the nanosecond.
// build: eh
// covers: f:futimens f:futimes f:lstat f:lutimes f:stat f:utime f:utimensat f:utimes
#include "common.h"
#include <sys/time.h>
#include <time.h>
#include <utime.h>

static void show(const char *label, const char *path, int link) {
  struct stat st;
  if (link ? lstat(path, &st) : stat(path, &st)) printf("%s: %s\n", label, errname(errno));
  else printf("%s: %ld.%09ld %ld.%09ld\n", label, (long)st.st_atim.tv_sec, st.st_atim.tv_nsec, (long)st.st_mtim.tv_sec, st.st_mtim.tv_nsec);
}

static int recent(time_t t) { time_t now = time(0); return t > now - 60 && t <= now + 1; }

int main(void) {
  workplace("w");
  close(open("f", O_CREAT | O_WRONLY | O_TRUNC, 0644));
  struct timespec two[2] = {{1000000, 123456789}, {2000000, 987654321}};
  printf("utimensat %s\n", err(utimensat(AT_FDCWD, "f", two, 0)));
  show("set", "f", 0);
  struct timespec omit[2] = {{0, UTIME_OMIT}, {3000000, 5}};
  utimensat(AT_FDCWD, "f", omit, 0);
  show("omit atime", "f", 0);
  struct timespec now[2] = {{0, UTIME_NOW}, {0, UTIME_OMIT}};
  utimensat(AT_FDCWD, "f", now, 0);
  struct stat st;
  stat("f", &st);
  printf("now %d mtime %ld\n", recent(st.st_atime), (long)st.st_mtime);
  int fd = open("f", O_RDWR);
  printf("futimens %s\n", err(futimens(fd, two)));
  show("fd", "f", 0);
  struct timeval micro[2] = {{4, 5}, {6, 7}};
  printf("futimes %s\n", err(futimes(fd, micro)));
  show("futimes", "f", 0);
  printf("utimes %s\n", err(utimes("f", micro)));
  struct utimbuf whole = {100, 200};
  printf("utime %s\n", err(utime("f", &whole)));
  show("utime", "f", 0);
  printf("to now %s\n", err(utime("f", 0)));
  stat("f", &st);
  printf("recent %d %d\n", recent(st.st_atime), recent(st.st_mtime));
  symlink("f", "l");
  utimensat(AT_FDCWD, "f", two, 0);
  printf("lutimes %s\n", err(lutimes("l", micro)));
  show("link", "l", 1);
  show("target", "f", 0);
  struct timespec bad[2] = {{1, 1000000000}, {1, 0}};
  printf("bad %s\n", err(utimensat(AT_FDCWD, "f", bad, 0)));
  printf("missing %s\n", err(utimensat(AT_FDCWD, "none", two, 0)));
  mkdir("d", 0755);
  utimensat(AT_FDCWD, "d", two, 0);
  show("folder", "d", 0);
  utimensat(AT_FDCWD, "f", two, 0);
  write(fd, "x", 1);
  stat("f", &st);
  printf("a write moves mtime %d\n", recent(st.st_mtime));
  utimensat(AT_FDCWD, "f", two, 0);
  rename("f", "g");
  show("renamed", "g", 0);
  return 0;
}
