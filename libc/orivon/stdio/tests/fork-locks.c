// fork while other threads are inside stdio: the child can use the same streams and does not wait for a lock nobody holds.
// build: fork
// limit: 60
// covers: f:fprintf f:fflush f:fork
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static atomic_int stop;
static FILE *out, *in;

static void *writer(void *a) {
  while (!stop) { fprintf(out, "busy %d\n", 1); fflush(NULL); }
  return 0;
}
static void *reader(void *a) {
  char *l = 0;
  size_t n = 0;
  while (!stop) { if (getline(&l, &n, in) < 0) rewind(in); }
  free(l);
  return 0;
}

int main(void) {
  FILE *f = fopen("in", "w");
  for (int i = 0; i < 100; i++) fprintf(f, "line %d\n", i);
  fclose(f);
  out = fopen("out", "w");
  in = fopen("in", "r");
  pthread_t t[2];
  pthread_create(&t[0], 0, writer, 0);
  pthread_create(&t[1], 0, reader, 0);
  int good = 0;
  for (int i = 0; i < 25; i++) {
    pid_t c = fork();
    if (!c) {
      alarm(20);
      fprintf(out, "child %d\n", i);
      fflush(out);
      /* the offset of `in` is shared with the parent's reader: only its lock is the child's to take */
      clearerr(in);
      flockfile(in);
      funlockfile(in);
      FILE *g = fopen("in", "r");
      char l[32];
      int ok = g && fgets(l, sizeof l, g) && !fclose(g);
      exit(ok ? 0 : 1);
    }
    int st = 0;
    good += c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st) && !WEXITSTATUS(st);
  }
  stop = 1;
  for (int i = 0; i < 2; i++) pthread_join(t[i], 0);
  printf("children that used the streams %d of 25\n", good);
  fclose(out);
  out = fopen("out", "r");
  char l[64];
  int told = 0;
  while (fgets(l, sizeof l, out)) told += strncmp(l, "child ", 6) == 0;
  printf("lines the children left %d\n", told);
  unlink("in");
  unlink("out");
  return 0;
}
