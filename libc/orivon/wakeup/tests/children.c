// build: fork
// Several children end at once, and the SIGCHLD handler and waitpid collect every one of them. Then vfork in a program
// with threads, with signals sent to the parent while the child borrows it.
// covers: f:waitpid
#include <errno.h>
#include <pthread.h>
#include "watch.h"

static volatile sig_atomic_t alive;
static void reaped(int sig) {
  (void)sig;
  int e = errno;
  while (waitpid(-1, 0, WNOHANG) > 0) alive--;
  errno = e;
}
static volatile int over;
static void *spinner(void *arg) {
  (void)arg;
  while (!over) napping(100000);
  return 0;
}
static void heard(int sig) { (void)sig; }

static int body(long rounds) {
  struct sigaction act = { .sa_handler = reaped };
  sigaction(SIGCHLD, &act, 0);
  act.sa_handler = heard;
  sigaction(SIGUSR1, &act, 0);
  sigset_t chld, old;
  sigemptyset(&chld); sigaddset(&chld, SIGCHLD);
  for (long i = 0; i < rounds; i++) {
    sigprocmask(SIG_BLOCK, &chld, &old);
    for (int k = 0; k < 6; k++) {
      pid_t p = fork();
      if (!p) _exit(0);
      if (p > 0) alive++;
    }
    while (alive > 0) sigsuspend(&old);
    sigprocmask(SIG_SETMASK, &old, 0);
    (*progress)++;
  }
  signal(SIGCHLD, SIG_DFL);
  pthread_t threads[3];
  for (int t = 0; t < 3; t++) pthread_create(&threads[t], 0, spinner, 0);
  for (long i = 0; i < rounds * 3; i++) {
    pid_t parent = getpid();
    pid_t p = vfork();
    if (!p) { kill(parent, SIGUSR1); _exit(7); }
    int status;
    while (waitpid(p, &status, 0) < 0) if (errno != EINTR) exit(3);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 7) exit(4);
    (*progress)++;
  }
  over = 1;
  for (int t = 0; t < 3; t++) pthread_join(threads[t], 0);
  return 0;
}

int main(int argc, char **argv) { return watched("children", body, rounds_of(argc, argv, 100)); }
