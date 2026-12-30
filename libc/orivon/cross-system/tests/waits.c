// How long short waits take, each a hundred times or so: none ends early, and on the whole none takes several times what was asked.
// The numbers go to stderr, which is not compared: a system that ends waits late, or starts programs slowly, shows there.
// build: fork
// limit: 120
// covers: f:usleep f:nanosleep f:poll f:pthread_cond_timedwait f:sem_timedwait f:sigtimedwait
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static struct timespec after(int ms) {
  struct timespec t;
  clock_gettime(CLOCK_REALTIME, &t);
  t.tv_nsec += ms * 1000000L;
  t.tv_sec += t.tv_nsec / 1000000000L;
  t.tv_nsec %= 1000000000L;
  return t;
}
static int order(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static sem_t sem;

static void by_usleep(int ms) { usleep(ms * 1000); }
static void by_poll(int ms) { poll(0, 0, ms); }
static void by_cond(int ms) { struct timespec t = after(ms); pthread_mutex_lock(&mutex); while (pthread_cond_timedwait(&cond, &mutex, &t) == 0) ; pthread_mutex_unlock(&mutex); }
static void by_sem(int ms) { struct timespec t = after(ms); while (sem_timedwait(&sem, &t) && errno == EINTR) ; }
static void by_signal(int ms) { sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); sigtimedwait(&s, 0, &(struct timespec){0, ms * 1000000L}); }

static void waits(const char *name, void (*one)(int), int ms, int times) {
  static double took[200];
  int early = 0;
  for (int i = 0; i < times; i++) {
    double from = now();
    one(ms);
    took[i] = now() - from;
    /* The clock that ends the wait may be a coarser one than the clock read here. */
    if (took[i] < ms - 1) early++;
  }
  qsort(took, times, sizeof *took, order);
  double middle = took[times / 2];
  fprintf(stderr, "%-8s %3d ms: least %.2f middle %.2f nine in ten %.2f most %.2f\n", name, ms, took[0], middle, took[times * 9 / 10], took[times - 1]);
  printf("%s %d ms: early %d, %s\n", name, ms, early, middle < ms + 40 ? "about as long as asked" : "far too long");
  fflush(stdout);
}

static void *nothing(void *arg) { return arg; }
static void made(const char *name, int times, double from) { fprintf(stderr, "%-8s %.2f ms each\n", name, (now() - from) / times); }

int main(void) {
  sem_init(&sem, 0, 0);
  sigset_t s;
  sigemptyset(&s);
  sigaddset(&s, SIGUSR1);
  sigprocmask(SIG_BLOCK, &s, 0);
  int each[] = {1, 10, 50};
  for (int i = 0; i < 3; i++) {
    int times = each[i] == 50 ? 20 : 100;
    waits("usleep", by_usleep, each[i], times);
    waits("poll", by_poll, each[i], times);
    waits("cond", by_cond, each[i], times);
    waits("sem", by_sem, each[i], times);
    waits("signal", by_signal, each[i], times);
  }
  double from = now();
  for (int i = 0; i < 2000; i++) getppid();
  made("getppid", 2000, from);
  from = now();
  for (int i = 0; i < 50; i++) { pthread_t t; pthread_create(&t, 0, nothing, 0); pthread_join(t, 0); }
  made("thread", 50, from);
  from = now();
  for (int i = 0; i < 20; i++) { pid_t pid = fork(); if (!pid) _exit(0); waitpid(pid, 0, 0); }
  made("fork", 20, from);
  int there[2], back[2];
  pipe(there);
  pipe(back);
  pid_t pid = fork();
  if (!pid) { char c; close(there[1]); while (read(there[0], &c, 1) == 1) write(back[1], &c, 1); _exit(0); }
  from = now();
  for (int i = 0; i < 500; i++) { char c = 0; write(there[1], &c, 1); read(back[0], &c, 1); }
  made("pipe", 500, from);
  close(there[1]);
  waitpid(pid, 0, 0);
  from = now();
  for (int i = 0; i < 100; i++) { FILE *f = fopen("f", "w"); fputs("x", f); fclose(f); unlink("f"); }
  made("file", 100, from);
  puts("done");
  return 0;
}
