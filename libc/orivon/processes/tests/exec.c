// The exec family: each form, its errors, scripts, what stays and what goes across it.
// build: fork
// limit: 90
// covers: f:execl f:execle f:execlp f:execv f:execve f:execvp f:execvpe f:fexecve
#include "common.h"
#include <pthread.h>
extern char **environ;

static void show(int argc, char **argv) {
  printf("child: %d args", argc - 2);
  if (strcmp(argv[1], "show")) printf(" first[%s]", argv[1]);
  for (int i = 2; i < argc; i++) {
    size_t n = strlen(argv[i]);
    if (n > 60) printf(" [len %zu %c%c]", n, argv[i][0], argv[i][n - 1]);
    else printf(" [%s]", argv[i]);
  }
  const char *k = getenv("KEY");
  int count = 0;
  for (char **e = environ; *e; e++) count++;
  printf(" KEY=%s few=%d\n", k ? k : "(none)", count < 3 ? count : 3);
  fflush(stdout);
}

#define RUN(label, call) do { fflush(stdout); pid_t p_ = fork(); if (p_ == 0) { errno = 0; call; printf("%s: -1 %s\n", label, en(errno)); fflush(stdout); _exit(99); } await(label, p_); } while (0)

static void write_file(const char *p, const char *text, int mode) {
  unlink(p);
  int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (write(fd, text, strlen(text)) < 0) printf("write failed\n");
  close(fd);
  chmod(p, mode);
}
static void handler(int s) { (void)s; }
static void *thread_exec(void *arg) {
  (void)arg;
  char pid[16];
  snprintf(pid, sizeof pid, "%d", getpid());
  execl("/proc/self/exe", "me", "samepid", pid, (char *)0);
  printf("thread exec failed %s\n", en(errno));
  return 0;
}
static void atx(void) { printf("atexit ran (wrong)\n"); }

int main(int argc, char **argv) {
  if (argc > 1 && !strncmp(argv[1], "show", 4)) { show(argc, argv); return 7; }
  if (argc > 1 && !strcmp(argv[1], "argv0")) { printf("argv0=%s argc=%d\n", argv[0], argc); return 0; }
  if (argc > 2 && !strcmp(argv[1], "samepid")) { printf("same pid %d\n", atoi(argv[2]) == getpid()); return 0; }
  if (argc > 1 && !strcmp(argv[1], "fds")) {
    char out[200];
    int f0 = fcntl(0, F_GETFD) >= 0, f1 = fcntl(1, F_GETFD) >= 0, f2 = fcntl(2, F_GETFD) >= 0;
    int log = open("fds.log", O_WRONLY | O_CREAT | O_APPEND, 0600);
    int n = snprintf(out, sizeof out, "open 0 1 2: %d %d %d, new fd %d\n", f0, f1, f2, log);
    if (write(log, out, n) != n) return 1;
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "inherit")) {
    char b[8] = {0};
    printf("kept fd: %d, cloexec fd: %d, dupfd_cloexec: %d, pipe2: %d\n", fcntl(10, F_GETFD), fcntl(11, F_GETFD), fcntl(12, F_GETFD), fcntl(13, F_GETFD));
    if (read(10, b, 3) == 3) printf("offset goes on: %s\n", b);
    struct sigaction a;
    sigaction(SIGUSR1, 0, &a); printf("caught is default: %d\n", a.sa_handler == SIG_DFL);
    sigaction(SIGUSR2, 0, &a); printf("ignored stays: %d\n", a.sa_handler == SIG_IGN);
    sigset_t s; sigprocmask(SIG_BLOCK, 0, &s); printf("mask stays: %d\n", sigismember(&s, SIGHUP));
    sigpending(&s); printf("pending stays: %d\n", sigismember(&s, SIGHUP));
    mode_t m = umask(0); printf("umask stays: %03o\n", m);
    char cwd[512]; printf("cwd stays: %d\n", getcwd(cwd, sizeof cwd) && strstr(cwd, "/sub") != 0);
    return 0;
  }
  if (argc > 1) { printf("unknown mode [%s]\n", argv[1]); return 98; }
  clearenv();
  setenv("ONE", "1", 1);
  setenv("TWO", "2", 1);
  setenv("KEY", "parent", 1);
  if (copyself("prog", 0755)) { printf("copy failed %s\n", en(errno)); return 1; }
  mkdir("bin", 0755);
  copyself("bin/onpath", 0755);
  char *env1[] = {"KEY=given", 0}, *env0[] = {0};
  char *a[] = {"x", "show", "one", "", "three four", 0};
  RUN("execl", execl("./prog", "x", "show", "one", "", "three four", (char *)0));
  RUN("execle", execle("./prog", "x", "show", "e", (char *)0, env1));
  RUN("execv", execv("./prog", a));
  RUN("execve", execve("./prog", a, env1));
  RUN("execve empty env", execve("./prog", a, env0));
  RUN("execve null env", execve("./prog", a, 0));
  RUN("execvp slash", execvp("./prog", a));
  RUN("execlp proc", execlp("/proc/self/exe", "x", "show", "p", (char *)0));
  char path[600], cwd[500];
  if (!getcwd(cwd, sizeof cwd)) return 1;
  snprintf(path, sizeof path, "/nonexistent:%s/bin", cwd);
  setenv("PATH", path, 1);
  RUN("execvp search", execvp("onpath", a));
  RUN("execlp search", execlp("onpath", "x", "show", "l", (char *)0));
  RUN("execvpe search", execvpe("onpath", a, env1));
  RUN("execvp empty name", execvp("", a));
  RUN("execvp not found", execvp("nothere", a));
  setenv("PATH", "", 1);
  RUN("execvp empty PATH", execvp("onpath", a));
  RUN("execv no search", execv("onpath", a));
  snprintf(path, sizeof path, ":%s", "/nonexistent");
  setenv("PATH", path, 1);
  RUN("execvp empty entry", execvp("prog", a));
  mkdir("noaccess", 0755);
  write_file("noaccess/onpath", "x", 0644);
  snprintf(path, sizeof path, "%s/noaccess:/nonexistent", cwd);
  setenv("PATH", path, 1);
  RUN("execvp only unrunnable", execvp("onpath", a));
  snprintf(path, sizeof path, "%s/noaccess:%s/bin", cwd, cwd);
  setenv("PATH", path, 1);
  RUN("execvp past unrunnable", execvp("onpath", a));
  unsetenv("PATH");

  write_file("plain", "not a program\n", 0755);
  write_file("noexec", "not a program\n", 0644);
  copyself("copy644", 0644);
  write_file("empty", "", 0755);
  RUN("ENOENT", execv("./nothere", a));
  RUN("empty path", execv("", a));
  RUN("directory", execv("./bin", a));
  RUN("mode 644 text", execv("./noexec", a));
  RUN("mode 644 program", execv("./copy644", a));
  RUN("ENOEXEC", execv("./plain", a));
  RUN("empty file", execv("./empty", a));
  RUN("ENOTDIR", execv("./plain/x", a));
  char longname[400];
  memset(longname, 'n', 300); longname[300] = 0;
  RUN("long name", execv(longname, a));
  symlink("loopb", "loopa"); symlink("loopa", "loopb");
  RUN("ELOOP", execv("./loopa", a));
  symlink("prog", "linked");
  RUN("through a link", execv("./linked", a));

  // Sizes: one argument may have 131071 bytes and its end.
  static char big[140000];
  memset(big, 'a', sizeof big - 1);
  big[131071] = 0;
  RUN("arg 131071", execl("./prog", "x", "show", big, (char *)0));
  big[131071] = 'a'; big[131072] = 0;
  RUN("arg 131072", execl("./prog", "x", "show", big, (char *)0));
  big[100000] = 0;
  { char *many[64]; int n = 0; many[n++] = "x"; many[n++] = "show"; for (int i = 0; i < 10; i++) many[n++] = big; many[n] = 0;
    RUN("ten of 100000", execv("./prog", many));
    n = 2; for (int i = 0; i < 40; i++) many[n++] = big; many[n] = 0;
    RUN("forty of 100000", execv("./prog", many)); }
  { static char ev[131200]; memset(ev, 'e', sizeof ev - 1); memcpy(ev, "KEY=", 4); ev[131071] = 0; char *env2[] = {ev, 0};
    RUN("env 131071", execle("./prog", "x", "show", (char *)0, (char *const *)env2) );
    ev[131071] = 'e'; ev[131072] = 0;
    RUN("env 131072", execle("./prog", "x", "show", (char *)0, (char *const *)env2)); }
  { static char *lots[20002]; int n = 0; lots[n++] = "x"; lots[n++] = "show"; while (n < 6) lots[n++] = "q"; lots[n] = 0;
    for (; n < 20000; n++) lots[n] = "y"; lots[n] = 0;
    fflush(stdout); pid_t p = fork(); if (p == 0) { int nul = open("/dev/null", O_WRONLY); dup2(nul, 1); execv("./prog", lots); _exit(99); } await("20000 args", p); }

  // Scripts.
  write_file("s1", "#!./prog show\n", 0755);
  RUN("script", execl("./s1", "zero", "u1", "u2", (char *)0));
  write_file("s2", "#! \t./prog   show  a b\t c   \nrest\n", 0755);
  RUN("script spaces", execl("./s2", "zero", "u1", (char *)0));
  write_file("s3", "#!./prog argv0\n", 0755);
  RUN("script argv0", execl("./s3", "zero", (char *)0));
  write_file("s4", "#!./s1 more\n", 0755);
  RUN("nested", execl("./s4", "zero", "u", (char *)0));
  write_file("s5", "#!./s4\n", 0755); write_file("s6", "#!./s5\n", 0755); write_file("s7", "#!./s6\n", 0755); write_file("s8", "#!./s7\n", 0755);
  RUN("nested 4", execl("./s6", "zero", (char *)0));
  RUN("nested 6", execl("./s8", "zero", (char *)0));
  write_file("self", "#!./self\n", 0755);
  RUN("interpreter itself", execl("./self", "zero", (char *)0));
  write_file("nointerp", "#!./nothere\n", 0755);
  RUN("interpreter missing", execl("./nointerp", "zero", (char *)0));
  write_file("dirinterp", "#!./bin\n", 0755);
  RUN("interpreter directory", execl("./dirinterp", "zero", (char *)0));
  write_file("blank", "#!   \n", 0755);
  RUN("interpreter blank", execl("./blank", "zero", (char *)0));
  write_file("nonl", "#!./prog show", 0755);
  RUN("no newline", execl("./nonl", "zero", (char *)0));
  { char line[600]; memset(line, 0, sizeof line); strcpy(line, "#!./prog show "); size_t n = strlen(line); memset(line + n, 'L', 500); line[n + 500] = '\n';
    write_file("longline", line, 0755);
    fflush(stdout); pid_t p = fork(); if (p == 0) { execl("./longline", "zero", (char *)0); printf("long line: -1 %s\n", en(errno)); fflush(stdout); _exit(99); } await("long line", p);
    memset(line, 0, sizeof line); strcpy(line, "#!./prog show "); memset(line + n, 'M', 127 - n); strcat(line, "\n"); write_file("line127", line, 0755);
    RUN("line of 127", execl("./line127", "zero", (char *)0));
    memset(line, 0, sizeof line); strcpy(line, "#!"); memset(line + 2, '/', 300); strcpy(line + 302, "prog\n"); write_file("longinterp", line, 0755);
    RUN("interpreter past the buffer", execl("./longinterp", "zero", (char *)0)); }
  write_file("s9", "#!./prog show\n", 0644);
  RUN("script mode 644", execl("./s9", "zero", (char *)0));
  { char *noargs[] = {0}; fflush(stdout); pid_t p = fork(); if (p == 0) { execv("./s3", noargs); _exit(99); } await("no argv", p); }

  // Descriptors 0, 1 and 2 closed.
  unlink("fds.log");
  for (int mask = 1; mask < 8; mask += 2) {
    fflush(stdout);
    pid_t p = fork();
    if (p == 0) { for (int i = 0; i < 3; i++) if (mask >> i & 1) close(i); execl("./prog", "x", "fds", (char *)0); _exit(99); }
    await("closed fds", p);
  }
  { char b[400] = {0}; int fd = open("fds.log", O_RDONLY); if (read(fd, b, 399) > 0) fputs(b, stdout); close(fd); }

  // What stays.
  mkdir("sub", 0755);
  write_file("data", "abcdefgh", 0644);
  fflush(stdout);
  pid_t p = fork();
  if (p == 0) {
    int fd = open("data", O_RDONLY), pf[2];
    char b[2];
    if (read(fd, b, 2) != 2) _exit(1);
    dup2(fd, 10);
    dup2(fd, 11); fcntl(11, F_SETFD, FD_CLOEXEC);
    fcntl(fd, F_DUPFD_CLOEXEC, 12);
    if (pipe2(pf, O_CLOEXEC)) _exit(2);
    fcntl(pf[0], F_DUPFD_CLOEXEC, 13);
    signal(SIGUSR1, handler);
    signal(SIGUSR2, SIG_IGN);
    sigset_t s; sigemptyset(&s); sigaddset(&s, SIGHUP); sigprocmask(SIG_BLOCK, &s, 0);
    raise(SIGHUP);
    umask(027);
    atexit(atx);
    printf("buffered and lost?");
    if (chdir("sub")) _exit(3);
    execl("../prog", "x", "inherit", (char *)0);
    _exit(99);
  }
  await("inherit", p);
  p = fork();
  if (p == 0) { pthread_t t; pthread_create(&t, 0, thread_exec, 0); for (;;) pause(); }
  await("exec from a thread", p);

  // fexecve of a file the program wrote.
  { int fd = open("prog", O_RDONLY);
    RUN("fexecve", fexecve(fd, a, env1));
    RUN("fexecve cloexec program", (fcntl(fd, F_SETFD, FD_CLOEXEC), fexecve(fd, a, env1)));
    close(fd);
    RUN("fexecve closed", fexecve(fd, a, env1)); }
  // Last, the program replaces itself: the status is the new one's.
  fflush(stdout);
  execl("./prog", "x", "show", "last", (char *)0);
  return 1;
}
