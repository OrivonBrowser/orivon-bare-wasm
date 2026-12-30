// posix_spawn and posix_spawnp: every file action and attribute, and what they answer when they cannot.
// limit: 90
// covers: f:posix_spawn f:posix_spawnp f:posix_spawn_file_actions_init f:posix_spawn_file_actions_destroy f:posix_spawn_file_actions_addclose
// covers: f:posix_spawn_file_actions_adddup2 f:posix_spawn_file_actions_addopen f:posix_spawn_file_actions_addchdir_np f:posix_spawn_file_actions_addfchdir_np
// covers: f:posix_spawnattr_init f:posix_spawnattr_destroy f:posix_spawnattr_setflags f:posix_spawnattr_getflags f:posix_spawnattr_setpgroup f:posix_spawnattr_getpgroup
// covers: f:posix_spawnattr_setsigmask f:posix_spawnattr_getsigmask f:posix_spawnattr_setsigdefault f:posix_spawnattr_getsigdefault
// covers: f:posix_spawnattr_setschedparam f:posix_spawnattr_getschedparam f:posix_spawnattr_setschedpolicy f:posix_spawnattr_getschedpolicy
#include "common.h"
#include <sched.h>
#include <spawn.h>
extern char **environ;

static int child(int argc, char **argv) {
  if (!strcmp(argv[1], "fds")) {
    for (int i = 2; i < argc; i++) printf("fd %s open=%d\n", argv[i], fcntl(atoi(argv[i]), F_GETFD) >= 0);
  } else if (!strcmp(argv[1], "cwd")) {
    char b[600];
    char *s = getcwd(b, sizeof b) ? strrchr(b, '/') : 0;
    printf("child cwd ends %s\n", s ? s : "?");
  } else if (!strcmp(argv[1], "read")) {
    char b[64] = {0};
    ssize_t n = read(atoi(argv[2]), b, 63);
    printf("child read %zd [%s]\n", n, b);
  } else if (!strcmp(argv[1], "sigs")) {
    sigset_t s;
    sigprocmask(SIG_BLOCK, 0, &s);
    printf("blocked HUP=%d USR1=%d\n", sigismember(&s, SIGHUP), sigismember(&s, SIGUSR1));
    struct sigaction a;
    sigaction(SIGUSR2, 0, &a); printf("USR2 %s\n", a.sa_handler == SIG_IGN ? "ignored" : a.sa_handler == SIG_DFL ? "default" : "caught");
    sigaction(SIGINT, 0, &a); printf("INT %s\n", a.sa_handler == SIG_IGN ? "ignored" : a.sa_handler == SIG_DFL ? "default" : "caught");
  } else if (!strcmp(argv[1], "env")) {
    printf("KEY=%s\n", getenv("KEY") ? getenv("KEY") : "(none)");
  }
  return 3;
}

static void run(const char *label, const char *path, posix_spawn_file_actions_t *fa, posix_spawnattr_t *at, char **argv, char **env, int search) {
  pid_t p = -7;
  fflush(stdout);
  int e = (search ? posix_spawnp : posix_spawn)(&p, path, fa, at, argv, env);
  if (e) { printf("%s: error %s\n", label, en(e)); errno = 0; printf("%s: nothing left behind %d\n", label, waitpid(-1, 0, WNOHANG) == -1 && errno == ECHILD); }
  else await(label, p);
  fflush(stdout);
}
#define ERR(label, call) do { int e_ = (call); printf("%s: %s\n", label, en(e_)); } while (0)
#define ARGS(...) ((char *[]){"x", __VA_ARGS__, 0})

int main(int argc, char **argv) {
  if (argc > 1) return child(argc, argv);
  char *env1[] = {"KEY=given", 0};
  setenv("KEY", "parent", 1);
  if (copyself("prog", 0755)) return 1;
  mkdir("bin", 0755); copyself("bin/onpath", 0755);
  mkdir("sub", 0755);
  int fd = open("data", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (write(fd, "file-data", 9) != 9) return 1;
  close(fd);

  run("plain", "./prog", 0, 0, ARGS("env"), environ, 0);
  run("given env", "./prog", 0, 0, ARGS("env"), env1, 0);
  run("missing", "./nothere", 0, 0, ARGS("env"), environ, 0);
  run("directory", "./bin", 0, 0, ARGS("env"), environ, 0);
  run("not a program", "./data", 0, 0, ARGS("env"), environ, 0);
  run("posix_spawn does not search", "onpath", 0, 0, ARGS("env"), environ, 0);
  setenv("PATH", "bin", 1);
  run("posix_spawnp searches", "onpath", 0, 0, ARGS("env"), env1, 1);
  run("posix_spawnp missing", "nothere", 0, 0, ARGS("env"), env1, 1);
  run("posix_spawnp slash", "./prog", 0, 0, ARGS("env"), env1, 1);
  unsetenv("PATH");
  { pid_t p; fflush(stdout); int e = posix_spawn(0, "./prog", 0, 0, ARGS("env"), env1); (void)p; int st; wait(&st); printf("null pid: %s\n", en(e)); status("null pid child", st); }

  posix_spawn_file_actions_t fa;
  SAY("fa init", posix_spawn_file_actions_init(&fa));
  ERR("addclose -1", posix_spawn_file_actions_addclose(&fa, -1));
  ERR("adddup2 -1", posix_spawn_file_actions_adddup2(&fa, -1, 3));
  ERR("adddup2 to -1", posix_spawn_file_actions_adddup2(&fa, 1, -1));
  ERR("addopen -1", posix_spawn_file_actions_addopen(&fa, -1, "data", O_RDONLY, 0));
  ERR("addfchdir -1", posix_spawn_file_actions_addfchdir_np(&fa, -1));
  SAY("fa destroy", posix_spawn_file_actions_destroy(&fa));

  posix_spawn_file_actions_init(&fa);
  {
    char path[16] = "data";
    SAY("addopen", posix_spawn_file_actions_addopen(&fa, 7, path, O_RDONLY, 0));
    strcpy(path, "zzzz"); // the path was copied
    posix_spawn_file_actions_adddup2(&fa, 7, 8);
    posix_spawn_file_actions_addclose(&fa, 7);
    run("open dup close", "./prog", &fa, 0, ARGS("fds", "7", "8"), environ, 0);
    run("same actions again", "./prog", &fa, 0, ARGS("read", "8"), environ, 0);
  }
  posix_spawn_file_actions_destroy(&fa);

  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addclose(&fa, 57);
  run("close of a closed one", "./prog", &fa, 0, ARGS("fds", "57"), environ, 0);
  posix_spawn_file_actions_destroy(&fa);
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, 57, 3);
  run("dup2 of a closed one", "./prog", &fa, 0, ARGS("env"), environ, 0);
  posix_spawn_file_actions_destroy(&fa);
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addopen(&fa, 7, "nothere", O_RDONLY, 0);
  run("open of a missing one", "./prog", &fa, 0, ARGS("env"), environ, 0);
  posix_spawn_file_actions_destroy(&fa);

  fd = open("data", O_RDONLY);
  dup2(fd, 20); fcntl(20, F_SETFD, FD_CLOEXEC); close(fd);
  run("cloexec is closed", "./prog", 0, 0, ARGS("fds", "20"), environ, 0);
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, 20, 20);
  run("dup2 on itself keeps it", "./prog", &fa, 0, ARGS("fds", "20"), environ, 0);
  SAY("the parent's flag stays", fcntl(20, F_GETFD));
  posix_spawn_file_actions_destroy(&fa);
  close(20);

  posix_spawn_file_actions_init(&fa);
  SAY("addopen create", posix_spawn_file_actions_addopen(&fa, 1, "out.txt", O_WRONLY | O_CREAT | O_TRUNC, 0600));
  posix_spawn_file_actions_adddup2(&fa, 1, 2);
  run("stdout to a file", "./prog", &fa, 0, ARGS("env"), env1, 0);
  { char b[100] = {0}; struct stat st; fd = open("out.txt", O_RDONLY); if (read(fd, b, 99) > 0) printf("file has %s", b); fstat(fd, &st); printf("mode %03o\n", st.st_mode & 0777); close(fd); }
  posix_spawn_file_actions_destroy(&fa);

  { int pf[2]; if (pipe(pf)) return 1;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, pf[1], 1);
    posix_spawn_file_actions_addclose(&fa, pf[0]);
    posix_spawn_file_actions_addclose(&fa, pf[1]);
    pid_t p; fflush(stdout);
    int e = posix_spawn(&p, "./prog", &fa, 0, ARGS("env"), env1);
    close(pf[1]);
    char b[100] = {0}; size_t got = 0; ssize_t n;
    while (!e && (n = read(pf[0], b + got, 99 - got)) > 0) got += n;
    printf("through a pipe: %s", b);
    close(pf[0]);
    await("pipe child", p);
    posix_spawn_file_actions_destroy(&fa); }

  posix_spawn_file_actions_init(&fa);
  SAY("addchdir", posix_spawn_file_actions_addchdir_np(&fa, "sub"));
  posix_spawn_file_actions_addopen(&fa, 9, "../data", O_RDONLY, 0);
  run("chdir then relative open", "../prog", &fa, 0, ARGS("read", "9"), environ, 0);
  run("chdir", "../prog", &fa, 0, ARGS("cwd"), environ, 0);
  posix_spawn_file_actions_destroy(&fa);
  { int dir = open("sub", O_RDONLY | O_DIRECTORY);
    posix_spawn_file_actions_init(&fa);
    SAY("addfchdir", posix_spawn_file_actions_addfchdir_np(&fa, dir));
    run("fchdir", "../prog", &fa, 0, ARGS("cwd"), environ, 0);
    posix_spawn_file_actions_destroy(&fa); close(dir); }
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addchdir_np(&fa, "nowhere");
  run("chdir to nowhere", "./prog", &fa, 0, ARGS("cwd"), environ, 0);
  posix_spawn_file_actions_destroy(&fa);
  { char b[600]; printf("the parent did not move %d\n", getcwd(b, sizeof b) && !strstr(b, "/sub")); }
  { posix_spawn_file_actions_init(&fa);
    for (int i = 0; i < 200; i++) posix_spawn_file_actions_adddup2(&fa, 1, 100 + i);
    run("200 actions", "./prog", &fa, 0, ARGS("fds", "100", "299"), environ, 0);
    posix_spawn_file_actions_destroy(&fa); }

  posix_spawnattr_t at;
  SAY("attr init", posix_spawnattr_init(&at));
  short f = -1; pid_t pg = -1; sigset_t s, t; struct sched_param sp; int pol = -1;
  posix_spawnattr_getflags(&at, &f); posix_spawnattr_getpgroup(&at, &pg); posix_spawnattr_getschedpolicy(&at, &pol);
  memset(&sp, 0x55, sizeof sp); posix_spawnattr_getschedparam(&at, &sp);
  memset(&t, 0x55, sizeof t); posix_spawnattr_getsigmask(&at, &t);
  printf("at first: flags %d pgroup %d policy %d priority %d mask-empty %d\n", f, (int)pg, pol, sp.sched_priority, !sigismember(&t, SIGHUP));
  memset(&t, 0x55, sizeof t); posix_spawnattr_getsigdefault(&at, &t);
  printf("default set at first empty %d\n", !sigismember(&t, SIGHUP));
  SAY("setflags all", posix_spawnattr_setflags(&at, POSIX_SPAWN_RESETIDS | POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSCHEDPARAM | POSIX_SPAWN_SETSCHEDULER));
  posix_spawnattr_getflags(&at, &f); printf("flags %d\n", f);
  ERR("setflags unknown", posix_spawnattr_setflags(&at, 0x4000));
  posix_spawnattr_getflags(&at, &f); printf("flags after %d\n", f);
  SAY("setpgroup", posix_spawnattr_setpgroup(&at, 4321)); posix_spawnattr_getpgroup(&at, &pg); printf("pgroup %d\n", (int)pg);
  sigemptyset(&s); sigaddset(&s, SIGHUP);
  SAY("setsigmask", posix_spawnattr_setsigmask(&at, &s)); posix_spawnattr_getsigmask(&at, &t); printf("mask HUP %d USR1 %d\n", sigismember(&t, SIGHUP), sigismember(&t, SIGUSR1));
  sigemptyset(&s); sigaddset(&s, SIGUSR2);
  SAY("setsigdefault", posix_spawnattr_setsigdefault(&at, &s)); posix_spawnattr_getsigdefault(&at, &t); printf("default USR2 %d HUP %d\n", sigismember(&t, SIGUSR2), sigismember(&t, SIGHUP));
  sp.sched_priority = 0;
  SAY("setschedparam", posix_spawnattr_setschedparam(&at, &sp)); sp.sched_priority = 9; posix_spawnattr_getschedparam(&at, &sp); printf("priority %d\n", sp.sched_priority);
  SAY("setschedpolicy", posix_spawnattr_setschedpolicy(&at, SCHED_OTHER)); posix_spawnattr_getschedpolicy(&at, &pol); printf("policy %d\n", pol);

  signal(SIGUSR2, SIG_IGN);
  signal(SIGINT, SIG_IGN);
  sigemptyset(&s); sigaddset(&s, SIGUSR1); sigprocmask(SIG_BLOCK, &s, 0);
  run("no attributes", "./prog", 0, 0, ARGS("sigs"), environ, 0);
  posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
  run("mask and default", "./prog", 0, &at, ARGS("sigs"), environ, 0);
  posix_spawnattr_setflags(&at, 0);
  run("set but no flags", "./prog", 0, &at, ARGS("sigs"), environ, 0);
  posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSCHEDULER);
  run("scheduler", "./prog", 0, &at, ARGS("env"), environ, 0);
  posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSID);
  run("new session", "./prog", 0, &at, ARGS("env"), environ, 0);
  posix_spawnattr_setpgroup(&at, 0);
  posix_spawnattr_setflags(&at, POSIX_SPAWN_SETPGROUP);
  run("new group", "./prog", 0, &at, ARGS("env"), environ, 0);
  SAY("attr destroy", posix_spawnattr_destroy(&at));

  // Many in a row, and several at once.
  { int ok = 0; for (int i = 0; i < 200; i++) { pid_t p; int st; if (!posix_spawn(&p, "./prog", 0, 0, ARGS("none"), environ) && waitpid(p, &st, 0) == p && WIFEXITED(st) && WEXITSTATUS(st) == 3) ok++; }
    printf("200 in a row: %d\n", ok); }
  { pid_t ps[20]; int ok = 0, started = 0; for (int i = 0; i < 20; i++) if (!posix_spawn(&ps[started], "./prog", 0, 0, ARGS("none"), environ)) started++;
    for (int i = 0; i < started; i++) { int st; if (waitpid(ps[i], &st, 0) == ps[i] && WIFEXITED(st) && WEXITSTATUS(st) == 3) ok++; }
    printf("20 at once: %d %d\n", started, ok); }
  return 0;
}
