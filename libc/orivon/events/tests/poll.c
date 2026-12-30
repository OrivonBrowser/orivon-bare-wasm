// poll, ppoll, select and pselect: the entries that ask for nothing, the third set, and the signal mask.
// build: fork
// covers: f:fork f:getppid f:kill f:sigismember
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile int caught;
static void handler(int s) { caught = s; }
static const char *err(void) { return strerror(errno); }

static void show(const char *what, int fd, short events) {
  struct pollfd p = {.fd = fd, .events = events};
  int r = poll(&p, 1, 0);
  printf("%s %d:%s%s%s%s%s%s\n", what, r, p.revents & POLLIN ? " IN" : "", p.revents & POLLOUT ? " OUT" : "",
         p.revents & POLLHUP ? " HUP" : "", p.revents & POLLERR ? " ERR" : "", p.revents & POLLNVAL ? " NVAL" : "",
         p.revents & POLLRDHUP ? " RDHUP" : "");
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int a[2], b[2], pair[2];
  pipe(a);
  pipe(b);
  show("negative", -1, POLLIN);
  int gone = dup(a[0]);
  close(gone);
  show("closed", gone, POLLIN);
  show("closed asks nothing", gone, 0);
  show("reader nothing", a[0], 0);
  show("priority", a[0], POLLPRI);
  write(a[1], "x", 1);
  show("data asks nothing", a[0], 0);
  show("data", a[0], POLLIN | POLLOUT);
  close(a[1]);
  show("hung up asks nothing", a[0], 0);
  show("hung up", a[0], POLLIN);
  close(b[0]);
  show("broken asks nothing", b[1], 0);
  show("broken", b[1], POLLOUT);
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  show("pair", pair[0], POLLIN | POLLOUT | POLLRDHUP);
  shutdown(pair[1], SHUT_WR);
  show("half closed", pair[0], POLLIN | POLLRDHUP);

  struct pollfd none[1] = {{.fd = -1}};
  struct timespec start, end;
  clock_gettime(CLOCK_MONOTONIC, &start);
  int r = poll(none, 1, 30);
  clock_gettime(CLOCK_MONOTONIC, &end);
  printf("slept %d %d\n", r, (end.tv_sec - start.tv_sec) * 1000000000L + end.tv_nsec - start.tv_nsec >= 29000000L);

  int c[2];
  pipe(c);
  fd_set in, out, except;
  FD_ZERO(&in); FD_ZERO(&out); FD_ZERO(&except);
  FD_SET(c[0], &in); FD_SET(c[1], &out); FD_SET(c[0], &except);
  struct timeval tv = {1, 0};
  r = select(c[1] + 1, &in, &out, &except, &tv);
  printf("select %d in %d out %d except %d left %d\n", r, !!FD_ISSET(c[0], &in), !!FD_ISSET(c[1], &out), !!FD_ISSET(c[0], &except), tv.tv_sec == 0 && tv.tv_usec > 500000);
  write(c[1], "y", 1);
  FD_ZERO(&in); FD_SET(c[0], &in); FD_ZERO(&except); FD_SET(c[0], &except);
  r = select(c[0] + 1, &in, 0, &except, 0);
  printf("select %d in %d except %d\n", r, !!FD_ISSET(c[0], &in), !!FD_ISSET(c[0], &except));
  gone = dup(c[0]);
  close(gone);
  FD_ZERO(&in); FD_SET(gone, &in);
  r = select(gone + 1, &in, 0, 0, 0);
  printf("select closed %d %d\n", r, errno == EBADF);
  tv.tv_sec = 0; tv.tv_usec = 20000;
  r = select(0, 0, 0, 0, &tv);
  printf("select sleep %d left %ld\n", r, (long)tv.tv_usec);

  // A signal blocked everywhere but in the wait, pending before it starts.
  struct sigaction action = {.sa_handler = handler};
  sigaction(SIGUSR1, &action, 0);
  sigset_t block, open_mask, now;
  sigemptyset(&block);
  sigaddset(&block, SIGUSR1);
  sigprocmask(SIG_BLOCK, &block, &open_mask);
  int quiet[2];
  pipe(quiet);
  struct pollfd wait_in = {.fd = quiet[0], .events = POLLIN};
  struct timespec second = {2, 0}, zero = {0, 0};
  raise(SIGUSR1);
  r = ppoll(&wait_in, 1, &second, &open_mask);
  printf("ppoll pending %d %s handler %d\n", r, r < 0 ? err() : "", caught == SIGUSR1);
  sigprocmask(SIG_BLOCK, 0, &now);
  printf("mask restored %d\n", sigismember(&now, SIGUSR1));
  caught = 0;
  raise(SIGUSR1);
  FD_ZERO(&in); FD_SET(quiet[0], &in);
  r = pselect(quiet[0] + 1, &in, 0, 0, &second, &open_mask);
  printf("pselect pending %d %s handler %d\n", r, r < 0 ? err() : "", caught == SIGUSR1);
  caught = 0;
  raise(SIGUSR1);
  int e = epoll_create1(0);
  struct epoll_event ev;
  r = epoll_pwait(e, &ev, 1, 2000, &open_mask);
  printf("epoll_pwait pending %d %s handler %d\n", r, r < 0 ? err() : "", caught == SIGUSR1);

  // One that comes during the wait, from a child.
  caught = 0;
  if (fork() == 0) { usleep(40000); kill(getppid(), SIGUSR1); _exit(0); }
  r = ppoll(&wait_in, 1, &second, &open_mask);
  printf("ppoll during %d %s handler %d\n", r, r < 0 ? err() : "", caught == SIGUSR1);
  wait(0);

  // One that stays blocked does not end it.
  caught = 0;
  if (fork() == 0) { usleep(20000); kill(getppid(), SIGUSR1); _exit(0); }
  struct timespec tenth = {0, 100000000};
  r = ppoll(&wait_in, 1, &tenth, 0);
  printf("blocked %d handler %d\n", r, caught);
  r = poll(&wait_in, 1, 30);
  printf("blocked poll %d handler %d\n", r, caught);
  wait(0);
  sigprocmask(SIG_SETMASK, &open_mask, 0);
  printf("then delivered %d\n", caught == SIGUSR1);

  ev.events = EPOLLIN;
  r = ppoll(&wait_in, 1, &(struct timespec){0, 2000000000}, 0);
  printf("bad timeout %d %s\n", r, err());
  struct timespec ten = {0, 10000000};
  printf("pwait2 %d\n", epoll_pwait2(e, &ev, 1, &ten, 0));
  r = epoll_create(0);
  printf("size 0 %d %s\n", r, err());
  r = epoll_wait(e, &ev, 0, 0);
  printf("most 0 %d %s\n", r, err());
  return 0;
}
