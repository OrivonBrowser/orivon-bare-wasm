// build: fork
// limit: 240
// fork() in a program with a second thread and a SIGCHLD handler: an earlier child's signal arrives during a later fork,
// and its handler runs only once fork holds no lock of the library.
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define FORKS 2000

// Two threads may run the handler at once.
static _Atomic int reaped, stop;

static void reap(int s) {
  int saved = errno;
  while (waitpid(-1, 0, WNOHANG) > 0) reaped++;
  errno = saved;
}

static void *beside(void *arg) {
  while (!stop) { char *volatile p = malloc(64); free(p); usleep(1000); }
  return arg;
}

int main(void) {
  struct sigaction sa = {.sa_handler = reap, .sa_flags = SA_RESTART};
  sigaction(SIGCHLD, &sa, 0);
  pthread_t t;
  pthread_create(&t, 0, beside, 0);
  int made = 0;
  for (int i = 0; i < FORKS; i++) {
    pid_t pid = fork();
    if (pid == 0) _exit(0);
    if (pid < 0) { printf("fork failed\n"); break; }
    made++;
    while (made - reaped > 4) usleep(100);
  }
  while (reaped < made) usleep(100);
  stop = 1;
  pthread_join(t, 0);
  printf("%d forks, %d children reaped\n", made, reaped);
  return 0;
}
