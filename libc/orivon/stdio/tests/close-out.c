// How coreutils ends: a standard output that is closed, full or a broken pipe is seen at fflush, ferror and fclose, with its errno.
// build: fork
// covers: f:fclose f:fflush f:ferror f:fputs
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void run(const char *what, int kind) {
  fflush(stdout);
  pid_t c = fork();
  if (!c) {
    int out = dup(1), p[2];
    if (kind == 0) close(1);
    else if (kind == 1) { if (pipe(p)) _exit(9); close(p[0]); dup2(p[1], 1); close(p[1]); }
    else if (kind == 2) dup2(open("/dev/full", O_WRONLY), 1);
    else dup2(open("/dev/null", O_RDONLY), 1);
    signal(SIGPIPE, SIG_IGN);
    int before = ferror(stdout) != 0;
    int put = fputs("data", stdout) >= 0;
    errno = 0;
    int flush = fflush(stdout);
    int why = errno;
    int bad = ferror(stdout) != 0;
    int closed = fclose(stdout);
    dup2(out, 1);
    char m[160];
    int n = snprintf(m, sizeof m, "%s: before %d fputs %d fflush %d %s ferror %d fclose %d\n", what, before, put, flush,
                     why == EBADF ? "EBADF" : why == EPIPE ? "EPIPE" : why == ENOSPC ? "ENOSPC" : "other", bad, closed);
    write(1, m, n);
    _exit(0);
  }
  waitpid(c, NULL, 0);
}

int main(void) {
  run("closed", 0);
  run("pipe", 1);
  run("full", 2);
  run("read only", 3);
  return 0;
}
