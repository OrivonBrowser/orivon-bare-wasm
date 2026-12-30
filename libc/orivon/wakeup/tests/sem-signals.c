// build: fork
// Two processes hand a turn back and forth over process-shared semaphores, then over a process-shared mutex and
// condition variable, while a third sprays both with signals that have handlers, with and without SA_RESTART.
// covers: f:pthread_cond_broadcast f:pthread_cond_signal f:sem_wait
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include "watch.h"

struct shape { sem_t turn[2]; pthread_mutex_t lock; pthread_cond_t cond; int whose; };
static volatile sig_atomic_t signals;
static void heard(int sig) { (void)sig; signals++; }

static void side(struct shape *s, int me, long rounds) {
  for (long i = 0; i < rounds; i++) {
    while (sem_wait(&s->turn[me])) if (errno != EINTR) exit(3);
    sem_post(&s->turn[!me]);
    if (!me) (*progress)++;
  }
  for (long i = 0; i < rounds; i++) {
    pthread_mutex_lock(&s->lock);
    while (s->whose != me) pthread_cond_wait(&s->cond, &s->lock);
    s->whose = !me;
    if (i & 1) pthread_cond_signal(&s->cond); else pthread_cond_broadcast(&s->cond);
    pthread_mutex_unlock(&s->lock);
    if (!me) (*progress)++;
  }
}

static int body(long rounds) {
  struct shape *s = shared(sizeof *s);
  sem_init(&s->turn[0], 1, 1);
  sem_init(&s->turn[1], 1, 0);
  pthread_mutexattr_t m; pthread_mutexattr_init(&m); pthread_mutexattr_setpshared(&m, PTHREAD_PROCESS_SHARED);
  pthread_condattr_t c; pthread_condattr_init(&c); pthread_condattr_setpshared(&c, PTHREAD_PROCESS_SHARED);
  pthread_mutex_init(&s->lock, &m);
  pthread_cond_init(&s->cond, &c);
  struct sigaction act = { .sa_handler = heard, .sa_flags = SA_RESTART };
  sigaction(SIGUSR1, &act, 0);
  act.sa_flags = 0;
  sigaction(SIGUSR2, &act, 0);
  pid_t sides[2];
  for (int i = 0; i < 2; i++) if (!(sides[i] = fork())) { side(s, i, rounds); exit(0); }
  pid_t spray = fork();
  if (!spray) {
    signal(SIGUSR1, SIG_IGN); signal(SIGUSR2, SIG_IGN);
    for (unsigned n = 0;; n++) { kill(sides[n & 1], n & 2 ? SIGUSR1 : SIGUSR2); napping(100000); }
  }
  int status, bad = 0;
  for (int i = 0; i < 2; i++) { waitpid(sides[i], &status, 0); bad |= status; }
  kill(spray, SIGKILL);
  waitpid(spray, &status, 0);
  return bad != 0;
}

int main(int argc, char **argv) { return watched("sem-signals", body, rounds_of(argc, argv, 2000)); }
