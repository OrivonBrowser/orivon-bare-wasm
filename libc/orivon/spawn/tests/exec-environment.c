// What a program changes in its environment reaches the program it becomes, through every exec that takes no environment
// of its own: execv, execl and execvp.
// build: fork
// env: KEPT=yes
// covers: f:execl f:execv f:execvp
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static const char *get(const char *name) { const char *v = getenv(name); return v ? v : "-"; }

static void run(const char *self, int how) {
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    char *argv[] = { (char *)self, "child", 0 };
    if (how == 0) execv(self, argv);
    if (how == 1) execl(self, self, "child", (char *)0);
    if (how == 2) execvp(self, argv);
    _exit(127);
  }
  int status;
  waitpid(pid, &status, 0);
  if (status) printf("child %d ended with %d\n", how, status);
}

int main(int argc, char **argv) {
  if (argc > 1) { printf("SET=%s KEPT=%s OWN=%s\n", get("SET"), get("KEPT"), get("OWN")); return 0; }
  setenv("SET", "by setenv", 1);
  unsetenv("KEPT");
  for (int how = 0; how < 3; how++) run("/proc/self/exe", how);
  static char *own[] = { "OWN=replaced", 0 };
  environ = own;
  for (int how = 0; how < 3; how++) run("/proc/self/exe", how);
  clearenv();
  run("/proc/self/exe", 0);
  return 0;
}
