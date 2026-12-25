// A second name of a file cannot be on another file system.
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static void show(const char *label, const char *from, const char *to) {
  int result = linkat(AT_FDCWD, from, AT_FDCWD, to, 0);
  printf("%s: %s\n", label, result ? errname(errno) : "ok");
  if (!result) unlink(to);
}

int main(void) {
  close(open("/tmp/link-across", O_CREAT | O_WRONLY, 0600));
  close(open("/dev/shm/link-across", O_CREAT | O_WRONLY, 0600));
  show("tmp to shm", "/tmp/link-across", "/dev/shm/link-across-2");
  show("shm to tmp", "/dev/shm/link-across", "/tmp/link-across-2");
  show("tmp to proc", "/tmp/link-across", "/proc/link-across");
  show("tmp to dev", "/tmp/link-across", "/dev/link-across");
  show("from proc", "/proc/self/status", "/tmp/link-across-6");
  show("within tmp", "/tmp/link-across", "/tmp/link-across-3");
  show("within shm", "/dev/shm/link-across", "/dev/shm/link-across-3");
  show("tmp to the working folder", "/tmp/link-across", "link-across-4");
  show("over one that is there", "/tmp/link-across", "/tmp/link-across");
  show("from what is not there", "/tmp/link-across-none", "/dev/shm/link-across-5");
  unlink("/tmp/link-across");
  unlink("/dev/shm/link-across");
  return 0;
}
