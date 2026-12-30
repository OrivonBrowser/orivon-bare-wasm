// As a shell runs `a | b | c > file` and `cmd` in backquotes, with job control off: fork, dup2, close, exec, wait in any order, $? from the last.
// build: fork
// limit: 90
// covers: f:fork f:execvp f:waitpid f:pipe2
#include "common.h"

static int tool(int argc, char **argv) {
  if (!strcmp(argv[1], "gen")) { int n = atoi(argv[2]); for (int i = 0; i < n; i++) printf("line %d\n", i); return fflush(stdout) || ferror(stdout); }
  if (!strcmp(argv[1], "count")) { char b[1000]; long bytes = 0; ssize_t n; while ((n = read(0, b, sizeof b)) > 0) bytes += n; printf("%ld\n", bytes); return 0; }
  if (!strcmp(argv[1], "pass")) { char b[777]; ssize_t n; while ((n = read(0, b, sizeof b)) > 0) if (write(1, b, n) != n) return 1; return 0; }
  if (!strcmp(argv[1], "head")) { char c; int lines = atoi(argv[2]); while (lines && read(0, &c, 1) == 1) { if (write(1, &c, 1) != 1) return 1; if (c == '\n') lines--; } return 0; }
  if (!strcmp(argv[1], "status")) return atoi(argv[2]);
  return argc;
}
static int pipeline(char ***cmds, int n, const char *outfile, int *statuses) {
  int in = -1;
  pid_t ps[16];
  for (int i = 0; i < n; i++) {
    int p[2] = {-1, -1};
    if (i < n - 1 && pipe2(p, O_CLOEXEC)) return -1;
    ps[i] = fork();
    if (ps[i] == 0) {
      if (in >= 0) dup2(in, 0);
      if (p[1] >= 0) dup2(p[1], 1);
      else if (outfile) { int f = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644); dup2(f, 1); close(f); }
      execvp(cmds[i][0], cmds[i]);
      _exit(127);
    }
    if (in >= 0) close(in);
    if (p[1] >= 0) close(p[1]);
    in = p[0];
  }
  for (int left = n; left > 0; left--) {
    int st; pid_t p = waitpid(-1, &st, 0);
    if (p < 0) return -1;
    for (int i = 0; i < n; i++) if (ps[i] == p) statuses[i] = st;
  }
  return 0;
}
#define CMD(...) ((char *[]){"/proc/self/exe", __VA_ARGS__, 0})
static void show(const char *label, int *st, int n) {
  printf("%s:", label);
  for (int i = 0; i < n; i++) if (WIFEXITED(st[i])) printf(" %d", WEXITSTATUS(st[i])); else printf(" sig%d", WTERMSIG(st[i]));
  printf("\n");
}
static void cat_file(const char *f) { char b[200] = {0}; int fd = open(f, O_RDONLY); if (read(fd, b, 199) > 0) printf("%s", b); close(fd); }

int main(int argc, char **argv) {
  if (argc > 1) return tool(argc, argv);
  int st[16];
  { char **c[] = {CMD("gen", "100000"), CMD("pass"), CMD("pass"), CMD("count")}; pipeline(c, 4, "out", st); show("big", st, 4); cat_file("out"); }
  { char **c[] = {CMD("gen", "1000000"), CMD("head", "3")}; pipeline(c, 2, "out", st); show("head", st, 2); cat_file("out"); }
  { char **c[] = {CMD("status", "1"), CMD("status", "0"), CMD("status", "5")}; pipeline(c, 3, 0, st); show("statuses", st, 3); }
  { char **c[] = {CMD("gen", "10"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("pass"), CMD("count")}; pipeline(c, 12, "out", st); show("twelve", st, 12); cat_file("out"); }
  // Backquotes, fifty times.
  int ok = 0;
  for (int i = 0; i < 50; i++) {
    int p[2]; if (pipe(p)) return 1;
    pid_t c = fork();
    if (c == 0) { close(p[0]); dup2(p[1], 1); close(p[1]); execvp("/proc/self/exe", CMD("gen", "3")); _exit(127); }
    close(p[1]);
    char b[100] = {0}; size_t got = 0; ssize_t n;
    while ((n = read(p[0], b + got, 99 - got)) > 0) got += n;
    close(p[0]);
    int s;
    if (waitpid(c, &s, 0) == c && s == 0 && !strcmp(b, "line 0\nline 1\nline 2\n")) ok++;
  }
  printf("backquotes %d\n", ok);
  return 0;
}
