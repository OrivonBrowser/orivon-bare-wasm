// build: fork
// covers: f:syscall f:pipe
// A call handed an address that is not the program's answers EFAULT, whether it is made by its number or by its name.
// Each is made in a child, so that one that ends the program is told and the rest are still asked.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define BAD ((void *)-4096L)

static int file, ends[2], sock, poller;

static const char *named(int error) {
  switch (error) {
    case 0: return "0";
    case EFAULT: return "EFAULT";
    case EINVAL: return "EINVAL";
    case EBADF: return "EBADF";
    case ENOENT: return "ENOENT";
    case ENOTSOCK: return "ENOTSOCK";
    case EPERM: return "EPERM";
    case ENOSYS: return "ENOSYS";
    case EACCES: return "EACCES";
    case ESRCH: return "ESRCH";
    case ECHILD: return "ECHILD";
    case EAGAIN: return "EAGAIN";
    case ENOTTY: return "ENOTTY";
  }
  static char number[16];
  snprintf(number, sizeof number, "errno %d", error);
  return number;
}

#define ASK(label, call) do {                                                   \
    fflush(stdout);                                                             \
    pid_t child = fork();                                                       \
    if (child == 0) {                                                           \
      alarm(3);                                                                 \
      errno = 0;                                                                \
      long got = (long)(call);                                                  \
      printf("%s: %s\n", label, got == -1 ? named(errno) : "done");             \
      fflush(stdout);                                                           \
      _exit(0);                                                                 \
    }                                                                           \
    int status = 0;                                                             \
    waitpid(child, &status, 0);                                                 \
    if (WIFSIGNALED(status)) printf("%s: signal %d\n", label, WTERMSIG(status)); \
  } while (0)

int main(void) {
  char room[256] = "x";
  struct timespec soon = { 0, 1000 };
  file = open("f", O_CREAT | O_RDWR | O_TRUNC, 0700);
  if (file < 0 || write(file, "hello", 5) != 5 || pipe(ends) || write(ends[1], "ab", 2) != 2) return 1;
  close(open("x", O_CREAT | O_WRONLY, 0700));
  sock = socket(AF_INET, SOCK_DGRAM, 0);
  poller = epoll_create1(0);
  struct iovec two = { BAD, 4 }, good = { room, 4 };

  // by name
  ASK("pipe(NULL)", pipe(0));
  ASK("pipe(bad)", pipe(BAD));
  ASK("pipe2(NULL)", pipe2(0, O_CLOEXEC));
  ASK("socketpair(NULL)", socketpair(AF_UNIX, SOCK_STREAM, 0, 0));

  // paths
  ASK("openat", syscall(SYS_openat, AT_FDCWD, BAD, O_RDONLY, 0));
  ASK("mkdirat", syscall(SYS_mkdirat, AT_FDCWD, BAD, 0700));
  ASK("mknodat", syscall(SYS_mknodat, AT_FDCWD, BAD, S_IFIFO | 0600, 0));
  ASK("unlinkat", syscall(SYS_unlinkat, AT_FDCWD, BAD, 0));
  ASK("faccessat", syscall(SYS_faccessat, AT_FDCWD, BAD, F_OK));
  ASK("faccessat2", syscall(SYS_faccessat2, AT_FDCWD, BAD, F_OK, 0));
  ASK("fchmodat", syscall(SYS_fchmodat, AT_FDCWD, BAD, 0600));
  ASK("fchownat", syscall(SYS_fchownat, AT_FDCWD, BAD, -1, -1, 0));
  ASK("readlinkat path", syscall(SYS_readlinkat, AT_FDCWD, BAD, room, sizeof room));
  ASK("newfstatat path", syscall(SYS_newfstatat, AT_FDCWD, BAD, room, 0));
  ASK("newfstatat buf", syscall(SYS_newfstatat, AT_FDCWD, "f", BAD, 0));
  ASK("utimensat path", syscall(SYS_utimensat, AT_FDCWD, BAD, 0, 0));
  ASK("utimensat times", syscall(SYS_utimensat, AT_FDCWD, "f", BAD, 0));
  ASK("symlinkat target", syscall(SYS_symlinkat, BAD, AT_FDCWD, "l"));
  ASK("symlinkat name", syscall(SYS_symlinkat, "f", AT_FDCWD, BAD));
  ASK("linkat old", syscall(SYS_linkat, AT_FDCWD, BAD, AT_FDCWD, "l", 0));
  ASK("linkat new", syscall(SYS_linkat, AT_FDCWD, "f", AT_FDCWD, BAD, 0));
  ASK("renameat old", syscall(SYS_renameat2, AT_FDCWD, BAD, AT_FDCWD, "g", 0));
  ASK("renameat new", syscall(SYS_renameat2, AT_FDCWD, "f", AT_FDCWD, BAD, 0));
  ASK("statfs path", syscall(SYS_statfs, BAD, room));
  ASK("statfs buf", syscall(SYS_statfs, ".", BAD));
  ASK("fstatfs buf", syscall(SYS_fstatfs, file, BAD));
  ASK("truncate", syscall(SYS_truncate, BAD, 0));
  ASK("chdir", syscall(SYS_chdir, BAD));
  ASK("chroot", syscall(SYS_chroot, BAD));
  ASK("getcwd", syscall(SYS_getcwd, BAD, 4096));
  ASK("statx path", syscall(SYS_statx, AT_FDCWD, BAD, 0, 0x7ff, room));
  ASK("statx buf", syscall(SYS_statx, AT_FDCWD, "f", 0, 0x7ff, BAD));
  ASK("setxattr path", syscall(SYS_setxattr, BAD, "user.a", "v", 1, 0));
  ASK("getxattr name", syscall(SYS_getxattr, "f", BAD, room, 10));
  ASK("listxattr path", syscall(SYS_listxattr, BAD, room, 10));
  ASK("removexattr name", syscall(SYS_removexattr, "f", BAD));
  ASK("openat2 how", syscall(SYS_openat2, AT_FDCWD, "f", BAD, 24));

  // descriptors
  ASK("read", syscall(SYS_read, file, BAD, 4));
  lseek(file, 0, SEEK_SET);
  ASK("read at start", syscall(SYS_read, file, BAD, 4));
  ASK("read pipe", syscall(SYS_read, ends[0], BAD, 2));
  ASK("write", syscall(SYS_write, file, BAD, 4));
  ASK("write pipe", syscall(SYS_write, ends[1], BAD, 4));
  ASK("readv vector", syscall(SYS_readv, file, BAD, 1));
  ASK("readv base", syscall(SYS_readv, file, &two, 1));
  ASK("writev vector", syscall(SYS_writev, file, BAD, 1));
  ASK("writev base", syscall(SYS_writev, file, &two, 1));
  ASK("pread64", syscall(SYS_pread64, file, BAD, 4, 0L, 0L));
  ASK("pwrite64", syscall(SYS_pwrite64, file, BAD, 4, 0L, 0L));
  ASK("preadv vector", syscall(SYS_preadv, file, BAD, 1, 0, 0));
  ASK("pwritev vector", syscall(SYS_pwritev, file, BAD, 1, 0, 0));
  ASK("fstat", syscall(SYS_fstat, file, BAD));
  ASK("getdents64", syscall(SYS_getdents64, open(".", O_RDONLY), BAD, 512));
  ASK("fcntl getlk", syscall(SYS_fcntl, file, F_GETLK, BAD));
  ASK("fcntl setlk", syscall(SYS_fcntl, file, F_SETLK, BAD));
  ASK("ioctl", syscall(SYS_ioctl, ends[0], 0x541bL /* FIONREAD */, BAD));
  ASK("pipe2", syscall(SYS_pipe2, BAD, 0));
  ASK("socketpair", syscall(SYS_socketpair, AF_UNIX, SOCK_STREAM, 0, BAD));
  ASK("ppoll fds", syscall(SYS_ppoll, BAD, 1, &soon, 0, 8));
  ASK("ppoll time", syscall(SYS_ppoll, 0, 0, BAD, 0, 8));
  ASK("pselect6 set", syscall(SYS_pselect6, 4, BAD, 0, 0, &soon, 0));
  ASK("epoll_ctl", syscall(SYS_epoll_ctl, poller, EPOLL_CTL_ADD, ends[0], BAD));
  ASK("epoll_pwait", syscall(SYS_epoll_pwait, poller, BAD, 4, 0, 0, 8));
  ASK("sendfile offset", syscall(SYS_sendfile, ends[1], file, BAD, 1));

  // sockets
  ASK("bind", syscall(SYS_bind, sock, BAD, 16));
  ASK("connect", syscall(SYS_connect, sock, BAD, 16));
  ASK("getsockname", syscall(SYS_getsockname, sock, BAD, BAD));
  ASK("sendto buf", syscall(SYS_sendto, sock, BAD, 4, 0, 0, 0));
  ASK("sendto addr", syscall(SYS_sendto, sock, "a", 1, 0, BAD, 16));
  ASK("recvfrom buf", syscall(SYS_recvfrom, sock, BAD, 4, MSG_DONTWAIT, 0, 0));
  ASK("sendmsg", syscall(SYS_sendmsg, sock, BAD, 0));
  ASK("recvmsg", syscall(SYS_recvmsg, sock, BAD, MSG_DONTWAIT));
  ASK("setsockopt", syscall(SYS_setsockopt, sock, SOL_SOCKET, SO_REUSEADDR, BAD, 4));
  ASK("getsockopt value", syscall(SYS_getsockopt, sock, SOL_SOCKET, SO_REUSEADDR, BAD, room));
  ASK("getsockopt length", syscall(SYS_getsockopt, sock, SOL_SOCKET, SO_REUSEADDR, room, BAD));

  // processes and clocks
  ASK("nanosleep", syscall(SYS_nanosleep, BAD, 0));
  ASK("clock_nanosleep", syscall(SYS_clock_nanosleep, CLOCK_MONOTONIC, 0, BAD, 0));
  ASK("clock_gettime", syscall(SYS_clock_gettime, CLOCK_MONOTONIC, BAD));
  ASK("clock_getres", syscall(SYS_clock_getres, CLOCK_MONOTONIC, BAD));
  ASK("clock_settime", syscall(SYS_clock_settime, CLOCK_REALTIME, BAD));
  ASK("gettimeofday", syscall(SYS_gettimeofday, BAD, 0));
  ASK("getresuid", syscall(SYS_getresuid, BAD, BAD, BAD));
  ASK("getresgid", syscall(SYS_getresgid, BAD, BAD, BAD));
  ASK("uname", syscall(SYS_uname, BAD));
  ASK("getcpu", syscall(SYS_getcpu, BAD, 0, 0));
  ASK("wait4 status", (fork() == 0 ? (_exit(0), 0) : syscall(SYS_wait4, -1, BAD, 0, 0)));
  ASK("waitid info", (fork() == 0 ? (_exit(0), 0) : syscall(SYS_waitid, P_ALL, 0, BAD, WEXITED, 0)));
  ASK("execve path", syscall(SYS_execve, BAD, 0, 0));
  ASK("execve args", syscall(SYS_execve, "./x", BAD, 0));
  ASK("execveat path", syscall(SYS_execveat, AT_FDCWD, BAD, 0, 0, 0));
  ASK("getrandom", syscall(SYS_getrandom, BAD, 16, 0));

  // signals
  ASK("sigaltstack", syscall(SYS_sigaltstack, BAD, 0));
  ASK("rt_sigaction new", syscall(SYS_rt_sigaction, SIGUSR1, BAD, 0, 8));
  ASK("rt_sigaction old", syscall(SYS_rt_sigaction, SIGUSR1, 0, BAD, 8));
  ASK("rt_sigprocmask new", syscall(SYS_rt_sigprocmask, SIG_BLOCK, BAD, 0, 8));
  ASK("rt_sigprocmask old", syscall(SYS_rt_sigprocmask, SIG_BLOCK, 0, BAD, 8));
  ASK("rt_sigsuspend", syscall(SYS_rt_sigsuspend, BAD, 8));
  ASK("rt_sigpending", syscall(SYS_rt_sigpending, BAD, 8));
  ASK("rt_sigtimedwait", syscall(SYS_rt_sigtimedwait, BAD, 0, &soon, 8));

  // what the host answers itself
  ASK("getitimer", syscall(SYS_getitimer, ITIMER_REAL, BAD));
  ASK("setitimer", syscall(SYS_setitimer, ITIMER_REAL, BAD, 0));
  ASK("getrlimit", syscall(SYS_getrlimit, RLIMIT_NOFILE, BAD));
  ASK("setrlimit", syscall(SYS_setrlimit, RLIMIT_NOFILE, BAD));
  ASK("prlimit64", syscall(SYS_prlimit64, 0, RLIMIT_NOFILE, BAD, 0));
  ASK("getrusage", syscall(SYS_getrusage, RUSAGE_SELF, BAD));
  ASK("sysinfo", syscall(SYS_sysinfo, BAD));
  ASK("times", syscall(SYS_times, BAD));
  ASK("adjtimex", syscall(SYS_adjtimex, BAD));
  ASK("sched_getaffinity", syscall(SYS_sched_getaffinity, 0, 128, BAD));
  ASK("sched_setaffinity", syscall(SYS_sched_setaffinity, 0, 128, BAD));
  ASK("sched_getparam", syscall(SYS_sched_getparam, 0, BAD));
  ASK("sched_setparam", syscall(SYS_sched_setparam, 0, BAD));
  ASK("sched_setscheduler", syscall(SYS_sched_setscheduler, 0, 0, BAD));
  ASK("sched_rr_get_interval", syscall(SYS_sched_rr_get_interval, 0, BAD));
  ASK("prctl get_name", syscall(SYS_prctl, 16 /* PR_GET_NAME */, BAD, 0, 0, 0));
  ASK("prctl set_name", syscall(SYS_prctl, 15 /* PR_SET_NAME */, BAD, 0, 0, 0));
  ASK("memfd_create", syscall(SYS_memfd_create, BAD, 0));
  ASK("mount type", syscall(SYS_mount, "a", "b", BAD, 0, 0));
  ASK("umount2", syscall(SYS_umount2, BAD, 0));
  ASK("quotactl bad type", syscall(SYS_quotactl, (0x800007 << 8) | 7, "/dev/sda", 0, 0));
  ASK("futex wait", syscall(SYS_futex, BAD, 0 /* FUTEX_WAIT */, 0, &soon, 0, 0));
  ASK("futex time", syscall(SYS_futex, room, 0, *(int *)room, BAD, 0, 0));
  ASK("mincore vector", syscall(SYS_mincore, (void *)((long)room & ~65535L), 4096, BAD));
  unlink("f");
  unlink("l");
  unlink("x");
  return 0;
}
