// swapcontext in one stack: a jump to a context of getcontext's, and back to the place that was left, once and in turns,
// from another stack too, with its signal mask and each argument evaluated once.
// covers: f:swapcontext f:setcontext f:getcontext h:ucontext.h
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>

static ucontext_t here, old, task, first, second;
static char stack[65536] __attribute__((aligned(16)));
static volatile int went;

static int blocked(int sig) {
  sigset_t now;
  sigprocmask(SIG_SETMASK, 0, &now);
  return sigismember(&now, sig);
}

static void within(void) {
  sigset_t usr1;
  sigemptyset(&usr1);
  sigaddset(&usr1, SIGUSR1);
  went = 0;
  getcontext(&here);
  if (went++ == 0) {
    sigprocmask(SIG_BLOCK, &usr1, 0);
    int answer = swapcontext(&old, &here);
    printf("came back: %d, SIGUSR1 blocked %d\n", answer, blocked(SIGUSR1));
    sigprocmask(SIG_UNBLOCK, &usr1, 0);
    return;
  }
  printf("jumped to the first place, SIGUSR1 blocked %d\n", blocked(SIGUSR1));
  errno = 0;
  setcontext(&old);
  printf("not reached: %s\n", strerror(errno));
}

/* glibc's own test of the pair: the place left is gone to again from the place jumped to, by swapcontext as well. */
static void turns(void) {
  volatile int round = 0;
  getcontext(&first);
  if (round < 3) {
    round++;
    swapcontext(&second, &first);
    printf("turn back in round %d\n", round);
    if (round < 6) {
      round++;
      setcontext(&second);
    }
    return;
  }
  printf("three in\n");
  setcontext(&second);
}

/* The place left is come back to from another stack, after its own stack went elsewhere. */
static ucontext_t main_one, main_two;
static void other(void) {
  printf("on the other stack\n");
  setcontext(&main_one);
}

static void across(void) {
  went = 0;
  getcontext(&task);
  task.uc_stack.ss_sp = stack;
  task.uc_stack.ss_size = sizeof stack;
  task.uc_link = 0;
  makecontext(&task, other, 0);
  getcontext(&here);
  if (went++ == 0) {
    swapcontext(&main_one, &here);
    printf("the first place left, from the other stack\n");
    return;
  }
  swapcontext(&main_two, &task);
  printf("not reached: the second place\n");
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  within();
  turns();
  across();
  static ucontext_t some[4];
  int i = 0;
  volatile int calls = 0;
  getcontext(&here);
  if (calls++ == 0) {
    printf("%d", swapcontext(&some[i++], &here));
    printf(" one argument evaluated %d time\n", i);
    return 0;
  }
  setcontext(&some[0]);
  return 1;
}
