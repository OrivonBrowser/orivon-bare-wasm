// Many datagrams in one call, each way: sendmmsg() sends every one it was given, in order, each with its own TTL, and recvmmsg()
// hands over what waits, says EAGAIN when nothing does, and names no sender once the socket hears no more.
// covers: f:bind f:getsockname f:poll f:sendmmsg
#include "common.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define MOST 60

static char data[MOST][64];
static struct iovec iov[MOST];
static struct mmsghdr messages[MOST];
static struct sockaddr_in names[MOST];
static union { struct cmsghdr header; char room[CMSG_SPACE(sizeof(int))]; } control[MOST];

static struct sockaddr_in loopback(int fd) {
  struct sockaddr_in at = { .sin_family = AF_INET };
  socklen_t length = sizeof at;
  inet_pton(AF_INET, "127.0.0.1", &at.sin_addr);
  if (bind(fd, (struct sockaddr *)&at, sizeof at) != 0 || getsockname(fd, (struct sockaddr *)&at, &length) != 0) perror("bind");
  return at;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int from = socket(AF_INET, SOCK_DGRAM, 0), to = socket(AF_INET, SOCK_DGRAM, 0);
  int on = 1, room = 1 << 20;
  struct sockaddr_in sender = loopback(from), receiver = loopback(to);
  setsockopt(to, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
  setsockopt(to, IPPROTO_IP, IP_RECVTTL, &on, sizeof on);

  for (int i = 0; i < MOST; i++) {
    iov[i] = (struct iovec){ data[i], (size_t)snprintf(data[i], sizeof data[i], "n%d", i) };
    names[i] = receiver;
    messages[i].msg_hdr = (struct msghdr){ .msg_name = &names[i], .msg_namelen = sizeof names[i], .msg_iov = &iov[i], .msg_iovlen = 1 };
    if (i % 3 != 2) continue;
    int ttl = 30 + i;
    control[i].header = (struct cmsghdr){ .cmsg_len = CMSG_LEN(sizeof ttl), .cmsg_level = IPPROTO_IP, .cmsg_type = IP_TTL };
    memcpy(CMSG_DATA(&control[i].header), &ttl, sizeof ttl);
    messages[i].msg_hdr.msg_control = &control[i];
    messages[i].msg_hdr.msg_controllen = sizeof control[i];
  }
  printf("sent %d of %d\n", sendmmsg(from, messages, MOST, 0), MOST);

  int got = 0, order = 1, who = 1, ttls = 1;
  while (got < MOST) {
    struct pollfd ready = { .fd = to, .events = POLLIN };
    if (poll(&ready, 1, 5000) != 1) break;
    for (int i = 0; i < 20; i++) {
      iov[i] = (struct iovec){ data[i], sizeof data[i] };
      messages[i].msg_hdr = (struct msghdr){ .msg_name = &names[i], .msg_namelen = sizeof names[i], .msg_iov = &iov[i], .msg_iovlen = 1, .msg_control = &control[i], .msg_controllen = sizeof control[i] };
    }
    int n = recvmmsg(to, messages, 20, MSG_DONTWAIT, NULL);
    if (n < 0) break;
    for (int i = 0; i < n; i++, got++) {
      char wanted[16];
      size_t length = (size_t)snprintf(wanted, sizeof wanted, "n%d", got);
      if (messages[i].msg_len != length || memcmp(data[i], wanted, length) != 0) order = 0;
      if (names[i].sin_port != sender.sin_port) who = 0;
      int ttl = 0;
      for (struct cmsghdr *c = CMSG_FIRSTHDR(&messages[i].msg_hdr); c; c = CMSG_NXTHDR(&messages[i].msg_hdr, c))
        if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_TTL) memcpy(&ttl, CMSG_DATA(c), sizeof ttl);
      if (got % 3 == 2 && ttl != 30 + got) ttls = 0;
    }
  }
  printf("came %d, in order %d, from the sender %d, each with its TTL %d\n", got, order, who, ttls);
  int n = recvmmsg(to, messages, 20, MSG_DONTWAIT, NULL);
  printf("nothing waits: %d %d\n", n, n < 0 && errno == EAGAIN);

  struct sockaddr_in end;
  socklen_t length = sizeof end;
  connect(to, (struct sockaddr *)&sender, sizeof sender);
  shutdown(to, SHUT_RD);
  int answer = (int)recvfrom(to, data[0], sizeof data[0], 0, (struct sockaddr *)&end, &length);
  printf("after shutdown: %d, an address of %d bytes\n", answer, (int)length);
  return 0;
}
