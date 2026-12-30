// select() on the bitmap: a set of the program's own size, descriptors past FD_SETSIZE's words, fds_bits read directly.
// covers: f:pipe f:write
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include <sys/select.h>
#include <unistd.h>

#ifdef __orivon__
// What an object built with the earlier list layout passes to the plain name.
struct listed { size_t n; int fds[1024]; };
int listed_select(int, struct listed *, void *, void *, struct timeval *) __asm__("select");
#endif

int main(void) {
  int p[2], q[2];
  if (pipe(p) || pipe(q) || write(p[1], "x", 1) != 1) return 1;
  fd_set set;
  printf("size %d\n", (int)sizeof set);
  FD_ZERO(&set); FD_SET(p[0], &set); FD_SET(q[0], &set);
  printf("set %d %d\n", FD_ISSET(p[0], &set) != 0, FD_ISSET(p[1], &set) != 0);
  printf("word %d\n", ((set.fds_bits[p[0] / NFDBITS] >> (p[0] % NFDBITS)) & 1) != 0);
  struct timeval t = { 1, 0 };
  int max = MAX(p[0], q[0]) + 1;
  int n = select(max, &set, 0, 0, &t);
  printf("ready %d %d %d\n", n, FD_ISSET(p[0], &set) != 0, FD_ISSET(q[0], &set) != 0);

  int high = dup2(p[0], 70);
  size_t words = howmany(high + 1, NFDBITS);
  fd_mask *mine = calloc(words + 1, sizeof *mine);
  mine[words] = 0x5a;
  FD_SET(high, (fd_set *)mine);
  FD_SET(q[0], (fd_set *)mine);
  t = (struct timeval){ 1, 0 };
  n = select(high + 1, (fd_set *)mine, 0, 0, &t);
  printf("high %d %d %d %d guard %d\n", high, n, FD_ISSET(high, (fd_set *)mine) != 0, FD_ISSET(q[0], (fd_set *)mine) != 0, mine[words] == 0x5a);

  memset(mine, 0, words * sizeof *mine);
  FD_SET(q[0], (fd_set *)mine);
  struct timespec none = { 0, 0 };
  n = pselect(high + 1, (fd_set *)mine, 0, 0, &none, 0);
  printf("nothing %d %d\n", n, FD_ISSET(q[0], (fd_set *)mine) != 0);
  FD_ZERO(&set); FD_SET(p[1], &set); FD_CLR(p[1], &set);
  printf("cleared %d\n", FD_ISSET(p[1], &set) != 0);
  close(q[0]);
  FD_ZERO(&set); FD_SET(q[0], &set);
  t = (struct timeval){ 0, 0 };
  n = select(q[0] + 1, &set, 0, 0, &t);
  printf("closed %d %d kept %d\n", n, errno == EBADF, FD_ISSET(q[0], &set) != 0);
#ifdef __orivon__
  struct listed old = { 2, { p[0], p[1] } };
  t = (struct timeval){ 1, 0 };
  n = listed_select(p[1] + 1, &old, 0, 0, &t);
  printf("listed %d %d %d\n", n, (int)old.n, old.fds[0] == p[0]);
#else
  printf("listed 1 1 1\n");
#endif
  return 0;
}
