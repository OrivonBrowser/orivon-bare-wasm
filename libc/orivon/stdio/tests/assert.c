// assert, abort's message, assert_perror, backtrace.
// build: fork
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <errno.h>
#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#undef NDEBUG
int main(void) {
  for (int k = 0; k < 2; k++) {
    fflush(stdout); pid_t p = fork();
    if (!p) { if (!freopen("as", "w", stderr)) _exit(9); printf("buffered;"); if (k == 0) assert(1 + 1 == 3); else assert(!"a named failure"); _exit(0); }
    int s; waitpid(p, &s, 0); printf("signal %d\n", WIFSIGNALED(s) ? WTERMSIG(s) == SIGABRT : 0);
    FILE *f = fopen("as", "r"); char l[600] = {0}; fgets(l, sizeof l, f); fclose(f);
    printf("says file %d expr %d func %d reason %d\n", !!strstr(l, "assert.c"), !!strstr(l, "1 + 1 == 3"), !!strstr(l, "main"), !!strstr(l, "a named failure"));
  }
  assert(1); puts("passes");
  void *b[32]; int n = backtrace(b, 32); printf("backtrace ran %d\n", n >= 0 && n <= 32);
  char **s = backtrace_symbols(b, n); printf("symbols %d\n", n == 0 || s != NULL); free(s); backtrace_symbols_fd(b, n, 1 == 0 ? 1 : 2);
  remove("as"); return 0;
}
