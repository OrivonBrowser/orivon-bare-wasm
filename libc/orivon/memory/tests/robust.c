// build: fork
// covers: o:MAP_SHARED
// limit: 60
// Robust and process-shared mutexes and condition variables in shared memory, with an owner that dies.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static const char *en(int e) { return e == 0 ? "0" : e == EOWNERDEAD ? "EOWNERDEAD" : e == ENOTRECOVERABLE ? "ENOTRECOVERABLE" : e == EBUSY ? "EBUSY" : e == ETIMEDOUT ? "ETIMEDOUT" : e == EPERM ? "EPERM" : e == EDEADLK ? "EDEADLK" : "other"; }
struct sh { pthread_mutex_t m; pthread_cond_t c; int state, n; };
static int status(pid_t p) { int s = -1; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 100 + WTERMSIG(s); }

static struct sh *s;
static void initm(int robust, int type) {
  pthread_mutexattr_t a; pthread_mutexattr_init(&a);
  pthread_mutexattr_setpshared(&a, PTHREAD_PROCESS_SHARED);
  if (robust) pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST);
  pthread_mutexattr_settype(&a, type);
  pthread_mutex_init(&s->m, &a);
}
static void *dies(void *x) { pthread_mutex_lock(&s->m); return x; }

int main(void) {
  s = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  initm(1, PTHREAD_MUTEX_NORMAL);
  fflush(stdout);
  pid_t p = fork();
  if (!p) { pthread_mutex_lock(&s->m); _exit(0); }
  status(p);
  int e = pthread_mutex_lock(&s->m);
  printf("lock after owner exited: %s\n", en(e));
  printf("consistent: %s\n", en(pthread_mutex_consistent(&s->m)));
  printf("unlock: %s\n", en(pthread_mutex_unlock(&s->m)));
  printf("lock again: %s\n", en(pthread_mutex_lock(&s->m)));
  pthread_mutex_unlock(&s->m);

  p = fork();
  if (!p) { pthread_mutex_lock(&s->m); raise(SIGKILL); _exit(0); }
  OK("child killed", status(p) == 100 + SIGKILL);
  printf("trylock after kill: %s\n", en(pthread_mutex_trylock(&s->m)));
  printf("unlock without consistent: %s\n", en(pthread_mutex_unlock(&s->m)));
  printf("then: %s\n", en(pthread_mutex_lock(&s->m)));
  pthread_mutex_destroy(&s->m);

  initm(1, PTHREAD_MUTEX_NORMAL);
  pthread_t t; pthread_create(&t, NULL, dies, NULL); pthread_join(t, NULL);
  struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 2;
  printf("timedlock after thread ended: %s\n", en(pthread_mutex_timedlock(&s->m, &ts)));
  pthread_mutex_consistent(&s->m); pthread_mutex_unlock(&s->m); pthread_mutex_destroy(&s->m);

  // a waiter already asleep when the owner dies
  initm(1, PTHREAD_MUTEX_NORMAL);
  fflush(stdout); p = fork();
  if (!p) { pthread_mutex_lock(&s->m); s->state = 1; usleep(200000); _exit(0); }
  while (!__atomic_load_n(&s->state, __ATOMIC_SEQ_CST)) usleep(1000);
  printf("waiter woken: %s\n", en(pthread_mutex_lock(&s->m)));
  status(p); pthread_mutex_consistent(&s->m); pthread_mutex_unlock(&s->m); pthread_mutex_destroy(&s->m);

  initm(1, PTHREAD_MUTEX_ERRORCHECK);
  pthread_mutex_lock(&s->m);
  printf("errorcheck relock: %s\n", en(pthread_mutex_lock(&s->m)));
  fflush(stdout); p = fork();
  if (!p) _exit(pthread_mutex_unlock(&s->m) == EPERM ? 0 : 1);
  OK("other process cannot unlock", status(p) == 0);
  pthread_mutex_unlock(&s->m); pthread_mutex_destroy(&s->m);

  // a shared condition variable across processes: eight children take turns
  initm(0, PTHREAD_MUTEX_NORMAL);
  pthread_condattr_t ca; pthread_condattr_init(&ca); pthread_condattr_setpshared(&ca, PTHREAD_PROCESS_SHARED);
  pthread_cond_init(&s->c, &ca);
  s->state = 0; s->n = 0;
  pid_t k[4];
  for (int i = 0; i < 4; i++) {
    fflush(stdout); k[i] = fork();
    if (!k[i]) {
      for (int j = 0; j < 25; j++) {
        pthread_mutex_lock(&s->m);
        while (s->state % 4 != i) pthread_cond_wait(&s->c, &s->m);
        s->state++; s->n++;
        pthread_cond_broadcast(&s->c);
        pthread_mutex_unlock(&s->m);
      }
      _exit(0);
    }
  }
  for (int i = 0; i < 4; i++) status(k[i]);
  printf("turns: %d\n", s->n);
  return 0;
}
