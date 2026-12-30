// timerfd_create(2): a timer read through a descriptor.
// build: fork
// covers: f:timerfd_create f:timerfd_settime f:timerfd_gettime
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <time.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "t.h"

static void msleep(int m) { struct timespec t = {m / 1000, (m % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static long long ns(struct timespec t) { return t.tv_sec * 1000000000L + t.tv_nsec; }
static struct itimerspec spec(long first, long every) { return (struct itimerspec){{every / 1000, every % 1000 * 1000000}, {first / 1000, first % 1000 * 1000000}}; }
static long take(int fd) { uint64_t v = 0; errno = 0; return read(fd, &v, 8) == 8 ? (long)v : -(long)errno; }
static int ready(int fd) { struct pollfd p = {fd, POLLIN, 0}; poll(&p, 1, 0); return !!(p.revents & POLLIN); }

int main(void) {
  alarm(60);
  struct itimerspec it, old; struct timespec now;
  static const struct { const char *n; int id; } clocks[] = {{"realtime", CLOCK_REALTIME}, {"monotonic", CLOCK_MONOTONIC}, {"boottime", CLOCK_BOOTTIME}};
  for (int k = 0; k < 3; k++) {
    int fd = timerfd_create(clocks[k].id, 0); SAY("%s: opened %d cloexec %d nonblock %d", clocks[k].n, fd >= 0, fcntl(fd, F_GETFD) & FD_CLOEXEC, !!(fcntl(fd, F_GETFL) & O_NONBLOCK));
    SAY("unset ready %d", ready(fd));
    it = spec(100, 0); long long t0 = ms(); R("set", timerfd_settime(fd, 0, &it, &old)); SAY("old zero %d", !ns(old.it_value) && !ns(old.it_interval));
    R("get", timerfd_gettime(fd, &it)); SAY("left ok %d ready %d", ns(it.it_value) > 0 && ns(it.it_value) <= 100000000, ready(fd));
    long v = take(fd); SAY("read %ld not early %d; ready after %d", v, ms() - t0 >= 99, ready(fd));
    clock_gettime(clocks[k].id, &now); it = (struct itimerspec){{0, 0}, {now.tv_sec, now.tv_nsec}}; it.it_value.tv_sec += 1; t0 = ms(); timerfd_settime(fd, TFD_TIMER_ABSTIME, &it, NULL); timerfd_gettime(fd, &it); SAY("absolute: left relative %d", ns(it.it_value) > 0 && ns(it.it_value) <= 1000000000);
    v = take(fd); SAY("read %ld after about a second %d", v, ms() - t0 >= 990 && ms() - t0 < 3000);
    it = (struct itimerspec){{0, 0}, {1, 0}}; timerfd_settime(fd, TFD_TIMER_ABSTIME, &it, NULL); msleep(5); SAY("past: read %ld", take(fd));
    close(fd);
  }
  int fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC); SAY("flags: cloexec %d nonblock %d", fcntl(fd, F_GETFD) & FD_CLOEXEC, !!(fcntl(fd, F_GETFL) & O_NONBLOCK));
  SAY("read unset: %s", take(fd) == -EAGAIN ? "EAGAIN" : "other");
  it = spec(10, 10); timerfd_settime(fd, 0, &it, NULL); msleep(205); long v = take(fd); SAY("many expiries in one read %d; then %s", v >= 20 && v < 500, take(fd) == -EAGAIN ? "EAGAIN" : "more");
  msleep(50); it = spec(5000, 7); timerfd_settime(fd, 0, &it, &old); SAY("set again clears the count: ready %d; old interval %lld", ready(fd), ns(old.it_interval));
  timerfd_gettime(fd, &it); SAY("interval %lld", ns(it.it_interval));
  it = spec(0, 10); timerfd_settime(fd, 0, &it, NULL); msleep(50); timerfd_gettime(fd, &it); SAY("zero value disarms: left %lld ready %d", ns(it.it_value), ready(fd));
  char buf[16]; it = spec(1, 0); timerfd_settime(fd, 0, &it, NULL); msleep(20);
  R("read 4 bytes", read(fd, buf, 4)); R("read 0 bytes", read(fd, buf, 0)); R("read 16 bytes", read(fd, buf, 16)); 
  struct stat st; R("fstat", fstat(fd, &st)); SAY("not a file or pipe %d", !S_ISREG(st.st_mode) && !S_ISFIFO(st.st_mode));
  int ep = epoll_create1(0); struct epoll_event ev = {.events = EPOLLIN, .data.fd = fd}; R("epoll add", epoll_ctl(ep, EPOLL_CTL_ADD, fd, &ev));
  it = spec(100, 0); timerfd_settime(fd, 0, &it, NULL); R("epoll before", epoll_wait(ep, &ev, 1, 0)); R("epoll after", epoll_wait(ep, &ev, 1, 3000)); SAY("in %d; read %ld", !!(ev.events & EPOLLIN), take(fd));
  R("edge: add", (ev.events = EPOLLIN | EPOLLET, epoll_ctl(ep, EPOLL_CTL_MOD, fd, &ev)));
  it = spec(20, 20); timerfd_settime(fd, 0, &it, NULL); R("edge first", epoll_wait(ep, &ev, 1, 3000)); R("edge again after the next expiry", epoll_wait(ep, &ev, 1, 3000)); it = spec(0, 0); timerfd_settime(fd, 0, &it, NULL);
  int d = dup(fd); it = spec(30, 0); timerfd_settime(d, 0, &it, NULL); msleep(60); long first = take(fd); SAY("dup shares: %ld then %d", first, take(d) == -EAGAIN);
  it = spec(100, 0); timerfd_settime(fd, 0, &it, NULL);
  pid_t c = fork(); if (c == 0) { fcntl(fd, F_SETFL, 0); uint64_t x = 0; _exit(read(fd, &x, 8) == 8 && x == 1 ? 0 : 1); }
  int s; waitpid(c, &s, 0); fcntl(fd, F_SETFL, O_NONBLOCK); SAY("a child reads the same timer %d; parent then %d", WEXITSTATUS(s) == 0, take(fd) == -EAGAIN);
  it = (struct itimerspec){{0, 0}, {0, 1000000000}}; R("bad nsec", timerfd_settime(fd, 0, &it, NULL));
  it = (struct itimerspec){{0, -1}, {1, 0}}; R("bad interval", timerfd_settime(fd, 0, &it, NULL));
  it = spec(1, 0); R("bad flags", timerfd_settime(fd, 1 << 10, &it, NULL));
  R("cancel on set", timerfd_settime(fd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &it, NULL));
  R("bad clock", timerfd_create(1000, 0)); R("cputime clock", timerfd_create(CLOCK_PROCESS_CPUTIME_ID, 0)); R("raw clock", timerfd_create(CLOCK_MONOTONIC_RAW, 0)); R("bad create flags", timerfd_create(CLOCK_MONOTONIC, 1));
    R("settime on a pipe", ({ int p[2]; pipe(p); timerfd_settime(p[0], 0, &it, NULL); }));
  R("gettime closed", timerfd_gettime(1000, &it));
  close(fd); close(d); R("settime after close", timerfd_settime(fd, 0, &it, NULL));
  /* many at once, the first to expire wakes the poll */
  struct pollfd p[20]; for (int i = 0; i < 20; i++) { p[i].fd = timerfd_create(CLOCK_MONOTONIC, 0); p[i].events = POLLIN; it = spec(i == 13 ? 50 : 3000 + i, 0); timerfd_settime(p[i].fd, 0, &it, NULL); }
  R("poll 20", poll(p, 20, 5000)); SAY("the right one %d", !!(p[13].revents & POLLIN));
  return 0;
}
