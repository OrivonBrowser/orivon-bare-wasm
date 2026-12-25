// build: fork
// limit: 30
// What a fork's child finds that one lock and one word say about other threads: a pthread_once whose initialiser another
// thread is in runs again in the child, a stream the forking thread holds stays its own, and raise() works.
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static pthread_once_t once = PTHREAD_ONCE_INIT;
static _Atomic int inside, leave, runs;
static volatile sig_atomic_t got;
static void handler(int sig) { got = sig; }

static void slow(void) {
  runs++;
  inside = 1;
  while (!leave) sched_yield();
}
static void quick(void) { runs++; }
static void *initialise(void *arg) { pthread_once(&once, slow); return 0; }

static int status_of(pid_t pid) {
  int status = -1;
  waitpid(pid, &status, 0);
  return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  signal(SIGUSR1, handler);
  pthread_t t;
  pthread_create(&t, 0, initialise, 0);
  while (!inside) sched_yield();
  pid_t pid = fork();
  if (pid == 0) {
    alarm(3);
    pthread_once(&once, quick);
    pthread_once(&once, quick);
    _exit(runs);
  }
  printf("once: the initialiser ran %d times in all in the child\n", status_of(pid));
  leave = 1;
  pthread_join(t, 0);
  pthread_once(&once, quick);
  printf("once: once in the parent, %d\n", runs);

  FILE *f = fopen("/dev/null", "w");
  flockfile(f);
  pid = fork();
  if (pid == 0) {
    alarm(3);
    flockfile(f);
    fputc('x', f);
    funlockfile(f);
    funlockfile(f);
    flockfile(f);
    funlockfile(f);
    got = 0;
    raise(SIGUSR1);
    _exit(got == SIGUSR1 ? 0 : 1);
  }
  printf("held stream: %d\n", status_of(pid));
  funlockfile(f);
  return 0;
}
