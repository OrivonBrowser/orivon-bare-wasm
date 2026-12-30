// A server that reads one byte of what a client sent and closes resets the connection, as Linux does: the client's read
// fails with ECONNRESET rather than ending.
// covers: f:connect f:recv f:send
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
  int server = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in at = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  socklen_t size = sizeof at;
  bind(server, (void *)&at, sizeof at);
  listen(server, 1);
  getsockname(server, (void *)&at, &size);
  int client = socket(AF_INET, SOCK_STREAM, 0);
  printf("connect %d\n", connect(client, (void *)&at, sizeof at));
  int peer = accept(server, 0, 0);
  char buf[512] = {0};
  printf("sent %zd\n", send(client, buf, sizeof buf, 0));
  printf("one byte %zd\n", recv(peer, buf, 1, 0));
  close(peer);
  usleep(100000);
  ssize_t got = recv(client, buf, sizeof buf, 0);
  printf("then %zd reset %d\n", got, got < 0 && errno == ECONNRESET);
  return 0;
}
