// syscall(): numbers answer as the C library's function does, 64-bit arguments are one argument, an unknown number is ENOSYS.
// build: fork
// covers: f:syscall l:10
#include "common.h"
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <sys/utsname.h>

int main(void) {
  SAY("getpid", syscall(SYS_getpid) == getpid());
  SAY("getppid", syscall(SYS_getppid) == getppid());
  SAY("gettid", syscall(SYS_gettid) == getpid());
  SAY("getuid", syscall(SYS_getuid) == getuid());
  SAY("write", syscall(SYS_write, 1, "direct\n", 7));
  SAY("write bad fd", syscall(SYS_write, 99, "x", 1));
  int fd = syscall(SYS_openat, AT_FDCWD, "f", O_RDWR | O_CREAT | O_TRUNC, 0600);
  printf("openat ok %d\n", fd >= 0);
  SAY("ftruncate past 4G", syscall(SYS_ftruncate, fd, 5000000000LL));
  struct stat st; fstat(fd, &st); printf("size %lld\n", (long long)st.st_size);
  SAY("pwrite past 4G", syscall(SYS_pwrite64, fd, "end", 3, 4999999997LL));
  { char b[4] = {0}; SAY("pread past 4G", syscall(SYS_pread64, fd, b, 3, 4999999997LL)); printf("%s\n", b); }
  SAY("lseek", syscall(SYS_lseek, fd, 1000LL, SEEK_SET));
  SAY("fsync", syscall(SYS_fsync, fd));
  SAY("close", syscall(SYS_close, fd));
  SAY("close again", syscall(SYS_close, fd));
  SAY("mkdirat", syscall(SYS_mkdirat, AT_FDCWD, "dd", 0700));
  SAY("mkdirat again", syscall(SYS_mkdirat, AT_FDCWD, "dd", 0700));
  SAY("unlinkat dir", syscall(SYS_unlinkat, AT_FDCWD, "dd", AT_REMOVEDIR));
  { char b[600]; long n = syscall(SYS_getcwd, b, sizeof b); printf("getcwd length matches %d\n", n == (long)strlen(b) + 1); }
  SAY("getcwd small", syscall(SYS_getcwd, (char[2]){0}, 1));
  { struct timespec t = {-1, -1}; SAY("clock_gettime", syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &t)); printf("sane %d\n", t.tv_sec >= 0); }
  { struct utsname u; SAY("uname", syscall(SYS_uname, &u)); printf("%s\n", u.sysname); }
  SAY("kill 0", syscall(SYS_kill, getpid(), 0));
  SAY("unknown number", syscall(100000));
  SAY("negative number", syscall(-1));
  SAY("sched_yield", syscall(SYS_sched_yield));
  { pid_t p = syscall(SYS_getpid); printf("%d\n", p > 0); }
  return 0;
}
