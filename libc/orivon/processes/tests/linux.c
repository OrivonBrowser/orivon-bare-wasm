// Calls that are Linux's own: personality, prctl, process_vm_*, ptrace, clone, namespaces, io_uring, netlink, seccomp.
// build: fork
// covers: f:personality f:prctl f:process_vm_readv f:process_vm_writev
#include "common.h"
#include <sched.h>
#include <sys/personality.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <pthread.h>

static void *namer(void *a) {
  char n[32] = {0};
  (void)a;
  prctl(PR_GET_NAME, n); printf("thread starts with %s\n", n);
  prctl(PR_SET_NAME, "worker"); prctl(PR_GET_NAME, n); printf("thread now %s\n", n);
  return 0;
}
static volatile sig_atomic_t got;
static void onsig(int s) { got = s; }
static int childfn(void *a) { return *(int *)a; }

int main(void) {
  SAY("personality query", personality(0xffffffff));
  SAY("personality set", personality(PER_LINUX));
  SAY("query again", personality(0xffffffff));

  char n[32] = {0};
  SAY("get name", prctl(PR_GET_NAME, n)); printf("name set %d\n", n[0] != 0);
  SAY("set name", prctl(PR_SET_NAME, "abc"));
  prctl(PR_GET_NAME, n); printf("name %s\n", n);
  SAY("long name", prctl(PR_SET_NAME, "0123456789abcdefghij"));
  prctl(PR_GET_NAME, n); printf("name %s\n", n);
  SAY("set name NULL", prctl(PR_SET_NAME, 0));
  SAY("get name NULL", prctl(PR_GET_NAME, 0));
  { pthread_t t; prctl(PR_SET_NAME, "main"); pthread_create(&t, 0, namer, 0); pthread_join(t, 0); prctl(PR_GET_NAME, n); printf("main still %s\n", n); }
  { int fd = open("/proc/self/comm", O_RDONLY); char b[32] = {0}; if (read(fd, b, 31) > 0) printf("comm %s", b); else printf("comm: %s\n", en(errno)); close(fd); }
  int sig = -1;
  SAY("get pdeathsig", prctl(PR_GET_PDEATHSIG, &sig)); printf("%d\n", sig);
  SAY("set pdeathsig", prctl(PR_SET_PDEATHSIG, SIGUSR1));
  prctl(PR_GET_PDEATHSIG, &sig); printf("%d\n", sig);
  SAY("bad pdeathsig", prctl(PR_SET_PDEATHSIG, 999));
  SAY("get pdeathsig NULL", prctl(PR_GET_PDEATHSIG, 0));
  { pid_t c = fork(); if (c == 0) { int s = -1; prctl(PR_GET_PDEATHSIG, &s); printf("child's pdeathsig %d\n", s); fflush(stdout); _exit(0); } await("child", c); }
  prctl(PR_SET_PDEATHSIG, 0);
  // The signal comes when the parent ends.
  { int p[2], r[2]; if (pipe(p) || pipe(r)) return 1; fflush(stdout);
    pid_t mid = fork();
    if (mid == 0) {
      int ready[2]; if (pipe(ready)) _exit(1);
      if (fork() == 0) { close(r[0]); signal(SIGUSR2, onsig); prctl(PR_SET_PDEATHSIG, SIGUSR2); if (write(ready[1], "r", 1) < 0) {} for (int i = 0; i < 300 && !got; i++) usleep(10000); int v = got; if (write(r[1], &v, sizeof v) < 0) {} _exit(0); }
      char b; if (read(ready[0], &b, 1) < 0) {} _exit(0);
    }
    close(r[1]); await("middle", mid); int v = 0; if (read(r[0], &v, sizeof v) == sizeof v) printf("orphan got signal %d\n", v == SIGUSR2); else printf("orphan silent\n"); close(r[0]); close(p[0]); close(p[1]); }
  // A subreaper takes in the orphans under it.
  { int sub = -1; SAY("get subreaper", prctl(PR_GET_CHILD_SUBREAPER, &sub)); printf("%d\n", sub);
    SAY("set subreaper", prctl(PR_SET_CHILD_SUBREAPER, 1)); prctl(PR_GET_CHILD_SUBREAPER, &sub); printf("%d\n", sub);
    pid_t me = getpid(); fflush(stdout);
    pid_t mid = fork();
    if (mid == 0) { if (fork() == 0) { for (int i = 0; i < 300 && getppid() != me; i++) usleep(10000); _exit(getppid() == me ? 44 : 45); } _exit(0); }
    await("middle", mid);
    int st = 0; pid_t got2 = wait(&st); printf("adopted %d\n", got2 > 0 && got2 != mid); status("grandchild", st);
    prctl(PR_SET_CHILD_SUBREAPER, 0); }
  SAY("dumpable", prctl(PR_GET_DUMPABLE));
  SAY("set dumpable 0", prctl(PR_SET_DUMPABLE, 0));
  SAY("dumpable now", prctl(PR_GET_DUMPABLE));
  SAY("set dumpable 7", prctl(PR_SET_DUMPABLE, 7));
  prctl(PR_SET_DUMPABLE, 1);
  SAY("no_new_privs set", prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0));
  SAY("no_new_privs get", prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0));
  SAY("unknown option", prctl(12345, 0, 0, 0, 0));
  SAY("timerslack", prctl(PR_GET_TIMERSLACK) > 0);

  // process_vm_*
  char src[64] = "read across one process", dst[64] = {0};
  struct iovec l = {dst, 10}, r = {src, 10};
  SAY("readv self", process_vm_readv(getpid(), &l, 1, &r, 1, 0)); printf("%s\n", dst);
  struct iovec ls[2] = {{dst, 3}, {dst + 20, 30}}, rs[2] = {{src, 8}, {src + 8, 8}};
  memset(dst, 0, sizeof dst);
  SAY("readv scattered", process_vm_readv(getpid(), ls, 2, rs, 2, 0)); printf("%s|%s\n", dst, dst + 20);
  { char a[] = "written", b[16] = {0}; struct iovec x = {a, 7}, y = {b, 16}; SAY("writev self", process_vm_writev(getpid(), &x, 1, &y, 1, 0)); printf("%s\n", b); }
  SAY("readv none", process_vm_readv(getpid(), &l, 0, &r, 0, 0));
  SAY("readv flags", process_vm_readv(getpid(), &l, 1, &r, 1, 1));
  SAY("readv nobody", process_vm_readv(999999, &l, 1, &r, 1, 0));
  SAY("readv too many", process_vm_readv(getpid(), &l, 100000, &r, 1, 0));
  { struct iovec bad = {(void *)0xfffffff0u, 8}; SAY("readv bad remote", process_vm_readv(getpid(), &l, 1, &bad, 1, 0)); SAY("readv bad local", process_vm_readv(getpid(), &bad, 1, &r, 1, 0)); }
  return 0;
}
