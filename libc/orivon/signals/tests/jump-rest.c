// build: fork
// Two signals unblocked at once, the first handler of which leaves by siglongjmp: the other handler still runs.
// covers: f:sigprocmask f:sigsetjmp
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static sigjmp_buf out;
static volatile sig_atomic_t first, second;
static void jump (int s) { (void)s; first++; siglongjmp (out, 1); }
static void other (int s) { (void)s; second++; }

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  sigset_t both;
  sigemptyset (&both);
  sigaddset (&both, SIGUSR1);
  sigaddset (&both, SIGUSR2);
  signal (SIGUSR1, jump);
  signal (SIGUSR2, other);
  for (int round = 0; round < 3; round++) {
    sigprocmask (SIG_BLOCK, &both, 0);
    kill (getpid (), SIGUSR1);
    kill (getpid (), SIGUSR2);
    if (!sigsetjmp (out, 1)) sigprocmask (SIG_UNBLOCK, &both, 0);
    sigprocmask (SIG_UNBLOCK, &both, 0);
    usleep (1000);
    printf ("round %d: first %d second %d\n", round, (int)first, (int)second);
  }
  return 0;
}
