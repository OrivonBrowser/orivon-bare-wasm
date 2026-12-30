// A relative path of PATH_MAX - 1 bytes, and a tree deeper than PATH_MAX reached a step at a time.
// covers: f:open f:mkdir f:chdir f:getcwd
#include "t.h"
#include <limits.h>

int main(void) {
  static char deep[5000];
  char part[201];
  struct stat s;
  mkdir("top", 0755);
  chdir("top");
  put("f", "f");
  for (int i = 0; i < 2047; i++) strcat(deep, "./");
  strcat(deep, "f");
  CK("stat 4095 bytes", stat(deep, &s));
  memset(part, 'p', 200);
  part[200] = 0;
  int levels = 0;
  for (; levels < 25; levels++)
    if (mkdir(part, 0755) || chdir(part)) break;
  printf("levels %d\n", levels);
  char *cwd = getcwd(NULL, 0);
  printf("getcwd %s\n", cwd ? (strlen(cwd) > 4096 ? "long" : "short") : en(errno));
  free(cwd);
  return 0;
}
