// err, warn and their kin.
// covers: f:err f:errx f:warn f:warnx f:verr f:verrx f:vwarn f:vwarnx
// build: fork
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <err.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static void vw(const char *f, ...) { va_list a; va_start(a, f); vwarn(f, a); va_end(a); }
static void vwx(const char *f, ...) { va_list a; va_start(a, f); vwarnx(f, a); va_end(a); }
static void ve(int c, const char *f, ...) { va_list a; va_start(a, f); verr(c, f, a); va_end(a); }
static void vex(int c, const char *f, ...) { va_list a; va_start(a, f); verrx(c, f, a); va_end(a); }
static void last(void) { fputs("atexit ran\n", stderr); }
static void die(int how) {
  fflush(stdout); pid_t p = fork();
  if (!p) { atexit(last); printf("buffered first;"); errno = EPERM;
    switch (how) { case 0: err(1, "err %d", 5); case 1: errx(2, "errx %s", "s"); case 2: ve(3, "verr %c", 'c'); case 3: vex(4, "verrx %.1f", 1.0); case 4: err(5, NULL); case 5: errx(6, NULL); case 6: errx(256 + 7, "wraps"); default: err(0, "zero"); } }
  int s; waitpid(p, &s, 0); printf(" -> %d\n", WEXITSTATUS(s));
}
int main(int argc, char **argv) {
  if (!freopen("er", "w", stderr)) return 1;
  errno = ENOENT; warn("open %s", "f"); printf("errno kept %d\n", errno == ENOENT);
  errno = EACCES; warnx("plain %d%%", 50); errno = EPIPE; warn(NULL); warnx(NULL); errno = EINVAL; vw("v %d %d", 1, 2); vwx("vx %s", "y"); errno = 0; warn("zero"); errno = ENOENT; warn("%s", ""); errno = EPERM; warn("%m then");
  warnx("%2$s %1$s", "a", "b"); warnx("%5000d", 1);
  fflush(stderr);
  for (int i = 0; i < 8; i++) die(i);
  FILE *e = fopen("er", "r"); static char l[6000]; while (fgets(l, sizeof l, e)) { char *m = strstr(l, "-program: "); if (!m) m = strstr(l, ".wasm: "); if (strlen(l) > 200) printf("long %zu\n", strlen(m ? strchr(m, ':') : l)); else if (m) printf("PROG%s", strchr(m, ':')); else fputs(l, stdout); } fclose(e); remove("er");
  return 0;
}
