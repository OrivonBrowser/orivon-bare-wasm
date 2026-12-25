// build: fork
// setjmp and longjmp inside a context made by makecontext, which runs on the stack the program gave it.
#include <setjmp.h>
#include <stdio.h>
#include <ucontext.h>

static ucontext_t back, task;
static char stack[65536];

static void jumps(void) {
  jmp_buf here;
  volatile int times = 0;
  if (setjmp(here) < 3) {
    times++;
    printf("jump %d\n", times);
    swapcontext(&task, &back);
    longjmp(here, times);
  }
  printf("done after %d\n", times);
}

int main(void) {
  getcontext(&task);
  task.uc_stack.ss_sp = stack;
  task.uc_stack.ss_size = sizeof stack;
  task.uc_link = &back;
  makecontext(&task, jumps, 0);
  for (int i = 0; i < 4; i++) {
    swapcontext(&back, &task);
    printf("back %d\n", i);
  }
  return 0;
}
