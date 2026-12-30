// A folder removed while it is open or current: nothing is listed in it or made in it, and it still answers stat.
// covers: f:readdir f:rmdir f:stat
#include "t.h"
#include <dirent.h>

int main(void) {
  mkdir("g", 0755);
  DIR *d = opendir("g");
  CK("rmdir", rmdir("g"));
  printf("lists %s\n", readdir(d) ? "something" : "nothing");
  closedir(d);
  struct stat s;
  char cwd[4096];
  int fd;
  mkdir("gone", 0755);
  chdir("gone");
  CK("rmdir the current folder", rmdir("../gone"));
  CK("stat .", stat(".", &s));
  CKFD("create in it", fd, open("x", O_WRONLY | O_CREAT, 0644));
  CK("mkdir in it", mkdir("y", 0755));
  CK("getcwd", getcwd(cwd, sizeof cwd) ? 0 : -1);
  CK("leave", chdir(".."));
  return 0;
}
