// What comes with a signal is what its sender sent, also after one of the same number was taken by a plain handler.
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t plain, code, value;
static void count (int s) { (void)s; plain++; }
static void with_info (int s, siginfo_t *si, void *u) { (void)s; (void)u; code = si->si_code == SI_QUEUE; value = si->si_value.sival_int; }

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  for (int round = 0; round < 3; round++) {
    signal (SIGUSR1, count);
    kill (getpid (), SIGUSR1);
    usleep (1000);
    struct sigaction act;
    memset (&act, 0, sizeof act);
    act.sa_sigaction = with_info;
    act.sa_flags = SA_SIGINFO;
    sigaction (SIGUSR1, &act, 0);
    union sigval sent = { .sival_int = 42 + round };
    sigqueue (getpid (), SIGUSR1, sent);
    usleep (1000);
    printf ("plain %d queued %d value %d\n", (int)plain, (int)code, (int)value);
  }
  return 0;
}
