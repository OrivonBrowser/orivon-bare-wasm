// build: fork
// A recursion that never ends is SIGSEGV, in the first thread and in another: it kills the program, a handler on an
// alternate stack hears of it, and one may leave by siglongjmp and go on.
// covers: f:siglongjmp
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// A table the program keeps: a stack that ran into the data would change it.
static unsigned table[4096];
static sigjmp_buf back;
static volatile int leave;
static char other[1 << 16];

__attribute__((noinline)) static int down(int n) {
  volatile char frame[512];
  frame[n % 512] = 1;
  if (n < 0) return 0;
  return down(n + 1) + frame[n % 512];
}

static void handler(int sig, siginfo_t *info, void *context) {
  (void)context;
  int here;
  int on_other = (char *)&here >= other && (char *)&here < other + sizeof other;
  if (leave) siglongjmp(back, on_other ? 1 : 2);
  char line[64];
  int length = snprintf(line, sizeof line, "handler: signal %d, alternate stack %d\n", sig == info->si_signo ? sig : -1, on_other);
  write(1, line, length);
  _exit(7);
}

static void handle(void) {
  stack_t stack = {.ss_sp = other, .ss_size = sizeof other};
  struct sigaction action = {.sa_sigaction = handler, .sa_flags = SA_SIGINFO | SA_ONSTACK};
  sigaltstack(&stack, NULL);
  sigaction(SIGSEGV, &action, NULL);
}

static int intact(void) {
  for (unsigned i = 0; i < 4096; i++)
    if (table[i] != i * 3) return 0;
  return 1;
}

static void *thread(void *unused) {
  down(0);
  return unused;
}

static void in_child(const char *name, void (*run)(void)) {
  pid_t child = fork();
  if (child == 0) {
    run();
    _exit(0);
  }
  int status = 0;
  waitpid(child, &status, 0);
  if (WIFSIGNALED(status)) printf("%s: signal %d\n", name, WTERMSIG(status));
  else printf("%s: exit %d\n", name, WEXITSTATUS(status));
}

static void plain(void) { down(0); }
static void handled(void) {
  handle();
  down(0);
}
static void in_thread(void) {
  pthread_t t;
  pthread_create(&t, NULL, thread, NULL);
  pthread_join(t, NULL);
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  for (unsigned i = 0; i < 4096; i++) table[i] = i * 3;
  in_child("no handler", plain);
  in_child("handler", handled);
  in_child("in a thread", in_thread);
  handle();
  leave = 1;
  for (int round = 1; round <= 3; round++) {
    int how = sigsetjmp(back, 1);
    if (how == 0) down(0);
    printf("round %d: back by %d, data intact %d\n", round, how, intact());
  }
  return 0;
}
