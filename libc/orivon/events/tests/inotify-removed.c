// What a file removed while it is open and watched still tells, and the watches /proc/self/fdinfo lists.
// build: fork
// covers: f:fork f:sscanf
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void tell(int fd, const char *label, int folder) {
  static char buffer[8192] __attribute__((aligned(8)));
  static const struct { unsigned bit; const char *name; } bits[] = {
    {IN_ACCESS, "ACCESS"}, {IN_MODIFY, "MODIFY"}, {IN_ATTRIB, "ATTRIB"}, {IN_CLOSE_WRITE, "CLOSE_WRITE"}, {IN_CLOSE_NOWRITE, "CLOSE_NOWRITE"},
    {IN_OPEN, "OPEN"}, {IN_DELETE, "DELETE"}, {IN_DELETE_SELF, "DELETE_SELF"}, {IN_IGNORED, "IGNORED"}};
  printf("%s:", label);
  for (;;) {
    int length = read(fd, buffer, sizeof buffer);
    if (length <= 0) break;
    for (char *at = buffer; at < buffer + length;) {
      struct inotify_event *event = (struct inotify_event *)at;
      printf(" [%s", event->wd == folder ? "d" : "f");
      if (event->len) printf(" %s", event->name);
      for (unsigned i = 0; i < sizeof bits / sizeof *bits; i++) if (event->mask & bits[i].bit) printf(" %s", bits[i].name);
      printf("]");
      at += sizeof *event + event->len;
    }
  }
  printf("\n");
}

static void info(int fd) {
  char path[64], line[256];
  snprintf(path, sizeof path, "/proc/%d/fdinfo/%d", getpid(), fd);
  FILE *f = fopen(path, "r");
  while (f && fgets(line, sizeof line, f)) {
    unsigned wd, mask, ino, dev;
    if (sscanf(line, "inotify wd:%u ino:%x sdev:%x mask:%x", &wd, &ino, &dev, &mask) == 4) printf("watch %u mask %x\n", wd, mask);
  }
  if (f) fclose(f);
  else printf("no fdinfo\n");
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  system("rm -rf /tmp/inotify-removed");
  mkdir("/tmp/inotify-removed", 0700);
  chdir("/tmp/inotify-removed");
  int fd = inotify_init1(IN_NONBLOCK);

  close(open("a", O_CREAT | O_WRONLY, 0600));
  int folder = inotify_add_watch(fd, ".", IN_ALL_EVENTS);
  inotify_add_watch(fd, "a", IN_ALL_EVENTS);
  info(fd);
  int file = open("a", O_RDWR);
  tell(fd, "open", folder);
  unlink("a");
  tell(fd, "removed", folder);
  write(file, "1", 1);
  tell(fd, "written", folder);
  char byte;
  pread(file, &byte, 1, 0);
  tell(fd, "read", folder);
  fchmod(file, 0400);
  tell(fd, "chmod", folder);
  close(file);
  tell(fd, "closed", folder);
  info(fd);

  // With IN_EXCL_UNLINK the folder hears nothing of a removed file.
  inotify_add_watch(fd, ".", IN_MODIFY | IN_EXCL_UNLINK);
  info(fd);
  file = open("b", O_CREAT | O_RDWR, 0600);
  write(file, "1", 1);
  tell(fd, "written", folder);
  unlink("b");
  write(file, "1", 1);
  close(file);
  tell(fd, "written after removal", folder);

  // A name told as deleted is gone.
  inotify_add_watch(fd, ".", IN_DELETE);
  if (fork() == 0) {
    for (int i = 0; i < 200; i++) {
      char name[16];
      snprintf(name, sizeof name, "%d", i);
      close(open(name, O_CREAT | O_WRONLY, 0600));
      unlink(name);
    }
    _exit(0);
  }
  int seen = 0, opened = 0;
  fcntl(fd, F_SETFL, 0);
  static char buffer[4096] __attribute__((aligned(8)));
  while (seen < 200) {
    int length = read(fd, buffer, sizeof buffer);
    for (char *at = buffer; at < buffer + length;) {
      struct inotify_event *event = (struct inotify_event *)at;
      if (event->mask & IN_DELETE) {
        seen++;
        if (access(event->name, F_OK) == 0) opened++;
      }
      at += sizeof *event + event->len;
    }
  }
  wait(0);
  printf("deleted %d, still there %d\n", seen, opened);
  return 0;
}
