// covers: f:socket f:bind f:sendto
// linux: no, how many sockets a site may hold is the browser's own
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "en.h"
static int fd[700];
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  for (int round = 0; round < 2; round++) {
    int n = 0, err = 0;
    for (; n < 700; n++) {
      fd[n] = socket(AF_INET, SOCK_DGRAM, 0); if (fd[n] < 0) { err = errno; break; }
      struct sockaddr_in a = {.sin_family = AF_INET};
      if (bind(fd[n], (void *)&a, sizeof a)) { err = errno; close(fd[n]); break; }
    }
    printf("bound %d then %s\n", n, err ? en(err) : "no limit");
    int bad = 0; for (int i = 0; i < n; i++) { struct sockaddr_in a; socklen_t l = sizeof a; bad += getsockname(fd[i], (void *)&a, &l) || !a.sin_port; }
    printf("bad names %d\n", bad);
    struct sockaddr_in to = {.sin_family = AF_INET, .sin_port = htons(9), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    printf("send %d\n", (int)sendto(fd[0], "x", 1, 0, (void *)&to, sizeof to));
    for (int i = 0; i < n; i++) close(fd[i]);
    int s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {.sin_family = AF_INET}; int r = bind(s, (void *)&a, sizeof a);
    printf("after: %s\n", r ? en(errno) : "ok"); close(s);
  }
  return 0;
}
