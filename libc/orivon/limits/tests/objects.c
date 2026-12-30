// The kernel objects a family may hold: at the most, one more fails with the errno Linux gives when its own count is used
// up, and after they are released another can be made at once.
// covers: f:inotify_init1 f:mq_open f:semget f:msgget f:posix_openpt f:pipe2
// build: fork
// limit: 120
// linux: no, the counts Linux allows differ from one computer to the next
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/inotify.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/resource.h>
#include <sys/sem.h>
#include "en.h"
static int held[20000];
#define MOST 20000
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  struct rlimit l; getrlimit(RLIMIT_NOFILE, &l); l.rlim_cur = 100000; setrlimit(RLIMIT_NOFILE, &l);
  int n = 0, why = 0;
  while (n < MOST && (held[n] = inotify_init1(0)) >= 0) n++;
  why = errno; printf("inotify %d %s\n", n, n < MOST ? en(why) : "no end");
  for (int i = 0; i < n; i++) close(held[i]);
  int f = inotify_init1(0); printf("again %d\n", f >= 0); close(f);

  char name[32]; mqd_t q[2000]; n = 0;
  while (n < 2000) { sprintf(name, "/lim%d", n); struct mq_attr a = {.mq_maxmsg = 1, .mq_msgsize = 16}; q[n] = mq_open(name, O_CREAT | O_EXCL | O_RDWR, 0600, &a); if (q[n] < 0) break; n++; }
  why = errno; printf("mq %d %s\n", n, n < 2000 ? en(why) : "no end");
  for (int i = 0; i < n; i++) { mq_close(q[i]); sprintf(name, "/lim%d", i); mq_unlink(name); }
  mqd_t one = mq_open("/limx", O_CREAT | O_RDWR, 0600, 0); printf("again %d\n", one >= 0); mq_close(one); mq_unlink("/limx");

  n = 0; while (n < MOST && (held[n] = msgget(IPC_PRIVATE, 0600)) >= 0) n++;
  why = errno; printf("msg %d %s\n", n, n < MOST ? en(why) : "no end");
  for (int i = 0; i < n; i++) msgctl(held[i], IPC_RMID, 0);
  f = msgget(IPC_PRIVATE, 0600); printf("again %d\n", f >= 0); msgctl(f, IPC_RMID, 0);

  n = 0; while (n < MOST && (held[n] = semget(IPC_PRIVATE, 1, 0600)) >= 0) n++;
  why = errno; printf("sem %d %s\n", n, n < MOST ? en(why) : "no end");
  for (int i = 0; i < n; i++) semctl(held[i], 0, IPC_RMID);
  f = semget(IPC_PRIVATE, 1, 0600); printf("again %d\n", f >= 0); semctl(f, 0, IPC_RMID);

  n = 0; while (n < 2000 && (held[n] = posix_openpt(O_RDWR | O_NOCTTY)) >= 0) n++;
  why = errno; printf("pty %d %s\n", n, n < 2000 ? en(why) : "no end");
  for (int i = 0; i < n; i++) close(held[i]);
  f = posix_openpt(O_RDWR | O_NOCTTY); printf("again %d\n", f >= 0); close(f);

  // Many pipes with nobody reading: each still takes a page, and a full one says so.
  static int p[1500][2]; n = 0; while (n < 1500 && pipe2(p[n], O_NONBLOCK) == 0) n++;
  printf("pipes %d\n", n);
  static char page[4096]; long took = 0; int stuck = 0, full = 0;
  for (int i = 0; i < n; i++) {
    long mine = 0; ssize_t w;
    while ((w = write(p[i][1], page, sizeof page)) > 0) mine += w;
    if (errno == EAGAIN) full++;
    if (mine < 4096) stuck++;
    took += mine;
  }
  printf("each took a page %d, full ones say EAGAIN %d\n", stuck == 0, full == n);
  fprintf(stderr, "held %ld bytes\n", took);
  for (int i = 0; i < n; i++) { close(p[i][0]); close(p[i][1]); }
  int q2[2]; pipe2(q2, O_NONBLOCK); long t = 0; ssize_t w; while ((w = write(q2[1], page, sizeof page)) > 0) t += w; printf("after: a pipe takes %ld\n", t);
  return 0;
}
