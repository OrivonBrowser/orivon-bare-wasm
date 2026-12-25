// build: fork
// Fork handlers declared with another type.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static int prepared, parented, childed;
static int before() { prepared++; return 0; }
static void in_parent(int unused) { parented++; }
static int in_child(void *unused) { childed++; return 0; }

int main(void) {
  pthread_atfork((void (*)(void))before, (void (*)(void))in_parent, (void (*)(void))in_child);
  pid_t child = fork();
  if (child == 0) _exit(10 * prepared + childed);
  int status;
  waitpid(child, &status, 0);
  printf("child %d, parent %d %d\n", WEXITSTATUS(status), prepared, parented);
  return 0;
}
