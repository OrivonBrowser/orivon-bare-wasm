// What a stream read ahead of a pipe or a socket stays after fflush, and goes with freopen.
// build: fork
// covers: f:fflush f:freopen f:fdopen f:fgets
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static void next(FILE *f) {
  char l[32];
  if (fgets(l, sizeof l, f)) printf(" %s", l);
  else printf(" <end %d>\n", ferror(f));
}

int main(void) {
  int p[2], s[2];
  if (pipe(p)) return 1;
  write(p[1], "one\ntwo\nthree\n", 14);
  FILE *f = fdopen(p[0], "r");
  next(f);
  printf("fflush pipe %d\n", fflush(f));
  next(f);
  ungetc('T', f);
  fflush(f);
  next(f);
  close(p[1]);
  next(f);
  fclose(f);

  if (socketpair(AF_UNIX, SOCK_STREAM, 0, s)) return 1;
  write(s[1], "a\nb\n", 4);
  f = fdopen(s[0], "r+");
  next(f);
  printf("fflush socket %d\n", fflush(f));
  next(f);
  fclose(f);
  close(s[1]);

  FILE *w = fopen("after", "w");
  fputs("of the file\n", w);
  fclose(w);
  if (pipe(p)) return 1;
  write(p[1], "old1\nold2\n", 10);
  close(p[1]);
  f = fdopen(p[0], "r");
  next(f);
  f = freopen("after", "r", f);
  printf("freopen %d\n", f != NULL);
  next(f);
  next(f);
  fclose(f);
  unlink("after");
  return 0;
}
