// Process groups and daemon(): a group of a child, signals and waits to it, and the errors.
// build: fork
// covers: f:getpgrp f:getpgid f:setpgid f:setpgrp f:daemon b:60
#include "common.h"

int main(void) {
  SAY("getpgrp is getpgid 0", getpgrp() == getpgid(0));
  SAY("group positive", getpgrp() > 0);
  SAY("getpgid nobody", getpgid(999999));
  SAY("setpgid negative", setpgid(0, -1));
  SAY("setpgid nobody", setpgid(999999, 0));
  SAY("setpgid to no group", setpgid(0, 999999));
  int p[2];
  if (pipe(p)) return 1;
  pid_t c = fork();
  if (c == 0) { close(p[1]); char b; if (read(p[0], &b, 1) < 0) {} _exit(0); }
  SAY("child starts in the parent's", getpgid(c) == getpgrp());
  SAY("setpgid child", setpgid(c, c));
  SAY("getpgid child", getpgid(c) == c);
  SAY("kill the group", kill(-c, SIGTERM));
  int st = 0;
  SAY("wait for the group", waitpid(-c, &st, 0) == c);
  status("child", st);
  close(p[0]); close(p[1]);
  c = fork();
  if (c == 0) {
    pid_t me = getpid();
    SAY("setpgid self", setpgid(0, 0));
    SAY("leader now", getpgrp() == me && getpgid(me) == me);
    SAY("setpgrp again", setpgrp());
    SAY("own again", getpgrp() == me);
    pid_t g = fork();
    if (g == 0) { SAY("grandchild in it", getpgrp() == me); _exit(0); }
    await("grandchild", g);
    SAY("a leader starts no session", setsid());
    _exit(0);
  }
  await("group leader", c);

  if (pipe(p)) return 1;
  fflush(stdout);
  c = fork();
  if (c == 0) {
    close(p[0]);
    if (daemon(1, 1)) _exit(1);
    if (write(p[1], getsid(0) > 0 ? "d" : "?", 1) < 0) {}
    _exit(0);
  }
  close(p[1]);
  await("daemon's parent", c);
  char b = 0;
  SAY("heard from the daemon", read(p[0], &b, 1));
  printf("it ran on %c\n", b);
  close(p[0]);
  if (pipe(p)) return 1;
  c = fork();
  if (c == 0) {
    if (chdir("/tmp")) {}
    if (daemon(0, 0)) _exit(1);
    char cwd[64] = "";
    int ok = getcwd(cwd, sizeof cwd) && !strcmp(cwd, "/");
    ok = ok && write(1, "lost\n", 5) == 5;
    if (write(p[1], ok ? "y" : "n", 1) < 0) {}
    _exit(0);
  }
  close(p[1]);
  await("second parent", c);
  SAY("heard", read(p[0], &b, 1));
  printf("at the root and quiet %c\n", b);
  return 0;
}
