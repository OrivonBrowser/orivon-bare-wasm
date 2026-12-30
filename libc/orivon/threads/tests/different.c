// What the table says is accepted and changes nothing: each call succeeds, and the program goes on working.
// linux: no, Linux keeps the name and reads a priority ceiling back
// covers: f:pthread_setname_np f:pthread_getname_np f:pthread_mutexattr_setprotocol f:pthread_mutex_getprioceiling f:pthread_mutex_setprioceiling
// covers: f:pthread_mutexattr_setprioceiling f:pthread_getcpuclockid f:pthread_setaffinity_np f:pthread_getaffinity_np b:37 b:39
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static volatile int stop;
static void *idle(void *a) { while (!stop) usleep(1000); return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20); pthread_t t; pthread_create(&t, 0, idle, 0); char n[64];
  printf("setname %d\n", pthread_setname_np(t, "worker-1")); strcpy(n, "?"); int r = pthread_getname_np(t, n, sizeof n); printf("getname %d '%s'\n", r, n);
  printf("setname of self %d\n", pthread_setname_np(pthread_self(), "main-loop"));
  printf("setname 15 chars %d\n", pthread_setname_np(t, "123456789012345"));
  int e = pthread_setname_np(t, "1234567890123456"); printf("setname 16 chars %s\n", e == ERANGE ? "ERANGE" : e ? "other" : "0");
  e = pthread_getname_np(t, n, 4); printf("getname in 4 bytes %s\n", e == ERANGE ? "ERANGE" : e ? "other" : "0");
  pthread_mutexattr_t a; pthread_mutexattr_init(&a); int v = -1;
  printf("setrobust %d\n", pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST)); pthread_mutexattr_getrobust(&a, &v); printf("robust reads %d\n", v);
  printf("setprotocol inherit %d\n", pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_INHERIT)); pthread_mutexattr_getprotocol(&a, &v); printf("protocol reads %d\n", v);
  printf("setprotocol protect %d\n", pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_PROTECT));
  e = pthread_mutexattr_setprioceiling(&a, 10); printf("setprioceiling attr %d\n", e);
  pthread_mutex_t m; printf("init %d\n", pthread_mutex_init(&m, 0)); printf("lock %d unlock %d\n", pthread_mutex_lock(&m), pthread_mutex_unlock(&m));
  int old = -5; e = pthread_mutex_setprioceiling(&m, 20, &old); printf("mutex setprioceiling %d\n", e); int c = -5; e = pthread_mutex_getprioceiling(&m, &c); printf("mutex getprioceiling %d\n", e);
  printf("still locks %d %d\n", pthread_mutex_lock(&m), pthread_mutex_unlock(&m));
  clockid_t id = -77; printf("getcpuclockid %d\n", pthread_getcpuclockid(t, &id)); struct timespec x, y; printf("gettime %d\n", clock_gettime(id, &x)); usleep(100000); clock_gettime(id, &y);
  printf("the clock does not go back %d\n", y.tv_sec > x.tv_sec || (y.tv_sec == x.tv_sec && y.tv_nsec >= x.tv_nsec));
  cpu_set_t s, q; CPU_ZERO(&s); printf("getaffinity %d\n", pthread_getaffinity_np(t, sizeof s, &s)); int cnt = CPU_COUNT(&s); printf("as many as sysconf %d\n", cnt == sysconf(_SC_NPROCESSORS_ONLN));
  CPU_ZERO(&q); CPU_SET(0, &q); printf("setaffinity one %d\n", pthread_setaffinity_np(t, sizeof q, &q)); CPU_ZERO(&s); pthread_getaffinity_np(t, sizeof s, &s); printf("kept %d (%d)\n", CPU_EQUAL(&s, &q) != 0, CPU_COUNT(&s));
  CPU_ZERO(&q); e = pthread_setaffinity_np(t, sizeof q, &q); printf("empty set %s\n", e == EINVAL ? "EINVAL" : e ? "other" : "0");
  stop = 1; pthread_join(t, 0); return 0;
}
