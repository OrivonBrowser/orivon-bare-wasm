// covers: f:sigqueue f:timer_create f:timerfd_create f:epoll_create1 f:epoll_wait f:inotify_init1 f:inotify_add_watch f:mmap f:munmap
// limit: 200
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/resource.h>
static const char *e(long r) { return r >= 0 ? "ok" : en(errno); }
static volatile int got, last, order_bad;
static void h(int s, siginfo_t *i, void *u) { if (i->si_value.sival_int != last + 1) order_bad++; last = i->si_value.sival_int; got++; }
static volatile int fired[2000];
static void th(int s, siginfo_t *i, void *u) { fired[i->si_value.sival_int]++; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  struct rlimit l; getrlimit(RLIMIT_NOFILE, &l); l.rlim_cur = 4096; setrlimit(RLIMIT_NOFILE, &l);
  /* signals queued */
  struct sigaction sa = {0}; sa.sa_sigaction = h; sa.sa_flags = SA_SIGINFO; sigaction(SIGRTMIN, &sa, 0);
  sigset_t m, o; sigemptyset(&m); sigaddset(&m, SIGRTMIN); sigprocmask(SIG_BLOCK, &m, &o);
  int n = 0; for (int i = 1; i <= 1000; i++) if (sigqueue(getpid(), SIGRTMIN, (union sigval){.sival_int = i}) == 0) n++;
  sigprocmask(SIG_SETMASK, &o, 0);
  printf("queued %d got %d out of order %d\n", n, got, order_bad);
  /* many posix timers */
  sa.sa_sigaction = th; sigaction(SIGUSR1, &sa, 0); sigaction(SIGRTMIN + 1, &sa, 0);
  static timer_t t[1000]; int made = 0;
  for (int i = 0; i < 1000; i++) { struct sigevent ev = {0}; ev.sigev_notify = SIGEV_SIGNAL; ev.sigev_signo = SIGRTMIN + 1; ev.sigev_value.sival_int = i; if (timer_create(CLOCK_MONOTONIC, &ev, &t[i])) break; made++; struct itimerspec it = {{0, 0}, {0, 1000000 * (i % 50 + 1)}}; timer_settime(t[i], 0, &it, 0); }
  printf("timers %d\n", made);
  { struct timespec ts = {1, 0}; while (nanosleep(&ts, &ts)) ; }
  int once = 0; for (int i = 0; i < 1000; i++) once += fired[i] == 1; printf("fired once %d\n", once);
  int del = 0; for (int i = 0; i < made; i++) del += timer_delete(t[i]) == 0; printf("deleted %d\n", del);
  /* 1000 timerfds in one epoll */
  static int tf[1000]; int ep = epoll_create1(0); made = 0;
  for (int i = 0; i < 1000; i++) { tf[i] = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK); if (tf[i] < 0) break; struct itimerspec it = {{0, 0}, {0, 1000000 * (i % 100 + 1)}}; timerfd_settime(tf[i], 0, &it, 0); struct epoll_event ev = {EPOLLIN, {.u32 = i}}; if (epoll_ctl(ep, EPOLL_CTL_ADD, tf[i], &ev)) break; made++; }
  printf("timerfds %d\n", made);
  static struct epoll_event evs[2000]; int total = 0;
  while (total < made) { int k = epoll_wait(ep, evs, 2000, 2000); if (k <= 0) break; for (int i = 0; i < k; i++) { uint64_t v; if (read(tf[evs[i].data.u32], &v, 8) == 8) total += v; } }
  printf("expirations %d\n", total);
  for (int i = 0; i < made; i++) close(tf[i]); close(ep);
  /* 2000 eventfds in one epoll */
  ep = epoll_create1(0); static int ef[2000]; made = 0;
  for (int i = 0; i < 2000; i++) { ef[i] = eventfd(0, EFD_NONBLOCK); struct epoll_event ev = {EPOLLIN, {.u32 = i}}; if (ef[i] < 0 || epoll_ctl(ep, EPOLL_CTL_ADD, ef[i], &ev)) break; made++; }
  uint64_t one = 1; for (int i = 0; i < made; i++) write(ef[i], &one, 8);
  static char seen[2000]; int distinct = 0; for (int r = 0; r < 100 && distinct < made; r++) { int k = epoll_wait(ep, evs, 2000, 0); for (int i = 0; i < k; i++) { distinct += !seen[evs[i].data.u32]; seen[evs[i].data.u32] = 1; } }
  int small = epoll_wait(ep, evs, 7, 0); printf("eventfds %d seen %d small %d\n", made, distinct, small);
  errno = 0; printf("maxevents 0 %s\n", e(epoll_wait(ep, evs, 0, 0)));
  for (int i = 0; i < made; i++) close(ef[i]); printf("after close %d\n", epoll_wait(ep, evs, 2000, 0)); close(ep);
  /* watches */
  mkdir("/tmp/limw2", 0700); int in = inotify_init1(IN_NONBLOCK); static int wd[1500]; made = 0; char name[64];
  for (int i = 0; i < 1500; i++) { sprintf(name, "/tmp/limw2/%d", i); mkdir(name, 0700); wd[i] = inotify_add_watch(in, name, IN_CREATE | IN_DELETE); if (wd[i] < 0) { printf("watch %d %s\n", i, en(errno)); break; } made++; }
  printf("watches %d\n", made);
  for (int i = 0; i < made; i++) { sprintf(name, "/tmp/limw2/%d/x", i); close(open(name, O_CREAT | O_WRONLY, 0600)); }
  int events = 0; char b[8192]; long r; while ((r = read(in, b, sizeof b)) > 0) for (char *p = b; p < b + r;) { struct inotify_event *ie = (void *)p; if (ie->mask & IN_CREATE) events++; if (ie->mask & IN_Q_OVERFLOW) printf("overflow\n"); p += sizeof *ie + ie->len; }
  printf("create events %d\n", events);
  for (int i = 0; i < made; i++) { sprintf(name, "/tmp/limw2/%d/x", i); unlink(name); sprintf(name, "/tmp/limw2/%d", i); rmdir(name); }
  close(in); rmdir("/tmp/limw2");
  /* mappings */
  static void *maps[4000]; made = 0;
  for (int i = 0; i < 4000; i++) { maps[i] = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (maps[i] == MAP_FAILED) break; *(int *)maps[i] = i; made++; }
  int bad = 0; for (int i = 0; i < made; i++) bad += *(int *)maps[i] != i || munmap(maps[i], 65536);
  printf("maps %d bad %d\n", made, bad);
  return 0;
}
