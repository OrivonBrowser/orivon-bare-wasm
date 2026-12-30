// covers: f:htonl f:htons f:ntohl f:ntohs f:sockatmark f:ioctl b:28 b:29 b:30
#include "t.h"
#include <net/if.h>

int main(void) {
  printf("htons %04x ntohs %04x\n", htons(0x1234), ntohs(htons(0x1234)));
  printf("htonl %08x ntohl %08x\n", htonl(0x01020304u), ntohl(htonl(0x01020304u)));
  unsigned char b[4];
  uint32_t n = htonl(0x0a0b0c0d);
  memcpy(b, &n, 4);
  printf("bytes %d %d %d %d\n", b[0], b[1], b[2], b[3]);
  uint16_t (*ps)(uint16_t) = htons;
  uint32_t (*pl)(uint32_t) = ntohl;
  uint32_t (*volatile pl2)(uint32_t) = htonl;
  uint16_t (*volatile ps2)(uint16_t) = ntohs;
  printf("by pointer too %08x %04x\n", pl2(0x01020304u), ps2(0x0102));
  volatile unsigned big = 0xfffffffeu;
  printf("by pointer %04x %08x, wide %08x %04x\n", ps(0xff00), pl(0x80), htonl(big), htons(0x12345));

  int t = socket(AF_INET, SOCK_STREAM, 0), u = socket(AF_INET, SOCK_DGRAM, 0), c, s;
  R("sockatmark fresh", sockatmark(t));
  R("sockatmark udp", sockatmark(u));
  R("sockatmark file", sockatmark(1));
  R("sockatmark bad", sockatmark(999));
  tcp_pair(&c, &s);
  send(c, "abc", 3, 0);
  msleep(30);
  R("sockatmark with data", sockatmark(s));

  int v = -1;
  R("FIONREAD", ioctl(s, FIONREAD, &v));
  printf("waiting %d\n", v);
  R("FIONREAD after peek", (recv(s, b, 1, MSG_PEEK), ioctl(s, FIONREAD, &v)));
  printf("waiting %d\n", v);
  v = 1;
  R("FIONBIO", ioctl(s, FIONBIO, &v));
  printf("nonblock %d\n", !!(fcntl(s, F_GETFL) & O_NONBLOCK));
  R("recv", recv(s, b, 3, 0));
  R("recv empty", recv(s, b, 3, 0));
  v = 0;
  ioctl(s, FIONBIO, &v);
  printf("blocking again %d\n", !(fcntl(s, F_GETFL) & O_NONBLOCK));
  R("TIOCOUTQ", ioctl(c, TIOCOUTQ, &v));
  int p = udp_bound(&v);
  struct sockaddr_in me = lo4(v);
  sendto(u, "12345", 5, 0, SA(&me), sizeof me);
  sendto(u, "123456789", 9, 0, SA(&me), sizeof me);
  msleep(30);
  R("udp FIONREAD", ioctl(p, FIONREAD, &v));
  printf("first datagram %d\n", v);
  R("FIONREAD null", ioctl(s, FIONREAD, (int *)0));
  R("unknown request", ioctl(s, 0x1234567, &v));
  R("terminal request", ioctl(s, TIOCGWINSZ, &v));
  R("bad fd", ioctl(999, FIONREAD, &v));

  struct ifreq r;
  memset(&r, 0, sizeof r);
  strcpy(r.ifr_name, "lo");
  R("SIOCGIFINDEX lo", ioctl(t, SIOCGIFINDEX, &r));
  printf("index %d\n", r.ifr_ifindex);
  R("SIOCGIFFLAGS", ioctl(t, SIOCGIFFLAGS, &r));
  printf("up %d loopback %d running %d\n", !!(r.ifr_flags & IFF_UP), !!(r.ifr_flags & IFF_LOOPBACK), !!(r.ifr_flags & IFF_RUNNING));
  R("SIOCGIFADDR", ioctl(t, SIOCGIFADDR, &r));
  printf("addr %s\n", inet_ntoa(((struct sockaddr_in *)&r.ifr_addr)->sin_addr));
  R("SIOCGIFNETMASK", ioctl(t, SIOCGIFNETMASK, &r));
  printf("mask %s\n", inet_ntoa(((struct sockaddr_in *)&r.ifr_netmask)->sin_addr));
  R("SIOCGIFMTU", ioctl(t, SIOCGIFMTU, &r));
  printf("mtu %d\n", r.ifr_mtu);
  strcpy(r.ifr_name, "nosuch0");
  R("SIOCGIFINDEX none", ioctl(t, SIOCGIFINDEX, &r));
  printf("if_nametoindex %u\n", if_nametoindex("lo"));
  char name[IF_NAMESIZE] = "";
  printf("if_indextoname %s\n", if_indextoname(1, name) ? name : "none");

  /* names */
  struct addrinfo h = {0}, *res, *a;
  h.ai_socktype = SOCK_STREAM;
  int e = getaddrinfo("localhost", "80", &h, &res);
  printf("localhost: %d\n", e);
  int four = 0;
  for (a = e ? 0 : res; a; a = a->ai_next)
    if (a->ai_family == AF_INET) four = ((struct sockaddr_in *)a->ai_addr)->sin_addr.s_addr == htonl(INADDR_LOOPBACK) && ((struct sockaddr_in *)a->ai_addr)->sin_port == htons(80);
  printf("has 127.0.0.1 port 80: %d\n", four);
  e = getaddrinfo("localhost", "http", &h, &res);
  printf("service by name: %d port %d\n", e, e ? 0 : ntohs(((struct sockaddr_in *)res->ai_addr)->sin_port));
  e = getaddrinfo("127.0.0.1", "nosuchservice", &h, &res);
  printf("unknown service: %s\n", e == EAI_SERVICE ? "EAI_SERVICE" : e == EAI_NONAME ? "EAI_NONAME" : "other");
  struct servent *sv = getservbyname("https", "tcp");
  printf("getservbyname https %d\n", sv ? ntohs(sv->s_port) : -1);
  sv = getservbyport(htons(25), "tcp");
  printf("getservbyport 25 %s\n", sv ? sv->s_name : "none");
  struct sockaddr_in q = lo4(80);
  char host[256], serv[32];
  e = getnameinfo(SA(&q), sizeof q, host, sizeof host, serv, sizeof serv, 0);
  printf("name behind 127.0.0.1: %d %s %s\n", e, e ? "" : host, e ? "" : serv);
  e = getnameinfo(SA(&q), sizeof q, host, sizeof host, serv, sizeof serv, NI_NUMERICHOST | NI_NUMERICSERV);
  printf("numeric: %d %s %s\n", e, host, serv);
  struct hostent *he = gethostbyname("localhost");
  printf("gethostbyname %d\n", he && he->h_length == 4 && *(uint32_t *)he->h_addr_list[0] == htonl(INADDR_LOOPBACK));
  he = gethostbyaddr(&q.sin_addr, 4, AF_INET);
  printf("gethostbyaddr %s\n", he ? he->h_name : "none");
  return 0;
}
