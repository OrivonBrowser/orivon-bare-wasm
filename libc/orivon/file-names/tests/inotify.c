// Every kind of inotify event, the watch descriptors, and the manual's errors.
// build: fork
// limit: 60
// covers: f:inotify_init f:inotify_init1 f:inotify_add_watch f:inotify_rm_watch
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "say.h"
static int in, wd, wf;
static void mask(unsigned m) {
#define B(x) if (m & x) printf(" %s", #x + 3);
  B(IN_ACCESS) B(IN_MODIFY) B(IN_ATTRIB) B(IN_CLOSE_WRITE) B(IN_CLOSE_NOWRITE) B(IN_OPEN) B(IN_MOVED_FROM) B(IN_MOVED_TO)
  B(IN_CREATE) B(IN_DELETE) B(IN_DELETE_SELF) B(IN_MOVE_SELF) B(IN_UNMOUNT) B(IN_Q_OVERFLOW) B(IN_IGNORED) B(IN_ISDIR)
}
// Prints every event that is waiting, waiting a little for the first.
static void drain(const char *label) {
  struct pollfd p = {in, POLLIN, 0}; char b[8192] __attribute__((aligned(8))); unsigned cookie = 0;
  printf("%s:", label);
  while (poll(&p, 1, 700) > 0) {
    ssize_t n = read(in, b, sizeof b); if (n <= 0) break;
    for (char *q = b; q < b + n;) { struct inotify_event *e = (void *)q;
      printf(" [%s", e->wd == wd ? "dir" : e->wd == wf ? "file" : e->wd == -1 ? "none" : "other"); if (e->len) printf("/%s", e->name); mask(e->mask);
      if (e->mask & IN_MOVED_FROM) cookie = e->cookie;
      if (e->mask & IN_MOVED_TO) printf(" %s", cookie && e->cookie == cookie ? "cookie-pairs" : "cookie-alone");
      printf("]"); if (e->len % sizeof(struct inotify_event)) printf("(odd len)"); q += sizeof *e + e->len; }
    p.revents = 0;
  }
  printf("\n"); fflush(stdout);
}
int main(void) {
  char b[64];
  in = inotify_init(); T("init", in >= 0); T("init blocking", !(fcntl(in, F_GETFL) & O_NONBLOCK)); T("init no cloexec", !(fcntl(in, F_GETFD) & FD_CLOEXEC)); close(in);
  in = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); T("init1", in >= 0); T("nonblock", fcntl(in, F_GETFL) & O_NONBLOCK); T("cloexec", fcntl(in, F_GETFD) & FD_CLOEXEC);
  R("empty read", read(in, b, sizeof b)); close(in);
  R("init1 bad flags", inotify_init1(0x1));
  in = inotify_init1(0); mkdir("d", 0755);
  R("add no file", inotify_add_watch(in, "nofile", IN_ALL_EVENTS));
  R("add empty mask", inotify_add_watch(in, "d", 0));
  R("add bad fd", inotify_add_watch(99, "d", IN_CREATE));
  { int f = open("plain", O_CREAT | O_WRONLY, 0644); R("add not inotify", inotify_add_watch(f, "d", IN_CREATE)); R("rm not inotify", inotify_rm_watch(f, 1)); close(f); }
  R("add onlydir on file", inotify_add_watch(in, "plain", IN_CREATE | IN_ONLYDIR));
  R("add through file", inotify_add_watch(in, "plain/x", IN_CREATE));
  { char n[400]; memset(n, 'a', 300); n[300] = 0; R("add long name", inotify_add_watch(in, n, IN_CREATE)); }
  R("rm bad wd", inotify_rm_watch(in, 12345));
  R("rm bad fd", inotify_rm_watch(99, 1));
  wd = inotify_add_watch(in, "d", IN_ALL_EVENTS); T("watch", wd >= 1); wf = -2;
  int fd = open("d/a", O_CREAT | O_WRONLY, 0644); drain("create");
  write(fd, "hello", 5); drain("write");
  write(fd, "a", 1); write(fd, "b", 1); drain("two writes coalesce");
  ftruncate(fd, 2); drain("ftruncate");
  close(fd); drain("close written");
  fd = open("d/a", O_RDONLY); drain("open read"); read(fd, b, 1); drain("read"); close(fd); drain("close read");
  chmod("d/a", 0600); drain("chmod");
  { struct timespec ts[2] = {{1000, 0}, {2000, 0}}; utimensat(AT_FDCWD, "d/a", ts, 0); drain("utime"); }
  rename("d/a", "d/b"); drain("rename inside");
  link("d/b", "d/c"); drain("link");
  unlink("d/c"); drain("unlink link");
  symlink("b", "d/s"); drain("symlink"); unlink("d/s"); drain("unlink symlink");
  mkdir("d/sub", 0755); drain("mkdir"); rmdir("d/sub"); drain("rmdir");
  rename("d/b", "out"); drain("moved out"); rename("out", "d/in"); drain("moved in");
  // A watch of a file of its own, and both together.
  wf = inotify_add_watch(in, "d/in", IN_ALL_EVENTS); T("second watch", wf > wd);
  fd = open("d/in", O_WRONLY); drain("open, both"); write(fd, "1", 1); drain("write, both"); close(fd); drain("close, both");
  R("same path same wd", inotify_add_watch(in, "d/in", IN_MODIFY) - wf);
  fd = open("d/in", O_WRONLY); write(fd, "2", 1); close(fd); drain("mask replaced");
  R("mask add", inotify_add_watch(in, "d/in", IN_ATTRIB | IN_MASK_ADD) - wf);
  chmod("d/in", 0644); drain("after add");
  R("mask create on existing", inotify_add_watch(in, "d/in", IN_ATTRIB | IN_MASK_CREATE));
  R("add and create both", inotify_add_watch(in, "d/in", IN_ATTRIB | IN_MASK_CREATE | IN_MASK_ADD));
  inotify_add_watch(in, "d/in", IN_ALL_EVENTS);
  rename("d/in", "d/in2"); drain("move self");
  unlink("d/in2"); drain("delete self");
  R("rm after ignored", inotify_rm_watch(in, wf));
  R("rm", inotify_rm_watch(in, wd)); drain("ignored");
  R("rm twice", inotify_rm_watch(in, wd));
  close(open("d/x", O_CREAT | O_WRONLY, 0644)); drain("nothing after rm");
  // oneshot
  wd = inotify_add_watch(in, "d", IN_CREATE | IN_ONESHOT); close(open("d/o1", O_CREAT | O_WRONLY, 0644)); close(open("d/o2", O_CREAT | O_WRONLY, 0644)); drain("oneshot");
  // IN_DONT_FOLLOW watches the link itself.
  symlink("d", "ld"); wd = inotify_add_watch(in, "ld", IN_ALL_EVENTS | IN_DONT_FOLLOW); close(open("d/y", O_CREAT | O_WRONLY, 0644)); drain("dont follow");
  inotify_rm_watch(in, wd); drain("rm link watch");
  // A watched folder that is removed.
  mkdir("gone", 0755); wd = inotify_add_watch(in, "gone", IN_ALL_EVENTS); rmdir("gone"); drain("watched folder removed");
  // FIONREAD and a small buffer.
  wd = inotify_add_watch(in, "d", IN_CREATE); close(open("d/n1", O_CREAT | O_WRONLY, 0644)); usleep(200000);
  { int n = 0; R("fionread", ioctl(in, FIONREAD, &n)); T("fionread counts", n >= (int)sizeof(struct inotify_event) + 3); }
  R("read too small", read(in, b, 8)); drain("still there");
  // Another program changes, while this one blocks in read.
  { pid_t p = fork(); if (p == 0) { usleep(300000); close(open("d/child", O_CREAT | O_WRONLY, 0644)); _exit(0); }
    char e[4096] __attribute__((aligned(8))); ssize_t n = read(in, e, sizeof e); T("blocked read wakes", n > 0 && !strcmp(((struct inotify_event *)e)->name, "child")); waitpid(p, 0, 0); }
  // A forked child reads the same queue.
  { pid_t p = fork(); if (p == 0) { close(open("d/fromchild", O_CREAT | O_WRONLY, 0644)); drain("child reads"); _exit(0); } waitpid(p, 0, 0); drain("parent after child"); }
  close(in); return 0;
}
