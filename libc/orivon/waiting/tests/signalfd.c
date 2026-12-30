// covers: f:signalfd
#include "common.h"
#include <sys/signalfd.h>
#include <sys/epoll.h>
#include <poll.h>
#include <signal.h>
#include <pthread.h>
#include <sys/time.h>

static int ready(int fd) { struct pollfd p = {fd, POLLIN, 0}; return poll(&p, 1, 300); }
static void *kick(void *x) { usleep(200000); kill(getpid(), SIGUSR2); return 0; }
int main(void) {
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); sigaddset(&s, SIGUSR2); sigaddset(&s, SIGALRM);
  sigprocmask(SIG_BLOCK, &s, 0);
  R("bad flags", signalfd(-1, &s, 0x10000000));
  R("not a signalfd", signalfd(1, &s, 0));
  R("closed fd", signalfd(500, &s, 0));
  int fd = signalfd(-1, &s, 0);
  printf("flags: cloexec %d nonblock %d\n", fcntl(fd, F_GETFD) & 1, !!(fcntl(fd, F_GETFL) & O_NONBLOCK));
  printf("ready before: %d\n", ready(fd));
  raise(SIGUSR1);
  printf("ready after: %d\n", ready(fd));
  struct signalfd_siginfo si[4];
  R("short read", read(fd, si, sizeof si[0] - 1));
  R("read", read(fd, si, sizeof si));
  printf("signo USR1 %d, pid mine %d, uid mine %d, code %d\n", si[0].ssi_signo == SIGUSR1, si[0].ssi_pid == (unsigned)getpid(), si[0].ssi_uid == getuid(), si[0].ssi_code);
  printf("ready drained: %d\n", ready(fd));
  raise(SIGUSR1); raise(SIGUSR1); raise(SIGUSR2);
  R("read all", read(fd, si, sizeof si));
  printf("first %d second %d\n", si[0].ssi_signo == SIGUSR1, si[1].ssi_signo == SIGUSR2);
  sigqueue(getpid(), SIGUSR1, (union sigval){.sival_int = 42});
  R("read queued", read(fd, si, sizeof si)); printf("code %d int %d\n", si[0].ssi_code, si[0].ssi_int);
  R("nonblock set", fcntl(fd, F_SETFL, O_NONBLOCK));
  R("read nothing", read(fd, si, sizeof si));
  // change its set
  sigset_t only; sigemptyset(&only); sigaddset(&only, SIGUSR2);
  int same = signalfd(fd, &only, 0); printf("same fd %d\n", same == fd);
  raise(SIGUSR1); raise(SIGUSR2);
  R("read narrowed", read(fd, si, sizeof si)); printf("usr2 %d\n", si[0].ssi_signo == SIGUSR2);
  sigset_t pend; sigpending(&pend); printf("usr1 still pending %d\n", sigismember(&pend, SIGUSR1));
  signalfd(fd, &s, 0);
  R("read the pending one", read(fd, si, sizeof si));
  // KILL and STOP are quietly left out
  sigset_t all; sigfillset(&all); int fa = signalfd(-1, &all, SFD_NONBLOCK | SFD_CLOEXEC); printf("fill set ok %d cloexec %d\n", fa >= 0, fcntl(fa, F_GETFD) & 1); close(fa);
  // in epoll, from a timer and from a thread
  int ep = epoll_create1(0); struct epoll_event e = {EPOLLIN, {.fd = fd}}, o; epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e);
  R("epoll idle", epoll_wait(ep, &o, 1, 0));
  struct itimerval it = {.it_value = {0, 100000}}; setitimer(ITIMER_REAL, &it, 0);
  R("epoll alarm", epoll_wait(ep, &o, 1, 3000));
  R("read alarm", read(fd, si, sizeof si)); printf("alrm %d\n", si[0].ssi_signo == SIGALRM);
  pthread_t t; pthread_create(&t, 0, kick, 0);
  R("epoll from thread", epoll_wait(ep, &o, 1, 3000)); pthread_join(t, 0);
  R("read", read(fd, si, sizeof si));
  // blocking read woken
  fcntl(fd, F_SETFL, 0);
  pthread_create(&t, 0, kick, 0);
  R("blocking read", read(fd, si, sizeof si)); pthread_join(t, 0);
  return 0;
}
