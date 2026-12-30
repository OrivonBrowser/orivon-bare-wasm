// Signal sets and the mask: sigsetops(3), sigprocmask(2), pthread_sigmask(3), sigpending(2).
// covers: f:sigemptyset f:sigfillset f:sigaddset f:sigdelset f:sigismember f:sigisemptyset f:sigorset f:sigandset f:sigprocmask f:pthread_sigmask f:sigpending b:50
#include <pthread.h>
#include "t.h"

static const int std[] = {1,2,3,4,5,6,7,8,10,11,12,13,14,15,16,17,18,20,21,22,23,24,25,26,27,28,29,30,31};
#define N (int)(sizeof std / sizeof *std)
static volatile int got[65], order[16], n;
static void h(int s) { got[s]++; if (n < 16) order[n++] = s; }

static int count(const sigset_t *s) { int c = 0; for (int i = 0; i < N; i++) c += sigismember(s, std[i]) == 1; return c; }

static void *thread(void *arg) {
  sigset_t cur, one, pend;
  pthread_sigmask(SIG_BLOCK, NULL, &cur);
  SAY("thread inherits mask: usr1 %d usr2 %d", sigismember(&cur, SIGUSR1), sigismember(&cur, SIGUSR2));
  sigemptyset(&one); sigaddset(&one, SIGUSR2);
  pthread_sigmask(SIG_BLOCK, &one, NULL);
  pthread_kill(pthread_self(), SIGUSR2);
  sigpending(&pend);
  SAY("thread pending usr2 %d, got %d", sigismember(&pend, SIGUSR2), got[SIGUSR2]);
  return arg;
}

int main(void) {
  sigset_t a, b, c, old, pend;
  memset(&a, 0xff, sizeof a);
  R("sigemptyset", sigemptyset(&a));
  SAY("empty: isempty %d members %d", sigisemptyset(&a), count(&a));
  R("sigfillset", sigfillset(&b));
  SAY("full: isempty %d members %d rt %d %d internal %d %d", sigisemptyset(&b), count(&b), sigismember(&b, SIGRTMIN), sigismember(&b, SIGRTMAX), sigismember(&b, 32), sigismember(&b, 33));
  SAY("rtmin above 31 %d, rtmax %d, at least 8 apart %d", SIGRTMIN > 31, SIGRTMAX, SIGRTMAX - SIGRTMIN >= 8);
  for (int i = 0; i < N; i++) { sigemptyset(&a); sigaddset(&a, std[i]); if (sigismember(&a, std[i]) != 1 || count(&a) != 1) SAY("add %d wrong", std[i]); sigdelset(&a, std[i]); if (!sigisemptyset(&a)) SAY("del %d wrong", std[i]); }
  sigemptyset(&a);
  R("add rtmin", sigaddset(&a, SIGRTMIN)); SAY("member rtmin %d", sigismember(&a, SIGRTMIN));
  R("add 0", sigaddset(&a, 0)); R("add 65", sigaddset(&a, 65)); R("add -1", sigaddset(&a, -1)); R("add 32", sigaddset(&a, 32));
  R("del 0", sigdelset(&a, 0)); R("del 65", sigdelset(&a, 65));
  R("ismember 0", sigismember(&a, 0)); R("ismember 65", sigismember(&a, 65));
  R("add twice", sigaddset(&a, SIGRTMIN)); R("del absent", sigdelset(&a, SIGHUP));
  sigemptyset(&a); sigaddset(&a, SIGHUP); sigaddset(&a, SIGINT);
  sigemptyset(&b); sigaddset(&b, SIGINT); sigaddset(&b, SIGTERM); sigaddset(&b, SIGRTMIN);
  R("sigorset", sigorset(&c, &a, &b));
  SAY("or: %d %d %d %d n=%d", sigismember(&c, SIGHUP), sigismember(&c, SIGINT), sigismember(&c, SIGTERM), sigismember(&c, SIGRTMIN), count(&c));
  R("sigandset", sigandset(&c, &a, &b));
  SAY("and: %d %d %d %d n=%d", sigismember(&c, SIGHUP), sigismember(&c, SIGINT), sigismember(&c, SIGTERM), sigismember(&c, SIGRTMIN), count(&c));
  R("or into own", sigorset(&a, &a, &b)); SAY("own n=%d", count(&a));

  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = h; sigfillset(&sa.sa_mask);
  for (int i = 0; i < N; i++) sigaction(std[i], &sa, NULL);
  sigaction(SIGRTMIN, &sa, NULL); sigaction(SIGRTMAX, &sa, NULL);

  R("bad how with set", sigprocmask(99, &a, NULL));
  R("bad how without set", sigprocmask(99, NULL, &old));
  SAY("pthread bad how: %s", en(pthread_sigmask(99, &a, NULL)));
  sigemptyset(&a);
  R("setmask empty", sigprocmask(SIG_SETMASK, &a, NULL));
  sigfillset(&a);
  R("block all", sigprocmask(SIG_BLOCK, &a, &old));
  SAY("old was empty %d", sigisemptyset(&old));
  sigprocmask(SIG_BLOCK, NULL, &c);
  SAY("blocked: n=%d kill %d stop %d rt %d", count(&c), sigismember(&c, SIGKILL), sigismember(&c, SIGSTOP), sigismember(&c, SIGRTMAX));
  sigpending(&pend); SAY("nothing pending %d", sigisemptyset(&pend));
  raise(SIGUSR1); raise(SIGUSR1); raise(SIGUSR1); kill(getpid(), SIGHUP); raise(SIGRTMIN); raise(SIGRTMIN);
  R("sigpending", sigpending(&pend));
  SAY("pending: usr1 %d hup %d rtmin %d usr2 %d n=%d; ran %d", sigismember(&pend, SIGUSR1), sigismember(&pend, SIGHUP), sigismember(&pend, SIGRTMIN), sigismember(&pend, SIGUSR2), count(&pend), n);
  sigemptyset(&b); sigaddset(&b, SIGUSR1);
  R("unblock usr1", sigprocmask(SIG_UNBLOCK, &b, NULL));
  SAY("after unblock: usr1 ran %d total %d", got[SIGUSR1], n);
  sigpending(&pend); SAY("usr1 still pending %d hup %d", sigismember(&pend, SIGUSR1), sigismember(&pend, SIGHUP));
  sigemptyset(&a); sigprocmask(SIG_SETMASK, &a, NULL);
  SAY("after setmask: hup %d rtmin %d total %d", got[SIGHUP], got[SIGRTMIN], n);
  sigpending(&pend); SAY("pending empty %d", sigisemptyset(&pend));
  /* a blocked signal set to be ignored is dropped */
  sigemptyset(&a); sigaddset(&a, SIGUSR2); sigprocmask(SIG_BLOCK, &a, NULL); raise(SIGUSR2);
  signal(SIGUSR2, SIG_IGN); signal(SIGUSR2, h); sigprocmask(SIG_UNBLOCK, &a, NULL);
  SAY("ignored while pending: ran %d", got[SIGUSR2]);
  /* a thread's mask and pending set are its own */
  sigemptyset(&a); sigaddset(&a, SIGUSR1); pthread_sigmask(SIG_BLOCK, &a, NULL);
  got[SIGUSR2] = 0; pthread_t t; pthread_create(&t, NULL, thread, NULL); pthread_join(t, NULL);
  sigprocmask(SIG_BLOCK, NULL, &c); SAY("main mask: usr1 %d usr2 %d; usr2 ran %d", sigismember(&c, SIGUSR1), sigismember(&c, SIGUSR2), got[SIGUSR2]);
  sigpending(&pend); SAY("main pending usr2 %d", sigismember(&pend, SIGUSR2));
  return 0;
}
