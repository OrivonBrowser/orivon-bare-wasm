// syscall(2) number by number with arguments that change nothing: each must fail as it does on Linux for an ordinary
// user, or succeed as there. A call this library does not have at all prints only that it failed.
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sched.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SHOW(name, ...) do { errno = 0; long r = syscall(SYS_##name, ##__VA_ARGS__); printf(#name ": %s\n", r < 0 ? errname(errno) : "ok"); } while (0)
#define ABSENT(name, ...) printf(#name ": %s\n", syscall(SYS_##name, ##__VA_ARGS__) < 0 ? "fails" : "ok")

static unsigned long long no_signals;
static long no_time[8];

static void files(void) {
  char buffer[64];
  struct stat status;
  SHOW(read, -1, buffer, 1L);
  SHOW(write, -1, buffer, 1L);
  SHOW(readv, -1, 0, 0);
  SHOW(writev, -1, 0, 0);
  SHOW(pread64, -1, buffer, 1L, (off_t)0);
  SHOW(pwrite64, -1, buffer, 1L, (off_t)0);
  SHOW(preadv, -1, 0, 0, 0L, 0L);
  SHOW(pwritev, -1, 0, 0, 0L, 0L);
  SHOW(sendfile, -1, -1, 0, 1L);
  SHOW(lseek, -1, (off_t)0, 0);
  SHOW(close, -1);
  SHOW(dup, -1);
  SHOW(dup3, -1, 100, 0);
  SHOW(fcntl, -1, F_GETFD);
  SHOW(ioctl, -1, 0x541B, buffer);
  SHOW(flock, -1, 1);
  SHOW(fstat, -1, &status);
  SHOW(fsync, -1);
  SHOW(fdatasync, -1);
  SHOW(syncfs, -1);
  SHOW(ftruncate, -1, (off_t)0);
  SHOW(fallocate, -1, 0, (off_t)0, (off_t)1);
  SHOW(fchdir, -1);
  SHOW(fchmod, -1, 0600);
  SHOW(fchown, -1, -1, -1);
  SHOW(fstatfs, -1, buffer);
  SHOW(getdents64, -1, buffer, sizeof buffer);
  SHOW(fgetxattr, -1, "user.a", buffer, 1L);
  SHOW(flistxattr, -1, buffer, 1L);
  SHOW(fremovexattr, -1, "user.a");
  SHOW(fsetxattr, -1, "user.a", buffer, 1L, 0);
  SHOW(readahead, -1, (off_t)0, 1L);
  SHOW(sync_file_range, -1, (off_t)0, (off_t)1, 0);
  SHOW(fadvise64, -1, (off_t)0, (off_t)1, 0);
  SHOW(vmsplice, -1, 0, 0, 0);
  SHOW(splice, -1, 0, -1, 0, 1L, 0);
  SHOW(tee, -1, -1, 1L, 0);
  SHOW(copy_file_range, -1, 0, -1, 0, 1L, 0);
  SHOW(epoll_create1, -1);
  SHOW(epoll_ctl, -1, 1, 0, 0);
  SHOW(epoll_pwait, -1, 0, 1, 0, 0, 8L);
  SHOW(epoll_pwait2, -1, 0, 1, 0, 0, 8L);
  SHOW(eventfd2, 0, -1);
  SHOW(signalfd4, -1, &no_signals, 8L, -1);
  SHOW(timerfd_create, -1, 0);
  SHOW(timerfd_gettime, -1, 0);
  SHOW(timerfd_settime, -1, 0, &no_time, 0);
  SHOW(inotify_init1, -1);
  SHOW(inotify_add_watch, -1, ".", 1);
  SHOW(inotify_rm_watch, -1, 1);
  SHOW(pipe2, 0, -1);
}

static void paths(void) {
  char buffer[64];
  struct stat status;
  SHOW(openat, AT_FDCWD, "absent", O_RDONLY);
  SHOW(mkdirat, AT_FDCWD, ".", 0700);
  SHOW(mknodat, AT_FDCWD, ".", S_IFIFO | 0600, 0);
  SHOW(unlinkat, AT_FDCWD, "absent", 0);
  SHOW(faccessat, AT_FDCWD, "absent", F_OK);
  SHOW(faccessat2, AT_FDCWD, ".", F_OK, -1);
  SHOW(fchmodat, AT_FDCWD, "absent", 0600);
  SHOW(fchownat, AT_FDCWD, "absent", -1, -1, 0);
  SHOW(readlinkat, AT_FDCWD, "absent", buffer, sizeof buffer);
  SHOW(newfstatat, AT_FDCWD, "absent", &status, 0);
  SHOW(statx, AT_FDCWD, "absent", 0, 0x7ff, buffer);
  SHOW(utimensat, AT_FDCWD, "absent", 0, 0);
  SHOW(symlinkat, "x", AT_FDCWD, ".");
  SHOW(linkat, AT_FDCWD, "absent", AT_FDCWD, "other", 0);
  SHOW(renameat, AT_FDCWD, "absent", AT_FDCWD, "other");
  SHOW(renameat2, AT_FDCWD, "absent", AT_FDCWD, "other", 0);
  SHOW(statfs, "absent", buffer);
  SHOW(truncate, "absent", (off_t)0);
  SHOW(chdir, "absent");
  SHOW(getcwd, buffer, 1L);
  SHOW(getcwd, 0, 0L);
  SHOW(getxattr, "absent", "user.a", buffer, 1L);
  SHOW(lgetxattr, "absent", "user.a", buffer, 1L);
  SHOW(listxattr, "absent", buffer, 1L);
  SHOW(llistxattr, "absent", buffer, 1L);
  SHOW(setxattr, "absent", "user.a", buffer, 1L, 0);
  SHOW(lsetxattr, "absent", "user.a", buffer, 1L, 0);
  SHOW(removexattr, "absent", "user.a");
  SHOW(lremovexattr, "absent", "user.a");
  SHOW(acct, "absent");
  SHOW(chroot, ".");
  SHOW(umount2, "absent", 0);
  SHOW(mount, "none", "absent", "tmpfs", 0L, 0);
  SHOW(pivot_root, ".", ".");
  SHOW(swapon, "absent", 0);
  SHOW(swapoff, "absent");
  unsigned long long how[3] = { O_RDONLY, 0, 0 };
  SHOW(openat2, AT_FDCWD, "absent", how, sizeof how);
  SHOW(openat2, AT_FDCWD, ".", how, 8L);
  SHOW(execve, "absent", 0, 0);
  SHOW(execveat, AT_FDCWD, "absent", 0, 0, 0);
}

static void processes(void) {
  int status, ids[3];
  SHOW(getpid);
  SHOW(getppid);
  SHOW(gettid);
  SHOW(getuid);
  SHOW(geteuid);
  SHOW(getgid);
  SHOW(getegid);
  SHOW(getresuid, &ids[0], &ids[1], &ids[2]);
  SHOW(getresgid, &ids[0], &ids[1], &ids[2]);
  SHOW(getgroups, -1, 0);
  SHOW(setuid, getuid());
  SHOW(setreuid, -1, -1);
  SHOW(setregid, -1, -1);
  SHOW(setresuid, -1, -1, -1);
  SHOW(setresgid, -1, -1, -1);
  SHOW(setgroups, 0L, 0);
  SHOW(getpgid, 999999999);
  SHOW(getsid, 999999999);
  SHOW(setpgid, 999999999, 0);
  SHOW(kill, 999999999, 0);
  SHOW(tkill, 999999999, 0);
  SHOW(tgkill, 999999999, 999999999, 0);
  SHOW(wait4, -1, &status, WNOHANG, 0);
  SHOW(waitid, P_ALL, 0, 0, WEXITED | WNOHANG, 0);
  SHOW(clone, CLONE_NEWNET | SIGCHLD, 0, 0, 0, 0);
  SHOW(pidfd_open, 999999999, 0);
  SHOW(pidfd_send_signal, -1, 0, 0, 0);
  SHOW(pidfd_getfd, -1, 0, 0);
  SHOW(prctl, -1, 0L, 0L, 0L, 0L);
  SHOW(prlimit64, 999999999, 0, 0, 0);
  SHOW(getrlimit, -1, 0);
  SHOW(setrlimit, -1, &no_time);
  SHOW(getrusage, 999, 0);
  SHOW(umask, 022);
  SHOW(getpriority, 99, 0);
  SHOW(setpriority, 99, 0, 0);
  SHOW(ioprio_get, 99, 0);
  SHOW(ioprio_set, 99, 0, 0);
  SHOW(sched_yield);
  SHOW(sched_getparam, 999999999, ids);
  SHOW(sched_setparam, 999999999, ids);
  SHOW(sched_getscheduler, 999999999);
  SHOW(sched_setscheduler, 999999999, 0, ids);
  SHOW(sched_getaffinity, 999999999, sizeof no_signals, &no_signals);
  SHOW(sched_setaffinity, 999999999, sizeof no_signals, &no_signals);
  SHOW(sched_get_priority_max, 99);
  SHOW(sched_get_priority_min, 99);
  SHOW(sched_rr_get_interval, 999999999, 0);
  SHOW(getcpu, 0, 0, 0);
  SHOW(uname, 0);
  SHOW(sethostname, "a", 1L);
  SHOW(setdomainname, "a", 1L);
  SHOW(sysinfo, 0);
  SHOW(times, 0);
  SHOW(capget, 0, 0);
  SHOW(capset, 0, 0);
  SHOW(unshare, -1);
  SHOW(setns, -1, 0);
  SHOW(kcmp, 999999999, 999999999, 0, 0, 0);
  SHOW(ptrace, 2, 999999999, 0, 0);
  SHOW(process_vm_readv, 999999999, 0, 0L, 0, 0L, 0L);
  SHOW(set_robust_list, 0, 1L);
  SHOW(getrandom, 0, 0L, -1);
}

static void signals_and_time(void) {
  unsigned long long set = 0;
  struct timespec time = { 0, 0 };
  SHOW(rt_sigaction, 999, 0, 0, 8L);
  SHOW(rt_sigaction, SIGUSR1, 0, 0, 4L);
  SHOW(rt_sigprocmask, 0, 0, &set, 8L);
  SHOW(rt_sigprocmask, 99, &set, 0, 8L);
  SHOW(rt_sigpending, &set, 8L);
  SHOW(rt_sigtimedwait, &set, 0, &time, 8L);
  siginfo_t info = { 0 };
  SHOW(rt_sigqueueinfo, 999999999, 0, &info);
  SHOW(sigaltstack, 0, 0);
  SHOW(nanosleep, &time, 0);
  SHOW(clock_gettime, 999, &time);
  SHOW(clock_getres, CLOCK_MONOTONIC, 0);
  SHOW(clock_settime, -1, &time);
  SHOW(clock_nanosleep, 999, 0, &time, 0);
  SHOW(gettimeofday, 0, 0);
  SHOW(settimeofday, 0, 0);
  SHOW(getitimer, 99, 0);
  SHOW(setitimer, 99, 0, 0);
  SHOW(timer_create, 999, 0, &set);
  SHOW(timer_delete, -1);
  SHOW(timer_getoverrun, -1);
  SHOW(timer_gettime, -1, &set);
  SHOW(timer_settime, -1, 0, 0, 0);
}

static void memory_and_sockets(void) {
  unsigned char byte;
  int length = sizeof byte;
  SHOW(mmap, 0, 0L, 0, MAP_ANONYMOUS | MAP_PRIVATE, -1, (off_t)0);
  SHOW(munmap, 1L, 1L);
  SHOW(mprotect, 1L, 1L, 0);
  SHOW(madvise, 1L, 1L, 0);
  SHOW(msync, 1L, 1L, 0);
  SHOW(mincore, 1L, 1L, &byte);
  SHOW(mlock, 0, 0L);
  SHOW(munlock, 0, 0L);
  SHOW(mremap, 1L, 1L, 1L, 0, 0);
  SHOW(shmat, -1, 0, 0);
  SHOW(shmdt, 1L);
  SHOW(shmget, 0x5eed, 0L, 0);
  SHOW(shmctl, -1, 0, 0);
  SHOW(msgget, 0x5eed, 0);
  SHOW(msgsnd, -1, &byte, 0L, 0);
  SHOW(msgrcv, -1, &byte, 0L, 0L, 0);
  SHOW(msgctl, -1, 0, 0);
  SHOW(semget, 0x5eed, 1, 0);
  SHOW(semop, -1, no_time, 1L);
  SHOW(semtimedop, -1, no_time, 1L, 0);
  SHOW(semctl, -1, 0, 0, 0);
  SHOW(mq_open, "absent", 0, 0, 0);
  SHOW(mq_unlink, "absent");
  SHOW(mq_timedsend, -1, "a", 1L, 0, 0);
  SHOW(mq_timedreceive, -1, &byte, 1L, 0, 0);
  SHOW(mq_getsetattr, -1, 0, 0);
  SHOW(mq_notify, -1, 0);
  SHOW(socket, 9999, SOCK_STREAM, 0);
  SHOW(socketpair, 9999, SOCK_STREAM, 0, 0);
  SHOW(bind, -1, 0, 0);
  SHOW(connect, -1, 0, 0);
  SHOW(listen, -1, 1);
  SHOW(accept, -1, 0, 0);
  SHOW(accept4, -1, 0, 0, 0);
  SHOW(getsockname, -1, 0, 0);
  SHOW(getpeername, -1, 0, 0);
  SHOW(sendto, -1, &byte, 1L, 0, 0, 0);
  SHOW(recvfrom, -1, &byte, 1L, 0, 0, 0);
  SHOW(setsockopt, -1, 1, 1, &byte, 1);
  SHOW(getsockopt, -1, 1, 1, &byte, &length);
  struct msghdr message = { 0 };
  struct mmsghdr messages = { 0 };
  SHOW(shutdown, -1, SHUT_RD);
  SHOW(sendmsg, -1, &message, 0);
  SHOW(recvmsg, -1, &message, 0);
  SHOW(sendmmsg, -1, &messages, 1, 0);
  SHOW(recvmmsg, -1, &messages, 1, 0, 0);
}

// What needs a right, is switched off on a usual Linux, or is not here: each fails, with its own errno there.
static void refused(void) {
  SHOW(vhangup);
  SHOW(init_module, 0, 0L, "");
  SHOW(delete_module, "absent", 0);
  SHOW(reboot, 0, 0, 0, 0);
  ABSENT(fanotify_mark, -1, 1, (off_t)8, AT_FDCWD, ".");
  SHOW(open_by_handle_at, -1, 0, 0);
  SHOW(kexec_load, 0L, 0L, 0, 0L);
  SHOW(finit_module, -1, "", 0);
  SHOW(perf_event_open, 0, 0, -1, -1, 0L);
  unsigned attributes[18] = { 1, 4, 4, 1 };
  SHOW(bpf, 0, attributes, sizeof attributes);
  SHOW(seccomp, 99, 0, 0);
  ABSENT(clone3, 0, 0L);
  ABSENT(io_uring_setup, 0, 0);
  ABSENT(rseq, 1L, 0, 0, 0);
  ABSENT(userfaultfd, -1);
  ABSENT(io_setup, 0, 0);
  ABSENT(open_tree, -1, "", 0);
  SHOW(membarrier, -1, 0);
  SHOW(memfd_create, "a", -1);
  SHOW(close_range, 5, 4, 0);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  files();
  paths();
  processes();
  signals_and_time();
  memory_and_sockets();
  refused();
  return 0;
}
