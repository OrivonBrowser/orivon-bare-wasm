// makecontext given other arguments than the function declares.
#include <stdio.h>
#include <ucontext.h>

static ucontext_t back, there;
static void one(int a) { printf("one of three: %d\n", a); }
static int answers(int a, int b) { printf("answers: %d %d\n", a, b); return 4; }
static void exact(int a, int b) { printf("exact: %d %d\n", a, b); }

static void run(void (*function)(void), int count, int a, int b, int c) {
  static char stack[1 << 16];
  getcontext(&there);
  there.uc_stack.ss_sp = stack;
  there.uc_stack.ss_size = sizeof stack;
  there.uc_link = &back;
  makecontext(&there, function, count, a, b, c);
  swapcontext(&back, &there);
}

int main(void) {
  run((void (*)(void))one, 3, 1, 2, 3);
  run((void (*)(void))answers, 2, 5, 6, 0);
  run((void (*)(void))exact, 2, 7, 8, 0);
  return 0;
}
