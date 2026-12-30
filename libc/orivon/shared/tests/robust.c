// build: fork
// covers: f:kill f:pthread_mutex_consistent f:pthread_mutex_init f:pthread_mutex_lock f:pthread_mutex_unlock f:pthread_mutexattr_setpshared
// covers: f:pthread_mutexattr_setrobust
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
struct all { pthread_mutex_t lock; volatile int held; };
static void one(const char *how, struct all *s, int kill_it) {
  printf("--- %s\n", how);
  s->held = 0;
  pid_t child = fork();
  if (child == 0) { pthread_mutex_lock(&s->lock); s->held = 1; if (kill_it) for (;;) pause(); _exit(0); }
  while (!s->held) usleep(1000);
  if (kill_it) kill(child, SIGKILL);
  struct timespec until; clock_gettime(CLOCK_REALTIME, &until); until.tv_sec += 5;
  int got = pthread_mutex_timedlock(&s->lock, &until);
  SAY(got == EOWNERDEAD);
  if (got == EOWNERDEAD) { SAY(pthread_mutex_consistent(&s->lock)); SAY(pthread_mutex_unlock(&s->lock)); }
  wait(NULL);
  SAY(pthread_mutex_lock(&s->lock)); SAY(pthread_mutex_unlock(&s->lock));
}
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  struct all *s = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pthread_mutexattr_t ma; pthread_mutexattr_init(&ma);
  SAY(pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_SHARED));
  SAY(pthread_mutexattr_setrobust(&ma, PTHREAD_MUTEX_ROBUST));
  SAY(pthread_mutex_init(&s->lock, &ma));
  one("the owner exits", s, 0);
  one("the owner is killed", s, 1);
  return 0;
}
