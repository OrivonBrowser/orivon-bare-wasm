// build: fork
// What tmux and others do before they run a shell: a new environ of their own, filled with setenv, then exec without
// naming an environment.
// covers: f:execl f:execv f:execvp f:fork
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void show (const char *who) {
  const char *a = getenv("MINE"), *b = getenv("KEPT"), *c = getenv("OLD");
  printf("%s: MINE=%s KEPT=%s OLD=%s\n", who, a ? a : "-", b ? b : "-", c ? c : "-");
  fflush(stdout);
}

static void in_child (int how, const char *self) {
  if (fork() == 0) {
    char **mine = calloc(1, sizeof *mine);
    environ = mine;
    setenv("MINE", "yes", 1);
    mine = NULL;
    putenv("KEPT=put");
    show("before exec");
    if (how == 0) execl(self, self, "child", "execl", (char *) 0);
    if (how == 1) { char *argv[] = { (char *) self, "child", "execv", 0 }; execv(self, argv); }
    if (how == 2) { char *argv[] = { (char *) self, "child", "execvp", 0 }; execvp(self, argv); }
    perror("exec");
    _exit(1);
  }
  wait(0);
}

int main (int argc, char **argv) {
  if (argc > 1) { show(argv[2]); return 0; }
  setenv("OLD", "old", 1);
  for (int how = 0; how < 3; how++) in_child(how, "/proc/self/exe");
  static char *plain[] = { "MINE=array", 0 };
  if (fork() == 0) {
    environ = plain;
    show("array");
    execl("/proc/self/exe", argv[0], "child", "after array", (char *) 0);
    _exit(1);
  }
  wait(0);
  if (fork() == 0) {
    environ = NULL;
    execl("/proc/self/exe", argv[0], "child", "after null", (char *) 0);
    _exit(1);
  }
  wait(0);
  show("parent");
  return 0;
}
