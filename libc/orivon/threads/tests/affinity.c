// One thread's processors are its own: what a worker is given leaves the main thread's, and a new thread starts with its maker's.
// covers: f:pthread_setaffinity_np f:pthread_getaffinity_np
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <unistd.h>
static volatile int stop;
static void *idle(void *a) { while (!stop) usleep(1000); return 0; }
static int count(pthread_t t) { cpu_set_t s; return pthread_getaffinity_np(t, sizeof s, &s) ? -1 : CPU_COUNT(&s); }
static void *born(void *a) { return (void *)(long)count(pthread_self()); }
static void *pins(void *a) { cpu_set_t one; CPU_ZERO(&one); CPU_SET(0, &one); sched_setaffinity(0, sizeof one, &one); pthread_t c; void *r; pthread_create(&c, 0, born, 0); pthread_join(c, &r); return (void *)(long)((int)(long)r * 10 + count(pthread_self())); }
int main(void) {
  alarm(20); pthread_t t, u; void *r; int all = count(pthread_self()); pthread_create(&t, 0, idle, 0); cpu_set_t one; CPU_ZERO(&one); CPU_SET(0, &one);
  printf("set %d\n", pthread_setaffinity_np(t, sizeof one, &one));
  printf("worker has one %d, main unchanged %d\n", count(t) == 1, count(pthread_self()) == all);
  pthread_create(&u, 0, pins, 0); pthread_join(u, &r); printf("a thread that pins itself, and the one it makes: %ld\n", (long)r);
  printf("main unchanged %d\n", count(pthread_self()) == all); stop = 1; pthread_join(t, 0); return 0;
}
