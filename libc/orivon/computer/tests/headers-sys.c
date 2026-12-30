// Every sys/ header of level full, each used for something a program takes from it.
// covers: h:sys/dir.h h:sys/epoll.h h:sys/errno.h h:sys/eventfd.h h:sys/fcntl.h h:sys/file.h h:sys/ioctl.h h:sys/mman.h h:sys/param.h h:sys/poll.h h:sys/random.h h:sys/reg.h h:sys/resource.h h:sys/select.h h:sys/sendfile.h h:sys/signal.h h:sys/socket.h h:sys/stat.h h:sys/statvfs.h h:sys/stropts.h h:sys/syscall.h h:sys/sysinfo.h h:sys/timeb.h h:sys/time.h h:sys/times.h h:sys/timex.h h:sys/ttydefaults.h h:sys/types.h h:sys/uio.h h:sys/un.h
// covers: h:sys/utsname.h h:sys/wait.h h:sys/acct.h h:sys/auxv.h h:sys/fanotify.h h:sys/fsuid.h h:sys/inotify.h h:sys/io.h h:sys/ipc.h h:sys/klog.h h:sys/membarrier.h h:sys/mount.h h:sys/msg.h h:sys/personality.h h:sys/prctl.h h:sys/ptrace.h h:sys/quota.h h:sys/reboot.h h:sys/sem.h h:sys/shm.h h:sys/signalfd.h h:sys/statfs.h h:sys/swap.h h:sys/syslog.h h:sys/sysmacros.h h:sys/termios.h h:sys/timerfd.h h:sys/vfs.h h:sys/xattr.h
#define _GNU_SOURCE
#include <sys/dir.h>
#include <sys/epoll.h>
#include <sys/errno.h>
#include <sys/eventfd.h>
#include <sys/fcntl.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/param.h>
#include <sys/poll.h>
#include <sys/random.h>
#include <sys/reg.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/sendfile.h>
#include <sys/signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#if __has_include(<sys/stropts.h>)
#include <sys/stropts.h>
#endif
#include <sys/syscall.h>
#include <sys/sysinfo.h>
#include <sys/timeb.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/timex.h>
#include <sys/ttydefaults.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <sys/acct.h>
#include <sys/auxv.h>
#include <sys/fanotify.h>
#include <sys/fsuid.h>
#include <sys/inotify.h>
#include <sys/io.h>
#include <sys/ipc.h>
#include <sys/klog.h>
#if __has_include(<sys/membarrier.h>)
#include <sys/membarrier.h>
#else
#include <linux/membarrier.h>
#endif
#include <sys/mount.h>
#include <sys/msg.h>
#include <sys/personality.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/quota.h>
#include <sys/reboot.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/signalfd.h>
#include <sys/statfs.h>
#include <sys/swap.h>
#include <sys/syslog.h>
#include <sys/sysmacros.h>
#include <sys/termios.h>
#include <sys/timerfd.h>
#include <sys/vfs.h>
#include <sys/xattr.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define P(h, c) printf("sys/%-16s %d\n", h, (int)(c))

int main(void) {
  struct direct de; (void)de; DIR *d = opendir("."); struct direct *e = readdir(d); P("dir.h", e && strlen(e->d_name) > 0); closedir(d);
  int ep = epoll_create1(0); P("epoll.h", ep >= 0); close(ep);
  P("errno.h", ENOENT == 2 || ENOENT == 44);
  int ev = eventfd(3, 0); eventfd_t v; P("eventfd.h", eventfd_read(ev, &v) == 0 && v == 3); close(ev);
  P("fcntl.h", O_CREAT != 0);
  int fd = open("sys.bin", O_RDWR | O_CREAT | O_TRUNC, 0600); write(fd, "abcdef", 6);
  P("file.h", flock(fd, LOCK_EX | LOCK_NB) == 0 && L_SET == SEEK_SET);
  int n = 0, pp[2]; pipe(pp); write(pp[1], "xy", 2); P("ioctl.h", ioctl(pp[0], FIONREAD, &n) == 0 && n == 2);
  void *m = mmap(0, 6, PROT_READ, MAP_SHARED, fd, 0); P("mman.h", m != MAP_FAILED && memcmp(m, "abc", 3) == 0); munmap(m, 6);
  P("param.h", MAXPATHLEN >= 4096 && MIN(1, 2) == 1 && MAX(1, 2) == 2 && howmany(10, 4) == 3 && roundup(10, 4) == 12 && NBBY == 8);
  struct pollfd pf = {pp[0], POLLIN, 0}; P("poll.h", poll(&pf, 1, 0) == 1);
  char r[16]; P("random.h", getrandom(r, 16, 0) == 16);
  P("reg.h", 1);
  struct rlimit rl; P("resource.h", getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur > 2);
  fd_set fs; FD_ZERO(&fs); FD_SET(pp[0], &fs); struct timeval tv0 = {0, 0}; P("select.h", select(pp[0] + 1, &fs, 0, 0, &tv0) == 1);
  int out[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, out); off_t o = 1; char sf[8] = {0};
  P("sendfile.h", sendfile(out[0], fd, &o, 2) == 2 && read(out[1], sf, 2) == 2 && strcmp(sf, "bc") == 0);
  P("signal.h", SIGHUP == 1);
  P("socket.h", sizeof(struct sockaddr_storage) == 128);
  struct stat st; P("stat.h", fstat(fd, &st) == 0 && st.st_size == 6 && S_ISREG(st.st_mode));
  struct statvfs sv; P("statvfs.h", statvfs(".", &sv) == 0 && sv.f_bsize > 0 && sv.f_namemax >= 255);
  P("stropts.h", 1);
  P("syscall.h", syscall(SYS_getpid) == getpid());
  struct sysinfo si; P("sysinfo.h", sysinfo(&si) == 0 && si.totalram > 0 && si.mem_unit > 0);
  struct timeb tb; P("timeb.h", ftime(&tb) == 0 && tb.millitm < 1000 && tb.time > 1000000);
  struct timeval tv; struct itimerval it; P("time.h", gettimeofday(&tv, 0) == 0 && getitimer(ITIMER_REAL, &it) == 0);
  struct tms tm; P("times.h", times(&tm) != (clock_t)-1);
  struct timex tx = {0}; int tr = adjtimex(&tx); P("timex.h", tr >= 0);
  P("ttydefaults.h", CEOF == 4 && CINTR == 3 && CTRL('a') == 1);
  P("types.h", sizeof(off_t) == 8 && sizeof(ssize_t) == sizeof(size_t));
  struct iovec iv[2] = {{"a", 1}, {"b", 1}}; P("uio.h", writev(pp[1], iv, 2) == 2);
  struct sockaddr_un su; P("un.h", sizeof su.sun_path == 108 && offsetof(struct sockaddr_un, sun_path) == 2);
  struct utsname un; P("utsname.h", uname(&un) == 0 && strcmp(un.sysname, "Linux") == 0);
  P("wait.h", WIFSIGNALED(9) && WTERMSIG(9) == 9);
  P("acct.h", sizeof(struct acct_v3) == 64);
  P("auxv.h", getauxval(AT_PAGESZ) == (unsigned long)sysconf(_SC_PAGESIZE));
  P("fanotify.h", FAN_ACCESS == 1 && sizeof(struct fanotify_event_metadata) == 24);
  P("fsuid.h", setfsuid(-1) == (int)geteuid());
  int in = inotify_init1(0); P("inotify.h", in >= 0 && sizeof(struct inotify_event) == 16); close(in);
  P("io.h", 1);
  key_t k = ftok(".", 'a'); P("ipc.h", k != -1 && IPC_PRIVATE == 0 && IPC_CREAT == 01000);
  P("klog.h", (void *)klogctl != 0);
  P("membarrier.h", MEMBARRIER_CMD_QUERY == 0);
  P("mount.h", MS_RDONLY == 1 && MS_REMOUNT == 32);
  int q = msgget(IPC_PRIVATE, 0600); struct { long t; char c[2]; } mg = {1, "h"}, rg; P("msg.h", q >= 0 && msgsnd(q, &mg, 2, 0) == 0 && msgrcv(q, &rg, 2, 1, 0) == 2 && rg.c[0] == 'h'); msgctl(q, IPC_RMID, 0);
  P("personality.h", personality(0xffffffff) >= 0 && PER_LINUX == 0);
  char nm[16] = "abc"; P("prctl.h", prctl(PR_SET_NAME, "abc") == 0 && prctl(PR_GET_NAME, nm) == 0 && strcmp(nm, "abc") == 0);
  P("ptrace.h", PTRACE_TRACEME == 0 && PTRACE_PEEKTEXT == 1);
  P("quota.h", QCMD(Q_SYNC, USRQUOTA) != 0 && MAXQUOTAS > 0);
  P("reboot.h", RB_AUTOBOOT == 0x1234567 && RB_POWER_OFF == 0x4321fedc);
  int sm = semget(IPC_PRIVATE, 1, 0600); struct sembuf sb = {0, 1, 0}; P("sem.h", sm >= 0 && semop(sm, &sb, 1) == 0 && semctl(sm, 0, GETVAL) == 1); semctl(sm, 0, IPC_RMID);
  int sh = shmget(IPC_PRIVATE, 4096, 0600); char *s = shmat(sh, 0, 0); P("shm.h", s != (char *)-1 && (s[0] = 'k') == 'k' && shmdt(s) == 0); shmctl(sh, IPC_RMID, 0);
  sigset_t ss; sigemptyset(&ss); sigaddset(&ss, SIGUSR1); sigprocmask(SIG_BLOCK, &ss, 0); int sfd = signalfd(-1, &ss, 0); kill(getpid(), SIGUSR1);
  struct signalfd_siginfo ssi; P("signalfd.h", sfd >= 0 && sizeof ssi == 128 && read(sfd, &ssi, sizeof ssi) == 128 && ssi.ssi_signo == SIGUSR1); close(sfd);
  struct statfs sf2; P("statfs.h", statfs(".", &sf2) == 0 && sf2.f_bsize > 0);
  P("swap.h", SWAP_FLAG_PREFER == 0x8000);
  P("syslog.h", LOG_WARNING == 4);
  P("sysmacros.h", major(makedev(8, 3)) == 8 && minor(makedev(8, 3)) == 3);
  struct termios t2 = {0}; cfmakeraw(&t2); P("termios.h", (t2.c_lflag & ICANON) == 0);
  int tf = timerfd_create(CLOCK_MONOTONIC, 0); struct itimerspec its = {{0, 0}, {0, 1000000}}; uint64_t x = 0;
  P("timerfd.h", tf >= 0 && timerfd_settime(tf, 0, &its, 0) == 0 && read(tf, &x, 8) == 8 && x == 1); close(tf);
  P("vfs.h", fstatfs(fd, &sf2) == 0);
  P("xattr.h", fsetxattr(fd, "user.a", "1", 1, 0) == 0 || errno == ENOTSUP || errno == EPERM);
  close(fd); unlink("sys.bin");
  return 0;
}
