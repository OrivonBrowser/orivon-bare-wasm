// Jumps off the alternate stack after the stack was changed and used, sigaltstack(2).
// build: fork
// covers: f:sigaltstack f:siglongjmp
#include <pthread.h>
#include <setjmp.h>
#include <stdint.h>
#include <time.h>
#include <sys/time.h>
#include <sys/wait.h>
#include "t.h"

static jmp_buf jb; static sigjmp_buf sj, outer;
static volatile int runs, on_alt, flags_in, change_err, depth;
static char *alt; static size_t altsize;
static int isblocked(int s) { sigset_t m; sigprocmask(SIG_BLOCK, NULL, &m); return sigismember(&m, s); }
static void deep(int n) { volatile char pad[256]; pad[0] = 1; if (n) deep(n - 1); else longjmp(jb, 7); pad[1] = 0; }
static void h(int s) {
  volatile char local = 0; runs++;
  on_alt = (char *)&local >= alt && (char *)&local < alt + altsize;
  stack_t o; sigaltstack(NULL, &o); flags_in = o.ss_flags;
  stack_t n = {.ss_sp = malloc(65536), .ss_size = 65536}; errno = 0; change_err = sigaltstack(&n, NULL) ? errno : 0;
}
static void jumper(int s) { runs++; siglongjmp(sj, s); }
static void plain_jumper(int s) { runs++; longjmp(jb, s); }
static void forker(int s) {
  pid_t c = fork();
  if (c == 0) { runs = 100; return; }
  int st; waitpid(c, &st, 0); runs += 1; depth = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void set(int s, void (*f)(int), int fl) { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = f; sa.sa_flags = fl; sigaction(s, &sa, NULL); }
static void *thr(void *a) {
  stack_t o; sigaltstack(NULL, &o); SAY("new thread has no stack of its own: disabled %d", o.ss_flags == SS_DISABLE);
  sigjmp_buf j; volatile int k = sigsetjmp(j, 1); if (k < 3) siglongjmp(j, k + 1);
  return (void *)(long)k;
}

int main(void) {
  alarm(60);
  volatile int v = 1; int r = setjmp(jb);
  if (r == 0) { v = 2; deep(30); }
  SAY("longjmp from 30 frames: %d v %d", r, v);
  r = setjmp(jb); if (r == 0) longjmp(jb, 0); SAY("longjmp 0 gives %d", r);
  r = setjmp(jb); if (r == 0) longjmp(jb, -5); SAY("longjmp -5 gives %d", r);
  { volatile int count = 0; setjmp(jb); if (++count < 100000) longjmp(jb, 1); SAY("100000 jumps to one place: %d", count); }
  { volatile int back = 0; sigjmp_buf a, b; if (!sigsetjmp(a, 0)) { if (!sigsetjmp(b, 0)) siglongjmp(b, 1); back = 1; siglongjmp(a, 2); } SAY("two buffers: %d", back); }

  /* the mask is restored only when it was saved */
  for (int save = 0; save < 2; save++) {
    sigset_t u; sigemptyset(&u); sigaddset(&u, SIGUSR2); sigprocmask(SIG_UNBLOCK, &u, NULL);
    if (sigsetjmp(sj, save) == 0) { sigprocmask(SIG_BLOCK, &u, NULL); siglongjmp(sj, 1); }
    SAY("savemask %d: usr2 blocked after %d", save, isblocked(SIGUSR2));
    sigprocmask(SIG_UNBLOCK, &u, NULL);
    set(SIGUSR1, jumper, 0); runs = 0;
    r = sigsetjmp(sj, save); if (r == 0) raise(SIGUSR1);
    SAY("out of a handler: %d, ran %d, its signal blocked %d", r == SIGUSR1, runs, isblocked(SIGUSR1));
    sigemptyset(&u); sigaddset(&u, SIGUSR1); sigprocmask(SIG_UNBLOCK, &u, NULL);
  }
  set(SIGUSR1, jumper, 0); runs = 0;
  for (volatile int i = 0; i < 2000; i++) { if (!sigsetjmp(sj, 1)) raise(SIGUSR1); }
  SAY("2000 jumps out of handlers: %d blocked %d", runs, isblocked(SIGUSR1));
  set(SIGUSR1, plain_jumper, SA_NODEFER); runs = 0; r = setjmp(jb); if (!r) raise(SIGUSR1); raise(SIGWINCH); SAY("longjmp out of a handler: %d", r == SIGUSR1);
  if (!r) return 1;

  /* a time limit on a call that waits: the handler jumps out of the read */
  { int p[2]; pipe(p); char c; set(SIGALRM, jumper, 0); volatile int tries = 0;
    r = sigsetjmp(sj, 1); if (tries++ < 3) { struct itimerval it = {{0, 0}, {0, 100000}}; setitimer(ITIMER_REAL, &it, NULL); read(p[0], &c, 1); SAY("read returned"); }
    SAY("jumped out of read %d times", tries - 1);
    write(p[1], "y", 1); R("the pipe still works", read(p[0], &c, 1)); SAY("got %c", c); close(p[0]); close(p[1]); alarm(60); signal(SIGALRM, SIG_DFL); }
  /* and out of a sleep */
  { set(SIGALRM, jumper, 0); r = sigsetjmp(sj, 1); if (!r) { struct itimerval it = {{0, 0}, {0, 100000}}; setitimer(ITIMER_REAL, &it, NULL); struct timespec t = {5, 0}; nanosleep(&t, NULL); SAY("slept through"); }
    SAY("jumped out of nanosleep %d", r == SIGALRM); signal(SIGALRM, SIG_DFL); alarm(60); }

  stack_t ss, old;
  R("query", sigaltstack(NULL, &old)); SAY("at start disabled %d", old.ss_flags == SS_DISABLE);
  altsize = 65536; alt = malloc(altsize);
  ss = (stack_t){.ss_sp = alt, .ss_size = 100}; R("too small", sigaltstack(&ss, NULL));
  ss = (stack_t){.ss_sp = alt, .ss_size = altsize, .ss_flags = 12345}; R("bad flags", sigaltstack(&ss, NULL));
  ss.ss_flags = 0; R("install", sigaltstack(&ss, &old)); SAY("old disabled %d", old.ss_flags == SS_DISABLE);
  sigaltstack(NULL, &old); SAY("kept: sp %d size %d flags %d", old.ss_sp == alt, old.ss_size == altsize, old.ss_flags);
  set(SIGUSR1, h, SA_ONSTACK); runs = 0; raise(SIGUSR1);
  SAY("onstack: ran %d on it %d flags ONSTACK %d change EPERM %d", runs, on_alt, flags_in == SS_ONSTACK, change_err == EPERM);
  sigaltstack(&ss, NULL); set(SIGUSR1, h, 0); runs = 0; raise(SIGUSR1);
  SAY("without the flag: on it %d flags %d", on_alt, flags_in);
  sigaltstack(&ss, NULL); set(SIGUSR1, jumper, SA_ONSTACK); runs = 0; for (volatile int i = 0; i < 50; i++) if (!sigsetjmp(sj, 1)) raise(SIGUSR1);
  SAY("50 jumps off the other stack: %d", runs); sigaltstack(NULL, &old); SAY("not on it after %d", old.ss_flags == 0);
  ss = (stack_t){.ss_flags = SS_DISABLE}; R("disable", sigaltstack(&ss, NULL)); sigaltstack(NULL, &old); SAY("disabled %d", old.ss_flags == SS_DISABLE);
  set(SIGUSR1, h, SA_ONSTACK); runs = 0; raise(SIGUSR1); SAY("onstack with no stack: ran %d on it %d", runs, on_alt);

  return 0;
}
