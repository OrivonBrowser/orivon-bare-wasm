// build: fork
// A signal already pending as a thread starts is taken where its handler may still fork.
// covers: f:waitpid
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t seen, forked;

static void handler(int sig) {
  int status;
  pid_t child = fork();
  if (child == 0) _exit(0);
  if (child > 0 && waitpid(child, &status, 0) == child) forked++;
  seen++;
}

static void *run(void *arg) {
  while (seen <= (long)arg) sched_yield();
  return 0;
}

int main(void) {
  signal(SIGUSR1, handler);
  for (long i = 0; i < 20; i++) {
    pthread_t t;
    pthread_create(&t, 0, run, (void *)i);
    pthread_kill(t, SIGUSR1);
    pthread_join(t, 0);
  }
  printf("handled %d, forked %d\n", (int)seen, (int)forked);
  return 0;
}
