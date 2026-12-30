// The end of a pseudo terminal belongs to whoever opened the master, who may change its mode.
// covers: f:chmod f:getuid f:grantpt f:ptsname f:stat f:unlockpt
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  struct stat st;
  int master = posix_openpt(O_RDWR | O_NOCTTY);
  if (master < 0 || grantpt(master) || unlockpt(master) || stat(ptsname(master), &st)) return 1;
  printf("owned by the caller: %d\n", st.st_uid == getuid());
  printf("a character device others cannot read: %d\n", S_ISCHR(st.st_mode) && !(st.st_mode & 0004));
  printf("chmod without group and other write: %d\n", chmod(ptsname(master), st.st_mode & ~022) == 0);
  return 0;
}
