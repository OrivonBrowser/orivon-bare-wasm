// build: fork
// covers: f:mq_open f:mq_close f:mq_unlink f:mq_send f:mq_receive f:mq_timedsend f:mq_timedreceive f:mq_notify f:mq_getattr f:mq_setattr
// POSIX message queues: priorities, limits, timeouts, notification, unlink while open.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static const char *en(int e) { return e == 0 ? "0" : e == EINVAL ? "EINVAL" : e == ENOENT ? "ENOENT" : e == EEXIST ? "EEXIST" : e == ENAMETOOLONG ? "ENAMETOOLONG" : e == ETIMEDOUT ? "ETIMEDOUT" : e == EAGAIN ? "EAGAIN" : e == EINTR ? "EINTR" : e == EMSGSIZE ? "EMSGSIZE" : e == EBADF ? "EBADF" : e == EBUSY ? "EBUSY" : e == EACCES ? "EACCES" : "other"; }
#define TRY(name, x) do { errno = 0; long r_ = (long)(x); printf("%s: %s\n", name, r_ == -1 ? en(errno) : "ok"); } while (0)
static int status(pid_t p) { int s = -1; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 100 + WTERMSIG(s); }
static volatile sig_atomic_t got, code, val;
static void onsig(int s, siginfo_t *i, void *u) { (void)s; (void)u; got = 1; code = i->si_code; val = i->si_value.sival_int; }
static sem_t threadran; static int threadval;
static void notified(union sigval v) { threadval = v.sival_int; sem_post(&threadran); }
static struct timespec soon(int ms) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += ms / 1000; t.tv_nsec += (ms % 1000) * 1000000L; while (t.tv_nsec >= 1000000000) t.tv_sec++, t.tv_nsec -= 1000000000; return t; }
static void after(mqd_t q, const char *msg, int ms) { fflush(stdout); if (!fork()) { usleep(ms * 1000); mq_send(q, msg, strlen(msg) + 1, 1); _exit(0); } }

int main(void) {
  char name[64], buf[128]; unsigned prio = 99;
  snprintf(name, sizeof name, "/rowmem-mq-%d", (int)getpid());
  mq_unlink(name);
  TRY("open missing", mq_open(name, O_RDWR));
  struct mq_attr a = {0, 4, 64, 0};
  struct mq_attr zero = {0, 0, 64, 0}, huge = {0, 10, 1 << 25, 0};
  TRY("maxmsg 0", mq_open(name, O_CREAT | O_RDWR, 0600, &zero));
  TRY("msgsize huge", mq_open(name, O_CREAT | O_RDWR, 0600, &huge));
  mqd_t q = mq_open(name, O_CREAT | O_EXCL | O_RDWR, 0600, &a);
  OK("create", q != (mqd_t)-1);
  TRY("create excl again", mq_open(name, O_CREAT | O_EXCL | O_RDWR, 0600, &a));
  struct mq_attr g; mq_getattr(q, &g);
  printf("attr: flags %ld max %ld size %ld cur %ld\n", g.mq_flags, g.mq_maxmsg, g.mq_msgsize, g.mq_curmsgs);
  TRY("send too long", mq_send(q, buf, 65, 0));
  TRY("send bad prio", mq_send(q, "x", 1, 32768));
  TRY("send max prio", mq_send(q, "top", 4, 32767));
  TRY("send low", mq_send(q, "low", 4, 1));
  TRY("send zero length", mq_send(q, "", 0, 5));
  TRY("send low again", mq_send(q, "low2", 5, 1));
  mq_getattr(q, &g); printf("cur %ld\n", g.mq_curmsgs);
  struct timespec t = soon(30);
  TRY("timedsend full", mq_timedsend(q, "y", 2, 0, &t));
  struct timespec bad = {0, -1};
  TRY("timedsend bad nsec", mq_timedsend(q, "y", 2, 0, &bad));
  TRY("receive short buffer", mq_receive(q, buf, 63, &prio));
  ssize_t n;
  for (int i = 0; i < 4; i++) { n = mq_receive(q, buf, sizeof buf, &prio); printf("receive: %zd %u %s\n", n, prio, n > 0 ? buf : ""); }
  t = soon(30);
  TRY("timedreceive empty", mq_timedreceive(q, buf, sizeof buf, NULL, &t));
  struct timespec past = {0, 0};
  TRY("timedreceive past", mq_timedreceive(q, buf, sizeof buf, NULL, &past));
  mq_send(q, "ready", 6, 0);
  TRY("timedreceive ready ignores bad time", mq_timedreceive(q, buf, sizeof buf, NULL, &bad));
  struct mq_attr nb = {O_NONBLOCK, 100, 100, 100}, old;
  TRY("setattr nonblock", mq_setattr(q, &nb, &old));
  OK("old attr", old.mq_flags == 0 && old.mq_maxmsg == 4);
  mq_getattr(q, &g); OK("only flags changed", (g.mq_flags & O_NONBLOCK) && g.mq_maxmsg == 4 && g.mq_msgsize == 64);
  TRY("receive nonblock empty", mq_receive(q, buf, sizeof buf, NULL));
  for (int i = 0; i < 4; i++) mq_send(q, "f", 2, 0);
  TRY("send nonblock full", mq_send(q, "f", 2, 0));
  for (int i = 0; i < 4; i++) mq_receive(q, buf, sizeof buf, NULL);
  struct pollfd pf = {q, POLLIN | POLLOUT, 0};
  OK("poll empty: writable only", poll(&pf, 1, 0) == 1 && pf.revents == POLLOUT);
  mq_send(q, "p", 2, 0);
  OK("poll with a message", poll(&pf, 1, 0) == 1 && pf.revents == (POLLIN | POLLOUT));
  mq_receive(q, buf, sizeof buf, NULL);
  nb.mq_flags = 0; mq_setattr(q, &nb, NULL);

  mqd_t ro = mq_open(name, O_RDONLY), wo = mq_open(name, O_WRONLY);
  TRY("send on read only", mq_send(ro, "a", 1, 0));
  TRY("receive on write only", mq_receive(wo, buf, sizeof buf, NULL));
  mq_close(ro); mq_close(wo);

  // Blocking receive and send, woken by another process.
  after(q, "late", 100);
  n = mq_receive(q, buf, sizeof buf, &prio); OK("blocking receive woken", n == 5 && !strcmp(buf, "late") && prio == 1); wait(NULL);
  for (int i = 0; i < 4; i++) mq_send(q, "f", 2, 0);
  fflush(stdout); pid_t p = fork();
  if (!p) { usleep(100000); char b[128]; mq_receive(q, b, sizeof b, NULL); _exit(0); }
  OK("blocking send woken", !mq_send(q, "g", 2, 0)); status(p);
  for (int i = 0; i < 4; i++) mq_receive(q, buf, sizeof buf, NULL);

  struct sigaction sa = {0}; sa.sa_sigaction = onsig; sa.sa_flags = SA_SIGINFO; sigaction(SIGUSR1, &sa, NULL);
  struct sigevent ev = {0}; ev.sigev_notify = SIGEV_SIGNAL; ev.sigev_signo = SIGUSR1; ev.sigev_value.sival_int = 77;
  TRY("notify", mq_notify(q, &ev));
  TRY("notify twice", mq_notify(q, &ev));
  after(q, "n", 50); wait(NULL);
  for (int i = 0; i < 100 && !got; i++) usleep(10000);
  OK("signal notification", got && val == 77 && code == SI_MESGQ);
  got = 0; mq_send(q, "again", 6, 0); usleep(50000);
  OK("notification only once", !got);
  TRY("register again", mq_notify(q, &ev));
  usleep(20000);
  mq_send(q, "more", 5, 0); usleep(50000);
  OK("no notification when not empty", !got);
  while (mq_getattr(q, &g), g.mq_curmsgs) mq_receive(q, buf, sizeof buf, NULL);
  TRY("unregister", mq_notify(q, NULL));
  mq_send(q, "z", 2, 0); usleep(50000); OK("unregistered gets none", !got); mq_receive(q, buf, sizeof buf, NULL);
  sem_init(&threadran, 0, 0);
  struct sigevent th = {0}; th.sigev_notify = SIGEV_THREAD; th.sigev_notify_function = notified; th.sigev_value.sival_int = 31;
  TRY("notify by thread", mq_notify(q, &th));
  after(q, "t", 50); wait(NULL);
  t = soon(3000);
  OK("thread notification", !sem_timedwait(&threadran, &t) && threadval == 31);
  mq_receive(q, buf, sizeof buf, NULL);

  TRY("unlink", mq_unlink(name));
  TRY("open after unlink", mq_open(name, O_RDWR));
  OK("open queue still works", !mq_send(q, "u", 2, 3) && mq_receive(q, buf, sizeof buf, &prio) == 2 && prio == 3);
  TRY("unlink missing", mq_unlink(name));
  OK("close", !mq_close(q));
  TRY("close twice", mq_close(q));
  TRY("receive closed", mq_receive(q, buf, sizeof buf, NULL));
  q = mq_open(name, O_CREAT | O_RDWR, 0600, NULL);
  mq_getattr(q, &g); printf("default attr: max %ld size %ld\n", g.mq_maxmsg, g.mq_msgsize);
  mq_close(q); mq_unlink(name);
  return 0;
}
