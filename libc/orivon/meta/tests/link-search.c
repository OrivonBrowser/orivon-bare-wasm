// A link in a folder that may not be searched cannot be followed, wherever it leads.
// build: eh
// covers: f:chdir
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SHOW(call) do { errno = 0; int r = (call); printf("%s: %s\n", #call, r < 0 ? strerror(errno) : "ok"); } while (0)

int main(void) {
  if (chdir("/tmp") != 0) return 1;
  chmod("locked", 0755);
  unlink("locked/out"); rmdir("locked"); unlink("outside"); unlink("to-link");
  close(open("outside", O_CREAT | O_WRONLY, 0644));
  mkdir("locked", 0755);
  symlink("../outside", "locked/out");
  symlink("locked/out", "to-link");
  chmod("locked", 0);
  struct stat status;
  SHOW(stat("locked/out", &status));
  SHOW(lstat("locked/out", &status));
  SHOW(open("locked/out", O_RDONLY));
  SHOW(stat("to-link", &status));
  SHOW(lstat("to-link", &status));
  SHOW(stat("outside", &status));
  chmod("locked", 0755);
  SHOW(stat("to-link", &status));
  return 0;
}
