// What a program counts on at its start and when it stamps files: errno is 0, and UTIME_NOW and UTIME_OMIT do what they say.
// covers: f:utimensat
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static void stamp(const char *label, int fd, long atime, long mtime) {
  struct timespec set[2] = {{1000, 0}, {1000, 0}}, next[2] = {{2000, atime}, {2000, mtime}};
  struct stat st;
  futimens(fd, set);
  int result = futimens(fd, next);
  fstat(fd, &st);
  // 0: left alone, 1: the given time, 2: now.
  printf("%s %d atime %d mtime %d\n", label, result, st.st_atime == 1000 ? 0 : st.st_atime == 2000 ? 1 : 2,
         st.st_mtime == 1000 ? 0 : st.st_mtime == 2000 ? 1 : 2);
}

int main(void) {
  printf("errno at start %d\n", errno);
  int fd = open("stamp", O_CREAT | O_RDWR, 0600);
  stamp("now now", fd, UTIME_NOW, UTIME_NOW);
  stamp("omit omit", fd, UTIME_OMIT, UTIME_OMIT);
  stamp("now omit", fd, UTIME_NOW, UTIME_OMIT);
  stamp("omit now", fd, UTIME_OMIT, UTIME_NOW);
  stamp("given omit", fd, 0, UTIME_OMIT);
  stamp("omit given", fd, UTIME_OMIT, 0);
  struct timespec touch[2] = {{0, UTIME_NOW}, {0, UTIME_NOW}};
  printf("by name %d\n", utimensat(AT_FDCWD, "stamp", touch, 0));
  unlink("stamp");
  return 0;
}
