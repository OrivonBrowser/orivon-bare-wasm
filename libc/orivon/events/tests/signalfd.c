// signalfd: blocked signals read from a descriptor, alone and under poll and epoll.
// build: fork
// covers: f:fork f:getpid f:poll f:read f:signalfd
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static void say(const char *what, int failed) { printf("%s %s\n", what, failed ? strerror(errno) : "ok"); }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGINT);
  sigaddset(&set, SIGTERM);
  sigaddset(&set, SIGCHLD);
  sigaddset(&set, SIGALRM);
  sigprocmask(SIG_BLOCK, &set, 0);
  int s = signalfd(-1, &set, SFD_NONBLOCK | SFD_CLOEXEC);
  printf("made %d size %zu\n", s >= 0, sizeof(struct signalfd_siginfo));
  struct signalfd_siginfo info[4];
  say("read empty", read(s, info, sizeof info) < 0);
  struct pollfd p = {.fd = s, .events = POLLIN};
  printf("poll empty %d\n", poll(&p, 1, 0));

  kill(getpid(), SIGTERM);
  int r = poll(&p, 1, 1000);
  printf("poll %d in %d\n", r, (p.revents & POLLIN) != 0);
  r = read(s, info, sizeof info);
  printf("read %d signo %u code %d own pid %d\n", r, info[0].ssi_signo, info[0].ssi_code, info[0].ssi_pid == (unsigned)getpid());

  kill(getpid(), SIGINT);
  kill(getpid(), SIGINT);
  kill(getpid(), SIGTERM);
  r = read(s, info, sizeof info);
  printf("coalesced %d first %u second %u\n", r / 128, info[0].ssi_signo, info[1].ssi_signo);

  int e = epoll_create1(0);
  struct epoll_event ev = {.events = EPOLLIN, .data.fd = s}, out;
  epoll_ctl(e, EPOLL_CTL_ADD, s, &ev);
  if (fork() == 0) { usleep(30000); _exit(7); }
  r = epoll_wait(e, &out, 1, 2000);
  printf("epoll %d fd %d\n", r, out.data.fd == s);
  read(s, info, sizeof info[0]);
  printf("child signo %u code %d status %d\n", info[0].ssi_signo, info[0].ssi_code, info[0].ssi_status);
  wait(0);

  struct itimerval timer = {.it_value = {0, 20000}};
  setitimer(ITIMER_REAL, &timer, 0);
  poll(&p, 1, 2000);
  r = read(s, info, sizeof info[0]);
  printf("alarm %d signo %u\n", r, info[0].ssi_signo);

  sigset_t one;
  sigemptyset(&one);
  sigaddset(&one, SIGTERM);
  printf("same fd %d\n", signalfd(s, &one, 0) == s);
  kill(getpid(), SIGTERM);
  r = read(s, info, sizeof info);
  printf("narrowed %d %u\n", r / 128, info[0].ssi_signo);

  say("short", read(s, info, 64) < 0);
  say("bad flags", signalfd(-1, &one, 0x10) < 0);
  say("not a signalfd", signalfd(e, &one, 0) < 0);
  return 0;
}
