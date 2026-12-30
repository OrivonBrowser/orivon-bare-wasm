// F_SETSIG: the signal asked for, with the descriptor and what it is ready for in siginfo.
// covers: f:fcntl o:O_ASYNC
#include "t.h"
#include <signal.h>

static volatile int got, sig_seen, band_in, fd_seen;
static void on_info(int s, siginfo_t *i, void *u) { got++; sig_seen = s; band_in = (i->si_band & 0x1 /*POLLIN*/) != 0; fd_seen = i->si_fd; }
static void wait_some(void) { for (int i = 0; i < 200 && !got; i++) usleep(2000); }

int main(void) {
  // F_SETSIG sends another signal and says which descriptor.
  struct sigaction a = {0};
  a.sa_sigaction = on_info;
  a.sa_flags = SA_SIGINFO;
  sigaction(SIGRTMIN, &a, 0);
  int p[2];
  pipe(p);
  got = 0;
  fcntl(p[0], F_SETOWN, getpid());
  CK("F_SETSIG", fcntl(p[0], F_SETSIG, SIGRTMIN));
  CK("F_GETSIG", fcntl(p[0], F_GETSIG) == SIGRTMIN);
  fcntl(p[0], F_SETFL, O_ASYNC);
  write(p[1], "q", 1);
  wait_some();
  printf("rt signal %d, fd %d, readable %d\n", sig_seen == SIGRTMIN, fd_seen == p[0], band_in);
  return 0;
}
