// A handler that forks and waits, over each call that waits: with SA_RESTART the call goes on, without it it says EINTR, signal(7).
// build: fork
// limit: 120
// covers: f:sigaction f:read f:write f:recv f:recvmsg f:accept f:waitpid f:flock f:fcntl f:mq_receive f:sem_wait f:readv f:nanosleep f:poll f:msgrcv
#include "t.h"
#include <fcntl.h>
#include <mqueue.h>
#include <poll.h>
#include <semaphore.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>
#define ROUNDS 10
static int p[2], full[2], sv[2], lsn, qid, lockfd, held; static mqd_t mq; static sem_t *sem; static volatile int ran, wrong, twice;
static pid_t slow; static char big[1 << 17];
static void h(int s) {
  int e = errno, st;
  for (int i = 0; i < 1 + twice; i++) { pid_t c = fork(); if (c == 0) _exit(5); if (c < 0 || waitpid(c, &st, 0) != c || WEXITSTATUS(st) != 5) wrong++; }
  ran++; errno = e;
}
static struct flock whole(int t) { struct flock l = {.l_type = t, .l_whence = SEEK_SET}; return l; }
static int c_read(void) { char c; return read(p[0], &c, 1); }           static void g_read(void) { write(p[1], "a", 1); }
static int c_readv(void) { char c; struct iovec v = {&c, 1}; return readv(p[0], &v, 1); }
static int c_write(void) { return write(full[1], big, 1); }             static void g_write(void) { read(full[0], big, sizeof big); }
static int c_recv(void) { char c; return recv(sv[0], &c, 1, 0); }       static void g_recv(void) { write(sv[1], "a", 1); }
static int c_recvmsg(void) { char c; struct iovec v = {&c, 1}; struct msghdr m = {.msg_iov = &v, .msg_iovlen = 1}; return recvmsg(sv[0], &m, 0); }
static int c_accept(void) { int f = accept(lsn, 0, 0); if (f >= 0) close(f); return f < 0 ? -1 : 1; }
static void g_accept(void) { struct sockaddr_un a = {AF_UNIX, "rl"}; int f = socket(AF_UNIX, SOCK_STREAM, 0); connect(f, (void *)&a, sizeof a); }
static int c_waitpid(void) { int st; return waitpid(slow, &st, 0) == slow ? 1 : -1; } static void g_none(void) {}
static int c_flock(void) { int r = flock(lockfd, LOCK_EX); if (!r) flock(lockfd, LOCK_UN); return r ? -1 : 1; } static void g_flock(void) { flock(held, LOCK_UN); }
static int c_setlkw(void) { struct flock l = whole(F_WRLCK), u = whole(F_UNLCK); int r = fcntl(lockfd, F_OFD_SETLKW, &l); if (!r) fcntl(lockfd, F_OFD_SETLK, &u); return r ? -1 : 1; }
static void g_setlkw(void) { struct flock u = whole(F_UNLCK); fcntl(held, F_OFD_SETLK, &u); }
static int c_mq(void) { char b[64]; return mq_receive(mq, b, 64, 0); }  static void g_mq(void) { mq_send(mq, "a", 1, 0); }
static int c_sem(void) { return sem_wait(sem) ? -1 : 1; }               static void g_sem(void) { sem_post(sem); }
static int c_nanosleep(void) { struct timespec t = {5, 0}; return nanosleep(&t, 0) ? -1 : 1; }
static int c_poll(void) { struct pollfd f = {p[0], POLLIN, 0}; return poll(&f, 1, 5000); }
static int c_msgrcv(void) { struct { long t; char b[8]; } b; return msgrcv(qid, &b, 8, 0, 0); }
static const struct { const char *name; int (*call)(void); void (*give)(void); } calls[] = {
  {"read", c_read, g_read}, {"readv", c_readv, g_read}, {"write", c_write, g_write}, {"recv", c_recv, g_recv}, {"recvmsg", c_recvmsg, g_recv}, {"accept", c_accept, g_accept}, {"waitpid", c_waitpid, g_none},
  {"flock", c_flock, g_flock}, {"F_OFD_SETLKW", c_setlkw, g_setlkw}, {"mq_receive", c_mq, g_mq}, {"sem_wait", c_sem, g_sem}, {"nanosleep", c_nanosleep, 0}, {"poll", c_poll, 0}, {"msgrcv", c_msgrcv, 0} };
static void nap(int ms) { struct timespec t = {0, ms * 1000000L}; nanosleep(&t, 0); }

int main(void) {
  pipe(p); pipe(full); fcntl(full[1], F_SETFL, O_NONBLOCK); while (write(full[1], big, 4096) > 0) ; while (write(full[1], big, 1) > 0) ; fcntl(full[1], F_SETFL, 0);
  socketpair(AF_UNIX, SOCK_STREAM, 0, sv); struct sockaddr_un a = {AF_UNIX, "rl"}; unlink("rl"); lsn = socket(AF_UNIX, SOCK_STREAM, 0); bind(lsn, (void *)&a, sizeof a); listen(lsn, 9);
  held = open("rlock", O_RDWR | O_CREAT, 0600); lockfd = open("rlock", O_RDWR); qid = msgget(IPC_PRIVATE, 0600 | IPC_CREAT);
  struct mq_attr at = {.mq_maxmsg = 2, .mq_msgsize = 64}; mq_unlink("/rf"); mq = mq_open("/rf", O_CREAT | O_RDWR, 0600, &at);
  sem = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); sem_init(sem, 1, 0);
  pid_t me = getpid();
  for (int k = 0; k < sizeof calls / sizeof *calls; k++) for (int restart = 1; restart >= 0; restart--) {
    int went = 0, eintr = 0, other = 0, late = 0; ran = wrong = 0;
    for (int r = 0; r < ROUNDS; r++) {
      twice = r % 2; on(SIGUSR1, SIG_IGN, 0);
      if (calls[k].give == g_write) { int f; fcntl(full[1], F_SETFL, O_NONBLOCK); while (write(full[1], big, 4096) > 0) ; while (write(full[1], big, 1) > 0) ; fcntl(full[1], F_SETFL, 0); }
      if (calls[k].give == g_flock) flock(held, LOCK_EX);
      if (calls[k].give == g_setlkw) { struct flock l = whole(F_WRLCK); fcntl(held, F_OFD_SETLK, &l); }
      if (calls[k].give == g_none) { if ((slow = fork()) == 0) { for (;;) pause(); } }
      on(SIGUSR1, h, restart ? SA_RESTART : 0);
      pid_t helper = fork();
      if (helper == 0) { signal(SIGUSR1, SIG_DFL); nap(20); kill(me, SIGUSR1); nap(60); kill(me, SIGUSR1); nap(60); if (calls[k].give == g_none) kill(slow, SIGKILL); else if (calls[k].give) calls[k].give(); _exit(0); }
      errno = 0; int got = calls[k].call(), e = errno;
      if (got > 0) went++; else if (got < 0 && e == EINTR) eintr++; else other++;
      int st; waitpid(helper, &st, 0) == helper || waitpid(helper, &st, 0);
      while (got <= 0 && calls[k].give && calls[k].call() < 0 && errno == EINTR) late++;
    }
    SAY("%s, restart %d: went on %d EINTR %d other %d; children lost %d", calls[k].name, restart, went, eintr, other, (int)wrong);
  }
  mq_unlink("/rf"); msgctl(qid, IPC_RMID, 0);
  return 0;
}
