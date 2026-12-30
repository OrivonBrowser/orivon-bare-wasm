// fork from a program with threads: atfork handlers, locks held across it, what the child can use.
// build: fork
// covers: f:pthread_atfork b:40 b:41
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
static char order[64]; static void add(char c) { size_t n = strlen(order); order[n] = c; }
static void p1(void) { add('a'); } static void a1(void) { add('1'); } static void c1(void) { add('x'); }
static void p2(void) { add('b'); } static void a2(void) { add('2'); } static void c2(void) { add('y'); }
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER, H = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t C = PTHREAD_COND_INITIALIZER;
static void lockm(void) { pthread_mutex_lock(&M); } static void unlockm(void) { pthread_mutex_unlock(&M); }
static volatile int stop, holding; static pthread_key_t key;
static void *churn(void *a) { while (!stop) { pthread_mutex_lock(&M); usleep(100); pthread_mutex_unlock(&M); usleep(50); } return 0; }
static void *holder(void *a) { pthread_mutex_lock(&H); holding = 1; while (!stop) usleep(1000); pthread_mutex_unlock(&H); return 0; }
static void *waiter(void *a) { pthread_mutex_lock(&H); while (!stop) pthread_cond_wait(&C, &H); pthread_mutex_unlock(&H); return 0; }
static void *fn(void *a) { return (void *)8; }
static int status(pid_t p) { int s = -1; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 100 + WTERMSIG(s); }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(40); pthread_t t, u; void *r;
  { int x = pthread_atfork(p1, a1, c1), y = pthread_atfork(p2, a2, c2), z = pthread_atfork(0, 0, 0); printf("atfork %d %d %d\n", x, y, z); }
  pid_t p = fork(); if (!p) { printf("child order %s\n", order); _exit(0); } status(p); printf("parent order %s\n", order);
  printf("atfork lock %d\n", pthread_atfork(lockm, unlockm, unlockm));
  pthread_key_create(&key, 0); pthread_setspecific(key, (void *)5);
  pthread_create(&t, 0, churn, 0); int bad = 0;
  for (int i = 0; i < 20; i++) { order[0] = 0; memset(order, 0, sizeof order); p = fork(); if (!p) { alarm(5); pthread_mutex_lock(&M); pthread_mutex_unlock(&M); _exit(0); } bad += status(p) != 0; }
  printf("20 forks while a thread takes the lock, children stuck %d\n", bad); stop = 1; pthread_join(t, 0); stop = 0;
  pthread_create(&u, 0, holder, 0); while (!holding) usleep(1000);
  p = fork(); if (!p) { alarm(5); printf("child: lock another thread held is %s\n", pthread_mutex_trylock(&H) == EBUSY ? "held" : "free");
    printf("child: key %ld\n", (long)pthread_getspecific(key));
    printf("child: create %d\n", pthread_create(&t, 0, fn, 0)); pthread_join(t, &r); printf("child: joined %ld\n", (long)r);
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; printf("child: own lock %d %d\n", pthread_mutex_lock(&m), pthread_mutex_unlock(&m)); _exit(3); }
  printf("child status %d\n", status(p)); stop = 1; pthread_join(u, 0); stop = 0;
  pthread_create(&u, 0, waiter, 0); usleep(20000);
  p = fork(); if (!p) { alarm(5); printf("child signal %d broadcast %d\n", pthread_cond_signal(&C), pthread_cond_broadcast(&C)); _exit(0); } printf("status %d\n", status(p));
  pthread_mutex_lock(&H); stop = 1; pthread_cond_broadcast(&C); pthread_mutex_unlock(&H); pthread_join(u, 0); stop = 0;
  printf("== from a thread\n");
  { extern void *forker(void *); pthread_create(&t, 0, forker, 0); pthread_join(t, &r); printf("forked from a thread, status %ld\n", (long)r); }
  printf("== between programs\n");
  struct shared { pthread_mutex_t m; pthread_cond_t c; sem_t s; pthread_barrier_t b; long n; int turn; } *sh = mmap(0, sizeof *sh, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  if (sh == MAP_FAILED) { puts("mmap failed"); return 1; }
  pthread_mutexattr_t ma; pthread_mutexattr_init(&ma); pthread_mutexattr_setpshared(&ma, 1); pthread_mutex_init(&sh->m, &ma);
  pthread_condattr_t ca; pthread_condattr_init(&ca); pthread_condattr_setpshared(&ca, 1); pthread_cond_init(&sh->c, &ca);
  pthread_barrierattr_t ba; pthread_barrierattr_init(&ba); pthread_barrierattr_setpshared(&ba, 1); printf("barrier %d\n", pthread_barrier_init(&sh->b, &ba, 2));
  sem_init(&sh->s, 1, 0);
  p = fork(); if (!p) { alarm(10); pthread_barrier_wait(&sh->b); for (int i = 0; i < 2000; i++) { pthread_mutex_lock(&sh->m); sh->n++; pthread_mutex_unlock(&sh->m); }
    for (int i = 0; i < 20; i++) { pthread_mutex_lock(&sh->m); while (sh->turn != 1) pthread_cond_wait(&sh->c, &sh->m); sh->turn = 0; pthread_cond_signal(&sh->c); pthread_mutex_unlock(&sh->m); } sem_post(&sh->s); _exit(0); }
  pthread_barrier_wait(&sh->b); for (int i = 0; i < 2000; i++) { pthread_mutex_lock(&sh->m); sh->n++; pthread_mutex_unlock(&sh->m); }
  for (int i = 0; i < 20; i++) { pthread_mutex_lock(&sh->m); sh->turn = 1; pthread_cond_signal(&sh->c); while (sh->turn != 0) pthread_cond_wait(&sh->c, &sh->m); pthread_mutex_unlock(&sh->m); }
  sem_wait(&sh->s); printf("child %d, both counted %ld, 20 turns\n", status(p), sh->n);
  sem_unlink("/orv-rt-fork"); sem_t *a = sem_open("/orv-rt-fork", O_CREAT, 0600, 0);
  p = fork(); if (!p) { alarm(10); sem_t *b = sem_open("/orv-rt-fork", 0); if (b == SEM_FAILED) _exit(1); usleep(30000); sem_post(b); sem_post(a); _exit(0); }
  sem_wait(a); sem_wait(a); printf("named semaphore across programs, child %d\n", status(p)); sem_unlink("/orv-rt-fork");
  return 0;
}
void *forker(void *x) { pid_t p = fork(); if (!p) { pthread_t t; void *r; pthread_create(&t, 0, fn, 0); pthread_join(t, &r); printf("child of a thread: self ok %d, joined %ld\n", pthread_equal(pthread_self(), pthread_self()) != 0, (long)r); exit(4); } return (void *)(long)status(p); }
