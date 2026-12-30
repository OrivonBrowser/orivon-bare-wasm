// POSIX asynchronous input and output: every call, lio_listio, the notifications by signal and by thread, and the errors.
// covers: f:aio_read f:aio_write f:aio_error f:aio_return f:aio_suspend f:aio_cancel f:aio_fsync f:lio_listio
#include <aio.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "say.h"
static void wait1(struct aiocb *c) { const struct aiocb *l[1] = {c}; while (aio_error(c) == EINPROGRESS) aio_suspend(l, 1, 0); }
static void done(const char *label, struct aiocb *c) { wait1(c); int e = aio_error(c); long n = aio_return(c); printf("%s: error %s return %ld\n", label, e ? en(e) : "0", n); fflush(stdout); }
static struct aiocb mk(int fd, void *b, size_t n, off_t at) { struct aiocb c; memset(&c, 0, sizeof c); c.aio_fildes = fd; c.aio_buf = b; c.aio_nbytes = n; c.aio_offset = at; c.aio_sigevent.sigev_notify = SIGEV_NONE; return c; }
static volatile sig_atomic_t got, gotval, gotcode, usr;
static void onsig(int s, siginfo_t *i, void *u) { got++; gotval = i->si_value.sival_int; gotcode = i->si_code == SI_ASYNCIO; }
static void onusr(int s) { usr++; }
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER; static int called, calledval; static pthread_t main_thread; static int other_thread;
static void onthread(union sigval v) { pthread_mutex_lock(&m); called++; calledval = v.sival_int; other_thread = !pthread_equal(pthread_self(), main_thread); pthread_cond_signal(&cv); pthread_mutex_unlock(&m); }
static void *from_thread(void *a) { static char b[8]; struct aiocb c = mk(*(int *)a, b, 5, 0); aio_read(&c); done("from a thread", &c); printf("thread data: %.5s\n", b); return 0; }
int main(void) {
  main_thread = pthread_self(); char b[64] = {0}, b2[64] = {0};
  int fd = open("f", O_CREAT | O_RDWR | O_TRUNC, 0644);
  struct aiocb w = mk(fd, "hello world", 11, 0); R("write", aio_write(&w)); done("write done", &w);
  R("offset untouched", lseek(fd, 0, SEEK_CUR));
  struct aiocb r = mk(fd, b, 5, 6); R("read", aio_read(&r)); done("read done", &r); printf("data: %.5s\n", b);
  r = mk(fd, b, 64, 0); aio_read(&r); done("read short", &r);
  r = mk(fd, b, 64, 11); aio_read(&r); done("read at end", &r);
  r = mk(fd, b, 0, 0); aio_read(&r); done("read nothing", &r);
  w = mk(fd, "Z", 1, 20); aio_write(&w); done("write past end", &w); R("size", lseek(fd, 0, SEEK_END));
  // Errors: at the call or in aio_error, the manual allows either; print which it is.
  { struct aiocb c = mk(99, b, 1, 0); int rc = aio_read(&c); int e = errno; if (rc) printf("bad fd: at once %s\n", en(e)); else done("bad fd", &c); }
  { int ro = open("f", O_RDONLY); struct aiocb c = mk(ro, "x", 1, 0); int rc = aio_write(&c); int e = errno; if (rc) printf("write read-only: at once %s\n", en(e)); else done("write read-only", &c); close(ro); }
  { struct aiocb c = mk(fd, b, 1, -1); int rc = aio_read(&c); int e = errno; if (rc) printf("negative offset: at once %s\n", en(e)); else done("negative offset", &c); }
  // Append ignores the offset, in the order of the calls.
  { int a = open("app", O_CREAT | O_WRONLY | O_APPEND | O_TRUNC, 0644); struct aiocb c[5]; const char *s = "abcde";
    for (int i = 0; i < 5; i++) { c[i] = mk(a, (void *)(s + i), 1, 0); aio_write(&c[i]); }
    for (int i = 0; i < 5; i++) { wait1(&c[i]); aio_return(&c[i]); } close(a);
    int rd = open("app", O_RDONLY); char x[8] = {0}; read(rd, x, 7); printf("appended: %s\n", x); close(rd); }
  // Sync.
  { struct aiocb c = mk(fd, 0, 0, 0); R("fsync", aio_fsync(O_SYNC, &c)); done("fsync done", &c); R("dsync", aio_fsync(O_DSYNC, &c)); done("dsync done", &c);
    R("fsync bad op", aio_fsync(12345, &c)); }
  // Cancel.
  R("cancel nothing", aio_cancel(fd, NULL) == AIO_ALLDONE);
  { struct aiocb c = mk(fd, b, 1, 0); aio_read(&c); wait1(&c); R("cancel done one", aio_cancel(fd, &c) == AIO_ALLDONE); aio_return(&c); }
  R("cancel bad fd", aio_cancel(99, NULL));
  // Requests on an empty pipe stay in progress; suspend times out, is ended by a signal, and cancel reports each.
  { int p[2]; pipe(p); struct aiocb c = mk(p[0], b, 8, 0), c2 = mk(p[0], b2, 8, 0); R("pipe read", aio_read(&c)); R("pipe read 2", aio_read(&c2));
    usleep(100000); R("in progress", aio_error(&c) == EINPROGRESS);
    const struct aiocb *l[3] = {NULL, &c, &c2}; struct timespec t = {0, 100000000};
    R("suspend times out", aio_suspend(l, 3, &t));
    struct sigaction sa = {0}; sa.sa_handler = onusr; sigaction(SIGALRM, &sa, 0); alarm(1);
    R("suspend interrupted", aio_suspend(l, 3, 0)); R("handler ran", usr);
    int rc = aio_cancel(p[0], &c2); printf("cancel queued: %s\n", rc == AIO_CANCELED ? "CANCELED" : rc == AIO_NOTCANCELED ? "NOTCANCELED" : "other");
    if (rc == AIO_CANCELED) { R("cancelled error", aio_error(&c2) == ECANCELED); R("cancelled return", aio_return(&c2)); }
    write(p[1], "12345678", 8); done("pipe read done", &c); printf("pipe data: %.8s\n", b);
    if (rc != AIO_CANCELED) { write(p[1], "x", 1); done("second", &c2); }
    // A write to a pipe.
    struct aiocb pw = mk(p[1], "via aio", 7, 0); aio_write(&pw); done("pipe write", &pw); memset(b, 0, sizeof b); read(p[0], b, 7); printf("pipe got: %s\n", b);
    close(p[0]); close(p[1]); }
  // Signal notification.
  { struct sigaction sa = {0}; sa.sa_sigaction = onsig; sa.sa_flags = SA_SIGINFO; sigaction(SIGRTMIN, &sa, 0);
    struct aiocb c = mk(fd, b, 5, 0); c.aio_sigevent.sigev_notify = SIGEV_SIGNAL; c.aio_sigevent.sigev_signo = SIGRTMIN; c.aio_sigevent.sigev_value.sival_int = 42;
    aio_read(&c); for (int i = 0; i < 300 && !got; i++) usleep(10000); R("signal came", got); R("signal value", gotval); R("si_code asyncio", gotcode); done("signalled", &c); }
  // Thread notification.
  { struct aiocb c = mk(fd, b, 5, 0); c.aio_sigevent.sigev_notify = SIGEV_THREAD; c.aio_sigevent.sigev_notify_function = onthread; c.aio_sigevent.sigev_value.sival_int = 7;
    aio_read(&c); pthread_mutex_lock(&m); struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 3; while (!called) if (pthread_cond_timedwait(&cv, &m, &t)) break; pthread_mutex_unlock(&m);
    R("thread called", called); R("thread value", calledval); R("on another thread", other_thread); done("threaded", &c); }
  { pthread_t t; pthread_create(&t, 0, from_thread, &fd); pthread_join(t, 0); }
  // lio_listio, waiting and not.
  { int lf = open("lio", O_CREAT | O_RDWR | O_TRUNC, 0644); write(lf, "0123456789", 10); char x[4] = {0}, y[4] = {0};
    struct aiocb a = mk(lf, x, 3, 0), c = mk(lf, y, 3, 5), d = mk(lf, "XY", 2, 10), n = mk(lf, 0, 0, 0); a.aio_lio_opcode = LIO_READ; c.aio_lio_opcode = LIO_READ; d.aio_lio_opcode = LIO_WRITE; n.aio_lio_opcode = LIO_NOP;
    struct aiocb *l[5] = {&a, NULL, &c, &d, &n}; R("lio wait", lio_listio(LIO_WAIT, l, 5, 0)); done("lio a", &a); done("lio c", &c); done("lio d", &d); printf("lio data: %s %s\n", x, y);
    R("lio bad mode", lio_listio(7, l, 5, 0));
    struct aiocb bad = mk(99, x, 1, 0); bad.aio_lio_opcode = LIO_READ; struct aiocb *lb[2] = {&a, &bad}; a = mk(lf, x, 3, 0); a.aio_lio_opcode = LIO_READ;
    R("lio one bad", lio_listio(LIO_WAIT, lb, 2, 0)); done("lio good of it", &a); printf("lio bad error: %s\n", en(aio_error(&bad))); R("lio bad return", aio_return(&bad));
    got = 0; struct sigevent se = {0}; se.sigev_notify = SIGEV_SIGNAL; se.sigev_signo = SIGRTMIN; se.sigev_value.sival_int = 99;
    a = mk(lf, x, 3, 0); a.aio_lio_opcode = LIO_READ; c = mk(lf, y, 3, 5); c.aio_lio_opcode = LIO_READ; struct aiocb *l2[2] = {&a, &c};
    R("lio nowait", lio_listio(LIO_NOWAIT, l2, 2, &se)); for (int i = 0; i < 300 && !got; i++) usleep(10000); usleep(50000); R("list signal once", got); R("list signal value", gotval); done("nowait a", &a); done("nowait c", &c);
    R("lio empty", lio_listio(LIO_WAIT, l2, 0, 0)); }
  // Many at once.
  { int mf = open("many", O_CREAT | O_RDWR | O_TRUNC, 0644); static struct aiocb c[200]; static char d[200]; int ok = 0;
    for (int i = 0; i < 200; i++) { d[i] = 'a' + i % 26; c[i] = mk(mf, d + i, 1, i); if (aio_write(&c[i])) break; }
    for (int i = 0; i < 200; i++) { wait1(&c[i]); ok += aio_return(&c[i]) == 1; } R("200 writes", ok);
    char all[201] = {0}; pread(mf, all, 200, 0); T("in place", !memcmp(all, d, 200)); }
  return 0;
}
