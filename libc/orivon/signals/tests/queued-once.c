// Real-time signals sent while the handler of one of them runs: each runs it once, with what was sent.
// covers: f:write
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#define SENT 400
static volatile int ran, odd;
static void one (int s, siginfo_t *info, void *context)
{
  if (info->si_code != SI_QUEUE || info->si_value.sival_int != 7) odd++;
  ran++;
  if (write (1, "", 0) < 0) odd++;
}

static void *send (void *unused)
{
  for (int i = 0; i < SENT; i++) {
    sigqueue (getpid (), SIGRTMIN, (union sigval){ .sival_int = 7 });
    if (i % 3 == 0) usleep (100);
  }
  return NULL;
}

int main (void)
{
  struct sigaction act = { .sa_sigaction = one, .sa_flags = SA_SIGINFO | SA_RESTART };
  sigaction (SIGRTMIN, &act, NULL);
  pthread_t thread;
  pthread_create (&thread, NULL, send, NULL);
  while (ran < SENT) usleep (1000);
  pthread_join (thread, NULL);
  for (int i = 0; i < 20; i++) usleep (1000);
  printf ("ran %d of %d, without what was sent %d\n", ran, SENT, odd);
  return 0;
}
