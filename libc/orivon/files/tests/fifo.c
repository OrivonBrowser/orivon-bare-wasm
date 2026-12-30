// A named pipe in a family: the usual reader and writer, the non-blocking answers, unlinking while open.
// build: eh
// covers: f:mkfifo f:mkfifoat f:mknod f:open f:read f:rename f:stat f:unlink f:write
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

static const char *err(int result) { return result < 0 ? errname(errno) : "ok"; }

static void *writer(void *arg) {
  int fd = open(arg, O_WRONLY);
  write(fd, "from a thread", 13);
  close(fd);
  return 0;
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  chdir("/tmp");
  unlink("fifo"); unlink("fifo2"); unlink("node"); unlink("moved");
  printf("mkfifo %s\n", err(mkfifo("fifo", 0600)));
  printf("again %s\n", err(mkfifo("fifo", 0600)));
  struct stat st;
  stat("fifo", &st);
  printf("is fifo %d size %ld\n", S_ISFIFO(st.st_mode) != 0, (long)st.st_size);
  printf("nonblock writer %s\n", err(open("fifo", O_WRONLY | O_NONBLOCK)));
  int reader = open("fifo", O_RDONLY | O_NONBLOCK);
  printf("nonblock reader %s\n", err(reader));
  char buf[64] = {0};
  printf("read with no writer %zd\n", read(reader, buf, sizeof buf));
  int w = open("fifo", O_WRONLY | O_NONBLOCK);
  printf("now a writer %s\n", err(w));
  printf("read empty %s\n", err(read(reader, buf, sizeof buf)));
  write(w, "abc", 3);
  struct pollfd p = {reader, POLLIN, 0};
  poll(&p, 1, 100);
  printf("poll in %d\n", (p.revents & POLLIN) != 0);
  int got = read(reader, buf, sizeof buf);
  printf("got %d %.*s\n", got, got, buf);
  close(w);
  printf("end %zd\n", read(reader, buf, sizeof buf));
  close(reader);

  pthread_t thread;
  pthread_create(&thread, 0, writer, "fifo");
  reader = open("fifo", O_RDONLY);
  memset(buf, 0, sizeof buf);
  got = read(reader, buf, sizeof buf);
  pthread_join(thread, 0);
  printf("blocking open got %d %s\n", got, buf);
  close(reader);

  int both = open("fifo", O_RDWR);
  write(both, "x", 1);
  printf("rdwr %zd\n", read(both, buf, 1));
  int w2 = open("fifo", O_WRONLY), r2 = open("fifo", O_RDONLY);
  printf("unlink while open %s\n", err(unlink("fifo")));
  write(w2, "y", 1);
  ssize_t still = read(r2, buf, 1);
  printf("still read %zd %c\n", still, buf[0]);
  close(both); close(r2);
  printf("broken %s\n", err(write(w2, "z", 1)));
  close(w2);
  printf("gone %s\n", err(stat("fifo", &st)));

  printf("mknod fifo %s\n", err(mknod("fifo2", S_IFIFO | 0600, 0)));
  printf("rename %s\n", err(rename("fifo2", "moved")));
  stat("moved", &st);
  printf("moved is fifo %d\n", S_ISFIFO(st.st_mode) != 0);
  printf("mknod file %s\n", err(mknod("node", S_IFREG | 0600, 0)));
  stat("node", &st);
  printf("is file %d\n", S_ISREG(st.st_mode) != 0);
  printf("mknod device %s\n", err(mknod("dev", S_IFCHR | 0600, makedev(1, 3))));
  printf("mkfifo no folder %s\n", err(mkfifo("none/f", 0600)));
  printf("mkfifoat %s\n", err(mkfifoat(AT_FDCWD, "fifo", 0600)));
  unlink("fifo"); unlink("moved"); unlink("node");
  return 0;
}
