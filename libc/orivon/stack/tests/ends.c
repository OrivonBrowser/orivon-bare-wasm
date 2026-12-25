// A program built without fork: its handler hears of the recursion on the alternate stack and ends it.
#include <signal.h>
#include <string.h>
#include <unistd.h>

static char other[1 << 16];

__attribute__((noinline)) static int down(int n) {
  volatile char frame[512];
  frame[n % 512] = 1;
  if (n < 0) return 0;
  return down(n + 1) + frame[n % 512];
}

static void handler(int sig) {
  int here;
  int on_other = (char *)&here >= other && (char *)&here < other + sizeof other;
  const char *line = sig == SIGSEGV && on_other ? "SIGSEGV on the alternate stack\n" : "something else\n";
  write(1, line, strlen(line));
  _exit(7);
}

int main(void) {
  stack_t stack = {.ss_sp = other, .ss_size = sizeof other};
  struct sigaction action = {.sa_handler = handler, .sa_flags = SA_ONSTACK};
  sigaltstack(&stack, NULL);
  sigaction(SIGSEGV, &action, NULL);
  return down(0);
}
