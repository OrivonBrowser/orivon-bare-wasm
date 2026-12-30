// covers: l:27 w:proc_spawn w:proc_spawn2 f:posix_spawn f:fork f:waitpid
// limit: 120
// build: fork
// linux: no, Linux's own limit on processes is far higher
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
extern char **environ;
static pid_t kids[400];
static int until_refused(int how, int *err) {
  int n = 0; *err = 0;
  char *av[] = {"p", "sleep", 0};
  while (n < 400) {
    pid_t pid;
    if (how == 0) { int r = posix_spawn(&pid, "/proc/self/exe", 0, 0, av, environ); if (r) { *err = r; break; } }
    else if (how == 1) { pid = fork(); if (pid < 0) { *err = errno; break; } if (pid == 0) { pause(); _exit(0); } }
    else { pid = vfork(); if (pid < 0) { *err = errno; break; } if (pid == 0) { execv("/proc/self/exe", av); _exit(9); } }
    kids[n++] = pid;
  }
  return n;
}
static int end_all(int n) { int ok = 0; for (int i = 0; i < n; i++) kill(kids[i], SIGKILL); for (int i = 0; i < n; i++) { int st; if (waitpid(kids[i], &st, 0) == kids[i] && WIFSIGNALED(st)) ok++; } return ok; }
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (argc > 1) { if (!strcmp(argv[1], "sleep")) { pause(); return 0; } return 0; }
  static const char *how[] = {"spawn", "fork", "vfork"};
  for (int h = 0; h < 3; h++) for (int round = 0; round < 2; round++) {
    int err, n = until_refused(h, &err);
    printf("%s: %d children then %s\n", how[h], n, err ? en(err) : "no limit");
    /* a full house still works */
    int p[2]; printf("pipe %d", pipe(p)); close(p[0]); close(p[1]);
    FILE *f = popen("true", "r"); printf(" popen %s", f ? "ran" : en(errno)); if (f) pclose(f);
    int r = system("true"); printf(" system %d\n", r);
    printf("ended %d\n", end_all(n));
    pid_t pid; char *av[] = {"p", "done", 0}; int e2 = posix_spawn(&pid, "/proc/self/exe", 0, 0, av, environ); int st = 1; if (!e2) waitpid(pid, &st, 0);
    printf("after: spawn %d status %d\n", e2, st);
  }
  /* zombies count until collected */
  int n = 0; pid_t pid;
  for (; n < 400; n++) { pid = fork(); if (pid < 0) break; if (pid == 0) _exit(0); usleep(2000); }
  printf("zombies: %d then %s\n", n, en(errno));
  int got = 0; while (wait(0) > 0) got++; printf("collected %d\n", got);
  signal(SIGCHLD, SIG_IGN);
  int made = 0; for (int i = 0; i < 300; i++) { pid = fork(); if (pid == 0) _exit(0); if (pid < 0) { usleep(20000); pid = fork(); if (pid == 0) _exit(0); } if (pid > 0) made++; usleep(1000); }
  printf("ignored SIGCHLD: made %d\n", made);
  return 0;
}
