// A thread asleep in each call that waits is cancelled there, runs its clean-up and frees what it held, pthreads(7), pthread_cancel(3).
// limit: 90
// covers: f:pthread_cancel f:epoll_wait f:mq_receive f:msgrcv f:waitpid f:waitid f:wait f:sigwait f:sigtimedwait f:accept f:recv f:pthread_testcancel f:pthread_setcanceltype
#include "t.h"
#include <fcntl.h>
#include <mqueue.h>
#include <poll.h>
#include <sched.h>
#include <pthread.h>
#include <semaphore.h>
#include <spawn.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/file.h>
#include <sys/msg.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#ifndef ROUNDS
#define ROUNDS 20
#endif
static int p[2], full[2], sv[2], lsn, ep, efd, qid; static mqd_t mq, mqfull; static pid_t child;
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER; static sem_t sem;
static pthread_t sleeper; static char big[1 << 20]; static volatile unsigned long spin;
static struct timespec later(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 60; return t; }
static void c_read(void) { char c; read(p[0], &c, 1); }
static void c_write(void) { write(full[1], big, sizeof big); }
static void c_recv(void) { char c; recv(sv[0], &c, 1, 0); }
static void c_recvmsg(void) { char c; struct iovec v = {&c, 1}; struct msghdr h = {.msg_iov = &v, .msg_iovlen = 1}; recvmsg(sv[0], &h, 0); }
static void c_accept(void) { accept(lsn, 0, 0); }
static void c_poll(void) { struct pollfd f = {p[0], POLLIN, 0}; poll(&f, 1, -1); }
static void c_ppoll(void) { struct pollfd f = {p[0], POLLIN, 0}; ppoll(&f, 1, 0, 0); }
static void c_select(void) { fd_set f; FD_ZERO(&f); FD_SET(p[0], &f); select(p[0] + 1, &f, 0, 0, 0); }
static void c_pselect(void) { fd_set f; FD_ZERO(&f); FD_SET(p[0], &f); pselect(p[0] + 1, &f, 0, 0, 0, 0); }
static void c_epoll(void) { struct epoll_event e; epoll_wait(ep, &e, 1, -1); }
static void c_eventfd(void) { eventfd_t v; eventfd_read(efd, &v); }
static void c_mqrecv(void) { char b[64]; mq_receive(mq, b, 64, 0); }
static void c_mqsend(void) { mq_send(mqfull, "x", 1, 0); }
static void c_mqtimed(void) { char b[64]; struct timespec t = later(); mq_timedreceive(mq, b, 64, 0, &t); }
static void c_msgrcv(void) { struct { long t; char b[8]; } b; msgrcv(qid, &b, 8, 0, 0); }
static void c_wait(void) { int s; wait(&s); }
static void c_waitpid(void) { int s; waitpid(child, &s, 0); }
static void c_waitid(void) { siginfo_t s; waitid(P_PID, child, &s, WEXITED); }
static void c_sem(void) { sem_wait(&sem); }
static void c_semtimed(void) { struct timespec t = later(); sem_timedwait(&sem, &t); }
static void unlock(void *a) { pthread_mutex_unlock(a); }
static void c_cond(void) { pthread_mutex_lock(&m); pthread_cleanup_push(unlock, &m); for (;;) pthread_cond_wait(&cv, &m); pthread_cleanup_pop(1); }
static void c_condtimed(void) { struct timespec t = later(); pthread_mutex_lock(&m); pthread_cleanup_push(unlock, &m); while (!pthread_cond_timedwait(&cv, &m, &t)) ; pthread_cleanup_pop(1); }
static void c_join(void) { pthread_join(sleeper, 0); }
static void c_sleep(void) { sleep(60); }
static void c_usleep(void) { usleep(900000); usleep(60000000); }
static void c_nanosleep(void) { struct timespec t = {60, 0}; nanosleep(&t, 0); }
static void c_clock(void) { struct timespec t = {60, 0}; clock_nanosleep(CLOCK_MONOTONIC, 0, &t, 0); }
static void c_pause(void) { pause(); }
static void c_sigsuspend(void) { sigset_t s; sigemptyset(&s); sigsuspend(&s); }
static void c_sigwait(void) { sigset_t s; int g; sigemptyset(&s); sigaddset(&s, SIGUSR1); sigwait(&s, &g); }
static void c_sigwaitinfo(void) { sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); sigwaitinfo(&s, 0); }
static void c_sigtimedwait(void) { sigset_t s; struct timespec t = {60, 0}; sigemptyset(&s); sigaddset(&s, SIGUSR1); sigtimedwait(&s, 0, &t); }
static void c_lockw(void) { struct flock l = {.l_type = F_WRLCK, .l_whence = SEEK_SET}; int fd = open("locked", O_RDWR); fcntl(fd, F_OFD_SETLKW, &l); }
static void c_testcancel(void) { for (;;) pthread_testcancel(); }
static void c_async(void) { int o; pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &o); for (;;) spin++; }

#define C(n) {#n, c_##n}
static const struct { const char *name; void (*f)(void); } calls[] = { C(read), C(write), C(recv), C(recvmsg), C(accept), C(poll), C(ppoll), C(select), C(pselect), C(epoll), C(eventfd), C(mqrecv), C(mqsend), C(mqtimed),
  C(msgrcv), C(wait), C(waitpid), C(waitid), C(sem), C(semtimed), C(cond), C(condtimed), C(join), C(sleep), C(usleep), C(nanosleep), C(clock), C(pause), C(sigsuspend), C(sigwait), C(sigwaitinfo), C(sigtimedwait),
  C(lockw), C(testcancel), C(async) };
static _Atomic int in, cleaned; static volatile int now;
static void clean(void *a) { cleaned++; }
static void *body(void *a) { pthread_cleanup_push(clean, 0); in = 1; calls[now].f(); pthread_cleanup_pop(0); return "returned"; }
static void *forever(void *a) { for (;;) pause(); }

int main(int argc, char **argv) {
  if (argc > 1) { for (;;) pause(); }
  pipe(p); pipe(full); fcntl(full[1], F_SETFL, O_NONBLOCK); while (write(full[1], big, 4096) > 0) ; fcntl(full[1], F_SETFL, 0);
  socketpair(AF_UNIX, SOCK_STREAM, 0, sv); efd = eventfd(0, 0);
  struct sockaddr_un a = {AF_UNIX, "listener"}; unlink("listener"); lsn = socket(AF_UNIX, SOCK_STREAM, 0); bind(lsn, (void *)&a, sizeof a); listen(lsn, 1);
  ep = epoll_create1(0); struct epoll_event e = {EPOLLIN, {0}}; epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e);
  struct mq_attr at = {.mq_maxmsg = 1, .mq_msgsize = 64}; mq_unlink("/fsa"); mq_unlink("/fsb"); mq = mq_open("/fsa", O_CREAT | O_RDWR, 0600, &at); mqfull = mq_open("/fsb", O_CREAT | O_RDWR, 0600, &at); mq_send(mqfull, "y", 1, 0);
  qid = msgget(IPC_PRIVATE, 0600 | IPC_CREAT); sem_init(&sem, 0, 0);
  int lk = open("locked", O_RDWR | O_CREAT, 0600); struct flock l = {.l_type = F_WRLCK, .l_whence = SEEK_SET}; fcntl(lk, F_OFD_SETLKW, &l);
  char *av[] = {argv[0], "child", 0}; char *ev[] = {0}; posix_spawn(&child, "/proc/self/exe", 0, 0, av, ev);
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); pthread_sigmask(SIG_BLOCK, &s, 0);
  every(ITIMER_REAL, 0, 0);
  pthread_create(&sleeper, 0, forever, 0);
  int good = 0;
  for (now = 0; now < sizeof calls / sizeof *calls; now++) {
    int ok = 0, stuck = 0; cleaned = 0;
    for (int r = 0; r < ROUNDS && !stuck; r++) {
      pthread_t t; void *v = 0; in = 0; pthread_create(&t, 0, body, 0);
      while (!in) sched_yield();
      /* asleep in the call, or, every other round, only on its way in */
      if (r % 2 == 0) usleep(2000);
      pthread_cancel(t);
      struct timespec lim = later(); lim.tv_sec -= 54;
      if (pthread_timedjoin_np(t, &v, &lim)) { stuck = 1; break; }
      ok += v == PTHREAD_CANCELED;
    }
    if (ok == ROUNDS && cleaned == ROUNDS) good++; else SAY("%s: cancelled %d cleaned %d stuck %d", calls[now].name, ok, cleaned, stuck);
  }
  SAY("%d of %d calls cancelled every time", good, (int)(sizeof calls / sizeof *calls));
  SAY("the mutex is free %d", pthread_mutex_trylock(&m) == 0);
  kill(child, SIGKILL); int st; SAY("the child is still there to wait for %d", waitpid(child, &st, 0) == child && WTERMSIG(st) == SIGKILL);
  mq_unlink("/fsa"); mq_unlink("/fsb"); msgctl(qid, IPC_RMID, 0); fflush(stdout); _exit(0);
}
