// flags: -std=c99 -pedantic-errors
// Headers that a program in strict C, which asks for no POSIX, takes on Linux all the same, <signal.h> before some of them and after others.
// covers: h:aio.h h:ucontext.h h:sys/pidfd.h h:signal.h h:linux/gsmmux.h h:linux/if_bonding.h
#undef _GNU_SOURCE
#undef _DEFAULT_SOURCE
#include <signal.h>
#include <aio.h>
#include <ucontext.h>
#include <sys/pidfd.h>
#include <linux/gsmmux.h>
#include <linux/if_bonding.h>
#include <stdio.h>

static ucontext_t here;

int main(void) {
  struct aiocb one = {0};
  siginfo_t told = {0};
  volatile int times = 0;
  one.aio_sigevent.sigev_notify = SIGEV_NONE;
  one.aio_fildes = -1;
  told.si_signo = 7;
  getcontext(&here);
  if (times++ == 0) setcontext(&here);
  printf("%d %d %d %d\n", times, told.si_signo, one.aio_sigevent.sigev_notify == SIGEV_NONE, aio_error(&one));
  printf("%d %d\n", (int)sizeof ((struct ifslave *)0)->slave_name, (int)sizeof ((struct gsm_netconfig *)0)->if_name);
  return 0;
}
