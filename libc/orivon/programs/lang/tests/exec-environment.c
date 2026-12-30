// What a runtime does when a program changes its environment and starts another: execv passes the environment as it is now, and
// build: fork
// env: GONE=there
// execve with no array gives the new program none.
// covers: f:execl f:execv
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void run (const char *what, const char *self, int how) {
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    char *argv[] = { (char *)self, "show", (char *)what, NULL };
    if (how == 0) execv(self, argv);
    else if (how == 1) execl(self, self, "show", what, (char *)NULL);
    else execve(self, argv, NULL);
    _exit(127);
  }
  int status = 0;
  waitpid(child, &status, 0);
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) printf("%s: failed\n", what);
}

int main (int argc, char **argv) {
  if (argc > 2) {
    const char *mine = getenv("MINE"), *gone = getenv("GONE");
    printf("%s: MINE=%s GONE=%s\n", argv[2], mine ? mine : "(unset)", gone ? gone : "(unset)");
    return 0;
  }
  const char *self = "/proc/self/exe";
  setenv("MINE", "set after the start", 1);
  unsetenv("GONE");
  run("execv", self, 0);
  run("execl", self, 1);
  run("execve with no array", self, 2);
  clearenv();
  run("execv after clearenv", self, 0);
  return 0;
}
