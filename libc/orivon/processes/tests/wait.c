// The wait family: status words, stopped and continued, WNOWAIT, orphans, SIGCHLD ignored, the errors.
// build: fork
// limit: 60
// covers: f:wait f:waitpid f:wait3 f:wait4 f:waitid f:getrusage
#include "common.h"
#include <sys/resource.h>
#include <sys/time.h>

static void si(const char *label, siginfo_t *s, pid_t p) {
  const char *c = s->si_code == CLD_EXITED ? "exited" : s->si_code == CLD_KILLED ? "killed" : s->si_code == CLD_DUMPED ? "dumped" : s->si_code == CLD_STOPPED ? "stopped" : s->si_code == CLD_CONTINUED ? "continued" : "none";
  printf("%s: signo %d code %s status %d pid-is-child %d\n", label, s->si_signo == SIGCHLD ? 1 : s->si_signo, c, s->si_status, s->si_pid == p);
  fflush(stdout);
}
static pid_t held(int *gate, int code) {
  int p[2];
  if (pipe(p)) return -1;
  fflush(stdout);
  pid_t c = fork();
  if (c == 0) { close(p[1]); char b; while (read(p[0], &b, 1) > 0) {} _exit(code); }
  close(p[0]);
  *gate = p[1];
  return c;
}
static volatile int chld, chld_code, chld_status;
static void onchld(int s, siginfo_t *i, void *u) { (void)s; (void)u; chld++; chld_code = i->si_code; chld_status = i->si_status; }
static void onalrm(int s) { (void)s; }

int main(void) {
  int st = -1, gate;
  pid_t c;
  SAY("wait with no child", wait(&st));
  SAY("waitpid -1 none", waitpid(-1, &st, WNOHANG));
  SAY("waitpid 0 none", waitpid(0, &st, 0));
  SAY("waitpid own pid", waitpid(getpid(), &st, 0));
  SAY("waitpid 1", waitpid(1, &st, 0));
  SAY("wait3 none", wait3(&st, WNOHANG, 0));
  SAY("wait4 none", wait4(-1, &st, 0, 0));
  { siginfo_t i; SAY("waitid none", waitid(P_ALL, 0, &i, WEXITED)); SAY("waitid no option", waitid(P_ALL, 0, &i, 0)); SAY("waitid bad option", waitid(P_ALL, 0, &i, WEXITED | 0x40000)); SAY("waitid bad type", waitid(99, 0, &i, WEXITED)); SAY("waitid pid -1", waitid(P_PID, -1, &i, WEXITED)); }
  SAY("waitpid bad option", waitpid(-1, &st, 0x40000));

  c = held(&gate, 5);
  st = 1234;
  SAY("running: waitpid WNOHANG", waitpid(c, &st, WNOHANG));
  printf("status untouched %d\n", st == 1234);
  { siginfo_t i; memset(&i, 0x55, sizeof i); SAY("running: waitid WNOHANG", waitid(P_PID, c, &i, WEXITED | WNOHANG)); printf("pid %d signo %d\n", i.si_pid, i.si_signo); }
  close(gate);
  { siginfo_t i; SAY("waitid WNOWAIT", waitid(P_PID, c, &i, WEXITED | WNOWAIT)); si("peek", &i, c); SAY("waitid again", waitid(P_PID, c, &i, WEXITED | WNOWAIT)); si("peek", &i, c); }
  SAY("zombie can be signalled", kill(c, 0));
  SAY("waitpid after peek", waitpid(c, &st, 0) == c);
  status("then", st);
  SAY("reaped: waitpid", waitpid(c, &st, 0));
  SAY("reaped: kill 0", kill(c, 0));

  c = held(&gate, 6); close(gate);
  SAY("wait gives the child", wait(&st) == c); status("wait", st);
  c = held(&gate, 7); close(gate);
  SAY("wait null status", wait(0) == c);
  c = held(&gate, 8); close(gate);
  SAY("waitpid -1", waitpid(-1, &st, 0) == c); status("any", st);
  c = held(&gate, 9); close(gate);
  SAY("waitpid 0", waitpid(0, &st, 0) == c); status("group", st);
  c = held(&gate, 10); close(gate);
  { struct rusage u; memset(&u, 0x55, sizeof u); SAY("wait4", wait4(c, &st, 0, &u) == c); status("wait4", st); printf("usage sane %d %d\n", u.ru_utime.tv_sec >= 0 && u.ru_utime.tv_sec < 100 && u.ru_utime.tv_usec < 1000000, u.ru_maxrss > 0); }
  c = held(&gate, 11); close(gate);
  { struct rusage u; memset(&u, 0x55, sizeof u); SAY("wait3", wait3(&st, 0, &u) == c); status("wait3", st); printf("usage sane %d\n", u.ru_stime.tv_sec >= 0 && u.ru_stime.tv_sec < 100); }

  // Killed.
  c = held(&gate, 0); SAY("kill TERM", kill(c, SIGTERM)); await("TERM", c); close(gate);
  c = held(&gate, 0); kill(c, SIGKILL); waitpid(c, &st, 0); printf("KILL %d %d %d %d\n", WIFSIGNALED(st), WTERMSIG(st), WIFEXITED(st), WIFSTOPPED(st)); close(gate);
  c = held(&gate, 0); kill(c, SIGQUIT); { siginfo_t i; waitid(P_PID, c, &i, WEXITED); printf("quit: killed-or-dumped %d status %d\n", i.si_code == CLD_KILLED || i.si_code == CLD_DUMPED, i.si_status); } close(gate);

  // Stopped and continued.
  c = held(&gate, 13);
  kill(c, SIGSTOP);
  SAY("waitpid WUNTRACED", waitpid(c, &st, WUNTRACED) == c);
  printf("stopped %d sig %d exited %d signalled %d continued %d\n", WIFSTOPPED(st), WSTOPSIG(st), WIFEXITED(st), WIFSIGNALED(st), WIFCONTINUED(st));
  SAY("stop reported once", waitpid(c, &st, WUNTRACED | WNOHANG));
  SAY("stopped is running without WUNTRACED", waitpid(c, &st, WNOHANG));
  kill(c, SIGCONT);
  SAY("waitpid WCONTINUED", waitpid(c, &st, WCONTINUED) == c);
  printf("continued %d stopped %d exited %d\n", WIFCONTINUED(st), WIFSTOPPED(st), WIFEXITED(st));
  SAY("continue reported once", waitpid(c, &st, WCONTINUED | WNOHANG));
  kill(c, SIGTSTP);
  { siginfo_t i; SAY("waitid WSTOPPED", waitid(P_PID, c, &i, WSTOPPED)); si("tstp", &i, c); }
  kill(c, SIGCONT);
  { siginfo_t i; SAY("waitid WCONTINUED", waitid(P_PID, c, &i, WCONTINUED)); si("cont", &i, c); }
  close(gate); await("goes on to end", c);
  c = held(&gate, 0); kill(c, SIGSTOP); waitpid(c, &st, WUNTRACED); SAY("kill a stopped one", kill(c, SIGKILL)); await("stopped then killed", c); close(gate);

  // SIGCHLD.
  { struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = onchld; a.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGCHLD, &a, 0);
    c = held(&gate, 14); close(gate); SAY("wait with handler", waitpid(c, &st, 0) == c); usleep(20000); printf("chld %d code-exited %d status %d\n", chld, chld_code == CLD_EXITED, chld_status);
    chld = 0; a.sa_flags = SA_SIGINFO | SA_NOCLDSTOP; sigaction(SIGCHLD, &a, 0);
    c = held(&gate, 0); kill(c, SIGSTOP); waitpid(c, &st, WUNTRACED); usleep(20000); printf("NOCLDSTOP: chld %d\n", chld); kill(c, SIGKILL); waitpid(c, &st, 0); close(gate);
    chld = 0; a.sa_flags = SA_SIGINFO; sigaction(SIGCHLD, &a, 0);
    c = held(&gate, 0); kill(c, SIGSTOP); waitpid(c, &st, WUNTRACED); usleep(50000); printf("stop raises chld %d code-stopped %d\n", chld > 0, chld_code == CLD_STOPPED); kill(c, SIGKILL); waitpid(c, &st, 0); close(gate);
    signal(SIGCHLD, SIG_DFL); }
  { signal(SIGCHLD, SIG_IGN);
    c = held(&gate, 15); close(gate);
    SAY("ignored: waitpid", waitpid(c, &st, 0));
    SAY("ignored: gone", kill(c, 0));
    c = held(&gate, 16); close(gate);
    SAY("ignored: wait", wait(&st));
    signal(SIGCHLD, SIG_DFL);
    struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = SIG_DFL; a.sa_flags = SA_NOCLDWAIT; sigaction(SIGCHLD, &a, 0);
    c = held(&gate, 17); close(gate);
    SAY("NOCLDWAIT: waitpid", waitpid(c, &st, 0));
    signal(SIGCHLD, SIG_DFL); }

  // A signal in a wait.
  { struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = onalrm; sigaction(SIGALRM, &a, 0);
    c = held(&gate, 18);
    alarm(1); SAY("interrupted", waitpid(c, &st, 0));
    a.sa_flags = SA_RESTART; sigaction(SIGALRM, &a, 0);
    pid_t k = fork(); if (k == 0) { usleep(1500000); if (write(gate, "", 0) < 0) {} _exit(0); }
    close(gate);
    alarm(1); SAY("restarted", waitpid(c, &st, 0) == c); status("restarted", st);
    alarm(0); while (wait(0) > 0) {} }

  // Grandchildren are not ours; an orphan has a parent still.
  { int p[2], q[2]; if (pipe(p) || pipe(q)) return 1; fflush(stdout);
    c = fork();
    if (c == 0) { pid_t m = getpid(); pid_t g = fork(); if (g == 0) { close(q[1]); char b; if (read(q[0], &b, 1) < 0) {} int v[2] = {getppid() != m, getppid() > 0}; if (write(p[1], v, sizeof v) < 0) {} _exit(0); } _exit(0); }
    close(p[1]); close(q[0]);
    await("parent of the orphan", c);
    SAY("no grandchild to wait for", waitpid(-1, &st, 0));
    close(q[1]);
    int v[2] = {0, 0}; if (read(p[0], v, sizeof v) == sizeof v) printf("orphan has another parent %d %d\n", v[0], v[1]); else printf("orphan silent\n");
    close(p[0]); }

  // Many at once, each status its own.
  { pid_t ps[30]; int seen = 0, sum = 0; fflush(stdout);
    for (int i = 0; i < 30; i++) { ps[i] = fork(); if (ps[i] == 0) _exit(i); }
    for (int i = 0; i < 30; i++) { c = wait(&st); if (c < 0) break; for (int j = 0; j < 30; j++) if (ps[j] == c && WEXITSTATUS(st) == j) { seen++; sum += j; ps[j] = 0; } }
    printf("30 reaped %d sum %d\n", seen, sum);
    SAY("no more", wait(&st)); }

  // getrusage.
  { struct rusage u, v; SAY("getrusage self", getrusage(RUSAGE_SELF, &u)); SAY("getrusage children", getrusage(RUSAGE_CHILDREN, &v)); SAY("getrusage thread", getrusage(RUSAGE_THREAD, &v)); SAY("getrusage bad", getrusage(7, &u));
    getrusage(RUSAGE_SELF, &u);
    volatile double x = 1; struct timeval a, b; gettimeofday(&a, 0); do { for (int i = 0; i < 100000; i++) x = x * 1.000001; gettimeofday(&b, 0); } while ((b.tv_sec - a.tv_sec) * 1000000 + b.tv_usec - a.tv_usec < 300000);
    getrusage(RUSAGE_SELF, &v);
    long ran = (v.ru_utime.tv_sec - u.ru_utime.tv_sec + v.ru_stime.tv_sec - u.ru_stime.tv_sec) * 1000000 + v.ru_utime.tv_usec - u.ru_utime.tv_usec + v.ru_stime.tv_usec - u.ru_stime.tv_usec;
    printf("time counted %d maxrss %d\n", ran > 100000 && ran < 3000000, v.ru_maxrss > 100);
    getrusage(RUSAGE_CHILDREN, &u);
    fflush(stdout); c = fork();
    if (c == 0) { volatile double y = 1; struct timeval s, t; gettimeofday(&s, 0); do { for (int i = 0; i < 100000; i++) y = y * 1.000001; gettimeofday(&t, 0); } while ((t.tv_sec - s.tv_sec) * 1000000 + t.tv_usec - s.tv_usec < 300000); _exit(0); }
    getrusage(RUSAGE_CHILDREN, &v); printf("child not counted before it is waited for %d\n", v.ru_utime.tv_sec == u.ru_utime.tv_sec && v.ru_utime.tv_usec == u.ru_utime.tv_usec);
    waitpid(c, &st, 0);
    getrusage(RUSAGE_CHILDREN, &v);
    ran = (v.ru_utime.tv_sec - u.ru_utime.tv_sec + v.ru_stime.tv_sec - u.ru_stime.tv_sec) * 1000000 + v.ru_utime.tv_usec - u.ru_utime.tv_usec + v.ru_stime.tv_usec - u.ru_stime.tv_usec;
    printf("child's time counted after %d\n", ran > 100000); }
  return 0;
}
