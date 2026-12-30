// lseek(2) in the descriptors that have no place: an event, a timer, an epoll, an inotify and a signal descriptor take it and
// answer 0, and refuse a whence Linux has not; a pipe and a socket refuse it.
// covers: f:lseek f:eventfd f:timerfd_create f:epoll_create1 f:inotify_init1 f:signalfd
#include <signal.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include "t.h"

int main(void) {
  int two[2], pair[2];
  sigset_t none;
  sigemptyset(&none);
  pipe(two);
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  const struct { const char *name; int fd; } all[] = {
    {"event", eventfd(3, EFD_NONBLOCK)}, {"timer", timerfd_create(CLOCK_MONOTONIC, 0)}, {"epoll", epoll_create1(0)}, {"inotify", inotify_init1(0)},
    {"signal", signalfd(-1, &none, 0)}, {"pipe", two[0]}, {"socket", pair[0]}};
  for (int i = 0; i < 7; i++) {
    printf("%s:\n", all[i].name);
    R(" cur", lseek(all[i].fd, 0, SEEK_CUR));
    R(" set", lseek(all[i].fd, 5, SEEK_SET));
    R(" end", lseek(all[i].fd, -5, SEEK_END));
    R(" whence 9", lseek(all[i].fd, 0, 9));
    int got = (int)pread(all[i].fd, &none, 8, 0);
    printf(" pread: %d ESPIPE %d\n", got, errno == ESPIPE);
  }
  eventfd_t was = 0;
  eventfd_read(all[0].fd, &was);
  printf("the event's count after it: %d\n", (int)was);
  return 0;
}
