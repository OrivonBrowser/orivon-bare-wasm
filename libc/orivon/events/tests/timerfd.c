// timerfd: what programs do with one, alone and under poll and epoll.
// build: fork
// covers: f:epoll_wait f:fork f:poll f:read f:timerfd_create f:timerfd_gettime f:timerfd_settime
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void say(const char *what, int failed) { printf("%s %s\n", what, failed ? strerror(errno) : "ok"); }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int t = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
  printf("made %d cloexec %d\n", t >= 0, fcntl(t, F_GETFD) & FD_CLOEXEC);
  uint64_t n = 0;
  say("read disarmed", read(t, &n, 8) < 0);
  struct itimerspec set = {.it_value = {0, 30000000}}, got;
  say("arm", timerfd_settime(t, 0, &set, &got) < 0);
  printf("old value zero %d\n", got.it_value.tv_sec == 0 && got.it_value.tv_nsec == 0);
  timerfd_gettime(t, &got);
  printf("left %d interval %ld\n", got.it_value.tv_nsec > 0 && got.it_value.tv_nsec <= 30000000, got.it_interval.tv_nsec);
  struct pollfd p = {.fd = t, .events = POLLIN};
  say("read early", read(t, &n, 8) < 0);
  int r = poll(&p, 1, 1000);
  printf("poll %d in %d\n", r, (p.revents & POLLIN) != 0);
  r = read(t, &n, 8);
  printf("read %d expired %llu\n", r, (unsigned long long)n);
  timerfd_gettime(t, &got);
  printf("disarmed after %d\n", got.it_value.tv_sec == 0 && got.it_value.tv_nsec == 0);

  set.it_value.tv_nsec = 5000000;
  set.it_interval.tv_nsec = 10000000;
  timerfd_settime(t, 0, &set, 0);
  usleep(120000);
  n = 0;
  read(t, &n, 8);
  printf("overruns %d\n", n >= 8 && n <= 20);
  timerfd_gettime(t, &got);
  printf("interval kept %ld\n", got.it_interval.tv_nsec);
  memset(&set, 0, sizeof set);
  timerfd_settime(t, 0, &set, &got);
  printf("old interval %ld\n", got.it_interval.tv_nsec);
  p.revents = 0;
  printf("disarmed poll %d\n", poll(&p, 1, 30));

  // Absolute, on both clocks, one in the past.
  for (int clock = 0; clock < 2; clock++) {
    int a = timerfd_create(clock ? CLOCK_REALTIME : CLOCK_MONOTONIC, 0);
    struct timespec now;
    clock_gettime(clock ? CLOCK_REALTIME : CLOCK_MONOTONIC, &now);
    set.it_value = now;
    set.it_value.tv_nsec += 20000000;
    if (set.it_value.tv_nsec >= 1000000000) { set.it_value.tv_nsec -= 1000000000; set.it_value.tv_sec++; }
    say("absolute", timerfd_settime(a, TFD_TIMER_ABSTIME, &set, 0) < 0);
    r = read(a, &n, 8);
    printf("blocking read %d %llu\n", r, (unsigned long long)n);
    set.it_value.tv_sec = 1;
    set.it_value.tv_nsec = 0;
    timerfd_settime(a, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &set, 0);
    r = read(a, &n, 8);
    printf("past %d\n", r);
    close(a);
  }

  int e = epoll_create1(EPOLL_CLOEXEC);
  struct epoll_event ev = {.events = EPOLLIN | EPOLLET, .data.u64 = 0x1234567890abcdefULL}, out[4];
  epoll_ctl(e, EPOLL_CTL_ADD, t, &ev);
  memset(&set, 0, sizeof set);
  set.it_value.tv_nsec = 5000000;
  set.it_interval.tv_nsec = 40000000;
  timerfd_settime(t, 0, &set, 0);
  r = epoll_wait(e, out, 4, 1000);
  printf("epoll %d %llx\n", r, (unsigned long long)out[0].data.u64);
  printf("edge again %d\n", epoll_wait(e, out, 4, 0));
  printf("next expiry %d\n", epoll_wait(e, out, 4, 1000));

  if (fork() == 0) {
    read(t, &n, 8);
    printf("child read %d\n", n >= 1);
    fflush(stdout);
    _exit(0);
  }
  wait(0);

  say("bad clock", timerfd_create(1234, 0) < 0);
  say("bad flags", timerfd_create(CLOCK_MONOTONIC, 0x10) < 0);
  set.it_value.tv_nsec = 2000000000;
  say("bad time", timerfd_settime(t, 0, &set, 0) < 0);
  say("not a timer", timerfd_gettime(e, &got) < 0);
  say("short read", read(t, &n, 4) < 0);
  return 0;
}
