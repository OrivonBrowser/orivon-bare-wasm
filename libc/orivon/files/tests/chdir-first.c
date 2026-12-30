// build: fork
// A program's first chdir, by a relative name, just after it was started in a folder: as `env -C` does it.
// covers: f:access f:chdir f:fork f:getcwd
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *tail(void) {
  static char cwd[PATH_MAX];
  if (!getcwd(cwd, sizeof cwd)) return "?";
  char *two = strstr(cwd, "/top");
  return two ? two : cwd;
}

int main(int argc, char **argv) {
  if (argc > 1) {
    int r = chdir("sub");
    printf("started there, chdir sub: %d %s\n", r, tail());
    printf("a file by its name: %d\n", access("here", F_OK));
    r = chdir("..");
    printf("back: %d %s\n", r, tail());
    return 0;
  }
  mkdir("top", 0755);
  mkdir("top/sub", 0755);
  fclose(fopen("top/sub/here", "w"));
  if (chdir("top")) return 1;
  if (!fork()) {
    execl("/proc/self/exe", argv[0], "again", (char *)0);
    _exit(127);
  }
  wait(0);
  return 0;
}
