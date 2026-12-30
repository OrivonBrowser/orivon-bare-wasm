// covers: f:epoll_wait f:epoll_ctl o:EPOLLEXCLUSIVE o:EPOLLONESHOT o:EPOLLET
#include "common.h"
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <sys/wait.h>

static atomic_int woke, events;
static int ep, efd;
static void *waiter(void *x) {
  struct epoll_event o; int r = epoll_wait(ep, &o, 1, 3000);
  if (r == 1) atomic_fetch_add(&woke, 1);
  return 0;
}
static int eps[8];
static void *own(void *x) {
  struct epoll_event o; int r = epoll_wait(eps[(long)x], &o, 1, 1500);
  if (r == 1) atomic_fetch_add(&woke, 1);
  return 0;
}
static void spawn8(pthread_t *t, void *(*f)(void *)) { for (long i = 0; i < 8; i++) pthread_create(&t[i], 0, f, (void *)i); }
static void join8(pthread_t *t) { for (int i = 0; i < 8; i++) pthread_join(t[i], 0); }

static int work_ep, items[64];
static atomic_int done[64], total;
static void *worker(void *x) {
  struct epoll_event o[4];
  for (;;) {
    int r = epoll_wait(work_ep, o, 4, 500);
    if (r <= 0) return 0;
    for (int i = 0; i < r; i++) {
      int k = o[i].data.u32; eventfd_t v;
      if (eventfd_read(items[k], &v) == 0) { atomic_fetch_add(&done[k], (int)v); atomic_fetch_add(&total, (int)v); }
      struct epoll_event e = {EPOLLIN | EPOLLONESHOT, {.u32 = k}};
      epoll_ctl(work_ep, EPOLL_CTL_MOD, items[k], &e);
    }
  }
}
int main(void) {
  pthread_t t[8];
  struct epoll_event e = {EPOLLIN, {0}};
  // one epoll, eight waiters, edge: one event, one thread
  ep = epoll_create1(0); efd = eventfd(0, EFD_NONBLOCK);
  e.events = EPOLLIN | EPOLLET; epoll_ctl(ep, EPOLL_CTL_ADD, efd, &e);
  spawn8(t, waiter); usleep(300000); eventfd_write(efd, 1); join8(t);
  printf("edge, one epoll: woke %d\n", atomic_load(&woke));
  eventfd_read(efd, &(eventfd_t){0});
  // level: all eight see it
  atomic_store(&woke, 0); e.events = EPOLLIN; epoll_ctl(ep, EPOLL_CTL_MOD, efd, &e);
  spawn8(t, waiter); usleep(300000); eventfd_write(efd, 1); join8(t);
  printf("level, one epoll: woke %d\n", atomic_load(&woke));
  eventfd_read(efd, &(eventfd_t){0});
  // eight epolls, EXCLUSIVE: at least one wakes
  atomic_store(&woke, 0);
  for (int i = 0; i < 8; i++) { eps[i] = epoll_create1(0); e.events = EPOLLIN | EPOLLEXCLUSIVE; if (epoll_ctl(eps[i], EPOLL_CTL_ADD, efd, &e)) printf("add %s\n", en(errno)); }
  spawn8(t, own); usleep(300000); eventfd_write(efd, 1); join8(t);
  printf("exclusive: at least one %d\n", atomic_load(&woke) >= 1);
  eventfd_read(efd, &(eventfd_t){0});
  // an add, and a mod, while another thread waits
  atomic_store(&woke, 0); int ep2 = epoll_create1(0); ep = ep2;
  int p[2]; pipe(p); write(p[1], "x", 1);
  pthread_create(&t[0], 0, waiter, 0); usleep(300000);
  e.events = EPOLLIN; epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e); pthread_join(t[0], 0);
  printf("added while waiting: woke %d\n", atomic_load(&woke));
  atomic_store(&woke, 0); e.events = 0; epoll_ctl(ep, EPOLL_CTL_MOD, p[0], &e);
  pthread_create(&t[0], 0, waiter, 0); usleep(300000);
  e.events = EPOLLIN; epoll_ctl(ep, EPOLL_CTL_MOD, p[0], &e); pthread_join(t[0], 0);
  printf("modified while waiting: woke %d\n", atomic_load(&woke));
  // another thread closes the only other end while it waits
  atomic_store(&woke, 0); int q[2]; pipe(q); ep = epoll_create1(0); e.events = EPOLLIN; epoll_ctl(ep, EPOLL_CTL_ADD, q[0], &e);
  pthread_create(&t[0], 0, waiter, 0); usleep(300000); close(q[1]); pthread_join(t[0], 0);
  printf("writer closed while waiting: woke %d\n", atomic_load(&woke));
  // a pool over oneshot: every count arrives once
  work_ep = epoll_create1(0);
  for (int i = 0; i < 64; i++) { items[i] = eventfd(0, EFD_NONBLOCK); struct epoll_event x = {EPOLLIN | EPOLLONESHOT, {.u32 = i}}; epoll_ctl(work_ep, EPOLL_CTL_ADD, items[i], &x); }
  spawn8(t, worker);
  for (int round = 0; round < 50; round++) { for (int i = 0; i < 64; i++) eventfd_write(items[i], 1); usleep(1000); }
  join8(t);
  int bad = 0; for (int i = 0; i < 64; i++) if (atomic_load(&done[i]) != 50) bad++;
  printf("pool: total %d, short %d\n", atomic_load(&total), bad);
  // across fork is in epoll_fork.c
  return 0;
}
