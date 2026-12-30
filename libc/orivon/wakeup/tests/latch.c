// build: fork
// A latch as PostgreSQL has it: the flag set in shared memory, then SIGURG to the sleeper, which has it blocked and reads
// it from a signalfd in an epoll with a long timeout. Then the older form, a handler that writes to a pipe.
// covers: f:epoll_ctl f:kill f:pipe2
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include "watch.h"

struct latch { volatile int set, sleeping; };
static int pipes[2];
static void heard(int sig) { (void)sig; int e = errno; write(pipes[1], "x", 1); errno = e; }

static void set_latch(struct latch *l, pid_t owner) {
  __sync_synchronize();
  if (l->set) return;
  l->set = 1;
  __sync_synchronize();
  if (l->sleeping) kill(owner, SIGURG);
}

static void wait_latch(struct latch *l, int events, int fd) {
  char buffer[1024];
  for (;;) {
    l->sleeping = 1;
    __sync_synchronize();
    if (l->set) break;
    struct epoll_event event;
    int n = epoll_wait(events, &event, 1, 60000);
    if (n < 0 && errno != EINTR) exit(3);
    if (n > 0) while (read(fd, buffer, sizeof buffer) > 0) {}
    l->sleeping = 0;
    if (l->set) break;
  }
  l->sleeping = 0;
  l->set = 0;
  __sync_synchronize();
}

static void side(struct latch *both, int me, pid_t other, int by_pipe, long rounds) {
  int fd;
  if (by_pipe) {
    if (pipe2(pipes, O_NONBLOCK)) exit(4);
    fd = pipes[0];
    struct sigaction act = { .sa_handler = heard, .sa_flags = SA_RESTART };
    sigaction(SIGURG, &act, 0);
    sigset_t urg; sigemptyset(&urg); sigaddset(&urg, SIGURG);
    sigprocmask(SIG_UNBLOCK, &urg, 0);
  } else {
    sigset_t urg; sigemptyset(&urg); sigaddset(&urg, SIGURG);
    fd = signalfd(-1, &urg, SFD_NONBLOCK | SFD_CLOEXEC);
  }
  int events = epoll_create1(EPOLL_CLOEXEC);
  struct epoll_event event = { .events = EPOLLIN };
  if (epoll_ctl(events, EPOLL_CTL_ADD, fd, &event)) exit(5);
  for (long i = 0; i < rounds; i++) {
    if (me == 0) { set_latch(&both[1], other); wait_latch(&both[0], events, fd); (*progress)++; }
    else { wait_latch(&both[1], events, fd); set_latch(&both[0], other); }
  }
  close(events);
  close(fd);
}

static int form(int by_pipe, long rounds) {
  struct latch *both = shared(2 * sizeof *both);
  memset(both, 0, 2 * sizeof *both);
  pid_t first = getpid();
  pid_t second = fork();
  if (!second) { side(both, 1, first, by_pipe, rounds); exit(0); }
  side(both, 0, second, by_pipe, rounds);
  int status;
  waitpid(second, &status, 0);
  return status != 0;
}

static int body(long rounds) {
  // The peer's last wake-up may land after the pipe's reading end is closed, on Linux too.
  signal(SIGPIPE, SIG_IGN);
  sigset_t urg; sigemptyset(&urg); sigaddset(&urg, SIGURG);
  sigprocmask(SIG_BLOCK, &urg, 0);
  return form(0, rounds) | form(1, rounds);
}

int main(int argc, char **argv) { return watched("latch", body, rounds_of(argc, argv, 2000)); }
