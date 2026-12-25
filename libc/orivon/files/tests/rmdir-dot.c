// build: eh
// rmdir of "." and "..", which `tar --remove-files .` and `rm` count on being refused.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "errname.h"

static void said(const char *what, int r) { printf("%s: %s\n", what, r ? errname(errno) : "0"); }

int main(void) {
  mkdir("top", 0755);
  chdir("top");
  mkdir("a", 0755);
  chdir("a");
  said("unlinkat .", unlinkat(AT_FDCWD, ".", AT_REMOVEDIR));
  int fd = open(".", O_RDONLY);
  said("unlinkat of the folder's own .", unlinkat(fd, ".", AT_REMOVEDIR));
  said("rmdir ./", rmdir("./"));
  said("rmdir ..", rmdir(".."));
  int up = open("..", O_RDONLY);
  said("unlinkat a/.", unlinkat(up, "a/.", AT_REMOVEDIR));
  said("rmdir nothing/.", rmdir("nothing/."));
  said("still there", access("../a", F_OK));
  said("rmdir by name", unlinkat(up, "a", AT_REMOVEDIR));
  return 0;
}
