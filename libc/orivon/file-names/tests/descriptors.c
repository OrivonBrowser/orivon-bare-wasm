// fcntl on descriptors: duplicates, close on exec, status flags, the owner and signal of asynchronous input and output, write lifetime hints.
// covers: o:F_DUPFD o:F_DUPFD_CLOEXEC o:F_GETFD o:F_SETFD o:F_GETFL o:F_SETFL o:F_GETOWN o:F_GETOWN_EX o:F_SETOWN_EX o:F_GETSIG o:F_SETSIG o:F_GET_RW_HINT o:F_SET_RW_HINT
// build: fork
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include "say.h"
static volatile sig_atomic_t got, gfd, gband, gsig;
static void onio(int s, siginfo_t *i, void *u) { got++; gsig = s; gfd = i->si_fd; gband = i->si_band & 1; }
int main(int argc, char **argv) {
  if (argc > 1) { // after exec: which of the numbers given are still open
    for (int i = 1; i < argc; i++) printf(" %s", fcntl(atoi(argv[i]), F_GETFD) < 0 ? "closed" : "open"); printf("\n"); return 0; }
  int fd = open("f", O_CREAT | O_RDWR | O_TRUNC, 0644); write(fd, "abcdef", 6); lseek(fd, 0, SEEK_SET);
  int d = fcntl(fd, F_DUPFD, 20); R("dupfd at 20", d); R("dupfd again", fcntl(fd, F_DUPFD, 20)); R("dupfd 0 flags", fcntl(d, F_GETFD));
  int c = fcntl(fd, F_DUPFD_CLOEXEC, 30); R("cloexec at 30", c); R("cloexec flag", fcntl(c, F_GETFD));
  R("dupfd negative", fcntl(fd, F_DUPFD, -1)); R("dupfd huge", fcntl(fd, F_DUPFD, 1 << 30));
  R("dupfd closed", fcntl(99, F_DUPFD, 0));
  { struct rlimit l, o; getrlimit(RLIMIT_NOFILE, &o); l = o; l.rlim_cur = 40; setrlimit(RLIMIT_NOFILE, &l);
    R("dupfd at limit", fcntl(fd, F_DUPFD, 40)); R("dupfd last", fcntl(fd, F_DUPFD, 39)); R("dupfd none left", fcntl(fd, F_DUPFD, 39)); close(39); setrlimit(RLIMIT_NOFILE, &o); }
  { char x[3] = {0}; read(d, x, 2); printf("dup reads: %s\n", x); R("shared offset", lseek(fd, 0, SEEK_CUR)); }
  R("getfd", fcntl(fd, F_GETFD)); R("setfd", fcntl(fd, F_SETFD, FD_CLOEXEC)); R("getfd after", fcntl(fd, F_GETFD)); R("dup has its own", fcntl(d, F_GETFD));
  R("setfd other bits", fcntl(fd, F_SETFD, 2)); R("getfd other bits", fcntl(fd, F_GETFD)); R("getfd closed", fcntl(99, F_GETFD)); R("setfd closed", fcntl(99, F_SETFD, 1));
  { int fl = fcntl(fd, F_GETFL); T("rdwr", (fl & O_ACCMODE) == O_RDWR); T("no append", !(fl & O_APPEND)); T("no creat or trunc", !(fl & (O_CREAT | O_TRUNC))); }
  { int ro = open("f", O_RDONLY); T("rdonly", (fcntl(ro, F_GETFL) & O_ACCMODE) == O_RDONLY); close(ro); int wo = open("f", O_WRONLY | O_APPEND); int fl = fcntl(wo, F_GETFL); T("wronly", (fl & O_ACCMODE) == O_WRONLY); T("append", fl & O_APPEND); close(wo);
    int nb = open("f", O_RDONLY | O_NONBLOCK | O_SYNC); fl = fcntl(nb, F_GETFL); T("nonblock kept", fl & O_NONBLOCK); T("sync kept", (fl & O_SYNC) == O_SYNC); close(nb); }
  R("setfl append", fcntl(fd, F_SETFL, O_APPEND)); T("append seen by dup", fcntl(d, F_GETFL) & O_APPEND);
  lseek(fd, 0, SEEK_SET); write(d, "g", 1); R("appended at end", lseek(fd, 0, SEEK_CUR));
  R("setfl cannot change access", fcntl(fd, F_SETFL, O_RDONLY | O_TRUNC)); T("still rdwr", (fcntl(fd, F_GETFL) & O_ACCMODE) == O_RDWR); T("append off", !(fcntl(fd, F_GETFL) & O_APPEND)); R("not truncated", lseek(fd, 0, SEEK_END));
  R("getfl closed", fcntl(99, F_GETFL)); R("setfl closed", fcntl(99, F_SETFL, 0));
  { int p[2]; pipe(p); R("pipe flags read end", fcntl(p[0], F_GETFL) & O_ACCMODE); R("pipe write end", fcntl(p[1], F_GETFL) & O_ACCMODE);
    R("pipe nonblock", fcntl(p[0], F_SETFL, O_NONBLOCK)); char x; R("pipe read empty", read(p[0], &x, 1)); T("other end blocking", !(fcntl(p[1], F_GETFL) & O_NONBLOCK)); close(p[0]); close(p[1]); }
  // Close on exec, over exec.
  { int a = open("f", O_RDONLY), b = open("f", O_RDONLY | O_CLOEXEC), e = fcntl(a, F_DUPFD, 25), g = fcntl(a, F_DUPFD_CLOEXEC, 26), h = open("f", O_RDONLY); fcntl(h, F_SETFD, FD_CLOEXEC);
    char s[5][8]; int n[5] = {a, b, e, g, h}; for (int i = 0; i < 5; i++) snprintf(s[i], 8, "%d", n[i]);
    printf("after exec:"); fflush(stdout); pid_t p = fork(); if (!p) { execl("/proc/self/exe", argv[0], s[0], s[1], s[2], s[3], s[4], (char *)0); _exit(9); } waitpid(p, 0, 0); close(a); close(b); close(e); close(g); close(h); }
  // Owner.
  int s[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, s);
  R("getown new", fcntl(s[0], F_GETOWN)); R("setown", fcntl(s[0], F_SETOWN, getpid())); T("getown me", fcntl(s[0], F_GETOWN) == getpid());
  R("setown group", fcntl(s[0], F_SETOWN, -getpgrp())); T("getown group", fcntl(s[0], F_GETOWN) == -getpgrp());
  R("setown nobody", fcntl(s[0], F_SETOWN, 999999));
  { struct f_owner_ex o = {F_OWNER_PID, getpid()}, q = {-5, -5}; R("setown_ex pid", fcntl(s[0], F_SETOWN_EX, &o)); R("getown_ex", fcntl(s[0], F_GETOWN_EX, &q)); T("pid owner", q.type == F_OWNER_PID && q.pid == getpid()); T("getown agrees", fcntl(s[0], F_GETOWN) == getpid());
    o.type = F_OWNER_PGRP; o.pid = getpgrp(); R("setown_ex pgrp", fcntl(s[0], F_SETOWN_EX, &o)); fcntl(s[0], F_GETOWN_EX, &q); T("pgrp owner", q.type == F_OWNER_PGRP && q.pid == getpgrp()); T("getown negative", fcntl(s[0], F_GETOWN) == -getpgrp());
    o.type = F_OWNER_TID; o.pid = syscall(SYS_gettid); R("setown_ex tid", fcntl(s[0], F_SETOWN_EX, &o)); fcntl(s[0], F_GETOWN_EX, &q); T("tid owner", q.type == F_OWNER_TID && q.pid == o.pid);
    o.type = 9; R("setown_ex bad type", fcntl(s[0], F_SETOWN_EX, &o)); o.type = F_OWNER_PID; o.pid = 999999; R("setown_ex nobody", fcntl(s[0], F_SETOWN_EX, &o));
    o.pid = 0; R("setown_ex zero", fcntl(s[0], F_SETOWN_EX, &o)); R("cleared", fcntl(s[0], F_GETOWN)); }
  R("getown closed", fcntl(99, F_GETOWN));
  // Signal driven input.
  R("getsig", fcntl(s[0], F_GETSIG)); R("setsig", fcntl(s[0], F_SETSIG, SIGRTMIN + 1)); T("getsig after", fcntl(s[0], F_GETSIG) == SIGRTMIN + 1); R("setsig bad", fcntl(s[0], F_SETSIG, 1000)); R("setsig negative", fcntl(s[0], F_SETSIG, -1));
  struct sigaction sa = {0}; sa.sa_sigaction = onio; sa.sa_flags = SA_SIGINFO; sigaction(SIGRTMIN + 1, &sa, 0); sigaction(SIGIO, &sa, 0);
  fcntl(s[0], F_SETOWN, getpid()); R("setfl async", fcntl(s[0], F_SETFL, O_ASYNC)); T("async in getfl", fcntl(s[0], F_GETFL) & O_ASYNC);
  write(s[1], "x", 1); for (int i = 0; i < 100 && !got; i++) usleep(10000);
  T("my signal came", got > 0 && gsig == SIGRTMIN + 1); T("si_fd", gfd == s[0]); T("si_band has POLLIN", gband);
  { char x; read(s[0], &x, 1); } usleep(50000); R("setsig back", fcntl(s[0], F_SETSIG, 0)); got = 0; write(s[1], "y", 1); for (int i = 0; i < 100 && !got; i++) usleep(10000); T("SIGIO came", got > 0 && gsig == SIGIO);
  fcntl(s[0], F_SETFL, 0); got = 0; write(s[1], "z", 1); usleep(100000); R("off, none", got);
  // Another program as the owner.
  { int q[2]; pipe(q); pid_t p = fork(); if (!p) { got = 0; for (int i = 0; i < 300 && !got; i++) usleep(10000); _exit(got ? 7 : 8); }
    usleep(100000); fcntl(q[0], F_SETOWN, p); fcntl(q[0], F_SETFL, O_ASYNC); write(q[1], "p", 1); int st; waitpid(p, &st, 0); R("child signalled, its exit", WEXITSTATUS(st)); }
  // Write lifetime hints.
  { uint64_t h = 99; R("get hint", fcntl(fd, F_GET_RW_HINT, &h)); R("hint", h); h = RWH_WRITE_LIFE_SHORT; R("set hint", fcntl(fd, F_SET_RW_HINT, &h)); h = 99; fcntl(fd, F_GET_RW_HINT, &h); R("hint read back", h);
    int o = open("f", O_RDONLY); h = 99; fcntl(o, F_GET_RW_HINT, &h); R("hint through another open", h); close(o);
    h = 6; R("hint too big", fcntl(fd, F_SET_RW_HINT, &h)); h = RWH_WRITE_LIFE_EXTREME; R("hint extreme", fcntl(fd, F_SET_RW_HINT, &h)); h = 0; R("hint unset", fcntl(fd, F_SET_RW_HINT, &h));
    R("get hint closed", fcntl(99, F_GET_RW_HINT, &h)); R("get hint null", fcntl(fd, F_GET_RW_HINT, NULL)); }
  R("unknown command", fcntl(fd, 9999));
  return 0;
}
