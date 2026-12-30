// Calls on processes, threads, signals and the terminal that no other area's test makes.
// build: fork
// covers: f:daemon f:fexecve f:posix_spawnattr_getschedparam f:posix_spawnattr_getschedpolicy f:posix_spawnattr_setschedparam
// covers: f:posix_spawnattr_setschedpolicy f:pthread_mutex_getprioceiling f:pthread_mutex_setprioceiling f:pthread_self f:pthread_setaffinity_np
// covers: f:sched_setparam f:tcgetsid f:verr f:verrx f:write
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#ifdef __orivon__
#include <sys/membarrier.h>
#else
#include <linux/membarrier.h>
#define membarrier(c, f) syscall(SYS_membarrier, c, f)
#endif
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <termios.h>
#include <ulimit.h>
#include <unistd.h>
#include <err.h>
#include <errno.h>
#include <sys/stat.h>
#include "say.h"

extern char **environ;
static volatile sig_atomic_t got;
static void take(int n) { got = n; }
static void say_v(int which, const char *format, ...) {
  va_list ap;
  va_start(ap, format);
  if (which == 0) vwarn(format, ap); else vwarnx(format, ap);
  va_end(ap);
}
static void end_v(int which, const char *format, ...) {
  va_list ap;
  va_start(ap, format);
  if (which == 0) verr(3, format, ap); else verrx(4, format, ap);
}
static int ran(pid_t pid) { int status = 0; waitpid(pid, &status, 0); return WIFEXITED(status) ? WEXITSTATUS(status) : -1; }

int main(int argc, char **argv) {
  if (argc > 1) return 7;
  signal(SIGALRM, take);
  sigset_t block, old, none;
  sigemptyset(&none);
  sigemptyset(&block);
  sigaddset(&block, SIGALRM);
  sigprocmask(SIG_BLOCK, &block, &old);
  raise(SIGALRM);
  SAY("sigsuspend", sigsuspend(&none) == -1 && errno == EINTR && got == SIGALRM ? 0 : -1);
  sigprocmask(SIG_SETMASK, &old, 0);
  got = 0;
  alarm(1);
  SAY("sigpause", sigpause(SIGUSR1) == -1 && got == SIGALRM ? 0 : -1);
  SAY("ulimit of file size", ulimit(UL_GETFSIZE) > 0 ? 0 : -1);
  struct sched_param param = { 0 };
  SAY("sched_setparam", sched_setparam(0, &param));
  param.sched_priority = 5;
  SAY("sched_setparam of a priority", sched_setparam(0, &param));
  SAY("pthread_setschedprio 0", pthread_setschedprio(pthread_self(), 0) ? -1 : 0);
  int ceiling = -1;
  pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
  printf("mutex prioceiling %s\n", why(pthread_mutex_getprioceiling(&mutex, &ceiling)));
  printf("mutex set prioceiling %s\n", why(pthread_mutex_setprioceiling(&mutex, 5, &ceiling)));
  cpu_set_t cpus;
  CPU_ZERO(&cpus);
  CPU_SET(0, &cpus);
  printf("pthread_setaffinity_np %s\n", why(pthread_setaffinity_np(pthread_self(), sizeof cpus, &cpus)));
  CPU_ZERO(&cpus);
  printf("pthread_setaffinity_np of no processor %s\n", why(pthread_setaffinity_np(pthread_self(), sizeof cpus, &cpus)));
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  int policy = -1;
  param.sched_priority = 0;
  printf("spawnattr schedpolicy %d %d\n", posix_spawnattr_setschedpolicy(&attr, SCHED_OTHER), posix_spawnattr_getschedpolicy(&attr, &policy));
  printf("spawnattr schedparam %d %d %d\n", posix_spawnattr_setschedparam(&attr, &param), posix_spawnattr_getschedparam(&attr, &param), policy);
  SAY("tcgetsid of a pipe", tcgetsid(0));
  int s = socket(AF_INET, SOCK_STREAM, 0);
  SAY("sockatmark", sockatmark(s));
  SAY("isastream of a socket", isatty(s) ? -1 : 0);
  SAY("membarrier query", membarrier(MEMBARRIER_CMD_QUERY, 0) >= 0 ? 0 : -1);
  printf("program name %d\n", program_invocation_short_name && *program_invocation_short_name && !strchr(program_invocation_short_name, '/'));
  // A copy of this program, made executable: fexecve runs what a descriptor holds.
  char copy[] = "/tmp/table-calls-XXXXXX", piece[65536];
  int from = open("/proc/self/exe", O_RDONLY), to = mkstemp(copy);
  for (ssize_t n; (n = read(from, piece, sizeof piece)) > 0;) write(to, piece, n);
  fchmod(to, 0755);
  close(to);
  int self = open(copy, O_RDONLY);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { char *args[] = { argv[0], "again", 0 }; fexecve(self, args, environ); _exit(1); }
  printf("fexecve: %d\n", ran(pid));
  pid = fork();
  if (pid == 0) { say_v(0, "vwarn %d", 1); say_v(1, "vwarnx %d", 2); end_v(0, "verr %d", 3); }
  printf("verr: %d\n", ran(pid));
  fflush(stdout);
  pid = fork();
  if (pid == 0) end_v(1, "verrx %d", 4);
  printf("verrx: %d\n", ran(pid));
  int p[2];
  pipe(p);
  fflush(stdout);
  pid = fork();
  if (pid == 0) {
    if (daemon(1, 1) == 0) { char ok = getpid() != 0; write(p[1], &ok, 1); }
    _exit(0);
  }
  ran(pid);
  char ok = 0;
  read(p[0], &ok, 1);
  printf("daemon: %d\n", ok);
  unlink(copy);
  return 0;
}
