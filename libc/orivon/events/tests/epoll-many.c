// Seventy descriptors ready at once are all reported by one wait that has room for them.
#include <stdio.h>
#include <sys/epoll.h>
#include <unistd.h>

int main(void) {
  int set = epoll_create1(0), ready = 0;
  for (int i = 0; i < 70; i++) {
    int ends[2];
    pipe(ends);
    write(ends[1], "x", 1);
    struct epoll_event event = { .events = EPOLLIN, .data.u32 = i };
    ready += epoll_ctl(set, EPOLL_CTL_ADD, ends[0], &event) == 0;
  }
  struct epoll_event out[128];
  char seen[70] = { 0 };
  int found = epoll_wait(set, out, 128, 1000), distinct = 0;
  for (int i = 0; i < found; i++) if (!seen[out[i].data.u32]++) distinct++;
  printf("added %d reported %d distinct %d\n", ready, found, distinct);
  return 0;
}
