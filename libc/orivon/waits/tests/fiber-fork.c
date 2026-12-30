// build: fork
// fork and vfork inside a context made by makecontext: the child goes on in that context, can switch to the contexts that
// were waiting and to new ones, and fork again; the parent's are as before.
// covers: f:execlp f:getpid
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>
static ucontext_t home, first, second, extra;
static char stacks[3][1 << 17];
static int steps, extras;
static int reap(pid_t pid) { int status = 0; waitpid(pid, &status, 0); return WIFEXITED(status) ? WEXITSTATUS(status) : -1; }
static void make(ucontext_t *c, int n, void (*fn)(void), ucontext_t *link) {
  getcontext(c); c->uc_stack.ss_sp = stacks[n]; c->uc_stack.ss_size = sizeof stacks[n]; c->uc_link = link; makecontext(c, fn, 0);
}
static void extra_body(void) { extras++; }
static void second_body(void) {
  int kept = 40;
  for (;;) { steps++; kept++; printf("  second ran, kept %d\n", kept); fflush(stdout); swapcontext(&second, &first); }
}
static void first_body(void) {
  volatile char local[16] = "local of first";
  swapcontext(&first, &second);
  fflush(stdout);
  pid_t pid = fork();
  if (!pid) {
    printf("child in the context: %s, steps %d\n", local, steps);
    swapcontext(&first, &second);
    make(&extra, 2, extra_body, &first); swapcontext(&first, &extra);
    printf("child: a new context ran %d\n", extras); fflush(stdout);
    pid_t inner = fork();
    if (!inner) { swapcontext(&first, &second); printf("grandchild: steps %d\n", steps); fflush(stdout); _exit(5); }
    printf("child: grandchild %d\n", reap(inner)); fflush(stdout);
    swapcontext(&first, &home);
    printf("child: back from home\n"); fflush(stdout);
    _exit(6);
  }
  printf("parent: child ended %d, steps %d\n", reap(pid), steps); fflush(stdout);
  pid = vfork();
  if (!pid) { execlp("sh", "sh", "-c", "exit 9", (char *)0); _exit(127); }
  printf("parent: vfork and exec %d, %s\n", reap(pid), local); fflush(stdout);
  pid = vfork();
  if (!pid) _exit(4);
  printf("parent: vfork and exit %d\n", reap(pid)); fflush(stdout);
  swapcontext(&first, &second);
  swapcontext(&first, &home);
}
int main(void) {
  int mark = 11;
  make(&first, 0, first_body, &home);
  make(&second, 1, second_body, &home);
  swapcontext(&home, &first);
  if (steps && mark == 11 && getpid() > 0) printf("main: context returned here, steps %d\n", steps);
  fflush(stdout);
  // A child of main itself, with contexts waiting.
  pid_t pid = fork();
  if (!pid) { swapcontext(&home, &second); _exit(0); }
  printf("main: child ended %d\n", reap(pid));
  return 0;
}
