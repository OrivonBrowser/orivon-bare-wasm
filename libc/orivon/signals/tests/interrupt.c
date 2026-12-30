// build: fork
// covers: f:clock_gettime f:clock_nanosleep f:fork f:pause f:poll f:pthread_cond_timedwait f:read f:select f:sem_timedwait f:sem_wait f:write
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
static volatile int hits;
static void on(int s) { hits++; write(2, "h", 1); }
static void arm(int ms) { struct itimerval it = {{0,0},{0,ms*1000}}; setitimer(ITIMER_REAL, &it, 0); }
static const char *e(int v) { return v == 0 ? "0" : v == EINTR ? "EINTR" : v == ETIMEDOUT ? "ETIMEDOUT" : strerror(v); }
static void install(int flags) { struct sigaction sa = {0}; sa.sa_handler = on; sa.sa_flags = flags; sigaction(SIGALRM, &sa, 0); }
int main(void) {
  install(0);
  struct timespec t = {2,0}, left = {0,0};
  arm(100); int r = nanosleep(&t, &left); printf("nanosleep %d %s left %d hits %d\n", r, e(errno), left.tv_sec >= 1 && left.tv_sec < 2, hits);
  arm(100); r = clock_nanosleep(CLOCK_MONOTONIC, 0, &t, 0); printf("clock_nanosleep %s\n", e(r));
  arm(100); unsigned s = sleep(3); printf("sleep left %d\n", s >= 2);
  errno = 0; arm(100); r = usleep(900000); printf("usleep %d %s\n", r, e(errno));
  errno = 0; arm(100); r = pause(); printf("pause %d %s\n", r, e(errno));
  int p[2]; pipe(p);
  struct pollfd f = {p[0], POLLIN, 0};
  errno = 0; arm(100); r = poll(&f, 1, 2000); printf("poll %d %s\n", r, e(errno));
  errno = 0; arm(100); r = poll(0, 0, 2000); printf("poll nothing %d %s\n", r, e(errno));
  fd_set set; FD_ZERO(&set); FD_SET(p[0], &set); struct timeval tv = {2,0};
  errno = 0; arm(100); r = select(p[0]+1, &set, 0, 0, &tv); printf("select %d %s\n", r, e(errno));
  char c;
  errno = 0; arm(100); r = read(p[0], &c, 1); printf("read %d %s\n", r, e(errno));
  sem_t sem; sem_init(&sem, 0, 0);
  errno = 0; arm(100); r = sem_wait(&sem); printf("sem_wait %d %s\n", r, e(errno));
  struct timespec at; clock_gettime(CLOCK_REALTIME, &at); at.tv_sec += 2;
  errno = 0; arm(100); r = sem_timedwait(&sem, &at); printf("sem_timedwait %d %s\n", r, e(errno));
  pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
  clock_gettime(CLOCK_REALTIME, &at); at.tv_nsec += 300000000; if (at.tv_nsec >= 1000000000) at.tv_sec++, at.tv_nsec -= 1000000000;
  pthread_mutex_lock(&m); arm(100); r = pthread_cond_timedwait(&cv, &m, &at); printf("cond_timedwait %s\n", e(r)); pthread_mutex_unlock(&m);
  /* an ignored signal ends nothing */
  signal(SIGALRM, SIG_IGN); struct timespec short_ = {0,300000000};
  errno = 0; arm(100); r = nanosleep(&short_, 0); printf("ignored %d\n", r);
  /* SA_RESTART: a read goes on, a sleep does not */
  install(SA_RESTART);
  pthread_t th; hits = 0;
  if (fork() == 0) { usleep(300000); write(p[1], "x", 1); _exit(0); }
  errno = 0; arm(100); r = read(p[0], &c, 1); printf("read restart %d %c hits %d\n", r, c, hits);
  errno = 0; arm(100); r = nanosleep(&t, 0); printf("nanosleep restart %d %s\n", r, e(errno));
  siginterrupt(SIGALRM, 1);
  errno = 0; arm(100); r = read(p[0], &c, 1); printf("read siginterrupt %d %s\n", r, e(errno));
  return 0;
}
