// A stream's lock, from several threads.
// covers: f:flockfile f:ftrylockfile f:funlockfile
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static FILE *f; static int got;
static void *try_it(void *x) { got = ftrylockfile(f); if (!got) funlockfile(f); return x; }
static int other(void) { pthread_t t; pthread_create(&t, 0, try_it, 0); pthread_join(t, 0); return !!got; }
static void *lines(void *x) { int k = (int)(long)x; for (int i = 0; i < 300; i++) { flockfile(f); for (int c = 0; c < 20; c++) putc_unlocked('a' + k, f); putc_unlocked('\n', f); funlockfile(f); fprintf(f, "%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d\n", k, k, k, k, k, k, k, k, k, k, k, k, k, k, k, k, k, k, k, k); } return 0; }
static void *waits(void *x) { flockfile(f); fputs("second\n", f); funlockfile(f); return x; }
int main(void) {
  f = fopen("lk", "w+");
  printf("free %d\n", other());
  flockfile(f); printf("held %d\n", other()); flockfile(f); printf("twice %d %d\n", ftrylockfile(f), other()); funlockfile(f); funlockfile(f); printf("one left %d\n", other()); funlockfile(f); printf("released %d\n", other());
  pthread_t t[6]; flockfile(f); pthread_create(&t[0], 0, waits, 0); usleep(50000); fputs("first\n", f); funlockfile(f); pthread_join(t[0], 0);
  for (long i = 0; i < 6; i++) pthread_create(&t[i], 0, lines, (void *)i); for (int i = 0; i < 6; i++) pthread_join(t[i], 0);
  rewind(f); char s[100]; int n = 0, bad = 0; fgets(s, sizeof s, f); fputs(s, stdout); fgets(s, sizeof s, f); fputs(s, stdout);
  while (fgets(s, sizeof s, f)) { n++; if (strlen(s) != 21) bad++; else for (int i = 1; i < 20; i++) if (s[i] != s[0]) { bad++; break; } }
  printf("lines %d torn %d\n", n, bad); fclose(f); remove("lk");
  return 0;
}
