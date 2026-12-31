// What waits until a time of day, while the clock is set: on past the time, which ends the wait soon, and back, which makes it longer.
// linux: no, only the administrator sets the clock there: clock_nanosleep(2), timerfd_create(2) and timer_settime(2) say what an absolute time does then
// flags: -pthread
// limit: 60
// covers: f:pthread_cond_timedwait f:sem_timedwait f:clock_nanosleep f:timerfd_settime f:pthread_mutex_timedlock f:timer_settime f:mq_timedreceive
#define _GNU_SOURCE
#include <errno.h>
#include <mqueue.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>
#include <wasi/api.h>

static double steady(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}
// The clock of this process alone: the computer's is not touched.
static void set(double by) {
  struct timespec t;
  clock_gettime(CLOCK_REALTIME, &t);
  __wasi_clock_time_set(__WASI_CLOCKID_REALTIME, (uint64_t)(t.tv_sec * 1000000000LL + t.tv_nsec + (int64_t)(by * 1e9)));
}

static struct timespec until;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER, taken = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t never = PTHREAD_COND_INITIALIZER;
static sem_t empty;
static mqd_t queue;
static timer_t timer;

static int cond(void) {
  pthread_mutex_lock(&lock);
  int r;
  do r = pthread_cond_timedwait(&never, &lock, &until); while (r == 0);
  pthread_mutex_unlock(&lock);
  return r;
}
static int semaphore(void) { return sem_timedwait(&empty, &until) ? errno : 0; }
static int mutex(void) { return pthread_mutex_timedlock(&taken, &until); }
static int asleep(void) { return clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &until, 0); }
static int message(void) { char text[64]; return mq_timedreceive(queue, text, sizeof text, 0, &until) < 0 ? errno : 0; }
static int descriptor(void) {
  uint64_t count = 0;
  int fd = timerfd_create(CLOCK_REALTIME, 0);
  timerfd_settime(fd, TFD_TIMER_ABSTIME, &(struct itimerspec){ .it_value = until }, 0);
  read(fd, &count, sizeof count);
  close(fd);
  return (int)count - 1;
}
static int posix_timer(void) {
  sigset_t s;
  sigemptyset(&s);
  sigaddset(&s, SIGUSR1);
  timer_settime(timer, TIMER_ABSTIME, &(struct itimerspec){ .it_value = until }, 0);
  return sigwaitinfo(&s, 0) == SIGUSR1 ? 0 : -1;
}

static struct { const char *name; int (*wait)(void); int answer; } waits[] = {
  { "pthread_cond_timedwait", cond, ETIMEDOUT }, { "sem_timedwait", semaphore, ETIMEDOUT }, { "pthread_mutex_timedlock", mutex, ETIMEDOUT },
  { "clock_nanosleep", asleep, 0 }, { "mq_timedreceive", message, ETIMEDOUT }, { "timerfd", descriptor, 0 }, { "timer_settime", posix_timer, 0 } };
enum { N = sizeof waits / sizeof *waits };
static double ended[N];
static int answers[N];

static void *one(void *at) {
  int i = (int)(intptr_t)at;
  answers[i] = waits[i].wait();
  ended[i] = steady();
  return 0;
}

// Each waits until the clock reads `in` seconds more than now, and the clock is set by `by` half a second later.
static void all(const char *what, double in, double by, double least, double most) {
  pthread_t threads[N];
  double began = steady();
  clock_gettime(CLOCK_REALTIME, &until);
  until.tv_sec += (time_t)in;
  for (int i = 0; i < N; i++) pthread_create(&threads[i], 0, one, (void *)(intptr_t)i);
  usleep(500000);
  set(by);
  for (int i = 0; i < N; i++) pthread_join(threads[i], 0);
  for (int i = 0; i < N; i++) {
    double took = ended[i] - began;
    printf("%s: %s %s, %s\n", what, waits[i].name, answers[i] == waits[i].answer ? "right" : strerror(answers[i]), took < least ? "TOO SOON" : took > most ? "TOO LATE" : "in time");
  }
}

int main(void) {
  sigset_t s;
  sigemptyset(&s);
  sigaddset(&s, SIGUSR1);
  pthread_sigmask(SIG_BLOCK, &s, 0);
  sem_init(&empty, 0, 0);
  pthread_mutex_lock(&taken);
  queue = mq_open("/clock-set", O_CREAT | O_RDWR, 0600, &(struct mq_attr){ .mq_maxmsg = 1, .mq_msgsize = 64 });
  timer_create(CLOCK_REALTIME, &(struct sigevent){ .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 }, &timer);
  all("set an hour on", 1800, 3600, 0.5, 5);
  all("set back", 2, -3, 4.9, 9);
  mq_unlink("/clock-set");
  return 0;
}
