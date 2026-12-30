// covers: f:socket
// IPv6 on a computer that may have none: a program that can make a socket of it can bind it to its loopback, and one that
// cannot bind it is told so when it makes the socket.
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
  int kinds[] = { SOCK_STREAM, SOCK_DGRAM };
  for (int i = 0; i < 2; i++) {
    int fd = socket(AF_INET6, kinds[i], 0);
    if (fd < 0) { printf("socket %d: %s\n", i, errno == EAFNOSUPPORT ? "made and bound, or refused here" : "another error"); continue; }
    struct sockaddr_in6 at = { .sin6_family = AF_INET6, .sin6_addr = IN6ADDR_LOOPBACK_INIT };
    printf("socket %d: %s\n", i, bind(fd, (void *)&at, sizeof at) ? "made and then not bound" : "made and bound, or refused here");
    close(fd);
  }
  return 0;
}
