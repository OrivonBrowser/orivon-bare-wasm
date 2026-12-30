// What inotify tells of changes the program and its child make to a watched folder and file.
// build: fork
// covers: f:fork f:inotify_add_watch f:inotify_rm_watch f:poll f:read f:unlink
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int fd;
static int ids[8];
static const char *names[8];
static int count;

static int watch(const char *path, unsigned mask) {
  int wd = inotify_add_watch(fd, path, mask);
  if (wd < 0) { printf("add %s: %s\n", path, strerror(errno)); return wd; }
  for (int i = 0; i < count; i++) if (ids[i] == wd) return wd;
  ids[count] = wd;
  names[count++] = path;
  return wd;
}

static void tell(const char *step) {
  static const struct { unsigned bit; const char *name; } bits[] = {
    {IN_ACCESS, "ACCESS"}, {IN_MODIFY, "MODIFY"}, {IN_ATTRIB, "ATTRIB"}, {IN_CLOSE_WRITE, "CLOSE_WRITE"},
    {IN_CLOSE_NOWRITE, "CLOSE_NOWRITE"}, {IN_OPEN, "OPEN"}, {IN_MOVED_FROM, "MOVED_FROM"}, {IN_MOVED_TO, "MOVED_TO"},
    {IN_CREATE, "CREATE"}, {IN_DELETE, "DELETE"}, {IN_DELETE_SELF, "DELETE_SELF"}, {IN_MOVE_SELF, "MOVE_SELF"},
    {IN_UNMOUNT, "UNMOUNT"}, {IN_Q_OVERFLOW, "Q_OVERFLOW"}, {IN_IGNORED, "IGNORED"}, {IN_ISDIR, "ISDIR"}};
  printf("-- %s\n", step);
  static char buffer[8192] __attribute__((aligned(8)));
  unsigned cookie = 0;
  for (;;) {
    int length = read(fd, buffer, sizeof buffer);
    if (length <= 0) { if (length < 0 && errno != EAGAIN) printf("read: %s\n", strerror(errno)); break; }
    for (char *at = buffer; at < buffer + length;) {
      struct inotify_event *event = (struct inotify_event *)at;
      const char *which = "?";
      for (int i = 0; i < count; i++) if (ids[i] == event->wd) which = names[i];
      printf("%s", which);
      if (event->len) printf(" %s", event->name);
      for (unsigned i = 0; i < sizeof bits / sizeof *bits; i++) if (event->mask & bits[i].bit) printf(" %s", bits[i].name);
      if (event->cookie) { printf(cookie == event->cookie ? " same-cookie" : " cookie"); cookie = event->cookie; }
      if (event->len % 16) printf(" len-not-padded");
      printf("\n");
      at += sizeof *event + event->len;
    }
  }
}

static void write_file(const char *path, const char *text) {
  int file = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (file < 0) { printf("open %s: %s\n", path, strerror(errno)); return; }
  write(file, text, strlen(text));
  close(file);
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
  printf("init %d, cloexec %d\n", fd >= 0, fcntl(fd, F_GETFD) & FD_CLOEXEC);
  mkdir("d", 0755);
  watch("d", IN_ALL_EVENTS);
  write_file("d/a", "hello");
  tell("create and write");
  write_file("d/a", "again");
  tell("rewrite");
  int file = open("d/a", O_RDONLY);
  char byte[16];
  read(file, byte, sizeof byte);
  close(file);
  tell("read");
  watch("d/a", IN_ALL_EVENTS);
  utimensat(AT_FDCWD, "d/a", 0, 0);
  tell("times");
  file = open("d/a", O_WRONLY);
  tell("open for writing");
  ftruncate(file, 1);
  tell("truncate");
  close(file);
  tell("close");
  rename("d/a", "d/b");
  tell("rename");
  mkdir("d/sub", 0755);
  tell("mkdir");
  rename("d/b", "d/sub/b");
  tell("move out of the folder");
  unlink("d/sub/b");
  tell("unlink the watched file");
  rmdir("d/sub");
  tell("rmdir");

  write_file("d/c", "x");
  tell("another file");
  file = open("d/c", O_RDONLY);
  watch("d/c", IN_ALL_EVENTS);
  unlink("d/c");
  tell("unlink while open");
  close(file);
  tell("then close");

  write_file("d/one", "1");
  write_file("d/two", "2");
  tell("two files");
  watch("d/two", IN_ALL_EVENTS);
  rename("d/one", "d/two");
  tell("rename over a watched file");

  // A child's changes are told too.
  if (fork() == 0) { write_file("d/child", "c"); unlink("d/child"); _exit(0); }
  wait(0);
  tell("child");

  printf("bad fd %s\n", inotify_add_watch(99, "d", IN_CREATE) < 0 ? strerror(errno) : "ok");
  printf("not inotify %s\n", inotify_add_watch(0, "d", IN_CREATE) < 0 ? strerror(errno) : "ok");
  printf("missing %s\n", inotify_add_watch(fd, "nothing", IN_CREATE) < 0 ? strerror(errno) : "ok");
  printf("no events %s\n", inotify_add_watch(fd, "d", 0) < 0 ? strerror(errno) : "ok");
  printf("onlydir %s\n", inotify_add_watch(fd, "d/two", IN_CREATE | IN_ONLYDIR) < 0 ? strerror(errno) : "ok");
  printf("create mask on a watched %s\n", inotify_add_watch(fd, "d", IN_CREATE | IN_MASK_CREATE) < 0 ? strerror(errno) : "ok");

  int same = inotify_add_watch(fd, "d", IN_CREATE);
  printf("same watch %d\n", same == ids[0]);
  write_file("d/e", "e");
  tell("replaced mask");
  inotify_add_watch(fd, "d", IN_DELETE | IN_MASK_ADD);
  unlink("d/e");
  write_file("d/e", "e");
  tell("added mask");
  inotify_rm_watch(fd, ids[0]);
  tell("removed watch");
  printf("remove again %s\n", inotify_rm_watch(fd, ids[0]) < 0 ? strerror(errno) : "ok");

  int once = watch("d", IN_CREATE | IN_ONESHOT);
  write_file("d/f", "f");
  write_file("d/g", "g");
  tell("oneshot");
  printf("oneshot gone %d\n", inotify_rm_watch(fd, once) < 0);

  watch("d", IN_ALL_EVENTS);
  int gone = open("d/h", O_WRONLY | O_CREAT, 0644);
  unlink("d/h");
  write(gone, "x", 1);
  close(gone);
  tell("write after unlink");
  inotify_add_watch(fd, "d", IN_ALL_EVENTS | IN_EXCL_UNLINK);
  gone = open("d/h", O_WRONLY | O_CREAT, 0644);
  unlink("d/h");
  write(gone, "x", 1);
  close(gone);
  tell("excl unlink");

  // The size of what waits, a buffer too small, and poll.
  write_file("d/i", "i");
  int waiting = 0;
  ioctl(fd, FIONREAD, &waiting);
  printf("waiting %d\n", waiting);
  struct pollfd ready = {.fd = fd, .events = POLLIN};
  int polled = poll(&ready, 1, 0);
  printf("poll %d %d\n", polled, (ready.revents & POLLIN) != 0);
  char small[8];
  printf("small %s\n", read(fd, small, sizeof small) < 0 ? strerror(errno) : "ok");
  tell("drain");
  printf("empty poll %d\n", poll(&ready, 1, 0));
  ioctl(fd, FIONREAD, &waiting);
  printf("waiting %d\n", waiting);

  // A read that waits, woken by a child.
  int blocking = inotify_init();
  inotify_add_watch(blocking, "d", IN_CREATE);
  if (fork() == 0) { usleep(50000); write_file("d/late", "l"); _exit(0); }
  char buffer[256];
  printf("woken %d\n", read(blocking, buffer, sizeof buffer) > 0);
  wait(0);

  watch("d/i", IN_ALL_EVENTS);
  mkdir("e", 0755);
  watch("e", IN_ALL_EVENTS);
  tell("setup");
  rename("d/i", "e/i");
  tell("move between watched folders");
  rename("e", "e2");
  write_file("e2/j", "j");
  tell("watched folder renamed");
  unlink("e2/i");
  unlink("e2/j");
  rmdir("e2");
  tell("watched folder removed");
  return 0;
}
