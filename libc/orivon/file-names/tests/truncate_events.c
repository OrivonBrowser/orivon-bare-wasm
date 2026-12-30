// truncate() by path tells a watch MODIFY alone, as Linux's own call does: no open and no close.
#include <fcntl.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#include "say.h"
int main(void) {
  mkdir("d", 0755); close(open("d/a", O_CREAT | O_WRONLY, 0644));
  int in = inotify_init1(0); inotify_add_watch(in, "d", IN_ALL_EVENTS);
  truncate("d/a", 3);
  struct pollfd p = {in, POLLIN, 0}; char b[4096] __attribute__((aligned(8))); printf("events:");
  while (poll(&p, 1, 500) > 0) { ssize_t n = read(in, b, sizeof b); for (char *q = b; q < b + n; q += sizeof(struct inotify_event) + ((struct inotify_event *)q)->len) printf(" %x", ((struct inotify_event *)q)->mask); }
  printf("\n"); return 0;
}
