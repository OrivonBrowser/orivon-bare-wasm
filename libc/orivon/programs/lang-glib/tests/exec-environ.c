// build: fork
// A program started by any of the exec calls gets the environment the caller has at that moment: GLib marks its test
// subprocesses with setenv and starts them with execv or posix_spawn.
// covers: f:execl f:execv f:execvp f:fork f:getenv f:posix_spawn
#define _GNU_SOURCE
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void run (const char *how, char *self)
{
  fflush(stdout);
  char *argv[] = { self, (char *)how, NULL };
  pid_t pid;
  if (!strcmp(how, "posix_spawn")) posix_spawn(&pid, self, NULL, NULL, argv, environ);
  else if (!(pid = fork())) {
    if (!strcmp(how, "execv")) execv(self, argv);
    else if (!strcmp(how, "execl")) execl(self, self, how, (char *)NULL);
    else if (!strcmp(how, "execvp")) execvp(self, argv);
    else execve(self, argv, environ);
    _exit(9);
  }
  waitpid(pid, NULL, 0);
}

int main (int argc, char **argv)
{
  if (argc > 1) {
    printf("%s: %s %s\n", argv[1], getenv("MARK") ? getenv("MARK") : "(unset)", getenv("GONE") ? "kept" : "gone");
    return 0;
  }
  setenv("GONE", "1", 1);
  setenv("MARK", "set", 1);
  unsetenv("GONE");
  const char *how[] = { "execv", "execl", "execvp", "execve", "posix_spawn" };
  for (int i = 0; i < 5; i++) run(how[i], "/proc/self/exe");
  return 0;
}
