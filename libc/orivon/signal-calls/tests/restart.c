// signal(7), "Interruption of system calls": which slow calls a handler ends with EINTR and which SA_RESTART takes up again.
// build: fork
// covers: o:SA_RESTART f:sigaction f:siginterrupt
#include <pthread.h>
#include <semaphore.h>
#include <mqueue.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <sys/epoll.h>
#include <sys/file.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include "t.h"

static volatile int runs;
static void h(int s) { runs++; }
static pthread_t target;
static void (*volatile wake)(void);
static void msleep(int ms) { struct timespec t = {ms / 1000, (ms % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
/* 120 ms in: the signal. 120 ms later: what the call waits for. */
static void *helper(void *a) { msleep(120); pthread_kill(target, SIGUSR1); msleep(150); wake(); return NULL; }

static int pf[2], sf[2], ls, lockfd, lockfd2, efd;
static sem_t sem; static mqd_t mq;
static struct sockaddr_in addr;
static char big[1 << 17];
static void w_pipe(void) { write(pf[1], "x", 1); }
static void w_drain(void) { fcntl(pf[0], F_SETFL, O_NONBLOCK); while (read(pf[0], big, sizeof big) > 0) ; fcntl(pf[0], F_SETFL, 0); }
static void w_sock(void) { write(sf[1], "x", 1); }
static void w_conn(void) { int c = socket(AF_INET, SOCK_STREAM, 0); connect(c, (void *)&addr, sizeof addr); }
static void w_sem(void) { sem_post(&sem); }
static void w_mq(void) { mq_send(mq, "m", 1, 0); }
static void w_flock(void) { flock(lockfd2, LOCK_UN); }
static void w_efd(void) { uint64_t one = 1; write(efd, &one, 8); }
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER; static int flag;
static void w_cv(void) { pthread_mutex_lock(&mu); flag = 1; pthread_cond_signal(&cv); pthread_mutex_unlock(&mu); }
static void w_none(void) { }

static void run(const char *what, long (*call)(void), void (*w)(void)) {
  for (int restart = 0; restart < 2; restart++) {
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = h; sa.sa_flags = restart ? SA_RESTART : 0; sigaction(SIGUSR1, &sa, NULL);
    runs = 0; wake = w; target = pthread_self(); pthread_t t; pthread_create(&t, NULL, helper, NULL);
    errno = 0; long r = call(); int e = errno;
    SAY("%s %s: %s%s, handler %d", what, restart ? "restart" : "plain", r < 0 ? "-1 " : "done", r < 0 ? en(e) : "", runs);
    pthread_join(t, NULL);
    /* leave nothing behind for the next round */
    fcntl(pf[0], F_SETFL, O_NONBLOCK); while (read(pf[0], big, sizeof big) > 0) ; fcntl(pf[0], F_SETFL, 0);
    fcntl(sf[0], F_SETFL, O_NONBLOCK); while (read(sf[0], big, sizeof big) > 0) ; fcntl(sf[0], F_SETFL, 0);
    while (!sem_trywait(&sem)) ; char m[64]; struct timespec past = {0, 0}; while (mq_timedreceive(mq, m, sizeof m, NULL, &past) >= 0) ;
    flag = 0;
    fcntl(ls, F_SETFL, O_NONBLOCK); for (int c; (c = accept(ls, NULL, NULL)) >= 0;) close(c); fcntl(ls, F_SETFL, 0);
    fcntl(efd, F_SETFL, O_NONBLOCK); uint64_t n; while (read(efd, &n, 8) > 0) ; fcntl(efd, F_SETFL, 0);
  }
}

static char b1[1];
static long c_read(void) { return read(pf[0], b1, 1); }
static long c_readv(void) { struct iovec v = {b1, 1}; return readv(pf[0], &v, 1); }
static long c_write(void) { fcntl(pf[1], F_SETFL, O_NONBLOCK); while (write(pf[1], big, 4096) > 0) ; fcntl(pf[1], F_SETFL, 0); return write(pf[1], big, 4096); }
static long c_recv(void) { return recv(sf[0], b1, 1, 0); }
static long c_recvfrom(void) { return recvfrom(sf[0], b1, 1, 0, NULL, NULL); }
static long c_recvmsg(void) { struct iovec v = {b1, 1}; struct msghdr m = {.msg_iov = &v, .msg_iovlen = 1}; return recvmsg(sf[0], &m, 0); }
static long c_waitall(void) { return recv(sf[0], big, 1, MSG_WAITALL); }
static long c_rcvtimeo(void) { struct timeval tv = {5, 0}; setsockopt(sf[0], SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); long r = recv(sf[0], b1, 1, 0); int e = errno; tv.tv_sec = 0; setsockopt(sf[0], SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); errno = e; return r; }
static long c_accept(void) { int c = accept(ls, NULL, NULL); if (c >= 0) close(c); return c; }
static long c_sem(void) { return sem_wait(&sem); }
static long c_semt(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 5; return sem_timedwait(&sem, &t); }
static long c_mq(void) { char m[64]; return mq_receive(mq, m, sizeof m, NULL); }
static long c_flock(void) { flock(lockfd2, LOCK_EX); long r = flock(lockfd, LOCK_EX); int e = errno; flock(lockfd, LOCK_UN); errno = e; return r; }
static long c_efd(void) { uint64_t v; return read(efd, &v, 8); }
static long c_tfd(void) { int f = timerfd_create(CLOCK_MONOTONIC, 0); struct itimerspec i = {{0, 0}, {0, 300000000}}; timerfd_settime(f, 0, &i, NULL); uint64_t v; long r = read(f, &v, 8); int e = errno; close(f); errno = e; return r; }
static long c_poll(void) { struct pollfd p = {pf[0], POLLIN, 0}; return poll(&p, 1, 5000); }
static long c_select(void) { fd_set f; FD_ZERO(&f); FD_SET(pf[0], &f); struct timeval tv = {5, 0}; return select(pf[0] + 1, &f, NULL, NULL, &tv); }
static long c_pselect(void) { fd_set f; FD_ZERO(&f); FD_SET(pf[0], &f); return pselect(pf[0] + 1, &f, NULL, NULL, NULL, NULL); }
static long c_epoll(void) { int e = epoll_create1(0); struct epoll_event ev = {.events = EPOLLIN}; epoll_ctl(e, EPOLL_CTL_ADD, pf[0], &ev); long r = epoll_wait(e, &ev, 1, 5000); int x = errno; close(e); errno = x; return r; }
static long c_nanosleep(void) { struct timespec t = {0, 400000000}; return nanosleep(&t, NULL); }
static long c_usleep(void) { return usleep(400000); }
static long c_cond(void) { pthread_mutex_lock(&mu); int r = 0; while (!flag && !r) r = pthread_cond_wait(&cv, &mu); pthread_mutex_unlock(&mu); return r ? -1 : 0; }
static volatile int holding;
static void *held(void *a) { pthread_mutex_lock(&mu); holding = 1; msleep(270); pthread_mutex_unlock(&mu); return NULL; }
static long c_lock(void) { pthread_t t; holding = 0; pthread_create(&t, NULL, held, NULL); while (!holding) msleep(1); int r = pthread_mutex_lock(&mu); if (!r) pthread_mutex_unlock(&mu); pthread_join(t, NULL); return r ? -1 : 0; }
static void *sleeper(void *a) { msleep(300); return a; }
static long c_join(void) { pthread_t t; pthread_create(&t, NULL, sleeper, NULL); int r = pthread_join(t, NULL); return r ? -1 : 0; }
static long c_waitpid(void) { pid_t c = fork(); if (c == 0) { msleep(350); _exit(0); } int st; long r = waitpid(c, &st, 0); int e = errno; if (r < 0) waitpid(c, &st, 0); errno = e; return r; }
static long c_wait(void) { pid_t c = fork(); if (c == 0) { msleep(350); _exit(0); } int st; long r = wait(&st); int e = errno; if (r < 0) waitpid(c, &st, 0); errno = e; return r; }
static long c_setlkw(void) {
  int p[2]; pipe(p); pid_t c = fork();
  if (c == 0) { struct flock l = {.l_type = F_WRLCK}; fcntl(lockfd, F_SETLKW, &l); write(p[1], "x", 1); msleep(350); _exit(0); }
  char x; read(p[0], &x, 1); struct flock l = {.l_type = F_WRLCK}; long r = fcntl(lockfd, F_SETLKW, &l); int e = errno; l.l_type = F_UNLCK; fcntl(lockfd, F_SETLK, &l);
  int st; waitpid(c, &st, 0); close(p[0]); close(p[1]); errno = e; return r;
}

int main(void) {
  alarm(90);
  pipe(pf); socketpair(AF_UNIX, SOCK_STREAM, 0, sf); sem_init(&sem, 0, 0); efd = eventfd(0, 0);
  ls = socket(AF_INET, SOCK_STREAM, 0); addr.sin_family = AF_INET; addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); bind(ls, (void *)&addr, sizeof addr); listen(ls, 8); socklen_t al = sizeof addr; getsockname(ls, (void *)&addr, &al);
  struct mq_attr at = {.mq_maxmsg = 4, .mq_msgsize = 64}; mq_unlink("/rs-restart"); mq = mq_open("/rs-restart", O_CREAT | O_RDWR, 0600, &at);
  lockfd = open("lock.tmp", O_CREAT | O_RDWR, 0600); lockfd2 = open("lock.tmp", O_RDWR);
  run("read", c_read, w_pipe); run("readv", c_readv, w_pipe); run("write", c_write, w_drain);
  run("recv", c_recv, w_sock); run("recvfrom", c_recvfrom, w_sock); run("recvmsg", c_recvmsg, w_sock); run("recv waitall", c_waitall, w_sock); run("recv with timeout", c_rcvtimeo, w_sock);
  run("accept", c_accept, w_conn); run("eventfd read", c_efd, w_efd); run("timerfd read", c_tfd, w_none);
  run("sem_wait", c_sem, w_sem); run("mq_receive", c_mq, w_mq);
  run("flock", c_flock, w_flock); run("fcntl setlkw", c_setlkw, w_none);
  run("waitpid", c_waitpid, w_none); run("wait", c_wait, w_none);
  run("poll", c_poll, w_pipe); run("select", c_select, w_pipe); run("pselect", c_pselect, w_pipe); run("epoll_wait", c_epoll, w_pipe);
  run("pthread_cond_wait", c_cond, w_cv); run("pthread_join", c_join, w_none);
  run("pthread_mutex_lock", c_lock, w_none);
  mq_close(mq); mq_unlink("/rs-restart"); unlink("lock.tmp");
  return 0;
}
