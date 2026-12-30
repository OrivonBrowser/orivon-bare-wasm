// Waiting by hand: pipes, event descriptors, poll_oneoff, epoll and the sleeps, each with its errnos and limits.
// linux: no, calls the WASI and WASIX imports by hand
// covers: w:fd_pipe w:fd_event w:poll_oneoff w:epoll_create w:epoll_ctl w:epoll_wait w:thread_sleep
#include "w.h"
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <wasi/api.h>
#include <wasi/api_wasix.h>

static uint32_t n; static __wasi_filesize_t fsize;
static uint64_t now (void) { uint64_t t; w_clock_time_get(1, 1, P(&t)); return t; }
static int nonblock (int fd) { return w_fd_fdstat_set_flags(fd, __WASI_FDFLAGS_NONBLOCK); }

static void pipes (void) {
  uint32_t r = 0, w = 0;
  CHK("pipe", w_fd_pipe(P(&r), P(&w)), 0); CHKT("two new numbers", r > 2 && w > 2 && r != w);
  CHKF("pipe read end past end", w_fd_pipe(BADP, P(&w)));
  CHKF("pipe write end past end", w_fd_pipe(P(&r), BADP));
  uint32_t probe = 0; w_fd_dup(0, P(&probe)); w_fd_close(probe);
  uint32_t a, b; w_fd_pipe(P(&a), BADP); uint32_t probe2 = 0; w_fd_dup(0, P(&probe2)); CHK("a failed pipe leaves no descriptor", probe2, probe); w_fd_close(probe2);
  w_fd_pipe(P(&r), P(&w));
  __wasi_fdstat_t f; w_fd_fdstat_get(r, P(&f)); CHKT("read end rights", (f.fs_rights_base & __WASI_RIGHTS_FD_READ) && !(f.fs_rights_base & __WASI_RIGHTS_FD_WRITE));
  w_fd_fdstat_get(w, P(&f)); CHKT("write end rights", (f.fs_rights_base & __WASI_RIGHTS_FD_WRITE) && !(f.fs_rights_base & __WASI_RIGHTS_FD_READ));
  __wasi_filestat_t s; CHK("stat", w_fd_filestat_get(r, P(&s)), 0); CHK("nlink", s.nlink, 1);
  CHK("write", w_fd_write(w, P(cv("hello", 5)), 1, P(&n)), 0); CHK("count", n, 5);
  char buf[16]; CHK("read some", w_fd_read(r, P(iv(buf, 2)), 1, P(&n)), 0); CHK("two", n, 2);
  CHK("read rest", w_fd_read(r, P(iv(buf, 16)), 1, P(&n)), 0); CHK("three", n, 3); CHKT("data", !memcmp(buf, "llo", 3));
  CHK("nonblock", nonblock(r), 0);
  CHK("empty read", w_fd_read(r, P(iv(buf, 16)), 1, P(&n)), ERR(AGAIN));
  static char big[200000];
  CHK("nonblock write end", nonblock(w), 0);
  CHK("fill", w_fd_write(w, P(cv(big, sizeof big)), 1, P(&n)), 0); CHK("one call takes 64 KiB", n, 65536);
  CHK("full", w_fd_write(w, P(cv(big, 1)), 1, P(&n)), ERR(AGAIN));
  CHK("drain", w_fd_read(r, P(iv(big, sizeof big)), 1, P(&n)), 0); CHK("all of it", n, 65536);
  CHK("small left of a full pipe", w_fd_write(w, P(cv(big, 65535)), 1, P(&n)), 0);
  CHK("atomic write does not split", w_fd_write(w, P(cv(big, 2)), 1, P(&n)), ERR(AGAIN));
  CHK("one more", w_fd_write(w, P(cv(big, 1)), 1, P(&n)), 0); CHK("one", n, 1);
  w_fd_read(r, P(iv(big, sizeof big)), 1, P(&n));
  w_fd_close(w);
  CHK("end of file", w_fd_read(r, P(iv(buf, 16)), 1, P(&n)), 0); CHK("zero", n, 0);
  w_fd_close(r);
  w_fd_pipe(P(&r), P(&w)); w_fd_close(r);
  CHK("broken pipe", w_fd_write(w, P(cv("x", 1)), 1, P(&n)), ERR(PIPE)); w_fd_close(w);
}

static void events (void) {
  uint32_t e; uint64_t v = 0;
  CHK("event", w_fd_event(3, 0, P(&e)), 0);
  CHKF("event result past end", w_fd_event(0, 0, BADP));
  { int e = w_fd_event(0, 2, P(&n)); CHKT("event unknown flags", e == 0 || e == ERR(INVAL)); }
  CHK("read", w_fd_read(e, P(iv(&v, 8)), 1, P(&n)), 0); CHK("count", n, 8); CHK("value", v, 3);
  nonblock(e); CHK("nothing left", w_fd_read(e, P(iv(&v, 8)), 1, P(&n)), ERR(AGAIN));
  v = 5; CHK("add 5", w_fd_write(e, P(cv(&v, 8)), 1, P(&n)), 0); v = 7; w_fd_write(e, P(cv(&v, 8)), 1, P(&n));
  w_fd_read(e, P(iv(&v, 8)), 1, P(&n)); CHK("sum", v, 12);
  CHK("short read", w_fd_read(e, P(iv(&v, 7)), 1, P(&n)), ERR(INVAL));
  CHK("short write", w_fd_write(e, P(cv(&v, 7)), 1, P(&n)), ERR(INVAL));
  v = ~0ull; CHK("write the maximum", w_fd_write(e, P(cv(&v, 8)), 1, P(&n)), ERR(INVAL));
  v = ~0ull - 1; CHK("write one below", w_fd_write(e, P(cv(&v, 8)), 1, P(&n)), 0);
  v = 1; CHK("overflow would block", w_fd_write(e, P(cv(&v, 8)), 1, P(&n)), ERR(AGAIN));
  w_fd_read(e, P(iv(&v, 8)), 1, P(&n)); CHK("big value", v, ~0ull - 1);
  CHK("seek an event", w_fd_seek(e, 0, 0, P(&fsize)), 0); CHK("which moves nothing", fsize, 0);
  w_fd_close(e);
  CHK("semaphore", w_fd_event(2, 1, P(&e)), 0); nonblock(e);
  w_fd_read(e, P(iv(&v, 8)), 1, P(&n)); CHK("one at a time", v, 1); w_fd_read(e, P(iv(&v, 8)), 1, P(&n)); CHK("again one", v, 1);
  CHK("then nothing", w_fd_read(e, P(iv(&v, 8)), 1, P(&n)), ERR(AGAIN)); w_fd_close(e);
}

static __wasi_subscription_t clk (uint64_t ud, int id, uint64_t timeout, int abs) {
  __wasi_subscription_t s; memset(&s, 0, sizeof s); s.userdata = ud; s.u.tag = __WASI_EVENTTYPE_CLOCK; s.u.u.clock.id = id; s.u.u.clock.timeout = timeout; s.u.u.clock.precision = 1; s.u.u.clock.flags = abs; return s;
}
static __wasi_subscription_t fds (uint64_t ud, int type, int fd) { __wasi_subscription_t s; memset(&s, 0, sizeof s); s.userdata = ud; s.u.tag = type; s.u.u.fd_read.file_descriptor = fd; return s; }
static int poll_ (__wasi_subscription_t *in, __wasi_event_t *out, int nsubs, uint32_t *got) { return w_poll_oneoff(P(in), P(out), nsubs, P(got)); }

static void *later (void *arg) { w_thread_sleep(50000000); int fd = *(int *)arg; write(fd, "z", 1); return 0; }

static void polls (void) {
  __wasi_subscription_t in[4]; __wasi_event_t out[4]; uint32_t got = 9, r, w;
  CHK("no subscriptions", poll_(in, out, 0, &got), ERR(INVAL));
  in[0] = clk(11, 1, 30000000, 0);
  uint64_t t = now(); CHK("sleep", poll_(in, out, 1, &got), 0); CHKT("slept 30 ms", now() - t >= 29000000);
  CHK("one event", got, 1); CHK("userdata", out[0].userdata, 11); CHK("no error", out[0].error, 0); CHK("type", out[0].type, __WASI_EVENTTYPE_CLOCK);
  in[0] = clk(12, 1, 0, 0); CHK("timeout 0", poll_(in, out, 1, &got), 0); CHK("fires at once", got, 1);
  in[0] = clk(13, 1, now() + 30000000, __WASI_SUBCLOCKFLAGS_SUBSCRIPTION_CLOCK_ABSTIME); t = now();
  CHK("absolute", poll_(in, out, 1, &got), 0); CHKT("waited to the time", now() - t >= 25000000);
  in[0] = clk(14, 0, 1, __WASI_SUBCLOCKFLAGS_SUBSCRIPTION_CLOCK_ABSTIME); CHK("a past absolute time", poll_(in, out, 1, &got), 0); CHK("past fires", got, 1);
  in[0] = clk(15, 1, 2000000000, 0); in[1] = clk(16, 1, 20000000, 0); CHK("two clocks", poll_(in, out, 2, &got), 0); CHK("the shorter", out[0].userdata, 16); CHK("one of two", got, 1);
  in[0] = clk(17, 99, 1, 0); { int e = poll_(in, out, 1, &got); CHKT("bad clock", e == ERR(INVAL) || (e == 0 && out[0].error == ERR(INVAL))); }
  in[0] = fds(18, 7, 0); CHK("bad type", poll_(in, out, 1, &got), ERR(INVAL));
  in[0] = fds(19, __WASI_EVENTTYPE_FD_READ, 200); CHK("closed descriptor", poll_(in, out, 1, &got), 0); CHK("closed error", out[0].error, ERR(BADF)); CHK("closed userdata", out[0].userdata, 19);
  w_fd_pipe(P(&r), P(&w));
  in[0] = fds(20, __WASI_EVENTTYPE_FD_READ, r); in[1] = clk(21, 1, 30000000, 0);
  CHK("empty pipe times out", poll_(in, out, 2, &got), 0); CHK("only the clock", got, 1); CHK("clock ud", out[0].userdata, 21);
  write(w, "abc", 3); CHK("readable", poll_(in, out, 2, &got), 0); CHK("read event", got, 1); CHK("read ud", out[0].userdata, 20); CHK("bytes to read", out[0].fd_readwrite.nbytes, 3);
  in[0] = fds(22, __WASI_EVENTTYPE_FD_WRITE, w); CHK("writable", poll_(in, out, 1, &got), 0); CHK("write ud", out[0].userdata, 22); CHK("write no error", out[0].error, 0);
  in[0] = fds(23, __WASI_EVENTTYPE_FD_READ, r); in[1] = fds(24, __WASI_EVENTTYPE_FD_WRITE, w); CHK("both ready", poll_(in, out, 2, &got), 0); CHK("two events", got, 2);
  int rfd = r; char tmp[8]; read(rfd, tmp, 8);
  pthread_t th; int wfd = w; pthread_create(&th, 0, later, &wfd);
  in[0] = fds(25, __WASI_EVENTTYPE_FD_READ, r); t = now(); CHK("woken by a thread", poll_(in, out, 1, &got), 0); CHKT("after 50 ms", now() - t >= 40000000); CHK("woken ud", out[0].userdata, 25);
  pthread_join(th, 0); read(rfd, tmp, 8);
  w_fd_close(w); CHK("hung up", poll_(in, out, 1, &got), 0); CHKT("hangup flag", out[0].fd_readwrite.flags & __WASI_EVENTRWFLAGS_FD_READWRITE_HANGUP);
  w_fd_close(r);
  int f = open("pf", O_CREAT | O_RDWR, 0600); in[0] = fds(26, __WASI_EVENTTYPE_FD_READ, f); CHK("a file is ready", poll_(in, out, 1, &got), 0); CHK("file ud", out[0].userdata, 26); close(f);
  CHKF("subscriptions past end", w_poll_oneoff(BADP, P(out), 1, P(&got)));
  in[0] = clk(1, 1, 0, 0);
  CHKF("events past end", w_poll_oneoff(P(in), BADP, 1, P(&got)));
  CHKF("nevents past end", w_poll_oneoff(P(in), P(out), 1, BADP));
  { int e = w_poll_oneoff(P(in), P(out), -1, P(&got)); CHKT("2^32-1 subscriptions", e == ERR(2BIG) || e == ERR(INVAL) || e == ERR(FAULT) || e == 78); }
}

static void sleeps (void) {
  uint64_t t = now(); CHK("sleep 20 ms", w_thread_sleep(20000000), 0); CHKT("slept", now() - t >= 19000000);
  t = now(); CHK("sleep 0", w_thread_sleep(0), 0); CHKT("at once", now() - t < 500000000);
}

// The numbers the C library and Wasmer use are Linux's (1 add, 2 delete, 3 change), not the WASIX header's.
#define CTL_ADD 1
#define CTL_DEL 2
#define CTL_MOD 3
static int ctl (int ep, int op, int fd, uint32_t events, uint64_t data) { __wasi_epoll_event_t e; memset(&e, 0, sizeof e); e.events = events; e.data.data2 = data; e.data.fd = fd; return w_epoll_ctl(ep, op, fd, P(&e)); }
static int wait_ (int ep, __wasi_epoll_event_t *ev, int max, uint64_t timeout, uint32_t *got) { return w_epoll_wait(ep, P(ev), max, timeout, P(got)); }

static void epolls (void) {
  uint32_t ep = 0, r, w, r2, w2, got = 9; __wasi_epoll_event_t ev[8];
  CHK("epoll_create", w_epoll_create(P(&ep)), 0); CHKF("create result past end", w_epoll_create(BADP));
  w_fd_pipe(P(&r), P(&w));
  CHK("add", ctl(ep, CTL_ADD, r, __WASI_EPOLL_TYPE_EPOLLIN, 1234), 0);
  CHK("add twice", ctl(ep, CTL_ADD, r, __WASI_EPOLL_TYPE_EPOLLIN, 1), ERR(EXIST));
  CHK("mod missing", ctl(ep, CTL_MOD, w, __WASI_EPOLL_TYPE_EPOLLOUT, 1), ERR(NOENT));
  CHK("del missing", ctl(ep, CTL_DEL, w, 0, 0), ERR(NOENT));
  CHK("add closed", ctl(ep, CTL_ADD, 200, __WASI_EPOLL_TYPE_EPOLLIN, 1), ERR(BADF));
  CHK("ctl on a closed epoll", ctl(200, CTL_ADD, r, 1, 1), ERR(BADF));
  CHK("ctl on a pipe", ctl(r, CTL_ADD, w, 1, 1), ERR(INVAL));
  CHK("add itself", ctl(ep, CTL_ADD, ep, __WASI_EPOLL_TYPE_EPOLLIN, 1), ERR(INVAL));
  int f = open("ef", O_CREAT | O_RDWR, 0600); CHK("add a file", ctl(ep, CTL_ADD, f, __WASI_EPOLL_TYPE_EPOLLIN, 1), ERR(PERM)); close(f);
  CHK("bad op", ctl(ep, 9, r, 1, 1), ERR(INVAL));
  CHKF("ctl event past end", w_epoll_ctl(ep, CTL_ADD, w, BADP));
  CHK("nothing yet", wait_(ep, ev, 8, 0, &got), 0); CHK("zero events", got, 0);
  uint64_t t = now(); CHK("times out", wait_(ep, ev, 8, 30000000, &got), 0); CHKT("waited", now() - t >= 25000000); CHK("none", got, 0);
  write(w, "x", 1);
  CHK("ready", wait_(ep, ev, 8, 0, &got), 0); CHK("one", got, 1); CHKT("in set", ev[0].events & __WASI_EPOLL_TYPE_EPOLLIN); CHK("data kept", ev[0].data.data2, 1234);
  CHK("level triggered stays", wait_(ep, ev, 8, 0, &got), 0); CHK("still one", got, 1);
  CHK("maxevents 0", wait_(ep, ev, 0, 0, &got), ERR(INVAL));
  CHK("wait on a pipe", wait_(r, ev, 8, 0, &got), ERR(INVAL)); CHK("wait closed", wait_(200, ev, 8, 0, &got), ERR(BADF));
  CHKF("events past end", w_epoll_wait(ep, BADP, 1, 0, P(&got))); CHKF("count past end", w_epoll_wait(ep, P(ev), 1, 0, BADP));
  CHK("edge", ctl(ep, CTL_MOD, r, __WASI_EPOLL_TYPE_EPOLLIN | __WASI_EPOLL_TYPE_EPOLLET, 5), 0);
  CHK("edge first", wait_(ep, ev, 8, 0, &got), 0); CHK("edge one", got, 1);
  CHK("edge second", wait_(ep, ev, 8, 0, &got), 0); CHK("edge none", got, 0);
  write(w, "y", 1); CHK("edge after more", wait_(ep, ev, 8, 0, &got), 0); CHK("edge again", got, 1);
  CHK("oneshot", ctl(ep, CTL_MOD, r, __WASI_EPOLL_TYPE_EPOLLIN | __WASI_EPOLL_TYPE_EPOLLONESHOT, 6), 0);
  wait_(ep, ev, 8, 0, &got); CHK("oneshot once", got, 1); wait_(ep, ev, 8, 0, &got); CHK("oneshot spent", got, 0);
  CHK("rearm", ctl(ep, CTL_MOD, r, __WASI_EPOLL_TYPE_EPOLLIN, 6), 0); wait_(ep, ev, 8, 0, &got); CHK("armed", got, 1);
  w_fd_pipe(P(&r2), P(&w2)); ctl(ep, CTL_ADD, w2, __WASI_EPOLL_TYPE_EPOLLOUT, 7);
  wait_(ep, ev, 8, 0, &got); CHK("two ready", got, 2); wait_(ep, ev, 1, 0, &got); CHK("max one", got, 1);
  CHK("del", ctl(ep, CTL_DEL, w2, 0, 0), 0); wait_(ep, ev, 8, 0, &got); CHK("back to one", got, 1);
  w_fd_close(w); wait_(ep, ev, 8, 0, &got); CHKT("hangup", ev[0].events & __WASI_EPOLL_TYPE_EPOLLHUP);
  w_fd_close(r); wait_(ep, ev, 8, 0, &got); CHK("closed leaves the set", got, 0);
  pthread_t th; uint32_t r3, w3; w_fd_pipe(P(&r3), P(&w3)); ctl(ep, CTL_ADD, r3, __WASI_EPOLL_TYPE_EPOLLIN, 8);
  int wfd = w3; pthread_create(&th, 0, later, &wfd); t = now();
  CHK("blocking wait", wait_(ep, ev, 8, ~0ull, &got), 0); CHKT("woken after 50 ms", now() - t >= 40000000); CHK("woken data", ev[0].data.data2, 8); pthread_join(th, 0);
  w_fd_close(ep); CHK("wait after close", wait_(ep, ev, 8, 0, &got), ERR(BADF));
}

int main (void) { signal(SIGPIPE, SIG_IGN); pipes(); events(); polls(); sleeps(); epolls(); done(); return 0; }
