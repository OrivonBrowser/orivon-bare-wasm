// Cancellation: at the cancellation points of pthreads(7), its states and types, and cleanup handlers.
// covers: f:pthread_cancel f:pthread_setcancelstate f:pthread_setcanceltype f:pthread_testcancel b:42
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <semaphore.h>
#include <stdlib.h>
#include <termios.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <sys/epoll.h>
#include <mqueue.h>
#include <sys/msg.h>
static int p[2], sp[2], lfd; static sem_t never; static volatile int started, cleaned;
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t C = PTHREAD_COND_INITIALIZER;
static void clean(void *a) { cleaned = cleaned * 10 + (int)(long)a; }
static void unlock(void *a) { cleaned = pthread_mutex_unlock(&M) == 0 ? 7 : 8; }
#define POINT(name, ...) static void *t_##name(void *a) { pthread_cleanup_push(clean, (void *)1L); started = 1; for (;;) { __VA_ARGS__; } pthread_cleanup_pop(0); return 0; }
static char buf[64];
POINT(read, read(p[0], buf, 1))
POINT(readv, struct iovec v = { buf, 1 }; readv(p[0], &v, 1))
POINT(recv, recv(sp[0], buf, 1, 0))
POINT(recvfrom, recvfrom(sp[0], buf, 1, 0, 0, 0))
POINT(recvmsg, struct iovec v = { buf, 1 }; struct msghdr m = { .msg_iov = &v, .msg_iovlen = 1 }; recvmsg(sp[0], &m, 0))
POINT(accept, accept(lfd, 0, 0))
POINT(poll, struct pollfd f = { p[0], POLLIN, 0 }; poll(&f, 1, -1))
POINT(ppoll, struct pollfd f = { p[0], POLLIN, 0 }; ppoll(&f, 1, 0, 0))
POINT(select, fd_set s; FD_ZERO(&s); FD_SET(p[0], &s); select(p[0] + 1, &s, 0, 0, 0))
POINT(pselect, fd_set s; FD_ZERO(&s); FD_SET(p[0], &s); pselect(p[0] + 1, &s, 0, 0, 0, 0))
POINT(epoll_wait, static int ep = -1; if (ep < 0) { ep = epoll_create1(0); struct epoll_event e = { EPOLLIN }; epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e); } struct epoll_event o; epoll_wait(ep, &o, 1, -1))
POINT(sleep, sleep(100))
POINT(usleep, usleep(100000000 / 1000))
POINT(nanosleep, struct timespec t = { 100, 0 }; nanosleep(&t, 0))
POINT(clock_nanosleep, struct timespec t = { 100, 0 }; clock_nanosleep(CLOCK_MONOTONIC, 0, &t, 0))
POINT(pause, pause())
POINT(sigsuspend, sigset_t s; sigemptyset(&s); sigsuspend(&s))
POINT(sigwait, sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR2); int sig; sigwait(&s, &sig))
POINT(sigwaitinfo, sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR2); sigwaitinfo(&s, 0))
POINT(sigtimedwait, sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR2); struct timespec t = { 100, 0 }; sigtimedwait(&s, 0, &t))
POINT(sem_wait, sem_wait(&never))
POINT(sem_timedwait, struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 100; sem_timedwait(&never, &t))
POINT(testcancel, pthread_testcancel())
POINT(fifo_open, open("fifo", O_RDONLY))
static void *idle_forever(void *a) { for (;;) pause(); return 0; }
POINT(join, pthread_t t; pthread_create(&t, 0, idle_forever, 0); pthread_cleanup_push((void (*)(void *))pthread_cancel, (void *)t); pthread_join(t, 0); pthread_cleanup_pop(0))
POINT(waitpid, waitpid(-1, 0, 0); usleep(1000))
POINT(write_full, static char big[65536]; write(p[1], big, sizeof big))
POINT(cond_wait, pthread_mutex_lock(&M); pthread_cleanup_push(unlock, 0); for (;;) pthread_cond_wait(&C, &M); pthread_cleanup_pop(0))
POINT(cond_timedwait, pthread_mutex_lock(&M); pthread_cleanup_push(unlock, 0); struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 100; for (;;) pthread_cond_timedwait(&C, &M, &t); pthread_cleanup_pop(0))
static void run(const char *name, void *(*f)(void *)) {
  pthread_t t; void *r = 0; started = cleaned = 0; pipe(p); socketpair(AF_UNIX, SOCK_STREAM, 0, sp);
  pthread_create(&t, 0, f, 0); while (!started) usleep(1000); usleep(30000);
  int c = pthread_cancel(t); struct timespec d; clock_gettime(CLOCK_REALTIME, &d); d.tv_sec += 3;
  int j = pthread_timedjoin_np(t, &r, &d);
  printf("%s cancel %d %s cleaned %d\n", name, c, j ? "STILL RUNNING" : r == PTHREAD_CANCELED ? "canceled" : "returned", cleaned);
  close(p[0]); close(p[1]); close(sp[0]); close(sp[1]);
}
static void *disabled(void *a) {
  int old = -1, x = pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &old); printf("disable %d old enabled %d\n", x, old == PTHREAD_CANCEL_ENABLE);
  started = 1; usleep(60000); pthread_testcancel(); puts("went past testcancel while disabled");
  pthread_cleanup_push(clean, (void *)1L); pthread_cleanup_push(clean, (void *)2L); pthread_cleanup_push(clean, (void *)3L);
  x = pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, &old); printf("enable %d old disabled %d\n", x, old == PTHREAD_CANCEL_DISABLE);
  pthread_testcancel(); puts("NOT canceled");
  pthread_cleanup_pop(0); pthread_cleanup_pop(0); pthread_cleanup_pop(0); return 0;
}
static void *popper(void *a) { pthread_cleanup_push(clean, (void *)4L); pthread_cleanup_push(clean, (void *)5L); pthread_cleanup_pop(1); pthread_cleanup_pop(0); return (void *)9L; }
static void *exiter(void *a) { pthread_cleanup_push(clean, (void *)1L); pthread_cleanup_push(clean, (void *)2L); pthread_exit((void *)3L); pthread_cleanup_pop(0); pthread_cleanup_pop(0); return 0; }
static pthread_key_t key; static void dtor(void *v) { cleaned = cleaned * 10 + 6; }
static void *order(void *a) { pthread_setspecific(key, (void *)1); pthread_cleanup_push(clean, (void *)1L); started = 1; pause(); pthread_cleanup_pop(0); return 0; }
static volatile long spin;
static void *asyncer(void *a) { int old = -1, x = pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &old); printf("settype async %d old deferred %d\n", x, old == PTHREAD_CANCEL_DEFERRED); started = 1; for (;;) spin++; return 0; }
static void *asyncsleep(void *a) { pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0); started = 1; for (;;) sleep(100); return 0; }
static void onusr(int s) {}
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(60); signal(SIGPIPE, SIG_IGN); signal(SIGUSR1, onusr);
  sem_init(&never, 0, 0); unlink("fifo"); mkfifo("fifo", 0600);
  lfd = socket(AF_UNIX, SOCK_STREAM, 0); struct sockaddr_un u = { AF_UNIX, "lsock" }; unlink("lsock"); bind(lfd, (void *)&u, sizeof u); listen(lfd, 1);
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR2); pthread_sigmask(SIG_BLOCK, &s, 0);
#define R(n) run(#n, t_##n)
  R(testcancel); R(read); R(readv); R(recv); R(recvfrom); R(recvmsg); R(accept); R(poll); R(ppoll); R(select); R(pselect); R(epoll_wait);
  R(sleep); R(usleep); R(nanosleep); R(clock_nanosleep); R(pause); R(sigsuspend); R(sigwait); R(sigwaitinfo); R(sigtimedwait);
  R(sem_wait); R(sem_timedwait); R(join); R(cond_wait); R(cond_timedwait); R(write_full); R(fifo_open);
  printf("mutex free after cond waits %d\n", pthread_mutex_trylock(&M)); pthread_mutex_unlock(&M);
  pthread_t t; void *r;
  cleaned = started = 0; pthread_create(&t, 0, disabled, 0); while (!started) usleep(1000); printf("cancel %d\n", pthread_cancel(t)); pthread_join(t, &r); printf("disabled then enabled: canceled %d, handlers %d\n", r == PTHREAD_CANCELED, cleaned);
  cleaned = 0; pthread_create(&t, 0, popper, 0); pthread_join(t, &r); printf("pop: ran %d, returned %ld\n", cleaned, (long)r);
  cleaned = 0; pthread_create(&t, 0, exiter, 0); pthread_join(t, &r); printf("exit: handlers %d value %ld\n", cleaned, (long)r);
  pthread_key_create(&key, dtor); cleaned = started = 0; pthread_create(&t, 0, order, 0); while (!started) usleep(1000); pthread_cancel(t); pthread_join(t, 0); printf("handlers before destructors %d\n", cleaned);
  started = 0; pthread_create(&t, 0, asyncsleep, 0); while (!started) usleep(1000); usleep(20000); pthread_cancel(t); { struct timespec d; clock_gettime(CLOCK_REALTIME, &d); d.tv_sec += 3; int j = pthread_timedjoin_np(t, &r, &d); printf("async in sleep %s\n", !j && r == PTHREAD_CANCELED ? "canceled" : "STILL RUNNING"); }
  { int old; printf("bad state %s\n", pthread_setcancelstate(7, &old) == EINVAL ? "EINVAL" : "other"); printf("bad type %s\n", pthread_setcanceltype(7, &old) == EINVAL ? "EINVAL" : "other"); }
  { pthread_t self = pthread_self(); pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, 0); printf("cancel self disabled %d\n", pthread_cancel(self)); pthread_testcancel(); puts("still here"); }
  unlink("fifo"); unlink("lsock"); return 0;
}
