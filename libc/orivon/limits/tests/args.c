// covers: f:execve f:posix_spawn
// build: fork
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <sys/wait.h>
extern char **environ;
static void run(const char *self, char **av, char **ev, const char *what) {
  pid_t pid; fflush(stdout);
  int r = posix_spawn(&pid, self, 0, 0, av, ev);
  if (r) { printf("%s: spawn %s\n", what, en(r)); }
  else { int st; waitpid(pid, &st, 0); printf("%s: status %d\n", what, WIFEXITED(st) ? WEXITSTATUS(st) : -WTERMSIG(st)); }
  pid = fork();
  if (pid == 0) { execve(self, av, ev); printf("%s: exec %s\n", what, en(errno)); fflush(stdout); _exit(3); }
  int st; waitpid(pid, &st, 0); printf("%s: forked status %d\n", what, WIFEXITED(st) ? WEXITSTATUS(st) : -WTERMSIG(st));
}
static char *str(int n, int c) { char *s = malloc(n + 1); memset(s, c, n); s[n] = 0; return s; }
int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "child")) {
    size_t t = 0; for (int i = 2; i < argc; i++) t += strlen(argv[i]); size_t et = 0; int ne = 0; for (char **p = environ; *p; p++) et += strlen(*p), ne++;
    printf("child argc %d bytes %zu env %d bytes %zu\n", argc - 2, t, ne, et); return 0;
  }
  const char *self = "/proc/self/exe";
  printf("ARG_MAX>=131072 %d\n", sysconf(_SC_ARG_MAX) >= 131072);
  char *ev[] = {"A=1", 0};
  { char *av[] = {"a", "child", str(131071, 'x'), 0}; run(self, av, ev, "one of 131071"); }
  { char *av[] = {"a", "child", str(131072, 'x'), 0}; run(self, av, ev, "one of 131072"); }
  { char *big = str(131072, 'E'); big[1] = '='; char *e2[] = {big, 0}; char *av[] = {"a", "child", 0}; run(self, av, e2, "env of 131072"); }
  { static char *av[20]; av[0] = "a"; av[1] = "child"; for (int i = 2; i < 12; i++) av[i] = str(100000, 'y'); run(self, av, ev, "1 MB in 10"); }
  { static char *av[50]; av[0] = "a"; av[1] = "child"; for (int i = 2; i < 34; i++) av[i] = str(100000, 'y'); run(self, av, ev, "3.2 MB"); }
  { static char *av[100010]; av[0] = "a"; av[1] = "child"; for (int i = 2; i < 100002; i++) av[i] = "z"; run(self, av, ev, "100000 args"); }
  { static char *e2[5000]; for (int i = 0; i < 4000; i++) { e2[i] = malloc(40); sprintf(e2[i], "V%d=%d", i, i); } char *av[] = {"a", "child", 0}; run(self, av, e2, "4000 env"); }
  { char *av[] = {"a", "child", "", "", 0}; char *e2[] = {0}; run(self, av, e2, "empty"); }
  return 0;
}
