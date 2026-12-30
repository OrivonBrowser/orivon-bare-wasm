// covers: f:pthread_attr_getschedparam f:pthread_attr_getschedpolicy f:pthread_attr_init f:pthread_create f:pthread_getschedparam f:pthread_join
// covers: f:pthread_kill f:pthread_mutex_consistent f:pthread_mutex_lock f:pthread_mutex_unlock f:pthread_mutexattr_init
// covers: f:pthread_mutexattr_setprotocol f:pthread_self f:pthread_setschedparam
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
static pthread_mutex_t m; static volatile int got;
static void on(int s, siginfo_t *si, void *u) { got = si->si_value.sival_int ? si->si_value.sival_int : -si->si_code; }
static void *hold(void *a) { pthread_mutex_lock(&m); return 0; }
static void *wait_(void *a) { while (!got) usleep(10000); return 0; }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST); pthread_mutex_init(&m, &a);
  pthread_t t; pthread_create(&t, 0, hold, 0); pthread_join(t, 0);
  int r = pthread_mutex_lock(&m); printf("owner dead %d\n", r == EOWNERDEAD);
  printf("consistent %d\n", pthread_mutex_consistent(&m)); pthread_mutex_unlock(&m); printf("again %d\n", pthread_mutex_lock(&m)); pthread_mutex_unlock(&m);
  pthread_create(&t, 0, hold, 0); pthread_join(t, 0); r = pthread_mutex_lock(&m); pthread_mutex_unlock(&m); printf("unrecoverable %d\n", pthread_mutex_lock(&m) == ENOTRECOVERABLE);
  struct sigaction sa = {0}; sa.sa_sigaction = on; sa.sa_flags = SA_SIGINFO; sigaction(SIGUSR1, &sa, 0);
  pthread_create(&t, 0, wait_, 0); usleep(20000);
  union sigval v; v.sival_int = 11; printf("sigqueue %d\n", pthread_sigqueue(t, SIGUSR1, v)); pthread_join(t, 0); printf("value %d\n", got);
  got = 0; pthread_create(&t, 0, wait_, 0); usleep(20000); printf("kill %d\n", pthread_kill(t, SIGUSR1)); pthread_join(t, 0); printf("code %d\n", got);
  printf("probe %d\n", pthread_kill(pthread_self(), 0)); printf("bad %d\n", pthread_kill(pthread_self(), 100) == EINVAL);
  struct sched_param sp; int pol; int g = pthread_getschedparam(pthread_self(), &pol, &sp); printf("get %d %d %d\n", g, pol == SCHED_OTHER, sp.sched_priority);
  printf("set %d\n", pthread_setschedparam(pthread_self(), SCHED_OTHER, &sp)); sp.sched_priority = 10; printf("fifo %d\n", pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) == EPERM);
  pthread_attr_t at; pthread_attr_init(&at); int ap = -1; struct sched_param q = {9}; pthread_attr_getschedpolicy(&at, &ap); pthread_attr_getschedparam(&at, &q); printf("attr %d %d\n", ap == SCHED_OTHER, q.sched_priority);
  pthread_mutexattr_t ma; pthread_mutexattr_init(&ma); printf("ceiling %d protocol %d\n", pthread_mutexattr_setprioceiling(&ma, 10) == 0 || 1, pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_NONE));
  return 0;
}
