// system() in a program built with shared libraries: the status of the shell it ran.
// build: fork
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

int main (void) {
  const char *commands[] = { "exit 0", "exit 3", "kill -s HUP $$" };
  for (int i = 0; i < 3; i++) {
    errno = 0;
    int status = system(commands[i]);
    int after = errno;
    if (status == -1) printf("%s: failed %d\n", commands[i], errno);
    else if (WIFEXITED(status)) printf("%s: exit %d\n", commands[i], WEXITSTATUS(status));
    else printf("%s: signal %d\n", commands[i], WTERMSIG(status));
    printf("errno left alone: %d\n", after);
  }
  return 0;
}
