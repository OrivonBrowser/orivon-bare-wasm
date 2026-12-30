// covers: f:epoll_ctl f:epoll_create1 f:link f:rename f:semctl f:msgrcv f:timerfd_create f:signalfd f:fcntl
// What Linux answers where a call meets something it cannot do, and what F_GETFL says of the files that wake a program.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <sys/timerfd.h>

static void say(const char *what, long r) {
  if (r == -1 && errno == ERANGE) printf("%s: ERANGE\n", what);
  else if (r == -1) printf("%s: %s\n", what, strerror(errno));
  else printf("%s: %ld\n", what, r);
}

int main(void) {
  int ep = epoll_create1(0);
  struct epoll_event e = { .events = EPOLLIN };
  say("epoll add itself", epoll_ctl(ep, EPOLL_CTL_ADD, ep, &e));
  say("epoll mod itself", epoll_ctl(ep, EPOLL_CTL_MOD, ep, &e));
  say("epoll del itself", epoll_ctl(ep, EPOLL_CTL_DEL, ep, &e));

  mkdir("d", 0755);
  mkdir("d/e", 0755);
  close(open("d/f", O_CREAT | O_WRONLY, 0644));
  say("link folder onto a folder", link("d", "d"));
  say("link folder onto a file", link("d", "d/f"));
  say("link folder to a new name", link("d", "g"));
  say("rename file onto the folder above", rename("d/f", "d"));
  say("rename folder onto the folder above", rename("d/e", "d"));
  unlink("d/f");
  rmdir("d/e");
  rmdir("d");

  int sem = semget(IPC_PRIVATE, 1, 0600);
  say("setval -1", semctl(sem, 0, SETVAL, -1));
  say("setval -1 of no semaphore", semctl(sem, 1, SETVAL, -1));
  say("setval of no semaphore", semctl(sem, 1, SETVAL, 1));
  semctl(sem, 0, IPC_RMID);

  int q = msgget(IPC_PRIVATE, 0600);
  struct { long type; char text[16]; } m = { 3, "hello" };
  msgsnd(q, &m, 5, 0);
  say("copy into too little room", msgrcv(q, &m, 0, 0, MSG_COPY | MSG_NOERROR | IPC_NOWAIT));
  say("cut into too little room", msgrcv(q, &m, 2, 0, MSG_NOERROR | IPC_NOWAIT));
  msgctl(q, IPC_RMID, 0);

  sigset_t s;
  sigemptyset(&s);
  int fds[3] = { eventfd(0, 0), timerfd_create(CLOCK_MONOTONIC, 0), signalfd(-1, &s, 0) };
  const char *names[3] = { "eventfd", "timerfd", "signalfd" };
  for (int i = 0; i < 3; i++) {
    printf("%s access mode %d\n", names[i], fcntl(fds[i], F_GETFL) & O_ACCMODE);
    if (i) say("  write to it", write(fds[i], "12345678", 8));
    char path[64], link[64] = { 0 };
    snprintf(path, sizeof path, "/proc/self/fd/%d", fds[i]);
    if (readlink(path, link, sizeof link - 1) < 0) strcpy(link, "none");
    printf("  %s\n", link);
    close(fds[i]);
  }
  return 0;
}
