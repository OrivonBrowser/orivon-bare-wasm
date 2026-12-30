// The signals a program's own instructions raise: SIGFPE, SIGILL, SIGSEGV, SIGABRT (signal(7), abort(3), assert(3)).
// build: fork
// covers: o:SIGABRT o:SIGFPE o:SIGILL o:SIGSEGV f:sigaction
#include <assert.h>
#include <setjmp.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "t.h"

static volatile int zero; static volatile long sink;
static sigjmp_buf sj;
static void say(int s) { char b[32]; int n = snprintf(b, sizeof b, "handler %d\n", s); write(1, b, n); }
static void leave(int s) { say(s); _exit(21); }
static void back(int s) { say(s); }
static void jump(int s) { siglongjmp(sj, 1); }

static void div0(void) { sink = 100 / zero; }
static void illegal(void) { __builtin_trap(); }
static int recurse(int n) { volatile char pad[4096]; pad[n % 4096] = n; return n == -1 ? 0 : recurse(n + 1) + pad[0]; }
static void overflow(void) { sink = recurse(0); }
static void ab(void) { abort(); }
static void as(void) { assert(zero == 1); }

static void run(const char *what, void (*f)(void), int sig, void (*h)(int), int block) {
  fflush(stdout);
  pid_t c = fork();
  if (c == 0) {
    if (h) signal(sig, h);
    if (block) { sigset_t s; sigemptyset(&s); sigaddset(&s, sig); sigprocmask(SIG_BLOCK, &s, NULL); }
    int fd = open("/dev/null", O_WRONLY); dup2(fd, 2);
    f(); _exit(0);
  }
  int st; waitpid(c, &st, 0);
  if (WIFSIGNALED(st)) SAY("%s: killed by %d", what, WTERMSIG(st)); else SAY("%s: exit %d", what, WEXITSTATUS(st));
}

int main(void) {
  alarm(60);
  run("divide by zero", div0, SIGFPE, NULL, 0);
  run("divide by zero, caught", div0, SIGFPE, leave, 0);
  run("divide by zero, ignored", div0, SIGFPE, SIG_IGN, 0);
  run("divide by zero, blocked", div0, SIGFPE, leave, 1);
  run("trap, caught", illegal, SIGILL, leave, 0);
  run("endless recursion", overflow, SIGSEGV, NULL, 0);
  run("abort", ab, SIGABRT, NULL, 0);
  run("abort, caught and returned", ab, SIGABRT, back, 0);
  run("abort, caught", ab, SIGABRT, leave, 0);
  run("abort, ignored", ab, SIGABRT, SIG_IGN, 0);
  run("abort, blocked", ab, SIGABRT, leave, 1);
  run("assert", as, SIGABRT, NULL, 0);
  run("assert, caught", as, SIGABRT, leave, 0);
  signal(SIGABRT, jump);
  if (!sigsetjmp(sj, 1)) abort();
  SAY("jumped out of abort");
  if (!sigsetjmp(sj, 1)) abort();
  SAY("jumped out of a second abort");
  return 0;
}
