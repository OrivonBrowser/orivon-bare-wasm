// A name that goes through 40 symbolic links is found, one that goes through 41 is ELOOP, whatever asks for it: links one
// after the other, and links to links.
// covers: f:realpath f:stat f:open f:access f:symlink
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *said(int bad) { return !bad ? "ok" : errno == ELOOP ? "ELOOP" : strerror(errno); }

static void all(const char *how, int n, const char *path) {
  struct stat s;
  char real[PATH_MAX], *own;
  printf("%d %s: stat %s", n, how, said(stat(path, &s)));
  printf(", open %s", said(open(path, O_RDONLY) < 0));
  printf(", access %s", said(access(path, R_OK)));
  printf(", chdir and back %s", said(chdir(path)));
  if (chdir(getenv("TOP"))) printf("(lost)");
  char *found = realpath(path, real);
  printf(", realpath %s %s", said(!found), found ? strrchr(found, '/') : "");
  own = realpath(path, 0);
  printf(", allocated %s\n", said(!own));
  free(own);
}

int main(void) {
  char top[PATH_MAX];
  setenv("TOP", getcwd(top, sizeof top), 1);
  mkdir("sl", 0700);
  mkdir("sl/child", 0700);
  symlink("..", "sl/child/up");
  for (int n = 38; n <= 42; n++) {
    char path[1024] = "sl";
    for (int i = 0; i < n; i++) strcat(path, "/child/up");
    all("one after the other", n, path);
  }
  for (int n = 1; n <= 42; n++) {
    char name[16], to[16];
    snprintf(name, sizeof name, "l%d", n);
    snprintf(to, sizeof to, n == 1 ? "sl/child" : "l%d", n - 1);
    symlink(to, name);
    if (n > 38) all("links to links", n, name);
  }
  symlink("round", "round");
  all("in a ring", 1, "round");
  return 0;
}
