// Buffered streams across fork, exec and popen.
// build: fork
// limit: 90
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static void status(const char *w, int s) { if (s == -1) printf("%s: -1 errno %d\n", w, errno); else if (WIFEXITED(s)) printf("%s: exit %d\n", w, WEXITSTATUS(s)); else printf("%s: signal %d\n", w, WTERMSIG(s)); }
int main(void) {
  char b[256];
  /* what is not flushed is in both processes after fork */
  FILE *f = fopen("fk", "w"); fputs("before,", f); pid_t p = fork(); if (!p) { fputs("child,", f); exit(0); } waitpid(p, 0, 0); fputs("parent", f); fclose(f);
  f = fopen("fk", "r"); fgets(b, sizeof b, f); printf("fork %s\n", b); fclose(f);
  f = fopen("fk", "w"); fputs("once,", f); p = fork(); if (!p) _exit(0); waitpid(p, 0, 0); fclose(f); f = fopen("fk", "r"); fgets(b, sizeof b, f); printf("_exit %s\n", b); fclose(f);
  fflush(stdout); printf("unflushed;"); p = fork(); if (!p) exit(0); waitpid(p, 0, 0); printf("\n");
  fflush(stdout);
  FILE *r = popen("echo one; echo two", "r"); while (fgets(b, sizeof b, r)) printf("got %s", b); status("pclose", pclose(r));
  r = popen("exit 7", "r"); int c1 = fgetc(r); printf("empty %d %d\n", c1, !!feof(r)); status("seven", pclose(r));
  r = popen("kill -TERM $$", "r"); status("killed", pclose(r));
  r = popen("no-such-command-here 2>/dev/null", "r"); status("missing", pclose(r));
  fflush(stdout); FILE *w = popen("cat", "w"); fputs("through cat\n", w); status("w", pclose(w));
  w = popen("read x; exit $x", "w"); fputs("5\n", w); status("status from input", pclose(w));
  errno = 0; r = popen("true", "x"); printf("bad type %d %d\n", !r, errno == EINVAL); errno = 0; r = popen("true", "rw"); printf("rw %d %d\n", !r, errno == EINVAL);
  r = popen("true", "re"); printf("e %d\n", fcntl(fileno(r), F_GETFD) & 1); pclose(r); r = popen("true", "r"); printf("no e %d\n", fcntl(fileno(r), F_GETFD) & 1); pclose(r);
  { FILE *many[12]; int ok = 0; char c[64]; for (int i = 0; i < 12; i++) { snprintf(c, sizeof c, "echo n%d; exit %d", i, i); many[i] = popen(c, "r"); } for (int i = 11; i >= 0; i--) { char want[16]; snprintf(want, sizeof want, "n%d\n", i); if (many[i] && fgets(b, sizeof b, many[i]) && !strcmp(b, want)) ok++; int s = pclose(many[i]); if (WIFEXITED(s) && WEXITSTATUS(s) == i) ok++; } printf("many %d\n", ok); }
  /* a later child does not hold an earlier popen's pipe open */
  { FILE *a = popen("cat > pa", "w"), *c = popen("cat > pb", "w"); fputs("A", a); fputs("B", c); status("first closed first", pclose(a)); status("second", pclose(c)); }
  /* more than a pipe holds */
  { r = popen("i=0; while [ $i -lt 2000 ]; do echo 0123456789012345678901234567890123456789012345678901234567890123456789; i=$((i+1)); done", "r"); size_t n = 0, k; while ((k = fread(b, 1, sizeof b, r))) n += k; printf("big %zu\n", n); status("big", pclose(r)); }
  { w = popen("cat >/dev/null", "w"); static char big[1 << 20]; printf("1MB %zu\n", fwrite(big, 1, sizeof big, w)); status("1MB", pclose(w)); }
  /* closed before the program is done writing: it dies of SIGPIPE, or sees the error */
  { r = popen("while :; do echo y || exit 9; done 2>/dev/null", "r"); fgets(b, sizeof b, r); int s = pclose(r); printf("endless ends %d\n", s != -1 && (WIFSIGNALED(s) || WEXITSTATUS(s) != 0)); }
  { signal(SIGPIPE, SIG_IGN); w = popen("exit 0", "w"); usleep(300000); errno = 0; int x = fprintf(w, "%20000s", ""); int y = fflush(w); printf("write to gone %d %d %d\n", x < 0 || y < 0, errno == EPIPE, !!ferror(w)); status("gone", pclose(w)); signal(SIGPIPE, SIG_DFL); }
  fflush(stdout); p = fork(); if (!p) { int fd[2]; pipe(fd); close(fd[0]); FILE *o = fdopen(fd[1], "w"); fputs("x", o); fflush(o); _exit(0); } { int s; waitpid(p, &s, 0); status("sigpipe kills", s); }
  /* exec drops what was buffered */
  fflush(stdout); p = fork(); if (!p) { printf("never seen"); execl("/bin/sh", "sh", "-c", "echo child exec; exit 3", (char *)0); _exit(127); } { int s; waitpid(p, &s, 0); status("exec", s); }
  /* exit flushes, from atexit too, and returning from main */
  fflush(stdout); p = fork(); if (!p) { if (!freopen("ex", "w", stdout)) _exit(1); printf("flushed at exit"); FILE *k = fopen("ex2", "w"); fputs("left open", k); exit(0); } waitpid(p, 0, 0);
  f = fopen("ex", "r"); fgets(b, sizeof b, f); printf("%s\n", b); fclose(f); f = fopen("ex2", "r"); fgets(b, sizeof b, f); printf("%s\n", b); fclose(f);
  /* posix: ftell on a stream shared with a child after fflush */
  f = fopen("fk", "w+"); fputs("ab", f); fflush(f); p = fork(); if (!p) { fputs("cd", f); fflush(f); _exit(0); } waitpid(p, 0, 0); fseek(f, 0, SEEK_CUR); fputs("ef", f); rewind(f); fgets(b, sizeof b, f); printf("shared %s\n", b); fclose(f);
  remove("fk"); remove("pa"); remove("pb"); remove("ex"); remove("ex2");
  return 0;
}
