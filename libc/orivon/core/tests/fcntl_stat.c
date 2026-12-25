// glibc's <fcntl.h> declares struct stat, which programs such as Squid fill having included no <sys/stat.h> themselves.
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <sys/types.h>

extern int stat(const char *, struct stat *);

int main(void) {
  struct stat about;
  int ok = stat("/", &about);
  printf("%d %d %d\n", ok, (about.st_mode & S_IFMT) == S_IFDIR, about.st_mtim.tv_sec >= 0);
  printf("%d %d\n", LINE_MAX >= 2048, EXPR_NEST_MAX >= 32);
  return 0;
}
