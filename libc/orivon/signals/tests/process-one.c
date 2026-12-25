// Process 1 is there and is another user's.
// needs: init
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static void show (const char *name, int r) { printf ("%s %d %d\n", name, r, errno == EPERM); errno = 0; }

int main (void)
{
  show ("asked about", kill (1, 0));
  show ("signalled", kill (1, SIGTERM));
  show ("queued", sigqueue (1, SIGTERM, (union sigval){ 0 }));
  struct sched_param p = { 0 };
  show ("scheduled", sched_setscheduler (1, SCHED_OTHER, &p));
  return 0;
}
