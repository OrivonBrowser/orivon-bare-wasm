// covers: f:abort f:raise f:kill f:waitpid
// build: fork
// A program that a signal ends says nothing: its stderr has what it wrote before, and who waits for it hears of the signal.
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void again(int sig) { signal(sig, SIG_DFL); raise(sig); }
static void nothing(int sig) { (void)sig; }

static void wait_for(int sig) {
  sigset_t one, before;
  sigemptyset(&one);
  sigaddset(&one, sig);
  sigprocmask(SIG_BLOCK, &one, &before);
  write(1, "r", 1);
  // Blocked while another process sends it, and taken as it is let in.
  for (sigset_t held; sigpending(&held), !sigismember(&held, sig);) usleep(2000);
  sigprocmask(SIG_SETMASK, &before, 0);
}

static void *thread(void *how) {
  if (how) abort();
  raise(SIGTERM);
  return 0;
}

static void end(int way) {
  pthread_t t;
  switch (way) {
    case 0: abort();
    case 1: raise(SIGTERM); break;
    case 2: kill(getpid(), SIGQUIT); break;
    case 3: wait_for(SIGTERM); break;
    case 4: wait_for(SIGUSR1); break;
    case 5: wait_for(SIGSEGV); break;
    case 6: signal(SIGHUP, again); raise(SIGHUP); break;
    case 7: { sigset_t all; sigfillset(&all); sigprocmask(SIG_BLOCK, &all, 0); signal(SIGABRT, nothing); abort(); }
    case 8: pthread_create(&t, 0, thread, 0); pthread_join(t, 0); break;
    case 9: pthread_create(&t, 0, thread, &t); pthread_join(t, 0); break;
    case 10: alarm(1); for (;;) pause();
    case 11: wait_for(SIGKILL); break;
    case 12: { int ends[2]; pipe(ends); close(ends[0]); write(ends[1], "x", 1); break; }
  }
  _exit(99);
}

int main(void) {
  static const int sent[] = { [3] = SIGTERM, [4] = SIGUSR1, [5] = SIGSEGV, [11] = SIGKILL, [12] = 0 };
  setvbuf(stdout, 0, _IONBF, 0);
  for (int way = 0; way < 13; way++) {
    int out[2], err[2], status;
    pipe(out);
    pipe(err);
    pid_t child = fork();
    if (child == 0) {
      dup2(out[1], 1); dup2(err[1], 2);
      close(out[0]); close(out[1]); close(err[0]); close(err[1]);
      write(2, "mine\n", 5);
      end(way);
    }
    close(out[1]);
    close(err[1]);
    char byte, said[4096];
    if (sent[way] && read(out[0], &byte, 1) == 1) kill(child, sent[way]);
    size_t length = 0;
    for (ssize_t n; (n = read(err[0], said + length, sizeof said - 1 - length)) > 0;) length += n;
    said[length] = 0;
    waitpid(child, &status, 0);
    if (WIFSIGNALED(status)) printf("%d ended by %s, stderr \"%.*s\" of %zu\n", way, strsignal(WTERMSIG(status)), (int)strcspn(said, "\n"), said, length);
    else printf("%d ended with %d\n", way, WEXITSTATUS(status));
    close(out[0]);
    close(err[0]);
  }
  return 0;
}
