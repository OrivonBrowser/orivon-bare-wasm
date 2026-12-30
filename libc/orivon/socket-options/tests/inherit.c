// An option belongs to the socket, not to the descriptor or the program: dup, a thread, a forked child and a program run by exec all
// see and change one value; an accepted connection starts with its listener's and then goes its own way.
// limit: 60
// covers: o:TCP_NODELAY o:TCP_KEEPIDLE o:IP_TOS o:IP_TTL o:TCP_USER_TIMEOUT
// build: fork
#include "t.h"
#include <pthread.h>
#include <stdlib.h>

static int geti(int s, int level, int o) { int v = -7; socklen_t n = 4; if (getsockopt(s, level, o, &v, &n)) return -errno; return v; }
static void seti(int s, int level, int o, int v) { if (setsockopt(s, level, o, &v, sizeof v)) printf("set %s\n", err(errno)); }
static void all(const char *w, int s) {
  printf("%s nodelay %d idle %d user %d tos %d ttl %d\n", w, geti(s, IPPROTO_TCP, TCP_NODELAY), geti(s, IPPROTO_TCP, TCP_KEEPIDLE),
         geti(s, IPPROTO_TCP, TCP_USER_TIMEOUT), geti(s, IPPROTO_IP, IP_TOS), geti(s, IPPROTO_IP, IP_TTL));
}
static void *thread(void *a) { int s = *(int *)a; all("thread sees", s); seti(s, IPPROTO_IP, IP_TTL, 33); return 0; }

int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  if (argc > 2) { int s = atoi(argv[2]); all("exec sees", s); seti(s, IPPROTO_IP, IP_TOS, 8); return 0; }
  int s = socket(AF_INET, SOCK_STREAM, 0);
  seti(s, IPPROTO_TCP, TCP_NODELAY, 1); seti(s, IPPROTO_TCP, TCP_KEEPIDLE, 55); seti(s, IPPROTO_TCP, TCP_USER_TIMEOUT, 4000);
  int d = dup(s);
  all("dup sees", d);
  pthread_t t; pthread_create(&t, NULL, thread, &d); pthread_join(t, NULL);
  all("after thread", s);
  pid_t p = fork();
  if (p == 0) { all("child sees", s); seti(s, IPPROTO_TCP, TCP_KEEPIDLE, 66); _exit(0); }
  waitpid(p, NULL, 0);
  all("after child", s);
  p = fork();
  if (p == 0) { char n[12]; snprintf(n, sizeof n, "%d", s); execl("/proc/self/exe", argv[0], "again", n, (char *)0); printf("exec %s\n", err(errno)); _exit(1); }
  waitpid(p, NULL, 0);
  all("after exec", s);
  int port, l = bound(AF_INET, SOCK_STREAM, &port);
  seti(l, IPPROTO_TCP, TCP_NODELAY, 1); seti(l, IPPROTO_TCP, TCP_KEEPIDLE, 77); seti(l, IPPROTO_IP, IP_TTL, 12);
  listen(l, 2);
  struct sockaddr_in to = addr4("127.0.0.1", port);
  SO("connect", connect(s, (void *)&to, sizeof to));
  all("connected", s);
  int x = accept(l, NULL, NULL);
  all("accepted", x);
  seti(l, IPPROTO_TCP, TCP_KEEPIDLE, 88); seti(x, IPPROTO_TCP, TCP_NODELAY, 0);
  all("accepted later", x);
  all("listener", l);
  return 0;
}
