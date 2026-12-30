// MSG_MORE and TCP_CORK on a stream: what is sent so is held back and arrives with what ends it.
// covers: f:send f:setsockopt
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int client, peer;

static void has(const char *when) {
  char buf[64];
  usleep(20000);
  int n = recv(peer, buf, sizeof buf - 1, MSG_DONTWAIT);
  if (n < 0) printf("%s: nothing\n", when);
  else {
    buf[n] = 0;
    printf("%s: %d \"%s\"\n", when, n, buf);
  }
}

static void cork(int on) { printf("cork %d: %d\n", on, setsockopt(client, IPPROTO_TCP, TCP_CORK, &on, sizeof on)); }

int main(void) {
  struct sockaddr_in at = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  socklen_t size = sizeof at;
  int server = socket(AF_INET, SOCK_STREAM, 0);
  bind(server, (struct sockaddr *)&at, sizeof at);
  listen(server, 1);
  getsockname(server, (struct sockaddr *)&at, &size);
  client = socket(AF_INET, SOCK_STREAM, 0);
  connect(client, (struct sockaddr *)&at, sizeof at);
  peer = accept(server, 0, 0);

  printf("send more %zd\n", send(client, "one ", 4, MSG_MORE));
  has("after MSG_MORE");
  printf("send %zd\n", send(client, "two", 3, 0));
  has("after the send that ends it");

  cork(1);
  int on = 0;
  socklen_t n = sizeof on;
  getsockopt(client, IPPROTO_TCP, TCP_CORK, &on, &n);
  printf("reads back %d\n", on != 0);
  write(client, "a", 1);
  write(client, "b", 1);
  has("corked");
  cork(0);
  has("uncorked");

  cork(1);
  write(client, "late", 4);
  usleep(400000);
  has("corked past 200 ms");
  cork(0);

  send(client, "last", 4, MSG_MORE);
  close(client);
  has("closed while held");
  return 0;
}
