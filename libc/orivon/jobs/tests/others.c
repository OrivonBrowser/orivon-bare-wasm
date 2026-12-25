// What changes the machine or reaches into another program, as Linux answers an ordinary user.
#define _GNU_SOURCE
#include "errname.h"
#include <sched.h>
#include <stdio.h>
#include <sys/klog.h>
#include <sys/personality.h>
#include <sys/ptrace.h>
#include <sys/reboot.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <time.h>
#include <unistd.h>

#define SHOW(what, call) do { errno = 0; long r = (call); printf("%s: %ld %s\n", what, r < 0 ? -1L : 0L, errname(r < 0 ? errno : 0)); } while (0)

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  SHOW("reboot", reboot(RB_AUTOBOOT));
  SHOW("sethostname", sethostname("x", 1));
  SHOW("setdomainname", setdomainname("x", 1));
  SHOW("vhangup", vhangup());
  struct timeval now;
  gettimeofday(&now, 0);
  SHOW("settimeofday", settimeofday(&now, 0));
  struct timex clock_state = { 0 };
  SHOW("adjtimex reads", adjtimex(&clock_state));
  clock_state.modes = ADJ_FREQUENCY;
  SHOW("adjtimex sets", adjtimex(&clock_state));
  SHOW("unshare files", unshare(CLONE_FILES));
  SHOW("unshare mounts", unshare(CLONE_NEWNS));
  SHOW("setns on a bad descriptor", setns(99, 0));
  SHOW("personality asked", personality(0xffffffff));
  return 0;
}
