// build: fork
// A thread that only computes takes a signal marked for it before it can be joined, and a new thread's mask is its own
// from its first call.
#define _GNU_SOURCE
#include <pthread.h>
#include "watch.h"

static volatile sig_atomic_t heard_count;
static void count_heard(int sig) { (void)sig; heard_count++; }
static volatile int thread_up, thread_gone;

static void *takes_it(void *usr) {
  pthread_sigmask(SIG_UNBLOCK, usr, 0);
  thread_up = 1;
  while (!thread_gone) {}
  return 0;
}

static int body(long rounds) {
  struct sigaction act = { .sa_handler = count_heard };
  sigaction(SIGUSR1, &act, 0);
  sigset_t usr;
  sigemptyset(&usr);
  sigaddset(&usr, SIGUSR1);
  sigprocmask(SIG_BLOCK, &usr, 0);
  int missed = 0;
  for (int i = 0; i < rounds; i++) {
    sig_atomic_t before = heard_count;
    pthread_t thread;
    thread_up = thread_gone = 0;
    pthread_create(&thread, 0, takes_it, &usr);
    while (!thread_up) napping(100000);
    kill(getpid(), SIGUSR1);
    thread_gone = 1;
    pthread_join(thread, 0);
    (*progress)++;
    if (heard_count == before) {
      struct timespec second = { 1, 0 };
      missed++;
      sigtimedwait(&usr, 0, &second);
    }
  }
  printf("handlers that had not run when their thread was joined: %d\n", missed);
  return missed != 0;
}

int main(int argc, char **argv) { return watched("thread-end", body, rounds_of(argc, argv, 100)); }
