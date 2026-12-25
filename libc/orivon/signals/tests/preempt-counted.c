// build: fork
// env: ORIVON_PREEMPT=1
// A loop that steps a counter only when a handler's flag is up is no counting loop: it takes its signals.
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>

static volatile int flag, other;
static void raise_flag (int s) { (void)s; flag = 1; }

__attribute__((noinline)) static int in_an_if (void)
{
  int got = 0;
  do { if (flag) { flag = 0; got++; } } while (got != 3);
  return got;
}

__attribute__((noinline)) static int set_elsewhere (void)
{
  int got = 0;
  do {
    got++;
    if (!flag) got = 1;
    else flag = 0, other++;
  } while (other != 3);
  return other;
}

int main (void)
{
  struct itimerval every = { { 0, 30000 }, { 0, 30000 } };
  signal (SIGALRM, raise_flag);
  setitimer (ITIMER_REAL, &every, 0);
  printf ("counted in an if %d\n", in_an_if ());
  printf ("set elsewhere %d\n", set_elsewhere ());
  return 0;
}
