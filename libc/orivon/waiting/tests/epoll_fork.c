// build: fork
// covers: f:epoll_create1 f:epoll_ctl f:epoll_wait f:eventfd f:eventfd_read f:eventfd_write
#include "common.h"
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
int main(int argc, char **argv) {
  if (argc > 1) { // after exec
    int e = atoi(argv[2]), c = atoi(argv[3]); struct epoll_event o;
    printf("exec: cloexec epoll gone %d\n", fcntl(c, F_GETFD) == -1 && errno == EBADF);
    R("exec: kept epoll waits", epoll_wait(e, &o, 1, 100));
    return 0;
  }
  int ep = epoll_create1(0), ev = eventfd(0, 0), back = eventfd(0, 0);
  struct epoll_event e = {EPOLLIN, {.fd = 7}}, o;
  epoll_ctl(ep, EPOLL_CTL_ADD, ev, &e);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    // the child waits on the epoll it inherited, for what the parent writes
    int r = epoll_wait(ep, &o, 1, 3000); eventfd_t v = 0;
    if (r == 1) eventfd_read(ev, &v);
    eventfd_write(back, r == 1 ? v + 100 : 99);
    _exit(0);
  }
  usleep(200000);
  eventfd_write(ev, 7);
  eventfd_t v = 0; eventfd_read(back, &v); printf("child saw %llu\n", (unsigned long long)v);
  waitpid(pid, 0, 0);
  // what a child adds, the parent sees: one object
  int late = eventfd(0, 0);
  fflush(stdout);
  if ((pid = fork()) == 0) { struct epoll_event a = {EPOLLIN, {.fd = 8}}; epoll_ctl(ep, EPOLL_CTL_ADD, late, &a); _exit(0); }
  waitpid(pid, 0, 0);
  eventfd_write(late, 1);
  int r = epoll_wait(ep, &o, 1, 500); printf("parent sees the child's add: %d %d\n", r, r == 1 ? o.data.fd : -1);
  // an exec keeps what is not close-on-exec
  int kept = epoll_create1(0), gone = epoll_create1(EPOLL_CLOEXEC);
  char a[16], b[16]; snprintf(a, sizeof a, "%d", kept); snprintf(b, sizeof b, "%d", gone);
  fflush(stdout);
  execl("/proc/self/exe", argv[0], "x", a, b, (char *)0);
  printf("exec failed %s\n", en(errno));
  return 1;
}
