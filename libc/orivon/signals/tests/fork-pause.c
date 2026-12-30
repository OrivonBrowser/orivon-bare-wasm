// A signal sent to a child that waits in pause, having made no call since its fork, is taken at once, as on Linux.
// build: fork
// limit: 20
// covers: f:fork
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void handler(int sig) {}

int main(void) {
  signal(SIGUSR1, handler);
  pid_t child[4];
  for (int i = 0; i < 4; i++)
    if (!(child[i] = fork())) {
      pause();
      _exit(3);
    }
  usleep(500000);
  for (int i = 0; i < 4; i++) kill(child[i], SIGUSR1);
  int woke = 0, status = 0;
  for (int i = 0; i < 4; i++)
    woke += waitpid(child[i], &status, 0) == child[i] && WIFEXITED(status) && WEXITSTATUS(status) == 3;
  printf("woken %d of 4\n", woke);
  return 0;
}
