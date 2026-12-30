// The other cancellation points of pthreads(7) that can block: a message queue, a record lock, a child, a queue of System V.
// build: fork
// covers: f:pthread_cancel
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/file.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
static volatile int started; static mqd_t q; static int msq, lockfd, ep, p[2], sp[2]; static pid_t child;
static void clean(void *a) { }
#define POINT(name, ...) static void *t_##name(void *a) { pthread_cleanup_push(clean, 0); started = 1; for (;;) { __VA_ARGS__; } pthread_cleanup_pop(0); return 0; }
static char buf[8192];
POINT(mq_receive, mq_receive(q, buf, sizeof buf, 0))
POINT(msgrcv, struct { long t; char b[8]; } m; msgrcv(msq, &m, 8, 0, 0))
POINT(setlkw, struct flock l = { .l_type = F_WRLCK }; fcntl(lockfd, F_SETLKW, &l); usleep(1000))
POINT(lockf, lockf(lockfd, F_LOCK, 0); usleep(1000))
POINT(wait, int s; wait(&s); usleep(1000))
POINT(waitpid, int s; waitpid(child, &s, 0); usleep(1000))
POINT(waitid, siginfo_t i; waitid(P_PID, child, &i, WEXITED); usleep(1000))
POINT(epoll_pwait, struct epoll_event e; epoll_pwait(ep, &e, 1, -1, 0))
POINT(send, send(sp[0], buf, sizeof buf, 0))
static void run(const char *name, void *(*f)(void *)) {
  pthread_t t; void *r = 0; started = 0; pthread_create(&t, 0, f, 0); while (!started) usleep(1000); usleep(50000);
  int c = pthread_cancel(t); struct timespec d; clock_gettime(CLOCK_REALTIME, &d); d.tv_sec += 3;
  int j = pthread_timedjoin_np(t, &r, &d);
  printf("%s cancel %d %s\n", name, c, j ? "STILL RUNNING" : r == PTHREAD_CANCELED ? "canceled" : "returned");
}
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(60);
  struct mq_attr ma = { .mq_maxmsg = 2, .mq_msgsize = 8 }; mq_unlink("/rt-cancel"); q = mq_open("/rt-cancel", O_CREAT | O_RDWR, 0600, &ma);
  msq = msgget(IPC_PRIVATE, 0600);
  unlink("lk"); lockfd = open("lk", O_CREAT | O_RDWR, 0600);
  int gate[2], ready[2]; pipe(gate); pipe(ready);
  child = fork(); if (!child) { close(gate[1]); struct flock l = { .l_type = F_WRLCK }; int fd = open("lk", O_RDWR); fcntl(fd, F_SETLK, &l); write(ready[1], "r", 1); char c; read(gate[0], &c, 1); _exit(0); }
  close(gate[0]); char c; read(ready[0], &c, 1);
  ep = epoll_create1(0); pipe(p); struct epoll_event e = { EPOLLIN }; epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e); socketpair(AF_UNIX, SOCK_STREAM, 0, sp);
#define R(n) run(#n, t_##n)
  R(mq_receive); R(msgrcv); R(setlkw); R(lockf); R(wait); R(waitpid); R(waitid); R(epoll_pwait); R(send);
  close(gate[1]); waitpid(child, 0, 0); msgctl(msq, IPC_RMID, 0); mq_unlink("/rt-cancel"); unlink("lk"); return 0;
}
