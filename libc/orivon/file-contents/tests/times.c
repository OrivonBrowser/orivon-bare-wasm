// Setting a file's times and reading them back, by every call that does it.
// build: fork
// covers: f:utime f:utimes f:futimens f:utimensat f:futimesat f:futimes f:lutimes f:stat f:fstat f:lstat
#include "t.h"
#include <utime.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>

static void show(const char *what, const char *path) {
  struct stat s;
  if (lstat(path, &s)) { printf("%s: %s\n", what, en(errno)); return; }
  printf("%s: a %lld.%09ld m %lld.%09ld\n", what, (long long)s.st_atim.tv_sec, s.st_atim.tv_nsec, (long long)s.st_mtim.tv_sec, s.st_mtim.tv_nsec);
}
static int recent(time_t t) { time_t n = time(0); return t > n - 100 && t < n + 100; }

int main(void) {
  struct stat s;
  put("f", "x");
  int fd = open("f", O_RDWR);
  symlink("f", "l");
  struct utimbuf u = {1000, 2000};
  CK("utime", utime("f", &u)); show("f", "f");
  struct timeval tv[2] = {{3000, 123456}, {4000, 654321}};
  CK("utimes", utimes("f", tv)); show("f", "f");
  tv[0].tv_sec = 5000; CK("futimes", futimes(fd, tv)); show("f", "f");
  tv[0].tv_sec = 6000; CK("futimesat", futimesat(AT_FDCWD, "f", tv)); show("f", "f");
  tv[0].tv_sec = 7000; CK("futimesat NULL path", futimesat(fd, NULL, tv)); show("f", "f");
  tv[0].tv_sec = 8000; CK("lutimes", lutimes("l", tv)); show("link", "l"); show("f unchanged", "f");
  struct timespec ts[2] = {{9000, 1}, {10000, 999999999}};
  CK("futimens", futimens(fd, ts)); show("f", "f");
  ts[0].tv_sec = 11000; CK("utimensat", utimensat(AT_FDCWD, "f", ts, 0)); show("f", "f");
  ts[0].tv_sec = 12000; CK("utimensat follows", utimensat(AT_FDCWD, "l", ts, 0)); show("f", "f");
  ts[0].tv_sec = 13000; CK("utimensat nofollow", utimensat(AT_FDCWD, "l", ts, AT_SYMLINK_NOFOLLOW)); show("link", "l"); show("f", "f");
  ts[0].tv_nsec = UTIME_OMIT; ts[1].tv_sec = 14000; CK("omit atime", utimensat(AT_FDCWD, "f", ts, 0)); show("f", "f");
  ts[0].tv_nsec = 5; ts[0].tv_sec = 15000; ts[1].tv_nsec = UTIME_OMIT; CK("omit mtime", futimens(fd, ts)); show("f", "f");
  ts[0].tv_nsec = UTIME_OMIT; CK("omit both", utimensat(AT_FDCWD, "f", ts, 0)); show("f", "f");
  CK("omit both on a missing file", utimensat(AT_FDCWD, "none", ts, 0));
  // Far times: before 1970, past 2038, past 2106.
  long long far[] = {-1000, 0, 2147483648LL, 5000000000LL};
  for (int i = 0; i < 4; i++) {
    struct timespec w[2] = {{far[i], 0}, {far[i], 500000000}};
    CK("far", utimensat(AT_FDCWD, "f", w, 0)); show("f", "f");
  }
  ts[0].tv_nsec = UTIME_NOW; ts[1].tv_nsec = UTIME_NOW;
  CK("UTIME_NOW", utimensat(AT_FDCWD, "f", ts, 0));
  fstat(fd, &s); printf("  now %d %d\n", recent(s.st_atime), recent(s.st_mtime));
  utime("f", &u);
  CK("utime NULL", utime("f", NULL)); fstat(fd, &s); printf("  now %d\n", recent(s.st_mtime));
  utime("f", &u);
  CK("utimes NULL", utimes("f", NULL)); fstat(fd, &s); printf("  now %d\n", recent(s.st_mtime));
  utime("f", &u);
  CK("futimens NULL", futimens(fd, NULL)); fstat(fd, &s); printf("  now %d\n", recent(s.st_mtime));
  ts[0].tv_nsec = 1000000000; ts[1].tv_nsec = 0;
  CK("nsec too big", utimensat(AT_FDCWD, "f", ts, 0));
  tv[0].tv_usec = 1000000; CK("usec too big", utimes("f", tv));
  ts[0].tv_nsec = 0;
  CK("utime missing", utime("none", &u));
  CK("utimes missing", utimes("none", NULL));
  CK("futimens bad", futimens(99, ts));
  CK("futimes bad", futimes(99, NULL));
  CK("utimensat bad flag", utimensat(AT_FDCWD, "f", ts, 0x40000));
  CK("lutimes missing", lutimes("none", NULL));
  // A write moves the time on, reading it back shows the change; rename and a later read keep it.
  utime("f", &u);
  write(fd, "y", 1);
  fstat(fd, &s); printf("write moves mtime %d\n", recent(s.st_mtime));
  utime("f", &u);
  ftruncate(fd, 0);
  fstat(fd, &s); printf("truncate moves mtime %d\n", recent(s.st_mtime));
  utime("f", &u);
  CK("rename", rename("f", "g")); show("moved keeps times", "g");
  close(fd);
  show("after close", "g");
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { show("in a child", "g"); struct utimbuf w = {111, 222}; utime("g", &w); fflush(stdout); _exit(0); }
  waitpid(pid, 0, 0);
  show("child's change seen", "g");
  // A folder has times too.
  mkdir("d", 0755);
  CK("utime folder", utime("d", &u)); show("folder", "d");
  put("d/in", "1");
  CK("stat folder", stat("d", &s)); printf("a new name moves the folder's mtime %d\n", recent(s.st_mtime));
  return 0;
}
