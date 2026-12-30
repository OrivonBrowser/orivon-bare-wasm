// linux: no, Linux sends urgent data; the browser's sockets carry none
// covers: f:send
// A byte sent as urgent data is refused, and the connection goes on as it was.
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
  struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  socklen_t length = sizeof at;
  int listener = socket(AF_INET, SOCK_STREAM, 0);
  bind(listener, (void *)&at, sizeof at);
  listen(listener, 1);
  getsockname(listener, (void *)&at, &length);
  int client = socket(AF_INET, SOCK_STREAM, 0);
  connect(client, (void *)&at, sizeof at);
  int served = accept(listener, 0, 0);
  int sent = send(client, "!", 1, MSG_OOB);
  printf("send urgent: %d %s\n", sent, sent < 0 ? (errno == EOPNOTSUPP ? "EOPNOTSUPP" : strerror(errno)) : "");
  char byte = 0;
  printf("send: %d\n", (int)send(client, "a", 1, 0));
  printf("recv: %d %c\n", (int)recv(served, &byte, 1, 0), byte);
  return 0;
}
