// build: fork
// getcontext, setcontext, makecontext, swapcontext: coroutines on stacks the program gives, uc_link, arguments, signal
// masks, a jump back, many switches, and threads.
// covers: f:sigismember
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

#define STACK (64 * 1024)

static ucontext_t main_context, ping_context, pong_context;
static char *stacks[3];
static int rounds;

static void make(ucontext_t *context, char *stack, ucontext_t *link, void (*function)(), int argc, int a, int b) {
  getcontext(context);
  context->uc_stack.ss_sp = stack;
  context->uc_stack.ss_size = STACK;
  context->uc_link = link;
  makecontext(context, function, argc, a, b);
}

static void ping(int a, int b) {
  int local[8] = { a, b };
  printf("ping begins with %d %d, on its own stack: %d\n", a, b, (char *)local >= stacks[0] && (char *)local < stacks[0] + STACK);
  for (int i = 0; i < 3; i++) {
    printf("ping %d\n", i);
    swapcontext(&ping_context, &pong_context);
  }
  printf("ping ends, locals kept: %d\n", local[0] + local[1]);
}

static void pong(void) {
  for (int i = 0;; i++) {
    printf("pong %d\n", i);
    swapcontext(&pong_context, &ping_context);
  }
}

static ucontext_t counting;
static void counter(void) {
  for (;;) {
    rounds++;
    swapcontext(&counting, &main_context);
  }
}

static sigset_t masked;
static void mask_check(void) {
  sigset_t now;
  sigprocmask(SIG_SETMASK, 0, &now);
  printf("mask of the new context: %d\n", sigismember(&now, SIGUSR1));
}

static void *in_thread(void *unused) {
  ucontext_t back, task;
  static char stack[STACK];
  volatile int done = 0;
  getcontext(&task);
  task.uc_stack.ss_sp = stack;
  task.uc_stack.ss_size = STACK;
  task.uc_link = &back;
  makecontext(&task, mask_check, 0);
  getcontext(&back);
  if (!done) { done = 1; swapcontext(&back, &task); }
  return 0;
}

static void jump_from_inside(void) { setcontext(&main_context); }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  for (int i = 0; i < 3; i++) stacks[i] = malloc(STACK);

  volatile int again = 0;
  getcontext(&main_context);
  if (again < 3) { again++; setcontext(&main_context); }
  printf("came back %d times\n", again);

  make(&ping_context, stacks[0], &main_context, (void (*)())ping, 2, 20, 22);
  make(&pong_context, stacks[1], 0, pong, 0, 0, 0);
  swapcontext(&main_context, &ping_context);
  printf("back in main after uc_link\n");

  make(&counting, stacks[2], 0, counter, 0, 0, 0);
  for (int i = 0; i < 1000; i++) swapcontext(&main_context, &counting);
  printf("switched %d times\n", rounds);

  sigemptyset(&masked);
  sigaddset(&masked, SIGUSR1);
  ucontext_t task;
  make(&task, stacks[2], &main_context, mask_check, 0, 0, 0);
  task.uc_sigmask = masked;
  swapcontext(&main_context, &task);
  sigset_t now;
  sigprocmask(SIG_SETMASK, 0, &now);
  printf("mask back in main: %d\n", sigismember(&now, SIGUSR1));

  volatile int jumped = 0;
  make(&task, stacks[2], 0, jump_from_inside, 0, 0, 0);
  getcontext(&main_context);
  if (!jumped) { jumped = 1; setcontext(&task); }
  printf("jumped out of a made context: %d\n", jumped);

  pthread_t thread;
  pthread_create(&thread, 0, in_thread, 0);
  pthread_join(thread, 0);
  return 0;
}
