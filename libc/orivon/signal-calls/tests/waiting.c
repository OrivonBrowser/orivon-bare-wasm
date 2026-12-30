// sigwait(3), sigwaitinfo(2), sigtimedwait(2), sigsuspend(2), pause(2), sigpause(3), from one thread and from several.
// build: fork
// covers: f:sigwait f:sigwaitinfo f:sigtimedwait f:sigsuspend f:pause f:sigpause
#include <pthread.h>
#include <time.h>
#include <sys/wait.h>
#include "t.h"

static volatile int runs[65];
static void h(int s) { runs[s]++; }
static pthread_t mainthread;
struct later { int sig, ms, proc; };
static void msleep(int ms) { struct timespec t = {ms / 1000, (ms % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static void *send(void *a) { struct later l = *(struct later *)a; msleep(l.ms); if (l.proc) kill(getpid(), l.sig); else pthread_kill(mainthread, l.sig); return NULL; }
static pthread_t after(int sig, int ms, int proc) { static struct later l[16]; static int i; i = (i + 1) % 16; l[i] = (struct later){sig, ms, proc}; sigset_t all, old; sigfillset(&all); pthread_sigmask(SIG_SETMASK, &all, &old); pthread_t t; pthread_create(&t, NULL, send, &l[i]); pthread_sigmask(SIG_SETMASK, &old, NULL); return t; }
static long long ms_since(struct timespec a) { struct timespec b; clock_gettime(CLOCK_MONOTONIC, &b); return (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000; }

static void *worker(void *arg) {
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGRTMIN);
  int got = 0, sum = 0; siginfo_t si;
  while (got < 20) { int r = sigwaitinfo(&s, &si); if (r == SIGRTMIN) { got++; sum += si.si_value.sival_int; } else if (errno != EINTR) break; }
  return (void *)(long)(got * 1000 + sum);
}

int main(void) {
  alarm(60);
  mainthread = pthread_self();
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = h; sa.sa_flags = SA_RESTART;
  sigaction(SIGUSR1, &sa, NULL); sigaction(SIGUSR2, &sa, NULL); sigaction(SIGHUP, &sa, NULL);
  sigset_t s, blk, empty, cur; siginfo_t si; struct timespec zero = {0, 0}, to; int sig;
  sigemptyset(&empty); sigemptyset(&blk); sigaddset(&blk, SIGUSR1); sigaddset(&blk, SIGRTMIN); sigaddset(&blk, SIGRTMIN + 1);
  sigprocmask(SIG_BLOCK, &blk, NULL);
  sigemptyset(&s); sigaddset(&s, SIGUSR1);

  raise(SIGUSR1); sig = 0; R("sigwait pending", sigwait(&s, &sig)); SAY("got usr1 %d, handler ran %d", sig == SIGUSR1, runs[SIGUSR1]);
  pthread_t t = after(SIGUSR1, 100, 0); sig = 0; R("sigwait later", sigwait(&s, &sig)); SAY("got usr1 %d", sig == SIGUSR1); pthread_join(t, NULL);
  t = after(SIGUSR1, 100, 1); sig = 0; R("sigwait process signal", sigwait(&s, &sig)); SAY("got usr1 %d", sig == SIGUSR1); pthread_join(t, NULL);
  /* sigwait is not ended by a handler of another signal */
  t = after(SIGUSR2, 50, 0); pthread_t t2 = after(SIGUSR1, 200, 0); sig = 0; R("sigwait past a handler", sigwait(&s, &sig)); SAY("got usr1 %d usr2 ran %d", sig == SIGUSR1, runs[SIGUSR2]); pthread_join(t, NULL); pthread_join(t2, NULL);

  sigqueue(getpid(), SIGUSR1, (union sigval){.sival_int = 42}); R("sigwaitinfo", sigwaitinfo(&s, &si) == SIGUSR1); SAY("signo %d queue %d value %d pid %d", si.si_signo == SIGUSR1, si.si_code == SI_QUEUE, si.si_value.sival_int, si.si_pid == getpid());
  raise(SIGUSR1); R("sigwaitinfo null info", sigwaitinfo(&s, NULL) == SIGUSR1);
  t = after(SIGUSR2, 100, 0); R("sigwaitinfo interrupted", sigwaitinfo(&s, &si)); SAY("usr2 ran %d", runs[SIGUSR2]); pthread_join(t, NULL);

  R("timedwait zero", sigtimedwait(&s, &si, &zero));
  to = (struct timespec){0, 200000000}; struct timespec a; clock_gettime(CLOCK_MONOTONIC, &a);
  R("timedwait 200ms", sigtimedwait(&s, &si, &to)); long long ms = ms_since(a); SAY("waited long enough %d not far too long %d", ms >= 199, ms < 2000);
  to = (struct timespec){0, 1000000000}; R("timedwait bad nsec", sigtimedwait(&s, &si, &to));
  to = (struct timespec){-1, 0}; R("timedwait negative", sigtimedwait(&s, &si, &to));
  to = (struct timespec){10, 0}; t = after(SIGUSR1, 100, 1); R("timedwait arrives", sigtimedwait(&s, &si, &to) == SIGUSR1); pthread_join(t, NULL);
  t = after(SIGUSR2, 100, 0); R("timedwait interrupted", sigtimedwait(&s, &si, &to)); pthread_join(t, NULL);
  raise(SIGUSR1); R("timedwait null timeout", sigtimedwait(&s, &si, NULL) == SIGUSR1);
  /* lowest real-time first */
  sigset_t rt; sigemptyset(&rt); sigaddset(&rt, SIGRTMIN); sigaddset(&rt, SIGRTMIN + 1);
  sigqueue(getpid(), SIGRTMIN + 1, (union sigval){.sival_int = 2}); sigqueue(getpid(), SIGRTMIN, (union sigval){.sival_int = 1}); sigqueue(getpid(), SIGRTMIN, (union sigval){.sival_int = 3});
  for (int i = 0; i < 4; i++) { int r = sigtimedwait(&rt, &si, &zero); SAY("rt %d value %d", r < 0 ? -1 : r - SIGRTMIN, r < 0 ? 0 : si.si_value.sival_int); }
  /* waiting for a signal that is not blocked takes it too */
  to = (struct timespec){10, 0}; sigset_t u2; sigemptyset(&u2); sigaddset(&u2, SIGHUP); t = after(SIGHUP, 100, 0); R("timedwait unblocked signal", sigtimedwait(&u2, &si, &to) == SIGHUP); SAY("handler ran %d", runs[SIGHUP]); pthread_join(t, NULL);

  runs[SIGUSR1] = 0; raise(SIGUSR1);
  R("sigsuspend pending", sigsuspend(&empty)); sigprocmask(SIG_BLOCK, NULL, &cur); SAY("ran %d, blocked again %d", runs[SIGUSR1], sigismember(&cur, SIGUSR1));
  t = after(SIGUSR1, 100, 1); R("sigsuspend later", sigsuspend(&empty)); SAY("ran %d", runs[SIGUSR1]); pthread_join(t, NULL);
  /* a signal the mask holds does not end it */
  sigset_t keep = empty; sigaddset(&keep, SIGUSR2); runs[SIGUSR2] = 0; t = after(SIGUSR2, 50, 0); t2 = after(SIGUSR1, 200, 0);
  R("sigsuspend keeps usr2 out", sigsuspend(&keep)); SAY("usr1 %d usr2 %d (runs once the old mask is back)", runs[SIGUSR1], runs[SIGUSR2]); pthread_join(t, NULL); pthread_join(t2, NULL);
  /* an ignored signal does not end it */
  signal(SIGWINCH, SIG_IGN); t = after(SIGWINCH, 50, 0); t2 = after(SIGUSR1, 200, 0); struct timespec b; clock_gettime(CLOCK_MONOTONIC, &b); R("sigsuspend over ignored", sigsuspend(&empty)); SAY("ignored did not end it %d", ms_since(b) >= 150); pthread_join(t, NULL); pthread_join(t2, NULL);

  runs[SIGUSR2] = 0; t = after(SIGUSR2, 100, 0); R("pause", pause()); SAY("ran %d", runs[SIGUSR2]); pthread_join(t, NULL);
  t = after(SIGWINCH, 50, 0); t2 = after(SIGUSR2, 200, 0); clock_gettime(CLOCK_MONOTONIC, &b); R("pause over ignored", pause()); SAY("ignored did not end it %d", ms_since(b) >= 150); pthread_join(t, NULL); pthread_join(t2, NULL);
  runs[SIGUSR1] = 0; raise(SIGUSR1); R("sigpause", sigpause(SIGUSR1)); sigprocmask(SIG_BLOCK, NULL, &cur); SAY("ran %d, blocked again %d", runs[SIGUSR1], sigismember(&cur, SIGUSR1));
  R("sigpause bad", sigpause(0));
  pid_t c = fork(); if (c == 0) { pause(); _exit(1); }
  msleep(100); kill(c, SIGTERM); int st; waitpid(c, &st, 0); SAY("paused child ended by term %d", WIFSIGNALED(st) && WTERMSIG(st) == SIGTERM);

  /* a thread takes real-time signals with sigwaitinfo */
  pthread_t w; pthread_create(&w, NULL, worker, NULL);
  for (int i = 0; i < 20; i++) sigqueue(getpid(), SIGRTMIN, (union sigval){.sival_int = i});
  void *res; pthread_join(w, &res); SAY("worker %ld", (long)res);
  return 0;
}
