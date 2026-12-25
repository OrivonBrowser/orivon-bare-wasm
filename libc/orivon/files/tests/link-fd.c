// build: eh
// A descriptor of a link itself (O_PATH and O_NOFOLLOW) is read with an empty path: how chmod of a name that may be a
// link looks before it changes anything.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "errname.h"

static void read_of(const char *name) {
  char to[64];
  int fd = openat(AT_FDCWD, name, O_PATH | O_NOFOLLOW);
  ssize_t n = readlinkat(fd, "", to, sizeof to - 1);
  if (n < 0) printf("%s: %s\n", name, errname(errno));
  else printf("%s: -> %.*s\n", name, (int)n, to);
  close(fd);
}

int main(void) {
  struct stat st;
  close(open("f", O_CREAT | O_WRONLY, 0644));
  mkdir("d", 0755);
  symlink("f", "l");
  symlink("nowhere", "dangling");
  read_of("l");
  read_of("dangling");
  read_of("f");
  read_of("d");
  int r = fchmodat(AT_FDCWD, "f", 0600, AT_SYMLINK_NOFOLLOW);
  stat("f", &st);
  printf("chmod f: %d %o\n", r, st.st_mode & 07777);
  r = fchmodat(AT_FDCWD, "l", 0700, AT_SYMLINK_NOFOLLOW);
  printf("chmod l: %s\n", r ? errname(errno) : "done");
  stat("f", &st);
  printf("f after: %o\n", st.st_mode & 07777);
  return 0;
}
