// build: fork
// covers: o:CLOCK_BOOTTIME o:CLOCK_MONOTONIC f:clock_gettime f:clock_nanosleep f:timerfd_create f:timerfd_settime f:sysinfo f:timer_settime
// The clocks that count from the start of the computer, /proc/uptime, sysinfo, /proc/stat's btime and the start times of processes
// all tell of one computer: they agree, they are small, none goes back, and every wait until a moment of one ends then.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/futex.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/sysinfo.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double at(clockid_t id) { struct timespec t; if (clock_gettime(id, &t)) return -1; return t.tv_sec + t.tv_nsec / 1e9; }
static struct timespec in(clockid_t id, double s) { double t = at(id) + s; struct timespec r = { (time_t)t, (long)((t - (time_t)t) * 1e9) }; return r; }
static int near(double a, double b, double by) { return a - b <= by && b - a <= by; }
static double uptime(void) { double up = -1; FILE *f = fopen("/proc/uptime", "r"); if (fscanf(f, "%lf", &up) != 1) up = -1; fclose(f); return up; }
static double btime(void) { char l[4096]; double b = -1; FILE *f = fopen("/proc/stat", "r"); while (fgets(l, sizeof l, f)) if (sscanf(l, "btime %lf", &b) == 1) break; fclose(f); return b; }
static double started(int pid) {
  char p[64], l[4096]; snprintf(p, sizeof p, "/proc/%d/stat", pid); FILE *f = fopen(p, "r"); if (!f) return -1;
  size_t n = fread(l, 1, sizeof l - 1, f); fclose(f); l[n] = 0; char *q = strrchr(l, ')'); if (!q) return -1; q += 2;
  for (int i = 3; i < 22; i++) q = strchr(q, ' ') + 1;
  return strtod(q, 0) / sysconf(_SC_CLK_TCK);
}
/* A wait of 0.1 s ended when it should: not before, and not much later. */
static void ended(const char *what, int result, double from, clockid_t id) { double took = at(id) - from; printf("%s: %s, %s\n", what, result == ETIMEDOUT ? "timed out" : result ? strerror(result) : "0", took >= 0.0999 && took < 5 ? "in time" : took < 0.0999 ? "too soon" : "too late"); }

static _Atomic long long newest; static atomic_int back;
static void *looks(void *a) {
  clockid_t id = *(clockid_t *)a; double until = at(CLOCK_MONOTONIC) + 0.3;
  for (int i = 0; ; i++) {
    long long before = atomic_load(&newest); struct timespec t; clock_gettime(id, &t); long long now = t.tv_sec * 1000000000LL + t.tv_nsec;
    if (now < before) atomic_fetch_add(&back, 1);
    while (now > before && !atomic_compare_exchange_weak(&newest, &before, now)) ;
    if (i % 64 == 0 && at(CLOCK_MONOTONIC) > until) return 0;
  }
}
static volatile sig_atomic_t rang; static void ring(int s) { (void)s; rang++; }

int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (argc > 1) { double was = strtod(argv[1], 0); double is = started(getpid()); printf("exec keeps the start time: %d\n", near(is, was, 0.001)); return 0; }
  double boot = at(CLOCK_BOOTTIME), up = uptime(); struct sysinfo s; sysinfo(&s);
  printf("boottime is the uptime: %d\nsysinfo too: %d\n", near(boot, up, 1), near(boot, s.uptime, 2));
  printf("monotonic: %d raw: %d coarse: %d\n", at(CLOCK_MONOTONIC) <= boot + 1, near(at(CLOCK_MONOTONIC_RAW), at(CLOCK_MONOTONIC), 60), near(at(CLOCK_MONOTONIC_COARSE), at(CLOCK_MONOTONIC), 0.1));
  printf("counts from the start and not from 1970: %d, and has begun: %d\n", boot < at(CLOCK_REALTIME) / 2, boot > 0 && up > 0 && at(CLOCK_MONOTONIC) > 0);
  printf("btime and the uptime make now: %d\n", near(btime() + uptime(), at(CLOCK_REALTIME), 2));
  double own = started(getpid());
  printf("this process started after the computer, before now, a moment ago: %d %d %d\n", own >= 0, own <= uptime() + 0.02, uptime() - own < 60);

  struct timespec t; double from = at(CLOCK_MONOTONIC); t = in(CLOCK_MONOTONIC, 0.1); ended("clock_nanosleep until, monotonic", clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, 0), from, CLOCK_MONOTONIC);
  from = at(CLOCK_BOOTTIME); t = in(CLOCK_BOOTTIME, 0.1); ended("clock_nanosleep until, boottime", clock_nanosleep(CLOCK_BOOTTIME, TIMER_ABSTIME, &t, 0), from, CLOCK_BOOTTIME);
  from = at(CLOCK_REALTIME); t = in(CLOCK_REALTIME, 0.1); ended("clock_nanosleep until, realtime", clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &t, 0), from, CLOCK_REALTIME);
  from = at(CLOCK_MONOTONIC); t = (struct timespec){ 0, 1 }; int r = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, 0); printf("a moment past: %d at once %d\n", r, at(CLOCK_MONOTONIC) - from < 2);

  static const struct { clockid_t id; const char *name; } fds[] = { { CLOCK_MONOTONIC, "monotonic" }, { CLOCK_BOOTTIME, "boottime" }, { CLOCK_REALTIME, "realtime" } };
  for (int i = 0; i < 3; i++) {
    int fd = timerfd_create(fds[i].id, TFD_CLOEXEC); struct itimerspec it = { { 0, 0 }, in(fds[i].id, 0.1) }; from = at(fds[i].id); uint64_t n = 0;
    int e = timerfd_settime(fd, TFD_TIMER_ABSTIME, &it, 0) ? errno : 0; struct itimerspec left; timerfd_gettime(fd, &left); int soon = left.it_value.tv_sec == 0 && left.it_value.tv_nsec > 0 && left.it_value.tv_nsec <= 100000000;
    if (!e && read(fd, &n, 8) != 8) e = errno; char w[64]; snprintf(w, sizeof w, "timerfd until, %s, %llu, left right %d", fds[i].name, (unsigned long long)n, soon); ended(w, e, from, fds[i].id); close(fd);
  }
  int fd = timerfd_create(CLOCK_MONOTONIC, 0); struct itimerspec far = { { 0, 0 }, in(CLOCK_MONOTONIC, 1000) }, left; timerfd_settime(fd, TFD_TIMER_ABSTIME, &far, 0); timerfd_gettime(fd, &left);
  printf("a timerfd far off has %d s left\n", (int)((left.it_value.tv_sec + 5) / 100 * 100)); close(fd);

  signal(SIGALRM, ring);
  for (int i = 0; i < 2; i++) {
    timer_t timer; struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGALRM }; if (timer_create(fds[i].id, &ev, &timer)) { printf("timer_create %s\n", strerror(errno)); continue; }
    struct itimerspec it = { { 0, 0 }, in(fds[i].id, 0.1) }; from = at(fds[i].id); rang = 0; r = timer_settime(timer, TIMER_ABSTIME, &it, 0) ? errno : 0; for (int k = 0; k < 500 && !rang; k++) usleep(10000);
    char w[64]; snprintf(w, sizeof w, "timer until, %s, rang %d", fds[i].name, (int)rang); ended(w, r, from, fds[i].id); timer_delete(timer);
  }

  pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c; pthread_condattr_t ca; pthread_condattr_init(&ca); pthread_condattr_setclock(&ca, CLOCK_MONOTONIC); pthread_cond_init(&c, &ca);
  pthread_mutex_lock(&m); from = at(CLOCK_MONOTONIC); t = in(CLOCK_MONOTONIC, 0.1); ended("a condition of the monotonic clock", pthread_cond_timedwait(&c, &m, &t), from, CLOCK_MONOTONIC);
  pthread_cond_t c2 = PTHREAD_COND_INITIALIZER; from = at(CLOCK_MONOTONIC); t = in(CLOCK_MONOTONIC, 0.1); ended("pthread_cond_clockwait", pthread_cond_clockwait(&c2, &m, CLOCK_MONOTONIC, &t), from, CLOCK_MONOTONIC);
  int word = 1; from = at(CLOCK_MONOTONIC); t = in(CLOCK_MONOTONIC, 0.1); r = syscall(SYS_futex, &word, FUTEX_WAIT_BITSET | FUTEX_PRIVATE_FLAG, 1, &t, 0, FUTEX_BITSET_MATCH_ANY) < 0 ? errno : 0; ended("futex until, monotonic", r, from, CLOCK_MONOTONIC);
  from = at(CLOCK_REALTIME); t = in(CLOCK_REALTIME, 0.1); r = syscall(SYS_futex, &word, FUTEX_WAIT_BITSET | FUTEX_PRIVATE_FLAG | FUTEX_CLOCK_REALTIME, 1, &t, 0, FUTEX_BITSET_MATCH_ANY) < 0 ? errno : 0; ended("futex until, realtime", r, from, CLOCK_REALTIME);

  int to[2], of[2]; pipe(to); pipe(of); double before = at(CLOCK_MONOTONIC); int child = fork();
  if (!child) { double mine = at(CLOCK_MONOTONIC), start = started(getpid()); write(of[1], &mine, 8); write(of[1], &start, 8); char go; read(to[0], &go, 1); char w[40]; snprintf(w, sizeof w, "%.2f", start); fflush(stdout); execl("/proc/self/exe", "one-computer", w, (char *)0); printf("exec: %s\n", strerror(errno)); _exit(1); }
  double its, start; read(of[0], &its, 8); read(of[0], &start, 8); double after = at(CLOCK_MONOTONIC);
  printf("a child's clock is this one's: %d\nit started after this process: %d, as this one reads it: %d\n", its >= before - 1e-6 && its <= after + 1e-6, start >= own && start <= uptime() + 0.02, near(started(child), start, 0.001));
  usleep(300000); write(to[1], "x", 1); int st; waitpid(child, &st, 0);

  static const clockid_t steady[] = { CLOCK_MONOTONIC, CLOCK_BOOTTIME }; for (int k = 0; k < 2; k++) { pthread_t th[4]; newest = 0; back = 0; for (int i = 0; i < 4; i++) pthread_create(&th[i], 0, looks, (void *)&steady[k]); for (int i = 0; i < 4; i++) pthread_join(th[i], 0); printf("four threads, went back: %d\n", atomic_load(&back)); }
  double u1 = uptime(); usleep(200000); double u2 = uptime(); printf("the uptime goes on: %d\n", u2 - u1 >= 0.19 && u2 - u1 < 5);
  return 0;
}
