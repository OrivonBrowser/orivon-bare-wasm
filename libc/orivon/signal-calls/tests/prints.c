// psignal(3) and psiginfo(3) write a line about a signal to standard error.
// covers: f:psignal f:psiginfo
#include <fcntl.h>
#include "t.h"

static char buf[512];
static const char *caught(void (*f)(void)) {
  int p[2], keep = dup(2); pipe(p); dup2(p[1], 2); f(); fflush(stderr); dup2(keep, 2); close(keep); close(p[1]);
  int n = 0, r; while ((r = read(p[0], buf + n, sizeof buf - 1 - n)) > 0) n += r; buf[n] = 0; close(p[0]); return buf;
}
static int sig; static const char *pre; static siginfo_t si;
static void a(void) { psignal(sig, pre); }
static void b(void) { psiginfo(&si, pre); }

int main(void) {
  static const int sigs[] = {1,2,3,4,6,9,10,11,13,14,15,18,19,20,28,31};
  for (int i = 0; i < 16; i++) {
    sig = sigs[i]; pre = "who"; printf("%s", caught(a));
    memset(&si, 0, sizeof si); si.si_signo = sig; si.si_code = SI_USER;
    const char *o = caught(b);
    SAY("psiginfo %d: prefix %d name %d one line %d", sig, !strncmp(o, "who: ", 5), !!strstr(o, strsignal(sig)), strchr(o, '\n') == o + strlen(o) - 1);
  }
  sig = SIGINT; pre = NULL; printf("%s", caught(a)); pre = ""; printf("%s", caught(a));
  si.si_signo = SIGINT; pre = NULL; SAY("psiginfo no prefix: starts with name %d", !strncmp(caught(b), strsignal(SIGINT), strlen(strsignal(SIGINT))));
  return 0;
}
