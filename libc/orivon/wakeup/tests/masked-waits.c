// build: fork
// SIGUSR1 sent just as a process is entering or leaving each kind of wait: epoll_pwait, ppoll, pselect with a mask and
// a timeout, sigsuspend, sem_timedwait, a read of a pipe, waitpid and fork. Every signal ends its wait or is taken.
// covers: f:kill f:pipe
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include "watch.h"

static volatile sig_atomic_t taken;
static void heard(int sig) { (void)sig; taken++; }

enum { EPOLL_PWAIT, PPOLL, PSELECT, SIGSUSPEND, SEM, READ, WAITPID, FORK, KINDS };
struct state { volatile long asked, done; sem_t ready; };

static void sleeper(struct state *s, long rounds) {
  sigset_t block, none;
  sigemptyset(&block); sigaddset(&block, SIGUSR1); sigemptyset(&none);
  int events = epoll_create1(0), fds[2];
  if (pipe(fds)) exit(3);
  struct epoll_event event = { .events = EPOLLIN };
  epoll_ctl(events, EPOLL_CTL_ADD, fds[0], &event);
  sem_t never; sem_init(&never, 0, 0);
  // A child of its own that does not end, for waitpid to wait for.
  pid_t kid = fork();
  if (!kid) { signal(SIGUSR1, SIG_IGN); for (;;) pause(); }
  for (long i = 0; i < rounds; i++) {
    int kind = i % KINDS;
    int masked = kind <= SIGSUSPEND;
    sigprocmask(masked ? SIG_BLOCK : SIG_UNBLOCK, &block, 0);
    sig_atomic_t before = taken;
    struct pollfd p = { .fd = fds[0], .events = POLLIN };
    fd_set set; FD_ZERO(&set); FD_SET(fds[0], &set);
    struct timespec minute = { 60, 0 };
    s->asked = i + 1;
    sem_post(&s->ready);
    switch (kind) {
      case EPOLL_PWAIT: while (taken == before) epoll_pwait(events, &event, 1, 60000, &none); break;
      case PPOLL: while (taken == before) ppoll(&p, 1, &minute, &none); break;
      case PSELECT: while (taken == before) pselect(fds[0] + 1, &set, 0, 0, &minute, &none); break;
      case SIGSUSPEND: while (taken == before) sigsuspend(&none); break;
      // Without a mask the signal may come before the wait, which then sleeps on: the sender sends again until it is done.
      case SEM: { while (taken == before) { struct timespec at; clock_gettime(CLOCK_REALTIME, &at); at.tv_sec += 60; sem_timedwait(&never, &at); } break; }
      case READ: { char c; while (taken == before) read(fds[0], &c, 1); break; }
      case WAITPID: while (taken == before) waitpid(kid, 0, 0); break;
      case FORK: {
        pid_t brief = fork();
        if (!brief) _exit(0);
        while (waitpid(brief, 0, 0) < 0 && errno == EINTR) {}
        while (taken == before) sched_yield();
        break;
      }
    }
    s->done = i + 1;
    (*progress)++;
  }
  kill(kid, SIGKILL);
  waitpid(kid, 0, 0);
}

static int body(long rounds) {
  struct state *s = shared(sizeof *s);
  memset(s, 0, sizeof *s);
  sem_init(&s->ready, 1, 0);
  struct sigaction act = { .sa_handler = heard };
  sigaction(SIGUSR1, &act, 0);
  sigset_t block; sigemptyset(&block); sigaddset(&block, SIGUSR1);
  sigprocmask(SIG_BLOCK, &block, 0);
  pid_t pid = fork();
  if (!pid) { sleeper(s, rounds); exit(0); }
  for (long i = 0; i < rounds; i++) {
    while (sem_wait(&s->ready)) {}
    int masked = i % KINDS <= SIGSUSPEND;
    if (i & 8) napping((i % 7) * 30000);
    kill(pid, SIGUSR1);
    // Where no mask closes the gap, one more is sent while the round is not over.
    for (long waited = 0; !masked && s->done <= i; waited++) {
      napping(100000);
      if (waited % 20 == 19 && s->done <= i) kill(pid, SIGUSR1);
      if (waited > 100000) break;
    }
  }
  int status;
  waitpid(pid, &status, 0);
  return status != 0;
}

int main(int argc, char **argv) { return watched("masked-waits", body, rounds_of(argc, argv, 800)); }
