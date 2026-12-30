// build: fork
// covers: p:/bin/sh
// A program that asks whether a tool is there runs "tool --version" and takes a status of 0 for yes (LuaRocks, many
// configure scripts). Every utility of /bin answers it, and --help, as the GNU ones do.
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

int main(void) {
  static const char *tools[] = { "awk", "base64", "basename", "cat", "cmp", "cp", "cut", "date", "diff", "dirname",
    "find", "grep", "egrep", "gzip", "head", "id", "install", "ln", "ls", "md5sum", "mkdir", "mktemp", "mv", "rm",
    "sed", "sha256sum", "sort", "stat", "tail", "tar", "tee", "touch", "tr", "uname", "uniq", "wc", "xargs", 0 };
  for (int i = 0; tools[i]; i++) {
    char cmd[160];
    snprintf(cmd, sizeof cmd, "%s --version < /dev/null > /dev/null 2>&1", tools[i]);
    int version = system(cmd);
    snprintf(cmd, sizeof cmd, "%s --help < /dev/null > /dev/null 2>&1", tools[i]);
    int help = system(cmd);
    printf("%s: --version %d, --help %d\n", tools[i], WEXITSTATUS(version), WEXITSTATUS(help));
  }
  return 0;
}
