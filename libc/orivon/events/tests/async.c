// SIGIO, the other owner commands, pipe sizes, hints, leases and folder notices of fcntl.
// covers: f:fcntl f:getpid f:ioctl f:read f:write
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int got;
static void handler(int s) { got = s; }
static const char *err(void) { return strerror(errno); }
static int heard(void) { for (int i = 0; i < 100 && !got; i++) usleep(2000); int s = got; got = 0; return s; }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  struct sigaction action = {.sa_handler = handler};
  sigaction(SIGIO, &action, 0);
  sigaction(SIGUSR2, &action, 0);
  int p[2];
  pipe(p);
  printf("owner %d sig %d\n", fcntl(p[0], F_GETOWN), fcntl(p[0], F_GETSIG));
  fcntl(p[0], F_SETOWN, getpid());
  printf("owner is self %d\n", fcntl(p[0], F_GETOWN) == getpid());
  fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) | O_ASYNC);
  printf("async %d\n", (fcntl(p[0], F_GETFL) & O_ASYNC) != 0);
  write(p[1], "a", 1);
  printf("pipe input %d\n", heard() == SIGIO);
  fcntl(p[0], F_SETSIG, SIGUSR2);
  write(p[1], "b", 1);
  printf("chosen signal %d sig %d\n", heard() == SIGUSR2, fcntl(p[0], F_GETSIG) == SIGUSR2);
  fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) & ~O_ASYNC);
  write(p[1], "c", 1);
  usleep(20000);
  printf("off %d\n", got);

  int s[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, s);
  int on = 1, owner = 0;
  struct f_owner_ex ex = {F_OWNER_PID, getpid()}, back = {0};
  fcntl(s[0], F_SETOWN_EX, &ex);
  fcntl(s[0], F_GETOWN_EX, &back);
  printf("owner_ex %d %d\n", back.type, back.pid == getpid());
  printf("ioctl async %d\n", ioctl(s[0], FIOASYNC, &on));
  write(s[1], "d", 1);
  printf("socket input %d\n", heard() == SIGIO);
  printf("ioctl setown %d\n", ioctl(s[1], FIOSETOWN, &(int){-getpgrp()}));
  ioctl(s[1], SIOCGPGRP, &owner);
  printf("group owner %d %d\n", owner == -getpgrp(), fcntl(s[1], F_GETOWN) == owner);
  int size = 0;
  int r = ioctl(s[0], FIONREAD, &size);
  printf("fionread %d %d\n", r, size);
  r = ioctl(s[0], FIOCLEX);
  printf("fioclex %d %d\n", r, fcntl(s[0], F_GETFD) & FD_CLOEXEC);
  r = ioctl(s[0], FIONCLEX);
  printf("fionclex %d %d\n", r, fcntl(s[0], F_GETFD) & FD_CLOEXEC);

  int q[2];
  pipe(q);
  printf("pipe size %d\n", fcntl(q[0], F_GETPIPE_SZ));
  printf("smallest %d\n", fcntl(q[1], F_SETPIPE_SZ, 1));
  fcntl(q[1], F_SETFL, O_NONBLOCK);
  static char block[65536];
  printf("fills %zd\n", write(q[1], block, sizeof block));
  r = write(q[1], "z", 1);
  printf("full %d %s\n", r, err());
  printf("bigger %d\n", fcntl(q[1], F_SETPIPE_SZ, 100000));
  printf("room %zd\n", write(q[1], block, sizeof block));
  r = fcntl(q[1], F_SETPIPE_SZ, 4096);
  printf("busy %d %d\n", r, errno == EBUSY);
  r = fcntl(q[1], F_SETPIPE_SZ, 1 << 24);
  printf("too big %d %s\n", r, err());
  printf("not a pipe %d\n", fcntl(s[0], F_GETPIPE_SZ) < 0);

  int f = open("file", O_RDWR | O_CREAT, 0644);
  uint64_t hint = 9;
  int r0 = fcntl(f, F_GET_RW_HINT, &hint);
  printf("hint %d %llu\n", r0, (unsigned long long)hint);
  hint = 2;
  int set = fcntl(f, F_SET_RW_HINT, &hint);
  hint = 0;
  fcntl(f, F_GET_RW_HINT, &hint);
  printf("set hint %d %llu\n", set, (unsigned long long)hint);
  hint = 99;
  r = fcntl(f, F_SET_RW_HINT, &hint);
  printf("bad hint %d %s\n", r, err());

  printf("lease %d\n", fcntl(f, F_GETLEASE));
  r = fcntl(f, F_SETLEASE, F_RDLCK);
  printf("read lease on a writer %d %s\n", r, err());
  printf("write lease %d\n", fcntl(f, F_SETLEASE, F_WRLCK));
  printf("holds %d\n", fcntl(f, F_GETLEASE) == F_WRLCK);
  printf("unlock %d\n", fcntl(f, F_SETLEASE, F_UNLCK));
  int r1 = open("file", O_RDONLY);
  r = fcntl(f, F_SETLEASE, F_WRLCK);
  printf("write lease with another %d %s\n", r, err());
  close(f);
  printf("read lease %d\n", fcntl(r1, F_SETLEASE, F_RDLCK));
  int r2 = open("file", O_RDONLY);
  printf("reader does not break %d %d\n", got, fcntl(r1, F_GETLEASE) == F_RDLCK);
  close(r2);
  printf("unlock %d\n", fcntl(r1, F_SETLEASE, F_UNLCK));
  close(r1);

  mkdir("d", 0755);
  int d = open("d", O_RDONLY | O_DIRECTORY);
  printf("notify %d\n", fcntl(d, F_NOTIFY, DN_CREATE | DN_DELETE));
  close(open("d/x", O_WRONLY | O_CREAT, 0644));
  printf("create told %d\n", heard() == SIGIO);
  unlink("d/x");
  usleep(20000);
  printf("once %d\n", got);
  fcntl(d, F_NOTIFY, DN_DELETE | DN_MULTISHOT);
  close(open("d/y", O_WRONLY | O_CREAT, 0644));
  usleep(10000);
  printf("not asked %d\n", got);
  unlink("d/y");
  printf("delete told %d\n", heard() == SIGIO);
  printf("notify a file %d\n", fcntl(p[0], F_NOTIFY, DN_CREATE) < 0);

  int ev = eventfd(3, EFD_SEMAPHORE | EFD_NONBLOCK);
  uint64_t v = 0;
  read(ev, &v, 8);
  printf("semaphore %llu", (unsigned long long)v);
  read(ev, &v, 8);
  read(ev, &v, 8);
  printf(" then %zd\n", read(ev, &v, 8));
  return 0;
}
