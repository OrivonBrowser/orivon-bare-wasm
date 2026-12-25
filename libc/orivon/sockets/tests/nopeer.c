// A TCP socket that never had a peer: a send answers EPIPE and a receive ENOTCONN.
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <sys/socket.h>

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  int one = socket(AF_INET, SOCK_STREAM, 0);
  char byte = 'x';
  errno = 0;
  long sent = send(one, &byte, 1, 0);
  printf("send: %ld, EPIPE %d\n", sent, errno == EPIPE);
  errno = 0;
  long received = recv(one, &byte, 1, 0);
  printf("recv: %ld, ENOTCONN %d\n", received, errno == ENOTCONN);
  return 0;
}
