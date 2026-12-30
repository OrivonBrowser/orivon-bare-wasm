// Shared by the tests of this folder: an errno by name, and a copy of the running program to run as a file.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// A line at a time, so that nothing is left in a buffer for a fork to print again.
__attribute__((constructor)) static void line_at_a_time(void) { setvbuf(stdout, 0, _IOLBF, 0); }

static inline const char *en(int e) {
  static char other[24];
  switch (e) {
#define E(x) case x: return #x;
    E(EPERM) E(ENOENT) E(ESRCH) E(EINTR) E(EIO) E(ENXIO) E(E2BIG) E(ENOEXEC) E(EBADF) E(ECHILD) E(EAGAIN) E(ENOMEM) E(EACCES)
    E(EFAULT) E(EBUSY) E(EEXIST) E(EXDEV) E(ENODEV) E(ENOTDIR) E(EISDIR) E(EINVAL) E(ENFILE) E(EMFILE) E(ENOTTY) E(ETXTBSY) E(EFBIG)
    E(ENOSPC) E(ESPIPE) E(EROFS) E(EPIPE) E(ERANGE) E(ENAMETOOLONG) E(ENOSYS) E(ENOTEMPTY) E(ELOOP) E(ENOTSUP) E(EOVERFLOW)
    E(EDEADLK) E(ENOTSOCK) E(EPROTONOSUPPORT) E(EAFNOSUPPORT)
#undef E
  case 0: return "0";
  }
  snprintf(other, sizeof other, "errno-%d", e);
  return other;
}
// One line a call: what it answered, and errno when it answered -1.
#define SAY(label, call) do { errno = 0; long r_ = (long)(call); if (r_ == -1) printf("%s: -1 %s\n", label, en(errno)); else printf("%s: %ld\n", label, r_); fflush(stdout); } while (0)

static inline int copyself(const char *to, int mode) {
  int in = open("/proc/self/exe", O_RDONLY), out;
  if (in < 0) return -1;
  unlink(to);
  out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0700);
  if (out < 0) return -1;
  static char b[65536];
  ssize_t n;
  while ((n = read(in, b, sizeof b)) > 0)
    if (write(out, b, n) != n) return -1;
  close(in);
  close(out);
  return chmod(to, mode);
}

static inline void status(const char *label, int st) {
  if (WIFEXITED(st)) printf("%s: exit %d\n", label, WEXITSTATUS(st));
  else if (WIFSIGNALED(st)) printf("%s: signal %d\n", label, WTERMSIG(st));
  else if (WIFSTOPPED(st)) printf("%s: stopped %d\n", label, WSTOPSIG(st));
  else printf("%s: other %#x\n", label, st);
  fflush(stdout);
}
static inline void await(const char *label, pid_t pid) {
  int st = 0;
  if (pid < 0) { printf("%s: no child %s\n", label, en(errno)); return; }
  if (waitpid(pid, &st, 0) != pid) { printf("%s: wait %s\n", label, en(errno)); return; }
  status(label, st);
}
