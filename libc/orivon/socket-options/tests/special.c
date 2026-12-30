// The TCP options whose value is not a number: congestion control by name, the ULP, fast open keys, the saved SYN, the clock of
// TCP_TIMESTAMP, TCP_SYNCNT's limits and short reads of TCP_ZEROCOPY_RECEIVE.
// limit: 60
// covers: o:TCP_CONGESTION o:TCP_ULP o:TCP_FASTOPEN_KEY o:TCP_SAVED_SYN o:TCP_CC_INFO o:TCP_TIMESTAMP o:TCP_ZEROCOPY_RECEIVE
#include "t.h"
#ifndef TCP_SAVE_SYN
#define TCP_SAVE_SYN 27
#define TCP_SAVED_SYN 28
#endif
#ifndef TCP_FASTOPEN_KEY
#define TCP_FASTOPEN_KEY 33
#endif
#ifndef TCP_ZEROCOPY_RECEIVE
#define TCP_ZEROCOPY_RECEIVE 35
#endif
#ifndef TCP_CC_INFO
#define TCP_CC_INFO 26
#endif
#ifndef TCP_TIMESTAMP
#define TCP_TIMESTAMP 24
#endif
#ifndef TCP_ULP
#define TCP_ULP 31
#endif
#ifndef TCP_CONGESTION
#define TCP_CONGESTION 13
#endif
#ifndef TCP_SYNCNT
#define TCP_SYNCNT 7
#endif

static void text(const char *w, int s, int o, int cap) {
  char b[64]; memset(b, '.', sizeof b); socklen_t n = cap; errno = 0;
  if (getsockopt(s, IPPROTO_TCP, o, b, &n)) { printf("%s %s\n", w, err(errno)); return; }
  printf("%s len %u [%.*s]\n", w, (unsigned)n, (int)strnlen(b, n), b);
}
static void put(const char *w, int s, int o, const void *v, int n) { SO(w, setsockopt(s, IPPROTO_TCP, o, v, n)); }

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int s = socket(AF_INET, SOCK_STREAM, 0), port;
  put("cc reno", s, TCP_CONGESTION, "reno", 4);
  text("cc read", s, TCP_CONGESTION, 16);
  text("cc read short", s, TCP_CONGESTION, 2);
  text("cc read long", s, TCP_CONGESTION, 40);
  put("cc unknown", s, TCP_CONGESTION, "nosuchalg", 9);
  put("cc too long a name", s, TCP_CONGESTION, "renorenorenorenorenorenoreno", 28);
  put("cc empty", s, TCP_CONGESTION, "", 0);
  put("cc reno with nul", s, TCP_CONGESTION, "reno", 5);
  put("cc null", s, TCP_CONGESTION, NULL, 4);
  text("cc kept", s, TCP_CONGESTION, 16);
  text("ulp fresh", s, TCP_ULP, 16);
  put("ulp unknown", s, TCP_ULP, "nosuch", 6);
  put("ulp empty", s, TCP_ULP, "", 0);
  text("key fresh", s, TCP_FASTOPEN_KEY, 64);
  char key[40] = {1, 2, 3, 4, 5};
  put("key 16", s, TCP_FASTOPEN_KEY, key, 16);
  put("key 32", s, TCP_FASTOPEN_KEY, key, 32);
  put("key 5", s, TCP_FASTOPEN_KEY, key, 5);
  put("key 0", s, TCP_FASTOPEN_KEY, key, 0);
  put("key 40", s, TCP_FASTOPEN_KEY, key, 40);
  text("saved fresh", s, TCP_SAVED_SYN, 64);
  text("ccinfo fresh", s, TCP_CC_INFO, 64);
  int v = 0; socklen_t n = 4;
  int r = getsockopt(s, IPPROTO_TCP, TCP_TIMESTAMP, &v, &n);
  unsigned a = v; usleep(100000); getsockopt(s, IPPROTO_TCP, TCP_TIMESTAMP, &v, &n);
  unsigned d = (unsigned)v - a;
  printf("timestamp %d len %u advances %d\n", r, (unsigned)n, d >= 50 && d < 5000);
  int one = 1;
  put("timestamp set", s, TCP_TIMESTAMP, &one, 4);
  char z[64] = {0}; n = 4; errno = 0;
  printf("zerocopy short %s\n", getsockopt(s, IPPROTO_TCP, TCP_ZEROCOPY_RECEIVE, z, &n) ? err(errno) : "ok");
  static const int counts[] = {0, 1, 127, 128, -1};
  for (int i = 0; i < 5; i++) { int c = counts[i]; printf("syncnt %d ", c); put("set", s, TCP_SYNCNT, &c, 4); }
  n = 4; getsockopt(s, IPPROTO_TCP, TCP_SYNCNT, &v, &n); printf("syncnt kept %d\n", v);
  close(s);
  // An accepted connection keeps what its listener was given; SAVE_SYN keeps the client's SYN once.
  int l = bound(AF_INET, SOCK_STREAM, &port);
  put("listener cc", l, TCP_CONGESTION, "reno", 4);
  put("listener savesyn", l, TCP_SAVE_SYN, &one, 4);
  SO("listen", listen(l, 4));
  int c = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in to = addr4("127.0.0.1", port);
  SO("connect", connect(c, (void *)&to, sizeof to));
  int x = accept(l, NULL, NULL);
  printf("accepted %d\n", x >= 0);
  text("accepted cc", x, TCP_CONGESTION, 16);
  text("accepted ccinfo", x, TCP_CC_INFO, 64);
  close(x); close(c); close(l);
  return 0;
}
