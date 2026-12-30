// covers: f:ppoll f:pselect f:poll f:select
#include "common.h"
#include <poll.h>
#include <sys/select.h>
#include <sys/epoll.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>

static volatile sig_atomic_t got;
static void h(int s) { got++; }
static pthread_t main_thread;
static volatile int go;
static void *kicker(void *x) { for (int i = 0; i < 100; i++) { while (go <= i) sched_yield(); pthread_kill(main_thread, SIGUSR1); } return 0; }
static void *kick_later(void *x) { usleep(200000); pthread_kill(main_thread, (int)(long)x); return 0; }

int main(void) {
  struct sigaction sa = {.sa_handler = h, .sa_flags = SA_RESTART}; sigaction(SIGUSR1, &sa, 0);
  signal(SIGUSR2, SIG_IGN);
  sigset_t blk, open, now; sigemptyset(&open); sigemptyset(&blk); sigaddset(&blk, SIGUSR1);
  int p[2]; pipe(p); struct pollfd v = {p[0], POLLIN, 0};
  struct timespec two = {2, 0}; fd_set rd;
  main_thread = pthread_self();
  // a signal ends each call, whatever SA_RESTART says
  for (int k = 0; k < 4; k++) {
    pthread_t t; got = 0; pthread_create(&t, 0, kick_later, (void *)(long)SIGUSR1);
    int r; errno = 0; FD_ZERO(&rd); FD_SET(p[0], &rd); struct timeval tv = {3, 0}; struct epoll_event e;
    if (k == 0) r = poll(&v, 1, 3000); else if (k == 1) r = select(p[0] + 1, &rd, 0, 0, &tv); else if (k == 2) r = ppoll(&v, 1, &two, 0); else r = pselect(p[0] + 1, &rd, 0, 0, &two, 0);
    printf("interrupted %s: %d %s, ran %d\n", k == 0 ? "poll" : k == 1 ? "select" : k == 2 ? "ppoll" : "pselect", r, en(errno), (int)got);
    pthread_join(t, 0);
    (void)e;
  }
  // an ignored signal does not end it
  pthread_t t; pthread_create(&t, 0, kick_later, (void *)(long)SIGUSR2);
  R("ignored signal", poll(&v, 1, 600)); pthread_join(t, 0);
  // the race the mask closes: the signal is pending before the call
  sigprocmask(SIG_BLOCK, &blk, 0);
  for (int k = 0; k < 2; k++) {
    got = 0; raise(SIGUSR1); printf("pending, ran %d\n", (int)got);
    errno = 0; int r = k == 0 ? ppoll(&v, 1, &two, &open) : pselect(0, 0, 0, 0, &two, &open);
    printf("%s with pending: %d %s, ran %d\n", k == 0 ? "ppoll" : "pselect", r, en(errno), (int)got);
    sigprocmask(SIG_SETMASK, 0, &now); printf("blocked again %d\n", sigismember(&now, SIGUSR1));
  }
  // a ready descriptor and a pending signal at once
  write(p[1], "a", 1); got = 0; raise(SIGUSR1);
  errno = 0; int n = ppoll(&v, 1, &two, &open);
  printf("ppoll ready and pending: ready or interrupted %d\n", n == 1 || (n == -1 && errno == EINTR));
  sigprocmask(SIG_SETMASK, 0, &now); printf("blocked again %d\n", sigismember(&now, SIGUSR1));
  sigprocmask(SIG_UNBLOCK, &blk, 0); printf("ran after unblock %d\n", (int)(got > 0));
  sigprocmask(SIG_BLOCK, &blk, 0);
  char c; read(p[0], &c, 1);
  // a zero timeout with a pending signal
  got = 0; raise(SIGUSR1); struct timespec zero = {0, 0};
  R("ppoll zero timeout pending", ppoll(&v, 1, &zero, &open)); printf("ran %d\n", (int)got);
  // a mask that keeps it blocked
  got = 0; raise(SIGUSR1); struct timespec short_ = {0, 50000000};
  R("ppoll with it kept blocked", ppoll(&v, 1, &short_, &blk)); printf("ran %d\n", (int)got);
  R("pselect opens it", pselect(0, 0, 0, 0, &two, &open)); printf("ran %d\n", (int)got);
  // 100 rounds against a thread: none lost, none hangs
  pthread_create(&t, 0, kicker, 0);
  int lost = 0; got = 0;
  for (int i = 0; i < 100; i++) {
    sig_atomic_t before = got; go = i + 1;
    struct timespec five = {5, 0};
    int r = ppoll(&v, 1, &five, &open);
    if (r != -1 || got == before) lost++;
  }
  pthread_join(t, 0);
  printf("rounds lost %d, ran %d\n", lost, (int)got);
  return 0;
}
