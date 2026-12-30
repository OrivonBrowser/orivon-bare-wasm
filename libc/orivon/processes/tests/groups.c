// Sessions, and asking whether a program is alive. build: a child that is no leader may start a session.
// build: fork
// covers: f:setsid f:getsid b:57 b:59
#include "common.h"

int main(void) {
  pid_t me = getpid();
  SAY("alive: me", kill(me, 0));
  SAY("alive: parent", kill(getppid(), 0) == 0 || errno == EPERM);
  SAY("alive: nobody", kill(999999, 0));
  SAY("alive: bad signal", kill(me, 999));
  int p[2];
  if (pipe(p)) return 1;
  pid_t c = fork();
  if (c == 0) { close(p[1]); char b; if (read(p[0], &b, 1) < 0) {} _exit(0); }
  close(p[0]);
  SAY("alive: child", kill(c, 0));
  SAY("getsid 0 positive", getsid(0) >= 0);
  SAY("getsid own", getsid(me) == getsid(0));
  SAY("getsid child same", getsid(c) == getsid(0));
  SAY("getsid nobody", getsid(999999));
  close(p[1]);
  usleep(100000);
  SAY("alive: zombie", kill(c, 0));
  await("child", c);
  SAY("alive: reaped", kill(c, 0));
  fflush(stdout);
  c = fork();
  if (c == 0) {
    pid_t mine = getpid();
    SAY("setsid gives the pid", setsid() == mine);
    SAY("sid is mine", getsid(0) == mine);
    SAY("group is mine", getpgrp() == mine);
    SAY("setsid again", setsid());
    pid_t g = fork();
    if (g == 0) { printf("grandchild in the session %d\n", getsid(0) == mine); fflush(stdout); _exit(0); }
    await("grandchild", g);
    fflush(stdout);
    _exit(0);
  }
  await("session leader", c);
  SAY("mine unchanged", getsid(0) != c);
  return 0;
}
