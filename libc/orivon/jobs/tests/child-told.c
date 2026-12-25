// build: fork
// What SIGCHLD says when a child stops and goes on.
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

static volatile int code, status, from;
static void told (int s, siginfo_t *info, void *context)
{
  code = info->si_code;
  status = info->si_status;
  from = info->si_pid;
}

int main (void)
{
  struct sigaction act = { .sa_sigaction = told, .sa_flags = SA_SIGINFO };
  sigaction (SIGCHLD, &act, NULL);
  pid_t child = fork ();
  if (!child) for (;;) usleep (1000);
  const int sent[2] = { SIGSTOP, SIGCONT }, wanted[2] = { CLD_STOPPED, CLD_CONTINUED };
  for (int i = 0; i < 2; i++) {
    code = 0;
    kill (child, sent[i]);
    for (int tries = 0; !code && tries < 3000; tries++) usleep (1000);
    printf ("told %d %d %d\n", code == wanted[i], status == sent[i], from == child);
    fflush (stdout);
  }
  kill (child, SIGKILL);
  wait (NULL);
  return 0;
}
