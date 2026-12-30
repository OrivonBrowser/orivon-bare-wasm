// Where this is not Linux, by design: each answer is the one the support table promises, and nothing crashes.
// build: fork
// linux: no, these answers are those of a program that has no kernel of its own
// covers: f:ptrace f:arch_prctl f:clone l:11 l:13 l:14
#include "common.h"
#include <sched.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <pthread.h>
#include <linux/seccomp.h>
#include <linux/filter.h>

extern int arch_prctl(int, unsigned long);
static char stack[65536] __attribute__((aligned(16)));
static int ran(void *a) { printf("clone child runs with %d\n", *(int *)a); fflush(stdout); return 9; }

int main(void) {
  int p[2];
  if (pipe(p)) return 1;
  pid_t c = fork();
  if (c == 0) { close(p[1]); char b; if (read(p[0], &b, 1) < 0) {} _exit(0); }
  SAY("ptrace traceme", ptrace(PTRACE_TRACEME, 0, 0, 0));
  SAY("ptrace attach child", ptrace(PTRACE_ATTACH, c, 0, 0));
  SAY("ptrace seize child", ptrace(PTRACE_SEIZE, c, 0, 0));
  SAY("ptrace peek", ptrace(PTRACE_PEEKDATA, c, stack, 0));
  SAY("ptrace syscall number", syscall(SYS_ptrace, PTRACE_ATTACH, c, 0, 0));
  close(p[0]); close(p[1]); await("child", c);

  unsigned long v = 0;
  SAY("arch_prctl get fs", arch_prctl(0x1003, (unsigned long)&v));
  SAY("arch_prctl set gs", arch_prctl(0x1001, 0));

  int seven = 7;
  c = clone(ran, stack + sizeof stack, SIGCHLD, &seven);
  await("clone as fork", c);
  c = clone(ran, stack + sizeof stack, CLONE_VFORK | CLONE_VM | SIGCHLD, &seven);
  await("clone as vfork", c);
  SAY("clone new pid namespace", clone(ran, stack + sizeof stack, CLONE_NEWPID | SIGCHLD, &seven));
  SAY("clone new user namespace", clone(ran, stack + sizeof stack, CLONE_NEWUSER | SIGCHLD, &seven));
  SAY("clone new net namespace", clone(ran, stack + sizeof stack, CLONE_NEWNET | SIGCHLD, &seven));
  SAY("clone as a thread", clone(ran, stack + sizeof stack, CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD, &seven));
  SAY("clone without a function", clone(0, stack + sizeof stack, SIGCHLD, 0));
  SAY("unshare user", unshare(CLONE_NEWUSER));
  SAY("unshare pid", unshare(CLONE_NEWPID));
  SAY("setns", setns(0, CLONE_NEWNET));

  SAY("seccomp strict by prctl", prctl(PR_SET_SECCOMP, SECCOMP_MODE_STRICT));
  struct sock_filter f[] = {BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW)};
  struct sock_fprog prog = {1, f};
  SAY("seccomp filter by prctl", prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog));
  SAY("seccomp call", syscall(SYS_seccomp, 1, 0, &prog));
  SAY("seccomp get", prctl(PR_GET_SECCOMP));

  char params[256] = {0};
  SAY("io_uring_setup", syscall(SYS_io_uring_setup, 4, params));
  SAY("io_uring_enter", syscall(SYS_io_uring_enter, 3, 1, 1, 0, 0, 0));
  SAY("io_uring_register", syscall(SYS_io_uring_register, 3, 0, 0, 0));
  SAY("still here", getpid() > 0);
  return 0;
}
