// covers: f:connect f:getsockname f:getpeername f:bind b:32
// `connect` to no family takes the peer away. With it goes a port the system chose, and stays one the program bound itself.
#include "t.h"

static const char *err (long r) { return r >= 0 ? "ok" : en(errno); }
static struct sockaddr_in at (int port) { return (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; }
static struct sockaddr_in name (int s) { struct sockaddr_in a = { 0 }; socklen_t n = sizeof a; getsockname(s, (void *)&a, &n); return a; }
static void says (const char *what, int s, int had) {
  struct sockaddr_in a = name(s), p; socklen_t n = sizeof p; int peer = getpeername(s, (void *)&p, &n);
  printf("%s: %s, port %s, peer %s\n", what, inet_ntoa(a.sin_addr), !a.sin_port ? "none" : ntohs(a.sin_port) == had ? "the same" : "one", err(peer));
}
static int off (int s) { struct sockaddr none = { .sa_family = AF_UNSPEC }; return connect(s, &none, sizeof none); }
static int hears (int s, int ms) { struct pollfd p = { s, POLLIN, 0 }; char b[8]; return poll(&p, 1, ms) == 1 && recv(s, b, 8, MSG_DONTWAIT) > 0; }

int main (void) {
  int there = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = at(0), b; bind(there, (void *)&a, sizeof a); b = name(there);

  int s = socket(AF_INET, SOCK_DGRAM, 0);
  says("new", s, -1); printf("disconnect %s\n", err(off(s))); says("never connected", s, -1);
  connect(s, (void *)&b, sizeof b); struct sockaddr_in was = name(s); says("connected", s, -1);
  sendto(there, "for it", 6, 0, (void *)&was, sizeof was); usleep(50000);
  printf("disconnect %s\n", err(off(s))); says("disconnected", s, ntohs(was.sin_port));
  printf("what had come is %s\n", hears(s, 1000) ? "read" : "gone");
  sendto(there, "late", 4, 0, (void *)&was, sizeof was); printf("what comes later is %s\n", hears(s, 200) ? "read" : "lost");
  printf("send %s\n", err(send(s, "x", 1, 0)));
  printf("sendto %s", err(sendto(s, "x", 1, 0, (void *)&b, sizeof b))); printf(", arrives %d\n", hears(there, 2000)); says("sent again", s, -1);
  close(s);

  // Its port is free for another at once, and the socket may be bound anew.
  s = socket(AF_INET, SOCK_DGRAM, 0); connect(s, (void *)&b, sizeof b); was = name(s); off(s);
  int t = socket(AF_INET, SOCK_DGRAM, 0); printf("its port by another %s\n", err(bind(t, (void *)&was, sizeof was))); close(t);
  a = at(0); printf("bind anew %s\n", err(bind(s, (void *)&a, sizeof a))); says("bound anew", s, -1);
  // Bound by the program to a port the system picked: the address stays, the port goes.
  connect(s, (void *)&b, sizeof b); was = name(s); off(s); says("bound to port 0", s, ntohs(was.sin_port));
  printf("sendto %s", err(sendto(s, "x", 1, 0, (void *)&b, sizeof b))); printf(", arrives %d\n", hears(there, 2000)); says("sent again", s, -1);
  close(s);

  // Bound to a port it named: that stays, whoever it was connected to, and anyone is heard again.
  a = at(0); t = socket(AF_INET, SOCK_DGRAM, 0); bind(t, (void *)&a, sizeof a); a = name(t); close(t);
  s = socket(AF_INET, SOCK_DGRAM, 0); printf("bind to a port %s\n", err(bind(s, (void *)&a, sizeof a)));
  struct sockaddr_in gone = at(9); connect(s, (void *)&gone, sizeof gone);
  sendto(there, "x", 1, 0, (void *)&a, sizeof a); printf("a stranger while connected %d\n", hears(s, 200));
  off(s); says("bound to a port", s, ntohs(a.sin_port));
  sendto(there, "x", 1, 0, (void *)&a, sizeof a); printf("a stranger after %d\n", hears(s, 2000));
  printf("bind again %s\n", err(bind(s, (void *)&a, sizeof a)));
  close(s); close(there);
  return 0;
}
