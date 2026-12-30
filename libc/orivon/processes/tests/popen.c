// system, popen, pclose, pipe and pipe2. The shell is /bin/sh: where there is none, the program puts itself there, and knows `echo`, `exit` and `cat`.
// build: fork
// limit: 60
// covers: f:system f:popen f:pclose f:pipe f:pipe2 b:58
#include "common.h"
#include <libgen.h>
#include <poll.h>

static int shell(const char *c) {
  if (!strncmp(c, "echo ", 5)) { printf("%s\n", c + 5); return 0; }
  if (!strncmp(c, "exit ", 5)) return atoi(c + 5);
  if (!strcmp(c, "cat")) { char b[4096]; ssize_t n; while ((n = read(0, b, sizeof b)) > 0) if (write(1, b, n) != n) return 1; return 0; }
  if (!strcmp(c, "printenv KEY")) { puts(getenv("KEY") ? getenv("KEY") : ""); return 0; }
  if (!strcmp(c, "kill -TERM $$")) { raise(SIGTERM); return 0; }
  return 127;
}
int main(int argc, char **argv) {
  if (argc > 2 && !strcmp(argv[1], "-c")) return shell(argv[argc - 1]);
  if (argc > 1) return 63;
  if (system(0) == 0) { mkdir("/bin", 0755); if (copyself("/bin/sh.wasm", 0755)) printf("could not make a shell %s\n", en(errno)); }
  printf("there is a shell %d\n", system(0) != 0);
  int st;
  fflush(stdout);
  st = system("echo from the shell"); status("system echo", st);
  st = system("exit 3"); status("system exit", st);
  st = system("no-such-command-here 2>/dev/null"); status("system not found", st);
  st = system("kill -TERM $$"); status("system killed", st);
  setenv("KEY", "v1", 1);
  st = system("printenv KEY"); status("system env", st);

  FILE *f = popen("echo read me", "r");
  char line[100] = {0};
  printf("popen r %d\n", f != 0);
  printf("got %s", fgets(line, sizeof line, f) ? line : "nothing\n");
  printf("then end %d\n", !fgets(line, sizeof line, f));
  status("pclose", pclose(f));
  f = popen("exit 5", "r"); status("pclose of exit 5", pclose(f));
  f = popen("cat", "w");
  printf("popen w %d\n", f != 0); fflush(stdout);
  fputs("written to it\n", f);
  status("pclose w", pclose(f));
  f = popen("echo x", "re"); printf("cloexec %d\n", fcntl(fileno(f), F_GETFD)); pclose(f);
  f = popen("echo x", "r"); printf("no cloexec %d\n", fcntl(fileno(f), F_GETFD));
  { FILE *g = popen("echo y", "r"); printf("two at once %d %d\n", fgets(line, sizeof line, f) && !strcmp(line, "x\n"), fgets(line, sizeof line, g) && !strcmp(line, "y\n")); status("first", pclose(f)); status("second", pclose(g)); }
  { char big[100]; int ok = 0; for (int i = 0; i < 40; i++) { f = popen("echo n", "r"); if (f && fgets(big, sizeof big, f) && !strcmp(big, "n\n") && pclose(f) == 0) ok++; } printf("40 popens %d\n", ok); }

  // pipe and pipe2.
  int p[2];
  SAY("pipe", pipe(p));
  printf("lowest numbers %d\n", p[1] == p[0] + 1);
  printf("flags %d %d %d %d\n", fcntl(p[0], F_GETFD), fcntl(p[1], F_GETFD), !!(fcntl(p[0], F_GETFL) & O_NONBLOCK), fcntl(p[1], F_GETFL) & O_ACCMODE);
  SAY("write", write(p[1], "abc", 3));
  char b[8] = {0};
  SAY("read", read(p[0], b, 8));
  printf("%s\n", b);
  SAY("read the writing end", read(p[1], b, 1));
  SAY("write the reading end", write(p[0], b, 1));
  SAY("lseek", lseek(p[0], 0, SEEK_CUR));
  { struct stat s; fstat(p[0], &s); printf("is a fifo %d\n", S_ISFIFO(s.st_mode)); }
  close(p[1]);
  SAY("end of file", read(p[0], b, 8));
  close(p[0]);
  if (pipe(p)) return 1;
  close(p[0]);
  signal(SIGPIPE, SIG_IGN);
  SAY("no reader", write(p[1], "x", 1));
  signal(SIGPIPE, SIG_DFL);
  { fflush(stdout); pid_t c = fork(); if (c == 0) { if (write(p[1], "x", 1) < 0) {} _exit(0); } await("no reader with the signal", c); }
  close(p[1]);
  SAY("pipe2 cloexec nonblock", pipe2(p, O_CLOEXEC | O_NONBLOCK));
  printf("flags %d %d %d %d\n", fcntl(p[0], F_GETFD), fcntl(p[1], F_GETFD), !!(fcntl(p[0], F_GETFL) & O_NONBLOCK), !!(fcntl(p[1], F_GETFL) & O_NONBLOCK));
  SAY("empty", read(p[0], b, 1));
  { static char z[4096]; long total = 0; ssize_t n; while ((n = write(p[1], z, sizeof z)) > 0 && total < 4000000) total += n; printf("fills at %ld then %s\n", total, en(errno)); }
  close(p[0]); close(p[1]);
  SAY("pipe2 bad flag", pipe2(p, 0x40000000));
  return 0;
}
