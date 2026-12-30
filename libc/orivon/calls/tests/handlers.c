// Signal handlers declared with another type than the one they are registered as.
// covers: f:sigaction f:sigaltstack f:signal
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static volatile sig_atomic_t seen;
static void none() { seen = 1; }
static int answers(int sig) { seen = sig == SIGUSR1; return 7; }
static void plain(int sig) { seen = sig == SIGUSR1; }
static void three(int sig, siginfo_t *si, void *context) { seen = sig == SIGUSR1; }
static void two(int sig, int code) { seen = sig == SIGUSR1; }
static int none_answers() { seen = 1; return 1; }
static long long wide(long long sig) { seen = (int)sig == SIGUSR1; return sig; }

static void by_signal(const char *name, void (*handler)(int)) {
  seen = 0;
  if (signal(SIGUSR1, handler) == SIG_ERR) exit(1);
  raise(SIGUSR1);
  raise(SIGUSR1);
  printf("signal %s: %d\n", name, (int)seen);
}

static void by_action(const char *name, void (*handler)(void), int flags) {
  struct sigaction action = {0};
  action.sa_handler = (void (*)(int))handler;
  action.sa_flags = flags;
  sigemptyset(&action.sa_mask);
  seen = 0;
  if (sigaction(SIGUSR1, &action, 0)) exit(1);
  raise(SIGUSR1);
  printf("sigaction %s: %d\n", name, (int)seen);
}

int main(void) {
  by_signal("void f()", (void (*)(int))none);
  by_signal("int f(int)", (void (*)(int))answers);
  by_signal("int f()", (void (*)(int))none_answers);
  by_signal("f(int, int)", (void (*)(int))two);
  by_signal("f(int, siginfo_t *, void *)", (void (*)(int))three);
  by_action("void f(int) with SA_SIGINFO", (void (*)(void))plain, SA_SIGINFO);
  by_action("int f(int) with SA_SIGINFO", (void (*)(void))answers, SA_SIGINFO);
  by_action("void f() with SA_SIGINFO", (void (*)(void))none, SA_SIGINFO);
  by_action("three without SA_SIGINFO", (void (*)(void))three, 0);
  static char other[1 << 16];
  stack_t stack = {.ss_sp = other, .ss_size = sizeof other};
  if (sigaltstack(&stack, 0)) exit(1);
  by_action("int f(int) on the other stack", (void (*)(void))answers, SA_ONSTACK);
  by_action("void f() on the other stack", (void (*)(void))none, SA_ONSTACK | SA_SIGINFO);
  return 0;
}
