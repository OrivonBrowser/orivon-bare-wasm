// What SA_SIGINFO tells: kill, sigqueue, killpg, pthread_kill, tgkill, children; the order of real-time signals.
// build: fork
// covers: f:kill f:killpg f:sigqueue f:pthread_kill o:SA_SIGINFO o:SA_NOCLDSTOP o:SA_NOCLDWAIT
#include <pthread.h>
#include <sys/wait.h>
#include "t.h"

static siginfo_t seen[64]; static volatile int n; static volatile pthread_t ran_on;
static void h(int s, siginfo_t *i, void *u) { if (n < 64) seen[n++] = *i; ran_on = pthread_self(); }
static pid_t me;
static const char *code(int s, int c) {
  if (c == SI_USER) return "SI_USER"; if (c == SI_QUEUE) return "SI_QUEUE"; if (c == SI_TKILL) return "SI_TKILL"; if (c == SI_KERNEL) return "SI_KERNEL";
  if (s == SIGCHLD) { if (c == CLD_EXITED) return "CLD_EXITED"; if (c == CLD_KILLED) return "CLD_KILLED"; if (c == CLD_DUMPED) return "CLD_DUMPED"; if (c == CLD_STOPPED) return "CLD_STOPPED"; if (c == CLD_CONTINUED) return "CLD_CONTINUED"; }
  static char b[16]; snprintf(b, sizeof b, "%d", c); return b;
}
static void show(const char *what) {
  for (int i = 0; i < n; i++) SAY("%s: sig %s code %s pid %s uid %d value %d", what, seen[i].si_signo == SIGRTMIN ? "rt0" : seen[i].si_signo == SIGRTMIN + 1 ? "rt1" : seen[i].si_signo == SIGRTMIN + 2 ? "rt2" : strsignal(seen[i].si_signo), code(seen[i].si_signo, seen[i].si_code),
    seen[i].si_pid == me ? "self" : seen[i].si_pid > 0 ? "other" : "none", seen[i].si_uid == getuid(), seen[i].si_code == SI_QUEUE ? seen[i].si_value.sival_int : 0);
  if (!n) SAY("%s: nothing", what);
  n = 0;
}
static void catch(int s, int flags) { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = h; sa.sa_flags = SA_SIGINFO | SA_RESTART | flags; sigfillset(&sa.sa_mask); sigaction(s, &sa, NULL); }
static sigset_t all;
static void block(void) { sigprocmask(SIG_BLOCK, &all, NULL); }
static void unblock(void) { sigprocmask(SIG_UNBLOCK, &all, NULL); }
static void settle(int want) { for (int i = 0; i < 300 && n < want; i++) usleep(10000); }

static void *waiter(void *arg) { while (n == 0) usleep(5000); return NULL; }

int main(void) {
  alarm(60);
  me = getpid(); sigfillset(&all); sigdelset(&all, SIGALRM);
  catch(SIGUSR1, 0); catch(SIGUSR2, 0); catch(SIGHUP, 0); for (int i = 0; i < 3; i++) catch(SIGRTMIN + i, 0);

  R("kill self", kill(me, SIGUSR1)); show("kill");
  R("kill 0 sig", kill(me, 0)); show("probe");
  R("kill bad sig", kill(me, 65)); R("kill neg sig", kill(me, -1)); R("kill no such", kill(999999, 0)); R("kill no such group", kill(-999999, 0));
  R("raise", raise(SIGUSR1)); show("raise");
  R("sigqueue", sigqueue(me, SIGUSR1, (union sigval){.sival_int = -7})); show("sigqueue");
  R("sigqueue 0", sigqueue(me, 0, (union sigval){0})); R("sigqueue bad", sigqueue(me, 65, (union sigval){0})); R("sigqueue no such", sigqueue(999999, SIGUSR1, (union sigval){0}));
  R("pthread_kill", pthread_kill(pthread_self(), SIGUSR2)); show("pthread_kill");
  R("pthread_kill 0", pthread_kill(pthread_self(), 0)); SAY("pthread_kill bad: %s", en(pthread_kill(pthread_self(), 65)));
  pthread_t t; block(); pthread_create(&t, NULL, waiter, NULL); unblock();
  pthread_sigmask(SIG_BLOCK, &all, NULL); n = 0;
  R("to the thread that has it open", 0);
  pthread_kill(t, SIGRTMIN); usleep(100000); SAY("blocked there too: ran %d", n);
  pthread_sigmask(SIG_UNBLOCK, &all, NULL); SAY("unblocking here runs nothing: %d", n);
  pthread_cancel(t); pthread_join(t, NULL); n = 0;
  pthread_create(&t, NULL, waiter, NULL); usleep(50000); pthread_kill(t, SIGUSR1); pthread_join(t, NULL); SAY("ran on the thread %d", pthread_equal(ran_on, t)); show("thread");
  block(); pthread_create(&t, NULL, waiter, NULL); pthread_join((usleep(20000), pthread_cancel(t), t), NULL);
  n = 0;

  /* queued while blocked */
  block();
  for (int i = 0; i < 3; i++) { sigqueue(me, SIGRTMIN + 2, (union sigval){.sival_int = 20 + i}); sigqueue(me, SIGRTMIN, (union sigval){.sival_int = i}); sigqueue(me, SIGUSR1, (union sigval){.sival_int = 30 + i}); }
  kill(me, SIGRTMIN + 1); raise(SIGRTMIN + 1); kill(me, SIGHUP); kill(me, SIGHUP);
  SAY("before unblock %d", n);
  /* one at a time, to see the order the kernel takes them in */
  { sigset_t one = all; siginfo_t si; struct timespec zero = {0, 0}; int k = 0;
    while (k < 32 && sigtimedwait(&one, &si, &zero) > 0) { seen[0] = si; n = 1; show("taken"); k++; } SAY("taken %d", k); }
  unblock(); SAY("left %d", n);
  block();
  for (int i = 0; i < 100; i++) if (sigqueue(me, SIGRTMIN, (union sigval){.sival_int = i})) { SAY("sigqueue failed at %d %s", i, en(errno)); break; }
  unblock();
  { int ok = n == 64; for (int i = 0; i < 64; i++) ok &= seen[i].si_value.sival_int == i; SAY("first 64 of 100 in order %d", ok); } n = 0;

  /* from a child */
  catch(SIGCHLD, 0);
  int st;
  pid_t c = fork(); if (c == 0) { kill(getppid(), SIGUSR1); sigqueue(getppid(), SIGRTMIN, (union sigval){.sival_int = 5}); usleep(200000); _exit(3); }
  settle(3); waitpid(c, &st, 0);
  SAY("child pid matches %d", n >= 3 && seen[0].si_pid == c);
  for (int i = 0; i < n; i++) if (seen[i].si_signo == SIGCHLD) SAY("chld: code %s status %d pid ok %d", code(SIGCHLD, seen[i].si_code), seen[i].si_status, seen[i].si_pid == c);
  n = 0;
  c = fork(); if (c == 0) { for (;;) usleep(10000); }
  usleep(50000); kill(c, SIGSTOP); settle(1); SAY("stop: n %d code %s status is stop %d", n, n ? code(SIGCHLD, seen[0].si_code) : "-", n && seen[0].si_status == SIGSTOP); n = 0;
  kill(c, SIGCONT); settle(1); SAY("cont: n %d code %s status is cont %d", n, n ? code(SIGCHLD, seen[0].si_code) : "-", n && seen[0].si_status == SIGCONT); n = 0;
  kill(c, SIGKILL); settle(1); SAY("kill: n %d code %s status is kill %d", n, n ? code(SIGCHLD, seen[0].si_code) : "-", n && seen[0].si_status == SIGKILL); n = 0;
  waitpid(c, &st, 0);
  catch(SIGCHLD, SA_NOCLDSTOP);
  c = fork(); if (c == 0) { for (;;) usleep(10000); }
  usleep(50000); kill(c, SIGSTOP); usleep(300000); SAY("nocldstop stop: n %d", n);
  R("wait sees the stop", waitpid(c, &st, WUNTRACED) == c && WIFSTOPPED(st));
  kill(c, SIGCONT); usleep(300000); SAY("nocldstop cont: n %d", n);
  kill(c, SIGTERM); settle(1); SAY("nocldstop end: n %d code %s", n, n ? code(SIGCHLD, seen[0].si_code) : "-"); n = 0; waitpid(c, &st, 0);

  catch(SIGCHLD, SA_NOCLDWAIT);
  c = fork(); if (c == 0) _exit(1);
  settle(1); SAY("nocldwait: handler ran %d", n > 0); R("wait", wait(&st)); n = 0;
  c = fork(); if (c == 0) { usleep(100000); _exit(1); }
  R("wait blocks until all gone", waitpid(c, &st, 0)); n = 0;
  signal(SIGCHLD, SIG_IGN);
  c = fork(); if (c == 0) _exit(1);
  usleep(100000); R("ignored chld: wait", wait(&st));
  signal(SIGCHLD, SIG_DFL);

  /* a group */
  int p[2]; pipe(p);
  c = fork();
  if (c == 0) {
    setpgid(0, 0); me = getpid(); pid_t d = fork(); if (d == 0) { write(p[1], "x", 1); settle(1); _exit(n ? 10 + (seen[0].si_code == SI_USER) : 1); }
    write(p[1], "x", 1); settle(1); int s2; while (waitpid(d, &s2, 0) < 0 && errno == EINTR) ; _exit(n && WEXITSTATUS(s2) == 11 ? 0 : 2);
  }
  setpgid(c, c); char x[2]; for (int got = 0; got < 2;) got += read(p[0], x, 2 - got); usleep(50000);
  n = 0; R("killpg", killpg(c, SIGUSR1)); waitpid(c, &st, 0); SAY("group: both heard %d; not the parent %d", WIFEXITED(st) && WEXITSTATUS(st) == 0, n == 0);
  R("killpg gone", killpg(c, SIGUSR1)); R("killpg negative", killpg(-5, SIGUSR1)); R("killpg bad sig", killpg(getpgrp(), 65));
  c = fork(); if (c == 0) { setpgid(0, 0); n = 0; killpg(0, SIGUSR2); settle(1); _exit(n == 1 ? 0 : 1); }
  waitpid(c, &st, 0); SAY("killpg 0 reaches own group only: %d %d", WIFEXITED(st) && WEXITSTATUS(st) == 0, n == 0);
  R("kill zombie", ({ c = fork(); if (c == 0) _exit(0); usleep(100000); kill(c, SIGTERM); }));
  waitpid(c, &st, 0); SAY("zombie kept its status %d", WIFEXITED(st)); R("kill reaped", kill(c, 0));
  return 0;
}
