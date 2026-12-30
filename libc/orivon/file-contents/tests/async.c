// O_ASYNC: a signal when a pipe or a socket gets input or room, to the owner set, with F_SETSIG, from fcntl.
// build: fork
// covers: o:O_ASYNC o:O_NONBLOCK f:fcntl
#include "t.h"
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>

static volatile int got, sig_seen, code, band_in, fd_seen;
static void on(int s) { got++; }
static void on_info(int s, siginfo_t *i, void *u) { got++; sig_seen = s; code = i->si_code; band_in = (i->si_band & 0x1 /*POLLIN*/) != 0; fd_seen = i->si_fd; }
static void wait_some(void) { for (int i = 0; i < 200 && !got; i++) usleep(2000); }

static void try_kind(int sockets) {
  int p[2];
  if (sockets) socketpair(AF_UNIX, SOCK_STREAM, 0, p); else pipe(p);
  int r = p[0], w = p[1];
  char b[8192];
  signal(SIGIO, on);
  got = 0;
  CK("set owner", fcntl(r, F_SETOWN, getpid()));
  CK("set O_ASYNC", fcntl(r, F_SETFL, O_ASYNC));
  CK("  shows", (fcntl(r, F_GETFL) & O_ASYNC) != 0);
  write(w, "x", 1);
  wait_some();
  printf("input signals %d\n", got > 0);
  read(r, b, 1);
  CK("clear O_ASYNC", fcntl(r, F_SETFL, 0));
  got = 0;
  write(w, "y", 1);
  usleep(100000);
  printf("after clear %d\n", got);
  read(r, b, 1);
  // Room: fill the writer, then make some.
  got = 0;
  fcntl(w, F_SETOWN, getpid());
  fcntl(w, F_SETFL, O_NONBLOCK);
  long total = 0; ssize_t n;
  memset(b, 'z', sizeof b);
  while ((n = write(w, b, sizeof b)) > 0) total += n;
  CK("full", write(w, b, 1));
  CK("async writer", fcntl(w, F_SETFL, O_ASYNC | O_NONBLOCK));
  got = 0;
  while (total > 0 && (n = read(r, b, sizeof b)) > 0) total -= n;
  wait_some();
  if (!sockets) printf("room signals %d\n", got > 0); // a socket may tell of room more often than Linux does
  close(r); close(w);
}

int main(void) {
  printf("pipe\n"); try_kind(0);
  printf("socket\n"); try_kind(1);
  // To a child that owns it.
  int q[2], done[2];
  pipe(q); pipe(done);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    signal(SIGIO, on);
    got = 0;
    write(done[1], "r", 1);
    for (int i = 0; i < 300 && !got; i++) usleep(2000);
    printf("child got %d\n", got > 0);
    fflush(stdout);
    _exit(0);
  }
  char c;
  read(done[0], &c, 1);
  signal(SIGIO, on);
  got = 0;
  CK("owner is the child", fcntl(q[0], F_SETOWN, pid));
  fcntl(q[0], F_SETFL, O_ASYNC);
  write(q[1], "c", 1);
  waitpid(pid, 0, 0);
  printf("parent got %d\n", got);
  return 0;
}
