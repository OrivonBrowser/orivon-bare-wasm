// build: fork
// A signal that arrives while a thread computes, just before it blocks it, is not lost: its handler has run, or a signalfd
// and sigtimedwait find it waiting. One sent to the process is not lost with a thread that ends before it takes it.
// covers: f:waitpid
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sys/signalfd.h>
#include "watch.h"

static volatile sig_atomic_t handled;
static void heard(int sig) { (void)sig; handled++; }

static volatile int up, gone;

// The one thread that takes SIGUSR1, and ends as it is sent.
static void *leaver(void *arg) {
  sigset_t *usr = arg;
  pthread_sigmask(SIG_UNBLOCK, usr, 0);
  up = 1;
  while (!gone) {}
  return 0;
}

static long late;

static long lost_with_a_thread(long rounds, sigset_t *usr) {
  long lost = 0;
  sigprocmask(SIG_BLOCK, usr, 0);
  for (long i = 0; i < rounds; i++) {
    sig_atomic_t before = handled;
    pthread_t thread;
    up = gone = 0;
    pthread_create(&thread, 0, leaver, usr);
    while (!up) napping(100000);
    kill(getpid(), SIGUSR1);
    gone = 1;
    pthread_join(thread, 0);
    late += handled == before;
    struct timespec second = { 1, 0 };
    if (handled == before && sigtimedwait(usr, 0, &second) != SIGUSR1) lost++;
    (*progress)++;
  }
  return lost;
}

static int body(long rounds) {
  volatile long *sent = shared(sizeof *sent);
  volatile long *ready = shared(sizeof *ready);
  struct sigaction act = { .sa_handler = heard };
  sigaction(SIGUSR1, &act, 0);
  sigset_t usr;
  sigemptyset(&usr);
  sigaddset(&usr, SIGUSR1);
  int fd = signalfd(-1, &usr, SFD_NONBLOCK);
  pid_t child = fork();
  if (!child) {
    long lost = 0;
    for (long i = 1; i <= rounds; i++) {
      sig_atomic_t before = handled;
      *ready = i;
      while (*sent < i) {}  // no call here: what is sent waits for the next one
      sigprocmask(SIG_BLOCK, &usr, 0);
      struct signalfd_siginfo info;
      if (read(fd, &info, sizeof info) != sizeof info && handled == before) {
        struct timespec second = { 1, 0 };
        if (sigtimedwait(&usr, 0, &second) != SIGUSR1) lost++;
      }
      sigprocmask(SIG_UNBLOCK, &usr, 0);
    }
    printf("signals lost: %ld\n", lost);
    exit(lost != 0);
  }
  for (long i = 1; i <= rounds; i++) {
    int status;
    while (*ready < i) if (waitpid(child, &status, WNOHANG) == child) return 1;
    kill(child, SIGUSR1);
    *sent = i;
    (*progress)++;
  }
  int status;
  waitpid(child, &status, 0);
  long lost = lost_with_a_thread(rounds, &usr);
  printf("signals lost with a thread: %ld\n", lost);
  printf("handlers that had not run when it ended: %ld\n", late);
  return status != 0 || lost != 0;
}

int main(int argc, char **argv) { return watched("block-in-flight", body, rounds_of(argc, argv, 10)); }
