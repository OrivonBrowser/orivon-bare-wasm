// build: fork
// env: ORIVON_PREEMPT=1
// A fork and a longjmp out of a function called through a pointer of another type.
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static jmp_buf back;
static int forks(int depth) {
  pid_t child = fork();
  if (child == 0) _exit(20 + depth);
  int status;
  waitpid(child, &status, 0);
  return WEXITSTATUS(status);
}
static void leaves(int value) { longjmp(back, value); }

int main(void) {
  int (*volatile forked)(int, int) = (int (*)(int, int))forks;
  printf("forked %d\n", forked(1, 2));
  printf("again %d\n", forked(3, 4));
  int (*volatile left)(int, int) = (int (*)(int, int))leaves;
  int value = setjmp(back);
  if (!value) left(5, 6);
  printf("left with %d\n", value);
  return 0;
}
