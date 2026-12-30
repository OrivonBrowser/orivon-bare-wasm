// What a shell does with traps: a signal in every state it can be in (reading, waiting for a job, starting one, computing), and the wait it jumps out of.
// build: fork
// limit: 120
// covers: f:waitpid f:sigsetjmp f:siglongjmp f:kill f:signal f:fork f:execve f:sigprocmask
#include "t.h"
#define ROUNDS 1000

static volatile sig_atomic_t pending[65], caught, waiting;
static volatile unsigned long spin;
static sigjmp_buf wait_buf;
static void trap(int s) { int e = errno; pending[s]++; caught++; if (waiting) { waiting = 0; siglongjmp(wait_buf, s); } errno = e; }
static int run_traps(int s) { int n = pending[s]; pending[s] = 0; return n; }
static int status(int st) { return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st); }

/* What `kill -USR1 $$` does in a subshell, after so many microseconds. */
static pid_t poke(int s, int us) { pid_t me = getpid(), c = fork(); if (c == 0) { struct timespec t = {0, us * 1000L}; nanosleep(&t, 0); kill(me, s); _exit(0); } return c; }

int main(void) {
  int st, p[2];
  pipe(p);
  on(SIGUSR1, trap, SA_RESTART);
  /* its own process, between commands */
  int n = 0; for (int i = 0; i < ROUNDS; i++) { kill(getpid(), SIGUSR1); n += run_traps(SIGUSR1); }
  SAY("to itself: %d", n);
  /* wait: a trapped signal ends the builtin, and the job is still there */
  int jumped = 0, whole = 0;
  sigset_t usr1; sigemptyset(&usr1); sigaddset(&usr1, SIGUSR1);
  for (volatile int i = 0; i < 100; i++) {
    int go[2]; pipe(go);
    pid_t job = fork();
    if (job == 0) { char c; signal(SIGUSR1, SIG_DFL); sigprocmask(SIG_UNBLOCK, &usr1, 0); close(go[1]); read(go[0], &c, 1); _exit(i); }
    close(go[0]);
    sigprocmask(SIG_BLOCK, &usr1, 0);
    pid_t k = poke(SIGUSR1, 200);
    if (sigsetjmp(wait_buf, 1) == 0) { waiting = 1; sigprocmask(SIG_UNBLOCK, &usr1, 0); waitpid(job, &st, 0); waiting = 0; } else jumped++;
    sigprocmask(SIG_UNBLOCK, &usr1, 0);
    n = run_traps(SIGUSR1);
    waitpid(k, 0, 0);
    close(go[1]);
    if (waitpid(job, &st, 0) == job && status(st) == (i & 255) && n == 1) whole++;
  }
  SAY("wait: jumped %d, the job kept %d", jumped, whole);
  /* a job in front: the trap waits for it */
  whole = 0;
  for (int i = 0; i < 100; i++) {
    pid_t k = poke(SIGUSR1, 0);
    pid_t job = fork();
    if (job == 0) { signal(SIGUSR1, SIG_DFL); _exit(7); }
    if (waitpid(job, &st, 0) == job && status(st) == 7) whole++;
    waitpid(k, 0, 0);
    whole += run_traps(SIGUSR1) == 1;
  }
  SAY("in front: %d", whole);
  /* read: SA_RESTART goes on, without it the builtin sees EINTR */
  for (int restart = 1; restart >= 0; restart--) {
    int eintr = 0, got = 0; on(SIGUSR1, trap, restart ? SA_RESTART : 0);
    for (int i = 0; i < 100; i++) {
      pid_t me = getpid(), c = fork(); char ch;
      if (c == 0) { struct timespec t = {0, 2000000}; do { nanosleep(&t, 0); kill(me, SIGUSR1); } while (!restart); nanosleep(&t, 0); write(p[1], "z", 1); _exit(0); }
      errno = 0; ssize_t r = read(p[0], &ch, 1);
      if (r == 1) got++; else if (errno == EINTR) eintr++;
      if (!restart) kill(c, SIGKILL);
      while (waitpid(c, 0, 0) < 0) ;
      run_traps(SIGUSR1);
    }
    SAY("read, restart %d: got %d EINTR %d", restart, got, eintr);
  }
  /* a trap reset in a child, an ignored one kept over exec */
  on(SIGUSR1, trap, SA_RESTART); signal(SIGUSR2, SIG_IGN);
  pid_t c = fork();
  if (c == 0) { execl("/bin/sh", "sh", "-c", "kill -USR2 $$; kill -USR1 $$; exit 3", (char *)0); _exit(99); }
  waitpid(c, &st, 0); SAY("exec: ignored stays, a handler goes: %d", status(st) == 128 + SIGUSR1);
  /* sh's own traps */
  const char *script[] = {
    "trap 'echo usr1' USR1; kill -USR1 $$; echo after",
    "trap 'echo bye; exit 4' EXIT; exit 2",
    "trap 'echo int' INT; (kill -INT $$); echo on",
    "trap '' TERM; kill -TERM $$; echo alive; trap - TERM; kill -TERM $$; echo never",
    "trap 'n=$((n+1))' USR1; n=0; i=0; while [ $i -lt 300 ]; do kill -USR1 $$; i=$((i+1)); done; echo $n",
    "trap 'echo waited; exit 5' USR1; (sleep 0.1; kill -USR1 $$) & sleep 5 & wait $!; echo no",
    "trap 'echo $(echo in a trap)' USR1; kill -USR1 $$; (trap; kill -USR1 $$; echo sub)",
    "trap 'echo t; exit 6' USR1; (sleep 0.1; kill -USR1 $$) & while kill -0 $$; do i=$((i+1)); done" };
  for (int i = 0; i < sizeof script / sizeof *script; i++) {
    fflush(stdout);
    c = fork();
    if (c == 0) { signal(SIGUSR1, SIG_DFL); signal(SIGUSR2, SIG_DFL); execl("/bin/sh", "sh", "-c", script[i], (char *)0); _exit(99); }
    while (waitpid(c, &st, 0) < 0) ;
    SAY("script %d: %d", i, status(st));
  }
  return 0;
}
