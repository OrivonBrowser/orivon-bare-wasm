// An alternate signal stack on the heap, above the program's own stack: a handler leaves it by siglongjmp, many times, or
// forks, in the first thread and in another.
// build: fork
// limit: 60
// covers: f:sigaltstack f:siglongjmp f:sigsetjmp o:SA_ONSTACK
#define _GNU_SOURCE
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define ROOM 65536

static unsigned table_before[2048] = {1};
static char *alternate;
static unsigned table_after[2048] = {1};
static unsigned zeroes[2048];
static sigjmp_buf back;
static volatile sig_atomic_t forks;

static int __attribute__((noinline)) deep(int left, volatile int *sink) {
  volatile int held[8];
  for (int i = 0; i < 8; i++) held[i] = left + i + *sink;
  if (left) {
    int got = deep(left - 1, sink);
    return got + held[3];
  }
  if (forks) {
    pid_t pid = fork();
    if (pid == 0) _exit(7);
    int status = 0;
    waitpid(pid, &status, 0);
    return pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 7;
  }
  siglongjmp(back, 1);
}

static volatile int result;
static volatile int zero;

static void handler(int sig) { result = deep(30, &zero); }

static void check(const char *where) {
  int wrong = 0;
  for (int i = 1; i < 2048; i++) wrong += table_before[i] != (unsigned)i || table_after[i] != (unsigned)~i || zeroes[i] != 0;
  printf("%s: static data %s\n", where, wrong ? "was written over" : "as it was");
}

static void *run(void *arg) {
  const char *where = arg;
  stack_t stack = {.ss_sp = alternate, .ss_size = ROOM}, old;
  if (sigaltstack(&stack, &old)) { printf("%s: no alternate stack\n", where); return 0; }
  volatile int round = 0;
  forks = 0;
  if (sigsetjmp(back, 1) == 0) raise(SIGUSR1);
  else printf("%s: jumped out of the handler\n", where);
  check(where);
  volatile int jumps = 0;
  sigsetjmp(back, 1);
  if (jumps < 40) {
    jumps++;
    raise(SIGUSR1);
  }
  printf("%s: %d jumps\n", where, jumps);
  forks = 1;
  result = 0;
  raise(SIGUSR1);
  printf("%s: fork in the handler %s\n", where, result > 0 ? "worked" : "failed");
  check(where);
  stack.ss_flags = SS_DISABLE;
  sigaltstack(&stack, 0);
  return 0;
}

int main(void) {
  alternate = malloc(ROOM);
  setvbuf(stdout, 0, _IOLBF, 0);
  for (int i = 1; i < 2048; i++) table_before[i] = i, table_after[i] = ~i;
  struct sigaction a = {.sa_handler = handler, .sa_flags = SA_ONSTACK};
  sigaction(SIGUSR1, &a, 0);
  run("first thread");
  pthread_t t;
  pthread_create(&t, 0, run, "another thread");
  pthread_join(t, 0);
  return 0;
}
