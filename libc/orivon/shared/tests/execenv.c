// execv and execl hand on the environment as it is now, not as the program was started with it.
// build: fork
// covers: f:execv
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
  if (argc > 1) {
    const char *value = getenv("ORIVON_SET");
    printf("%s sees %s\n", argv[1], value ? value : "nothing");
    return 0;
  }
  setenv("ORIVON_SET", "what was set", 1);
  for (int how = 0; how < 2; how++) {
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
      char *next[] = { argv[0], "execv", NULL };
      if (how == 0) execv("/proc/self/exe", next);
      else execl("/proc/self/exe", argv[0], "execl", (char *)NULL);
      _exit(127);
    }
    int status;
    waitpid(child, &status, 0);
    printf("status %d\n", WEXITSTATUS(status));
  }
  return 0;
}
