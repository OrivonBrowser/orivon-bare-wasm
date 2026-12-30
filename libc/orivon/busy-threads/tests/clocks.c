// build: eh
// flags: -lpthread
// covers: f:clock_gettime f:gettimeofday
// A clock never goes back from one thread to another, nor in one: each thread reads the latest time any was told, then the clock.
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
static int clocks[] = { CLOCK_MONOTONIC, CLOCK_REALTIME, CLOCK_BOOTTIME, CLOCK_MONOTONIC_RAW, CLOCK_MONOTONIC_COARSE, CLOCK_REALTIME_COARSE, -1 };
static const char *names[] = { "monotonic", "realtime", "boottime", "raw", "coarse", "realtime coarse", "gettimeofday" };
static _Atomic long long last, back, most;
static int which;
static long long now(void) {
  if (clocks[which] < 0) { struct timeval v; gettimeofday(&v, 0); return v.tv_sec * 1000000000LL + v.tv_usec * 1000LL; }
  struct timespec t; clock_gettime(clocks[which], &t); return t.tv_sec * 1000000000LL + t.tv_nsec;
}
static void raise_to(_Atomic long long *w, long long v) { long long o = *w; while (o < v && !atomic_compare_exchange_weak(w, &o, v)) {} }
static void *watch(void *a) {
  for (int i = 0; i < 60000; i++) {
    long long before = last, t = now();
    if (t < before) { back++; raise_to(&most, before - t); }
    raise_to(&last, t);
  }
  return 0;
}
int main(void) {
  for (which = 0; which < 7; which++) {
    pthread_t t[4]; last = back = most = 0;
    for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, watch, 0);
    for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
    printf("%s went back %lld times, by %lld ns at most\n", names[which], (long long)back, (long long)most);
  }
  struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
  for (int i = 0; i < 100000; i++) clock_gettime(CLOCK_MONOTONIC, &b);
  fprintf(stderr, "clock_gettime %lld ns\n", ((b.tv_sec - a.tv_sec) * 1000000000LL + b.tv_nsec - a.tv_nsec) / 100000);
  return 0;
}
