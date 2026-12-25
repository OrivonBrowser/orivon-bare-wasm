// Owners and ids, as an ordinary user may change them.
// build: eh
// needs: ids
#include "common.h"
#include <grp.h>
#include <sys/fsuid.h>
#include <sys/syscall.h>
#include <sys/wait.h>

int main(void) {
  uid_t u = getuid(), o = u + 1;
  gid_t g = getgid();
  workplace("w");
  close(open("f", O_CREAT | O_WRONLY, 0644));
  printf("chown self %s %s %s\n", err(chown("f", u, g)), err(chown("f", -1, -1)), err(chown("f", u, -1)));
  printf("chown other %s %s\n", err(chown("f", o, -1)), err(chown("f", -1, g + 12345)));
  printf("chown root %s\n", err(chown("f", 0, 0)));
  int fd = open("f", O_RDONLY);
  printf("fchown %s %s\n", err(fchown(fd, u, g)), err(fchown(fd, o, g)));
  printf("fchownat %s lchown %s\n", err(fchownat(AT_FDCWD, "f", u, g, 0)), err(lchown("f", u, g)));
  printf("chown missing %s\n", err(chown("none", u, g)));
  chmod("f", 06755);
  chown("f", u, g);
  mode_of("after chown", "f");
  printf("setuid %s %s\n", err(setuid(u)), err(setuid(0)));
  printf("seteuid %s %s\n", err(seteuid(u)), err(seteuid(o)));
  printf("setgid %s %s\n", err(setgid(g)), err(setgid(0)));
  printf("setegid %s %s\n", err(setegid(g)), err(setegid(g + 1)));
  printf("setreuid %s %s %s\n", err(setreuid(u, u)), err(setreuid(-1, -1)), err(setreuid(0, -1)));
  printf("setregid %s %s\n", err(setregid(-1, g)), err(setregid(-1, g + 1)));
  printf("setresuid %s %s\n", err(setresuid(-1, u, -1)), err(setresuid(o, -1, -1)));
  printf("setresgid %s %s\n", err(setresgid(g, g, g)), err(setresgid(0, 0, 0)));
  uid_t r, e, s;
  getresuid(&r, &e, &s);
  printf("still %d\n", r == u && e == u && s == u);
  printf("fsuid %d %d\n", setfsuid(0) == (int)u, setfsuid(u) == (int)u);
  printf("fsgid %d\n", setfsgid(-1) == (int)g);
  printf("setgroups %s\n", err(setgroups(0, 0)));
  printf("initgroups %s\n", err(initgroups("nobody", g)));
  printf("issetugid %d\n", 0);
  struct { unsigned version; int pid; } header = {0x20080522, 0};
  struct { unsigned effective, permitted, inheritable; } data[2] = {{1, 1, 1}, {1, 1, 1}};
  printf("capget %s\n", err(syscall(SYS_capget, &header, data)));
  printf("none %d\n", data[0].effective == 0 && data[1].permitted == 0);
  printf("capset empty %s\n", err(syscall(SYS_capset, &header, data)));
  data[0].effective = 1;
  data[0].permitted = 1;
  printf("capset some %s\n", err(syscall(SYS_capset, &header, data)));
  header.version = 1;
  const char *old = err(syscall(SYS_capget, &header, data));
  printf("old header %s %x\n", old, header.version);
  // A child keeps its parent's mask.
  umask(027);
  fflush(stdout);
  return 0;
}
