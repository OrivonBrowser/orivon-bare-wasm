// covers: h:ucontext.h
// build: fork
// linux: no, a context of another thread goes on there
// A context is among the stacks of the thread it was left in: another thread is refused it with EINVAL, and never given one of its own in its place.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

static ucontext_t home, away, taken, other_home, other_away;
static int steps;
static void task(void) { for (;;) { steps++; swapcontext(&away, &home); } }
static void second(void) { for (;;) { steps += 100; swapcontext(&other_away, &other_home); } }

static void make(ucontext_t *context, void (*function)(void)) {
  getcontext(context);
  context->uc_stack.ss_sp = malloc(65536);
  context->uc_stack.ss_size = 65536;
  context->uc_link = 0;
  makecontext(context, function, 0);
}

static void refused(const char *what, int result) { printf("%s %d %s\n", what, result, errno == EINVAL ? "EINVAL" : strerror(errno)); }

static void *thread(void *unused) {
  // One of its own, which has the number the first thread's has there.
  make(&other_away, second);
  swapcontext(&other_home, &other_away);
  printf("its own %d\n", steps);
  ucontext_t here;
  errno = 0; refused("a left one", swapcontext(&here, &away));
  errno = 0; refused("the first of a thread", swapcontext(&here, &home));
  errno = 0; refused("a taken one", setcontext(&taken));
  printf("nothing ran %d\n", steps);
  swapcontext(&other_home, &other_away);
  printf("its own again %d\n", steps);
  return unused;
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  make(&away, task);
  swapcontext(&home, &away);
  printf("first %d\n", steps);
  getcontext(&taken);
  pthread_t t;
  pthread_create(&t, 0, thread, 0);
  pthread_join(t, 0);
  swapcontext(&home, &away);
  printf("goes on %d\n", steps);
  return 0;
}
