// The times of a file that has no name any more are set and kept, on its open descriptor.
// covers: f:futimens f:utimensat f:tmpfile
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

static void show(const char *what, int fd) {
  struct stat st;
  fstat(fd, &st);
  printf("%s: atime %d mtime %d links %d\n", what, st.st_atim.tv_sec == 5 && st.st_atim.tv_nsec == 1000, st.st_mtim.tv_sec == 7 && st.st_mtim.tv_nsec == 2000, (int)st.st_nlink);
}

int main(void) {
  struct timespec t[2] = {{5, 1000}, {7, 2000}};
  struct timeval v[2] = {{5, 1}, {7, 2}};
  int fd = open("gone", O_CREAT | O_RDWR, 0600);
  write(fd, "abc", 3);
  unlink("gone");
  int r = futimens(fd, t);
  printf("futimens %d\n", r);
  show("unlinked", fd);
  int n = open("named", O_CREAT | O_RDWR, 0600);
  printf("utimensat %d\n", utimensat(AT_FDCWD, "named", t, 0));
  show("by name", n);
  unlink("named");
  printf("utimensat by a gone name %d\n", utimensat(AT_FDCWD, "named", t, 0));
  FILE *f = tmpfile();
  printf("futimes %d\n", futimes(fileno(f), v));
  show("tmpfile", fileno(f));
  struct timespec only[2] = {{0, UTIME_OMIT}, {9, 0}};
  futimens(fileno(f), only);
  struct stat st;
  fstat(fileno(f), &st);
  printf("omit keeps atime %d, mtime %d\n", st.st_atim.tv_sec == 5, st.st_mtim.tv_sec == 9);
  return 0;
}
