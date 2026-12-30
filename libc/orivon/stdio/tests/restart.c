// Signals with SA_RESTART while stdio blocks on a full or empty pipe: no byte is lost and no stream fails.
// build: fork
// limit: 60
// covers: f:fwrite f:fprintf f:fread f:fgets
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t ticks;
static void on(int s) { ticks++; }

static void timer(long us) {
  struct itimerval v = {{0, us}, {0, us}};
  setitimer(ITIMER_REAL, &v, NULL);
}

int main(void) {
  struct sigaction sa = {0};
  sa.sa_handler = on;
  sa.sa_flags = SA_RESTART;
  sigaction(SIGALRM, &sa, NULL);
  int p[2], back[2];
  if (pipe(p) || pipe(back)) return 1;
  pid_t c = fork();
  if (!c) {
    close(p[0]);
    FILE *w = fdopen(p[1], "w");
    timer(3000);
    for (int i = 0; i < 40000; i++) fprintf(w, "%09d\n", i);
    static char big[300000];
    memset(big, 'z', sizeof big);
    size_t n = fwrite(big, 1, sizeof big, w);
    int bad = n != sizeof big || ferror(w) || fclose(w);
    timer(0);
    _exit(bad);
  }
  close(p[1]);
  FILE *r = fdopen(p[0], "r");
  timer(3000);
  char l[32];
  int lines = 0, wrong = 0;
  for (; lines < 40000 && fgets(l, sizeof l, r); lines++) {
    int v = -1;
    sscanf(l, "%d", &v);
    wrong += v != lines;
    if (lines % 4000 == 0) usleep(20000);
  }
  static char got[300001];
  size_t n = fread(got, 1, sizeof got, r);
  int st = 0;
  while (waitpid(c, &st, 0) < 0) {}
  timer(0);
  printf("lines %d wrong %d tail %zu error %d writer %d signals %d\n", lines, wrong, n, !!ferror(r), WIFEXITED(st) ? WEXITSTATUS(st) : -1, ticks > 0);
  return 0;
}
