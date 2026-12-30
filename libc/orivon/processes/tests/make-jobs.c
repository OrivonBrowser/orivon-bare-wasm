// As GNU make runs jobs: a jobserver pipe of tokens, SIGCHLD blocked but while waiting in pselect, posix_spawn with the output gathered, waitpid(-1).
// build: fork
// limit: 90
// covers: f:posix_spawn f:waitpid f:pipe
#include "common.h"
#include <spawn.h>
#include <sys/select.h>
extern char **environ;
static volatile sig_atomic_t dead;
static void onchld(int s) { (void)s; dead = 1; }

int main(int argc, char **argv) {
  if (argc > 1) {
    int job = atoi(argv[1]), rfd = atoi(argv[2]), wfd = atoi(argv[3]);
    char t;
    // A recipe that is itself make takes a token and gives it back.
    fd_set f; FD_ZERO(&f); FD_SET(rfd, &f); struct timeval tv = {0, 0};
    int had = select(rfd + 1, &f, 0, 0, &tv) > 0 && read(rfd, &t, 1) == 1;
    if (had && write(wfd, &t, 1) != 1) return 2;
    printf("job %d done\n", job);
    return job % 7 == 3 ? 2 : 0;
  }
  int js[2];
  if (pipe(js)) return 1;
  if (write(js[1], "+++", 3) != 3) return 1;
  struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = onchld; sigaction(SIGCHLD, &a, 0);
  sigset_t block, waitmask; sigemptyset(&block); sigaddset(&block, SIGCHLD); sigprocmask(SIG_BLOCK, &block, &waitmask); sigdelset(&waitmask, SIGCHLD);
  struct { pid_t pid; int fd, job; char token; } run[8] = {0};
  int next = 0, live = 0, done = 0, failed = 0, lines = 0;
  char rfd[12], wfd[12];
  snprintf(rfd, sizeof rfd, "%d", js[0]); snprintf(wfd, sizeof wfd, "%d", js[1]);
  while (done < 100) {
    while (next < 100 && live < 4) {
      char tok = 0;
      if (live) { fd_set f; FD_ZERO(&f); FD_SET(js[0], &f); struct timeval tv = {0, 0}; if (select(js[0] + 1, &f, 0, 0, &tv) <= 0 || read(js[0], &tok, 1) != 1) break; }
      int out[2]; if (pipe(out)) return 1;
      posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
      posix_spawn_file_actions_adddup2(&fa, out[1], 1); posix_spawn_file_actions_addclose(&fa, out[0]); posix_spawn_file_actions_addclose(&fa, out[1]);
      posix_spawnattr_t at; posix_spawnattr_init(&at); sigset_t none; sigemptyset(&none); posix_spawnattr_setsigmask(&at, &none); posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSIGMASK);
      char n[12]; snprintf(n, sizeof n, "%d", next);
      char *av[] = {"make", n, rfd, wfd, 0};
      int i = 0; while (run[i].pid) i++;
      int e = posix_spawn(&run[i].pid, "/proc/self/exe", &fa, &at, av, environ);
      if (e) { printf("spawn %s\n", en(e)); return 1; }
      posix_spawn_file_actions_destroy(&fa); posix_spawnattr_destroy(&at);
      close(out[1]);
      run[i].fd = out[0]; run[i].job = next++; run[i].token = tok; live++;
    }
    while (!dead) { int r = pselect(0, 0, 0, 0, 0, &waitmask); if (r < 0 && errno != EINTR) { printf("pselect %s\n", en(errno)); return 1; } }
    dead = 0;
    for (;;) {
      int st; pid_t p = waitpid(-1, &st, WNOHANG);
      if (p <= 0) break;
      int i = 0; while (i < 8 && run[i].pid != p) i++;
      if (i == 8) { printf("unknown child\n"); return 1; }
      char b[64] = {0}, want[64]; size_t got = 0; ssize_t n;
      while ((n = read(run[i].fd, b + got, 63 - got)) > 0) got += n;
      close(run[i].fd);
      snprintf(want, sizeof want, "job %d done\n", run[i].job);
      lines += !strcmp(b, want);
      failed += WEXITSTATUS(st) != 0;
      if (run[i].token && write(js[1], &run[i].token, 1) != 1) return 1;
      run[i].pid = 0; live--; done++;
    }
  }
  char t[8];
  fcntl(js[0], F_SETFL, O_NONBLOCK);
  printf("jobs %d, output whole %d, failed %d, tokens back %zd\n", done, lines, failed, read(js[0], t, 8));
  return 0;
}
