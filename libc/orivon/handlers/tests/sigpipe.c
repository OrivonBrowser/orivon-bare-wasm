// SIGPIPE where nobody reads: its default action, ignored, caught, blocked, on a pipe and a socket, and left by a jump, pipe(7), send(2).
// build: fork
// covers: b:51 f:write f:send f:signal f:siglongjmp
#include "t.h"
#include <sys/socket.h>
#include <sys/uio.h>
static sigjmp_buf out; static volatile int ran;
static void count(int s) { ran++; } static void leave(int s) { siglongjmp(out, s); }
static void ends(int k, int f[2]) { if (k) socketpair(AF_UNIX, SOCK_STREAM, 0, f); else pipe(f); close(f[0]); }
int main(void) {
  for (int k = 0; k < 2; k++) {
    int f[2], st; char b[10000] = {0}; const char *what = k ? "socket" : "pipe";
    pid_t c = fork(); if (c == 0) { ends(k, f); write(f[1], "x", 1); _exit(1); }
    waitpid(c, &st, 0); SAY("%s: by default ended by SIGPIPE %d", what, WIFSIGNALED(st) && WTERMSIG(st) == SIGPIPE);
    ends(k, f); signal(SIGPIPE, SIG_IGN); errno = 0; int r = write(f[1], "x", 1); SAY("ignored: %d EPIPE %d", r, errno == EPIPE);
    ran = 0; on(SIGPIPE, count, SA_RESTART); int bad = 0; for (int i = 0; i < 500; i++) { errno = 0; bad += write(f[1], b, i * 20) != -1 && i || i && errno != EPIPE; } SAY("caught: %d wrong %d", ran, bad);
    struct iovec v[2] = {{b, 5}, {b, 5}}; errno = 0; r = writev(f[1], v, 2); SAY("writev: %d EPIPE %d ran %d", r, errno == EPIPE, ran);
    if (k) { ran = 0; errno = 0; r = send(f[1], "x", 1, MSG_NOSIGNAL); SAY("MSG_NOSIGNAL: %d EPIPE %d ran %d", r, errno == EPIPE, ran); }
    sigset_t s; sigemptyset(&s); sigaddset(&s, SIGPIPE); ran = 0; sigprocmask(SIG_BLOCK, &s, 0); r = write(f[1], "x", 1); sigset_t p; sigpending(&p);
    SAY("blocked: %d pending %d ran %d", r, sigismember(&p, SIGPIPE), ran); sigprocmask(SIG_UNBLOCK, &s, 0); SAY("then ran %d", ran);
    on(SIGPIPE, leave, 0); volatile int n = 0; for (volatile int i = 0; i < 200; i++) if (sigsetjmp(out, 1) == 0) write(f[1], "x", 1); else n++; SAY("left by a jump %d", n);
    signal(SIGPIPE, SIG_DFL); close(f[1]);
  }
  /* a reader that goes while the writer waits for room */
  int p[2], st; pipe(p); pid_t c = fork();
  if (c == 0) { close(p[0]); char b[4096] = {0}; for (;;) write(p[1], b, sizeof b); }
  close(p[1]); struct timespec t = {0, 50000000}; nanosleep(&t, 0); close(p[0]); waitpid(c, &st, 0); SAY("while it waits: %d", WIFSIGNALED(st) && WTERMSIG(st) == SIGPIPE);
  return 0;
}
