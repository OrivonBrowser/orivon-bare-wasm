// sigaction(2), signal(2), sigset(3), siginterrupt(3), raise(3) and the flags that change what a handler does.
// covers: f:sigaction f:signal f:bsd_signal f:sigset f:sighold f:sigrelse f:sigignore f:siginterrupt f:raise o:SA_NODEFER o:SA_RESETHAND o:SA_NOMASK o:SA_ONESHOT o:SA_SIGINFO
#include <pthread.h>
#include "t.h"
extern void (*bsd_signal(int, void (*)(int)))(int);

static volatile int runs, depth, deepest, blocked_self, blocked_usr2, info_ok, usr2;
static void h(int s) { runs++; sigset_t m; sigprocmask(SIG_BLOCK, NULL, &m); blocked_self = sigismember(&m, s); blocked_usr2 = sigismember(&m, SIGUSR2); }
static void other(int s) { usr2++; }
static void nest(int s) { depth++; if (depth > deepest) deepest = depth; if (++runs < 4) raise(s); depth--; }
static void three(int s, siginfo_t *i, void *u) { runs++; info_ok = i && i->si_signo == s && u; }

static const char *name(void (*f)(int)) { return f == SIG_DFL ? "DFL" : f == SIG_IGN ? "IGN" : f == SIG_ERR ? "ERR" : f == SIG_HOLD ? "HOLD" : f == h ? "h" : f == other ? "other" : "?"; }
static struct sigaction query(int s) { struct sigaction o; memset(&o, 0x55, sizeof o); sigaction(s, NULL, &o); return o; }
static void set(int s, void (*f)(int), int flags, int masked) { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = f; sa.sa_flags = flags; if (masked) sigaddset(&sa.sa_mask, masked); sigaction(s, &sa, NULL); }
static void flags(const char *what, int s) { struct sigaction o = query(s); SAY("%s: %s restart %d nodefer %d reset %d info %d", what, name(o.sa_handler), !!(o.sa_flags & SA_RESTART), !!(o.sa_flags & SA_NODEFER), !!(o.sa_flags & SA_RESETHAND), !!(o.sa_flags & SA_SIGINFO)); }
static int isblocked(int s) { sigset_t m; sigprocmask(SIG_BLOCK, NULL, &m); return sigismember(&m, s); }

int main(void) {
  flags("at start", SIGUSR1);
  R("sigaction KILL", sigaction(SIGKILL, &(struct sigaction){.sa_handler = h}, NULL));
  R("sigaction STOP", sigaction(SIGSTOP, &(struct sigaction){.sa_handler = SIG_IGN}, NULL));
  R("sigaction KILL dfl", sigaction(SIGKILL, &(struct sigaction){.sa_handler = SIG_DFL}, NULL));
  R("query KILL", sigaction(SIGKILL, NULL, &(struct sigaction){0}));
  R("sigaction 0", sigaction(0, NULL, NULL)); R("sigaction 65", sigaction(65, NULL, NULL)); R("sigaction -1", sigaction(-1, NULL, NULL));
  R("sigaction 32", sigaction(32, &(struct sigaction){.sa_handler = h}, NULL));
  R("sigaction nothing", sigaction(SIGHUP, NULL, NULL));
  R("sigaction rtmax", sigaction(SIGRTMAX, &(struct sigaction){.sa_handler = h}, NULL)); runs = 0; raise(SIGRTMAX); SAY("rtmax ran %d", runs);

  set(SIGUSR1, h, SA_RESTART, SIGUSR2);
  struct sigaction old; set(SIGUSR1, h, SA_RESTART, SIGUSR2);
  sigaction(SIGUSR1, &(struct sigaction){.sa_handler = other}, &old);
  SAY("old: %s restart %d mask usr2 %d hup %d", name(old.sa_handler), !!(old.sa_flags & SA_RESTART), sigismember(&old.sa_mask, SIGUSR2), sigismember(&old.sa_mask, SIGHUP));
  sigaction(SIGUSR1, &old, NULL); runs = 0; R("raise", raise(SIGUSR1));
  SAY("ran %d self blocked %d usr2 blocked %d; after: %d %d", runs, blocked_self, blocked_usr2, isblocked(SIGUSR1), isblocked(SIGUSR2));
  struct sigaction full = {.sa_handler = h}; sigfillset(&full.sa_mask); sigaction(SIGHUP, &full, NULL); old = query(SIGHUP);
  SAY("kill in mask %d stop in mask %d", sigismember(&old.sa_mask, SIGKILL), sigismember(&old.sa_mask, SIGSTOP));

  set(SIGUSR1, nest, 0, 0); runs = depth = deepest = 0; raise(SIGUSR1); SAY("raise in handler, deferred: ran %d depth %d", runs, deepest);
  set(SIGUSR1, nest, SA_NODEFER, 0); runs = depth = deepest = 0; raise(SIGUSR1); SAY("nodefer: ran %d depth %d", runs, deepest);
  set(SIGUSR1, nest, SA_NOMASK, 0); runs = depth = deepest = 0; raise(SIGUSR1); SAY("nomask: ran %d depth %d", runs, deepest);
  set(SIGUSR1, h, SA_NODEFER, SIGUSR1); runs = 0; raise(SIGUSR1); SAY("nodefer but in mask: blocked %d", blocked_self);
  set(SIGUSR1, h, SA_NODEFER, SIGUSR2); runs = 0; raise(SIGUSR1); SAY("nodefer keeps mask: self %d usr2 %d", blocked_self, blocked_usr2);

  set(SIGUSR1, h, SA_RESETHAND, 0); runs = 0; raise(SIGUSR1); SAY("resethand: ran %d", runs); flags("after resethand", SIGUSR1);
  set(SIGWINCH, h, SA_ONESHOT, 0); runs = 0; raise(SIGWINCH); raise(SIGWINCH); SAY("oneshot: ran %d", runs); flags("after oneshot", SIGWINCH);

  struct sigaction si; memset(&si, 0, sizeof si); si.sa_sigaction = three; si.sa_flags = SA_SIGINFO; sigaction(SIGUSR1, &si, NULL);
  runs = 0; raise(SIGUSR1); SAY("siginfo: ran %d ok %d", runs, info_ok); old = query(SIGUSR1); SAY("query three %d flag %d", old.sa_sigaction == three, !!(old.sa_flags & SA_SIGINFO));

  /* signal() has BSD meaning: it stays, restarts and blocks itself */
  signal(SIGUSR1, SIG_DFL);
  SAY("signal returns %s", name(signal(SIGUSR1, h)));
  flags("signal", SIGUSR1);
  runs = 0; raise(SIGUSR1); raise(SIGUSR1); SAY("signal: ran %d self blocked %d", runs, blocked_self);
  SAY("signal again returns %s", name(signal(SIGUSR1, SIG_IGN)));
  runs = 0; raise(SIGUSR1); SAY("ignored: ran %d", runs);
  errno = 0; void (*r)(int) = signal(SIGKILL, h); SAY("signal KILL %s %s", name(r), en(errno));
  errno = 0; r = signal(0, h); SAY("signal 0 %s %s", name(r), en(errno));
  errno = 0; r = signal(65, h); SAY("signal 65 %s %s", name(r), en(errno));
  errno = 0; r = signal(SIGUSR1, SIG_ERR); SAY("signal SIG_ERR handler: %s %s", name(r), en(r == SIG_ERR ? errno : 0));

  signal(SIGUSR2, SIG_DFL);
  SAY("bsd_signal returns %s", name(bsd_signal(SIGUSR2, h)));
  flags("bsd_signal", SIGUSR2);
  runs = 0; raise(SIGUSR2); raise(SIGUSR2); SAY("bsd_signal: ran %d", runs);

  signal(SIGINT, SIG_DFL);
  SAY("sigset returns %s", name(sigset(SIGINT, h)));
  flags("sigset", SIGINT);
  runs = 0; raise(SIGINT); SAY("sigset: ran %d blocked in it %d after %d", runs, blocked_self, isblocked(SIGINT));
  R("sighold", sighold(SIGINT)); runs = 0; raise(SIGINT); SAY("held: ran %d blocked %d", runs, isblocked(SIGINT));
  R("sigrelse", sigrelse(SIGINT)); SAY("released: ran %d blocked %d", runs, isblocked(SIGINT));
  SAY("sigset hold returns %s", name(sigset(SIGINT, SIG_HOLD))); SAY("blocked %d handler %s", isblocked(SIGINT), name(query(SIGINT).sa_handler));
  SAY("sigset on held returns %s", name(sigset(SIGINT, other))); SAY("blocked %d handler %s", isblocked(SIGINT), name(query(SIGINT).sa_handler));
  R("sigignore", sigignore(SIGINT)); SAY("handler %s", name(query(SIGINT).sa_handler)); raise(SIGINT);
  R("sighold 0", sighold(0)); R("sigrelse 65", sigrelse(65)); R("sigignore KILL", sigignore(SIGKILL));
  errno = 0; r = sigset(SIGKILL, h); SAY("sigset KILL %s %s", name(r), en(errno));

  signal(SIGHUP, h);
  R("siginterrupt 1", siginterrupt(SIGHUP, 1)); flags("interrupting", SIGHUP);
  R("siginterrupt 0", siginterrupt(SIGHUP, 0)); flags("restarting", SIGHUP);
  R("siginterrupt 0 bad", siginterrupt(0, 1)); R("siginterrupt 65", siginterrupt(65, 1));
  return 0;
}
