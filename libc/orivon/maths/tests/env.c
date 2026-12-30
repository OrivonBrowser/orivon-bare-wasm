// The environment calls and getsubopt.
// build: fork
// native: -m32 -msse2 -mfpmath=sse
// covers: f:getenv f:setenv f:putenv f:unsetenv f:clearenv f:secure_getenv f:getsubopt
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }
extern char **environ;
static const char *g(const char *n) { char *v = getenv(n); return v ? v : "(null)"; }
static int count(const char *n) { int k = 0; size_t l = strlen(n); for (char **e = environ; e && *e; e++) if (!strncmp(*e, n, l) && (*e)[l] == '=') k++; return k; }
#define R(call) do { errno = 0; int r_ = (call); printf("%s -> %d errno=%s\n", #call, r_, en(r_ ? errno : 0)); } while (0)
static void *churn(void *a) { char n[16]; int bad = 0; for (int i = 0; i < 2000; i++) { snprintf(n, sizeof n, "T%ld_%d", (long)a, i % 20); if (setenv(n, "x", 1)) bad++; if (!getenv("KEEP")) bad++; if (i % 3 == 0) unsetenv(n); } return (void *)(long)bad; }

int main(int argc, char **argv) {
  if (argc > 1) { printf("child A=%s P=%s EMPTY=[%s] BIG=%zu GONE=%s n=%d\n", g("A"), g("P"), g("EMPTY"), strlen(g("BIG")), g("GONE"), count("A")); return 0; }
  R(setenv("A", "1", 0)); printf("A=%s\n", g("A")); R(setenv("A", "2", 0)); printf("A=%s\n", g("A")); R(setenv("A", "3", 1)); printf("A=%s n=%d\n", g("A"), count("A"));
  R(setenv("EMPTY", "", 1)); printf("EMPTY=[%s]\n", g("EMPTY")); R(setenv("EQ", "a=b=c", 1)); printf("EQ=%s prefix=%s\n", g("EQ"), g("E"));
  R(setenv("", "v", 1)); R(setenv("a=b", "v", 1)); R(setenv(NULL, "v", 1)); R(unsetenv("")); R(unsetenv("a=b")); R(unsetenv("NEVER"));
  printf("getenv empty name=%s\n", g(""));
  static char p[] = "P=first"; R(putenv(p)); printf("P=%s same=%d\n", g("P"), getenv("P") == p + 2); p[2] = 'F'; printf("P=%s\n", g("P"));
  static char p2[] = "P=second"; R(putenv(p2)); printf("P=%s n=%d\n", g("P"), count("P")); static char p3[] = "P"; R(putenv(p3)); printf("P=%s\n", g("P")); R(putenv(p2));
  R(setenv("P", "set", 1)); printf("P=%s string kept=%s\n", g("P"), p2);
  { char name[] = "COPY", val[] = "orig"; setenv(name, val, 1); name[0] = 'X'; val[0] = 'X'; printf("copy=%s\n", g("COPY")); }
  { char *big = malloc(1000001); memset(big, 'z', 1000000); big[1000000] = 0; R(setenv("BIG", big, 1)); printf("BIG=%zu\n", strlen(g("BIG"))); free(big); setenv("BIG", "bbbbbbbbbb", 1); }
  { char n[32], val[32]; int ok = 1; for (int i = 0; i < 3000; i++) { sprintf(n, "MANY%d", i); sprintf(val, "%d", i * 3); ok &= !setenv(n, val, 1); } for (int i = 0; i < 3000; i++) { sprintf(n, "MANY%d", i); ok &= atoi(g(n)) == i * 3; unsetenv(n); } printf("many %d left=%s\n", ok, g("MANY7")); }
  setenv("GONE", "x", 1); R(unsetenv("GONE")); printf("GONE=%s\n", g("GONE"));
  printf("secure=%s\n", secure_getenv("A") ? secure_getenv("A") : "(null)"); printf("secure miss=%d\n", secure_getenv("NEVER") == 0);
  setenv("KEEP", "1", 1);
  { pthread_t t[4]; long bad = 0; for (long i = 0; i < 4; i++) pthread_create(&t[i], 0, churn, (void *)i); for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); bad += (long)r; } printf("threads bad=%ld KEEP=%s\n", bad, g("KEEP")); }
  fflush(stdout);
  pid_t c = fork(); if (c == 0) { setenv("A", "child", 1); printf("forked A=%s P=%s\n", g("A"), g("P")); fflush(stdout); execl("/proc/self/exe", argv[0], "x", (char *)0); execl(argv[0], argv[0], "x", (char *)0); printf("execl failed %s\n", en(errno)); _exit(1); }
  waitpid(c, 0, 0); printf("parent A=%s\n", g("A"));
  c = fork(); if (c == 0) { char *ev[] = { "A=execve", "P=q", "EMPTY=", "BIG=12", NULL }; char *av[] = { argv[0], "x", NULL }; execve("/proc/self/exe", av, ev); execve(argv[0], av, ev); _exit(1); }
  waitpid(c, 0, 0);
  R(clearenv()); printf("after clear A=%s environ empty=%d\n", g("A"), !environ || !*environ);
  R(setenv("A", "new", 0)); printf("A=%s\n", g("A"));
  environ = NULL; printf("null environ %s\n", g("A")); R(unsetenv("A")); R(setenv("B", "b", 1)); printf("B=%s\n", g("B")); R(clearenv());
  static char *mine[] = { "Z=1", "Y=2", NULL }; environ = mine; printf("own environ %s %s\n", g("Z"), g("Y")); R(setenv("W", "3", 1)); printf("%s %s %s\n", g("Z"), g("Y"), g("W"));

  /* getsubopt */
  char *const tok[] = { "ro", "rw", "size", "name", "", NULL };
  const char *cases[] = { "ro", "rw,size=10", "size=,name=a=b", "ro,,rw", "bogus=1,ro", "siz=1", "sizes", "=v", "", ",", "name=a,b" };
  for (int i = 0; i < 11; i++) {
    char buf[64]; strcpy(buf, cases[i]); char *o = buf; printf("\"%s\":", cases[i]); int guard = 0;
    while (*o && guard++ < 10) { char *val = (char *)"unset"; int r = getsubopt(&o, tok, &val); printf(" (%d,%s,@%d)", r, val ? val : "null", (int)(o - buf)); }
    putchar('\n');
  }
  { char buf[1] = ""; char *o = buf, *val; int r = getsubopt(&o, tok, &val); printf("on empty %d\n", r); }
  return 0;
}
