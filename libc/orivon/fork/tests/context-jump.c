// build: fork
// env: ORIVON_PREEMPT=1
// limit: 30
// A handler that leaves a computing loop by siglongjmp, inside a context made by makecontext: the jump lands, the
// context goes on and switches back.
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <ucontext.h>
#include <unistd.h>

static ucontext_t first, other;
static sigjmp_buf back;
static char stack[65536];
static volatile unsigned long spins;

static void handler(int sig) { siglongjmp(back, 1); }

static void run(void) {
  for (int round = 0; round < 3; round++) {
    if (!sigsetjmp(back, 1)) {
      struct itimerval once = {.it_value = {0, 100000}};
      setitimer(ITIMER_REAL, &once, 0);
      for (;;) spins++;
    }
    printf("jumped, round %d\n", round);
    swapcontext(&other, &first);
  }
  printf("done in the context\n");
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  signal(SIGALRM, handler);
  getcontext(&other);
  other.uc_stack.ss_sp = stack;
  other.uc_stack.ss_size = sizeof stack;
  other.uc_link = &first;
  makecontext(&other, run, 0);
  for (int round = 0; round < 3; round++) {
    swapcontext(&first, &other);
    printf("back in main, round %d\n", round);
  }
  swapcontext(&first, &other);
  printf("end\n");
  return 0;
}
