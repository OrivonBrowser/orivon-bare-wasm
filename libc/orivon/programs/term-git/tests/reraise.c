// build: fork
// What git and others do on a fatal signal: the handler puts the default back and raises the signal again, so that
// whoever waits sees the signal.
// covers: f:fork f:raise f:signal
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static int sig_now;
static void (*old)(int);

static void again (int sig) {
  puts("handler");
  fflush(stdout);
  signal(sig, SIG_DFL);
  raise(sig);
  puts("after raise");
  fflush(stdout);
}

static void sigaction_again (int sig) {
  struct sigaction sa = { 0 };
  sa.sa_handler = SIG_DFL;
  sigaction(sig, &sa, 0);
  kill(getpid(), sig);
}

static void one (int sig) { puts("one"); fflush(stdout); signal(sig, SIG_DFL); raise(sig); }
static void two (int sig) { puts("two"); fflush(stdout); signal(sig, one); raise(sig); }

static void run (const char *name, int sig, void (*handler)(int)) {
  if (fork() == 0) {
    signal(sig, handler);
    raise(sig);
    puts("lived");
    fflush(stdout);
    _exit(3);
  }
  int status = 0;
  wait(&status);
  if (WIFSIGNALED(status)) printf("%s %d: signal %d\n", name, sig, WTERMSIG(status));
  else printf("%s %d: exit %d\n", name, sig, WEXITSTATUS(status));
  fflush(stdout);
}

int main (void) {
  int sigs[] = { SIGTERM, SIGINT, SIGHUP, SIGPIPE, SIGQUIT, SIGUSR1 };
  for (int i = 0; i < 6; i++) run("signal", sigs[i], again);
  run("sigaction", SIGTERM, sigaction_again);
  run("chain", SIGTERM, two);
  run("default", SIGTERM, SIG_DFL);
  return 0;
}
