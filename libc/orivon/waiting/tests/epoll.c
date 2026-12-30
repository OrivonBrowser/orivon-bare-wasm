// covers: f:epoll_create f:epoll_create1 f:epoll_ctl f:epoll_wait f:epoll_pwait
#include "common.h"
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <signal.h>
#include <stdint.h>
#include <sys/resource.h>

static int add(int ep, int fd, uint32_t ev, int tag) { struct epoll_event e = {ev, {.u64 = 0}}; e.data.fd = tag; return epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e); }
static int mod(int ep, int fd, uint32_t ev, int tag) { struct epoll_event e = {ev, {.u64 = 0}}; e.data.fd = tag; return epoll_ctl(ep, EPOLL_CTL_MOD, fd, &e); }
static void waitp(const char *n, int ep) {
  struct epoll_event e[8]; errno = 0; int r = epoll_wait(ep, e, 8, 0);
  printf("%s: %d", n, r);
  if (r < 0) printf(" %s", en(errno));
  for (int i = 0; i < r; i++) printf(" [%d 0x%x]", e[i].data.fd, e[i].events);
  printf("\n");
}
static volatile sig_atomic_t got;
static void h(int s) { got++; }

int main(void) {
  struct epoll_event e[64];
  R("create(0)", epoll_create(0));
  R("create(-1)", epoll_create(-1));
  int a = epoll_create(1); printf("create(1): %s\n", a >= 0 ? "ok" : en(errno));
  printf("create cloexec: %d\n", fcntl(a, F_GETFD) & FD_CLOEXEC);
  int b = epoll_create1(0); printf("create1(0) cloexec: %d\n", fcntl(b, F_GETFD) & FD_CLOEXEC);
  int c = epoll_create1(EPOLL_CLOEXEC); printf("create1(CLOEXEC) cloexec: %d\n", fcntl(c, F_GETFD) & FD_CLOEXEC);
  R("create1(1)", epoll_create1(1));
  R("create1(NONBLOCK)", epoll_create1(O_NONBLOCK));

  int p[2]; pipe(p);
  int f = open("reg", O_CREAT | O_RDWR, 0600);
  int d = open(".", O_RDONLY);
  struct epoll_event ev = {EPOLLIN, {.fd = 1}};
  R("ctl add regular file", epoll_ctl(a, EPOLL_CTL_ADD, f, &ev));
  R("ctl add directory", epoll_ctl(a, EPOLL_CTL_ADD, d, &ev));
  int nul = open("/dev/null", O_RDWR);
  R("ctl add /dev/null", epoll_ctl(a, EPOLL_CTL_ADD, nul, &ev));
  R("ctl add fd -1", epoll_ctl(a, EPOLL_CTL_ADD, -1, &ev));
  R("ctl add fd 900", epoll_ctl(a, EPOLL_CTL_ADD, 900, &ev));
  R("ctl epfd -1", epoll_ctl(-1, EPOLL_CTL_ADD, p[0], &ev));
  R("ctl epfd not epoll", epoll_ctl(p[1], EPOLL_CTL_ADD, p[0], &ev));
  R("ctl add self", epoll_ctl(a, EPOLL_CTL_ADD, a, &ev));
  R("ctl op 99", epoll_ctl(a, 99, p[0], &ev));
  R("ctl add NULL event", epoll_ctl(a, EPOLL_CTL_ADD, p[0], NULL));
  R("ctl mod unregistered", epoll_ctl(a, EPOLL_CTL_MOD, p[0], &ev));
  R("ctl del unregistered", epoll_ctl(a, EPOLL_CTL_DEL, p[0], &ev));
  R("ctl add", add(a, p[0], EPOLLIN, 10));
  R("ctl add twice", add(a, p[0], EPOLLIN, 10));
  R("ctl del NULL event", epoll_ctl(a, EPOLL_CTL_DEL, p[0], NULL));
  R("ctl add again", add(a, p[0], EPOLLIN, 10));

  R("wait max 0", epoll_wait(a, e, 0, 0));
  R("wait max -1", epoll_wait(a, e, -1, 0));
  R("wait fd -1", epoll_wait(-1, e, 1, 0));
  R("wait not epoll", epoll_wait(p[0], e, 1, 0));
  R("wait timeout 30", epoll_wait(a, e, 1, 30));
  write(p[1], "ab", 2);
  waitp("level 1", a);
  waitp("level 2", a);
  mod(a, p[0], EPOLLIN | EPOLLET, 11);
  waitp("edge after mod", a);
  waitp("edge again", a);
  write(p[1], "c", 1);
  waitp("edge new data", a);
  waitp("edge again", a);
  char buf[16]; read(p[0], buf, 16);
  waitp("edge drained", a);
  mod(a, p[0], EPOLLIN | EPOLLONESHOT, 12);
  write(p[1], "d", 1);
  waitp("oneshot 1", a);
  waitp("oneshot 2", a);
  write(p[1], "e", 1);
  waitp("oneshot new data", a);
  R("oneshot add again", add(a, p[0], EPOLLIN, 1));
  R("oneshot rearm", mod(a, p[0], EPOLLIN | EPOLLONESHOT, 13));
  waitp("oneshot rearmed", a);
  read(p[0], buf, 16);
  epoll_ctl(a, EPOLL_CTL_DEL, p[0], NULL);

  // closing: the registration lasts until every descriptor of the file is closed
  int q[2]; pipe(q); add(a, q[0], EPOLLIN, 20);
  int q2 = dup(q[0]);
  write(q[1], "x", 1);
  close(q[0]);
  waitp("closed one of two", a);
  R("del closed number", epoll_ctl(a, EPOLL_CTL_DEL, q[0], NULL));
  close(q2);
  waitp("closed both", a);
  close(q[1]);
  // a new file at the old number is a new one
  int r[2]; pipe(r); add(a, r[0], EPOLLIN, 30); write(r[1], "y", 1); int n0 = r[0]; close(r[0]); close(r[1]);
  int s[2]; pipe(s);
  if (s[0] != n0) dup2(s[0], n0);
  R("add reused number", add(a, n0, EPOLLIN, 31));
  waitp("reused number empty", a);
  write(s[1], "z", 1); waitp("reused number data", a);
  epoll_ctl(a, EPOLL_CTL_DEL, n0, NULL);
  // the same file under two numbers may be added twice
  int t[2]; pipe(t); int t2 = dup(t[0]);
  R("add fd", add(a, t[0], EPOLLIN, 40));
  R("add its dup", add(a, t2, EPOLLIN, 41));
  write(t[1], "1", 1);
  int got2 = epoll_wait(a, e, 8, 0); printf("both reported: %d sum %d\n", got2, got2 == 2 ? e[0].data.fd + e[1].data.fd : -1);
  R("max 1 gets one", epoll_wait(a, e, 1, 0));
  close(t[0]); close(t2); close(t[1]);
  waitp("all closed", a);

  // nested
  int in = epoll_create1(0), out = epoll_create1(0);
  int u[2]; pipe(u); add(in, u[0], EPOLLIN, 50);
  R("nest add", add(out, in, EPOLLIN, 51));
  waitp("outer idle", out);
  write(u[1], "n", 1);
  waitp("outer ready", out);
  waitp("inner ready", in);
  read(u[0], buf, 16);
  waitp("outer drained", out);
  R("nest cycle", add(in, out, EPOLLIN, 52));
  int chain[8]; chain[0] = epoll_create1(0); int depth = 1;
  for (int i = 1; i < 8; i++) { chain[i] = epoll_create1(0); if (add(chain[i], chain[i - 1], EPOLLIN, i) != 0) { printf("chain stops: %s\n", en(errno)); break; } depth++; }
  printf("chain depth %d\n", depth);

  // 1000 descriptors
  struct rlimit lim; getrlimit(RLIMIT_NOFILE, &lim); if (lim.rlim_cur < 1100) { lim.rlim_cur = 1100; setrlimit(RLIMIT_NOFILE, &lim); }
  int big = epoll_create1(0), made = 0; static int fds[1000];
  for (int i = 0; i < 1000; i++) { fds[i] = eventfd(0, EFD_NONBLOCK); if (fds[i] < 0 || add(big, fds[i], EPOLLIN, i) != 0) break; made++; }
  printf("registered %d\n", made);
  waitp("1000 idle", big);
  for (int i = 0; i < made; i++) eventfd_write(fds[i], 1);
  static char seen[1000]; static struct epoll_event many[1000];
  int total = 0, calls = 0;
  while (total < made && calls < 100) { int k = epoll_wait(big, many, 64, 0); calls++; if (k <= 0) break; for (int i = 0; i < k; i++) if (!seen[many[i].data.fd]) { seen[many[i].data.fd] = 1; total++; } }
  printf("level rounds see all: %d\n", total);
  printf("one call takes at least 256: %d\n", epoll_wait(big, many, 1000, 0) >= 256);
  for (int i = 0; i < made; i++) { eventfd_t v; eventfd_read(fds[i], &v); }
  waitp("1000 drained", big);
  eventfd_write(fds[999], 3); waitp("last of 1000", big);
  for (int i = 0; i < made; i++) close(fds[i]);
  waitp("1000 closed", big);

  // pwait: the mask holds only while it waits
  struct sigaction sa = {.sa_handler = h, .sa_flags = SA_RESTART}; sigaction(SIGUSR1, &sa, NULL);
  sigset_t blk, none, now; sigemptyset(&none); sigemptyset(&blk); sigaddset(&blk, SIGUSR1);
  sigprocmask(SIG_BLOCK, &blk, NULL);
  int w = epoll_create1(0);
  raise(SIGUSR1); printf("blocked pending, handler ran %d\n", (int)got);
  R("wait with it blocked", epoll_wait(w, e, 1, 20));
  R("pwait same mask", epoll_pwait(w, e, 1, 20, &blk));
  R("pwait open mask", epoll_pwait(w, e, 1, 2000, &none));
  printf("handler ran %d\n", (int)got);
  sigprocmask(SIG_SETMASK, NULL, &now); printf("blocked again %d\n", sigismember(&now, SIGUSR1));
  R("pwait NULL mask", epoll_pwait(w, e, 1, 10, NULL));
  // SA_RESTART never restarts epoll_wait
  sigprocmask(SIG_UNBLOCK, &blk, NULL); got = 0;
  struct sigaction al = {.sa_handler = h, .sa_flags = SA_RESTART}; sigaction(SIGALRM, &al, NULL);
  alarm(1); R("alarm during wait", epoll_wait(w, e, 1, 5000)); printf("handler ran %d\n", (int)got);
  unlink("reg");
  return 0;
}
