// What the host answers to the system calls these add-ons make. Build with wasixcc -D_GNU_SOURCE -pthread; run with a --dir that holds the
// program, and --argv0 /<its name>, so that it can start itself. It prints what it sees and judges nothing.
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <sys/utsname.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
extern char **environ;
#define R(name, expr) do { errno = 0; long r = (long)(expr); printf("%-28s %ld errno=%d %s\n", name, r, errno, errno ? strerror(errno) : ""); fflush(stdout); } while (0)
static volatile int got; static void h(int s) { got = s; }
int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "child")) { printf("child ran pid=%d\n", getpid()); return 7; }
  R("getuid", getuid()); R("getgid", getgid()); R("geteuid", geteuid());
  R("setuid(0)", setuid(0)); R("setuid(1000)", setuid(1000)); R("seteuid(0)", seteuid(0)); R("setgid(0)", setgid(0)); R("setegid(0)", setegid(0));
  errno = 0; struct passwd *p = getpwnam("root"); printf("getpwnam(root) %s errno=%d\n", p ? p->pw_dir : "NULL", errno);
  errno = 0; struct group *g = getgrnam("root"); printf("getgrnam(root) %s errno=%d\n", g ? g->gr_name : "NULL", errno);
  R("getpid", getpid()); R("getppid", getppid());
  R("isatty(0)", isatty(0)); R("isatty(1)", isatty(1));
  struct winsize w; R("TIOCGWINSZ", ioctl(1, TIOCGWINSZ, &w));
  struct termios t; R("tcgetattr", tcgetattr(0, &t));
  signal(SIGUSR1, h); R("raise(USR1)", raise(SIGUSR1)); printf("got %d\n", got);
  signal(SIGUSR2, h); got = 0; R("kill(self,USR2)", kill(getpid(), SIGUSR2)); usleep(50000); printf("got %d\n", got);
  R("kill(9999,0)", kill(9999, 0)); R("kill(1,0)", kill(1, 0));
  struct utsname u; R("uname", uname(&u)); printf("%s %s %s\n", u.sysname, u.release, u.machine);
  char b[256]; R("gethostname", gethostname(b, sizeof b)); printf("%s\n", b);
  R("symlink", symlink("x", "l")); R("mkdir", mkdir("d", 0700)); R("chmod", chmod("d", 0500)); R("chown", chown("d", 0, 0));
  struct statvfs v; R("statvfs", statvfs(".", &v));
  R("sysconf(NPROC)", sysconf(_SC_NPROCESSORS_ONLN)); R("sysconf(PHYS)", sysconf(_SC_PHYS_PAGES));

  pid_t c; char *a[] = {argv[0], "child", 0}; int e = posix_spawn(&c, argv[0], 0, 0, a, environ); printf("posix_spawn %d %s pid=%d\n", e, e ? strerror(e) : "", e ? 0 : c);
  if (!e) { int st; R("waitpid", waitpid(c, &st, 0)); printf("exit %d\n", WEXITSTATUS(st)); }
  char *a2[] = {"/bin/ls", 0}; e = posix_spawn(&c, "/bin/ls", 0, 0, a2, environ); printf("posix_spawn /bin/ls %d %s\n", e, e ? strerror(e) : "");
  if (!e) { int st; waitpid(c, &st, 0); printf("exit %d sig %d\n", WEXITSTATUS(st), WTERMSIG(st)); }
  return 0;
}
