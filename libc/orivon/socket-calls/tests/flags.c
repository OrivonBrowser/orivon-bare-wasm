// covers: o:MSG_PEEK o:MSG_WAITALL o:MSG_DONTWAIT o:MSG_NOSIGNAL o:MSG_TRUNC o:MSG_MORE o:MSG_WAITFORONE o:MSG_EOR o:MSG_CONFIRM o:MSG_DONTROUTE o:MSG_BATCH o:MSG_CMSG_CLOEXEC o:MSG_CTRUNC o:MSG_FIN o:MSG_SYN o:MSG_RST o:MSG_PROXY o:MSG_ZEROCOPY o:MSG_FASTOPEN o:send:MSG_PEEK o:send:MSG_WAITALL o:send:MSG_DONTWAIT o:send:MSG_NOSIGNAL o:send:MSG_TRUNC o:send:MSG_MORE o:send:MSG_WAITFORONE o:send:MSG_EOR o:send:MSG_CONFIRM o:send:MSG_DONTROUTE o:send:MSG_BATCH o:send:MSG_CMSG_CLOEXEC o:send:MSG_CTRUNC o:send:MSG_FIN o:send:MSG_SYN o:send:MSG_RST o:send:MSG_PROXY o:send:MSG_ZEROCOPY o:send:MSG_FASTOPEN
#include "t.h"

static volatile int pipes;
static void on_pipe(int s) { (void)s; pipes++; }
static int late_fd;
static const char *late_text;
static void *late(void *x) { msleep(150); send(late_fd, late_text, strlen(late_text), 0); return x; }
static void *late_more(void *x) { msleep(100); send(late_fd, "cd", 2, 0); msleep(100); send(late_fd, "ef", 2, 0); return x; }
static void *late_close(void *x) { msleep(100); send(late_fd, "gh", 2, 0); msleep(100); shutdown(late_fd, SHUT_WR); return x; }

static void take(const char *label, int fd, size_t len, int flags) {
  char buf[64] = {0};
  errno = 0;
  long n = recv(fd, buf, len, flags);
  if (n < 0) printf("%s: %s\n", label, en(errno));
  else printf("%s: %ld '%.*s'\n", label, n, (int)(n < 60 ? n : 0), buf);
}

int main(void) {
  signal(SIGPIPE, on_pipe);
  int c, s;
  pthread_t th;
  tcp_pair(&c, &s);

  take("dontwait empty", s, 8, MSG_DONTWAIT);
  take("peek empty dontwait", s, 8, MSG_PEEK | MSG_DONTWAIT);
  send(c, "abcdef", 6, 0);
  ev("arrived", s, POLLIN, 1000);
  take("peek 3", s, 3, MSG_PEEK);
  take("peek all", s, 32, MSG_PEEK);
  take("read 2", s, 2, 0);
  take("peek rest", s, 32, MSG_PEEK);
  take("read rest", s, 32, 0);
  late_fd = c; late_text = "late";
  pthread_create(&th, 0, late, 0);
  take("peek waits", s, 32, MSG_PEEK);
  take("then read", s, 32, 0);
  pthread_join(th, 0);

  send(c, "ab", 2, 0);
  msleep(30);
  pthread_create(&th, 0, late_more, 0);
  take("waitall gathers", s, 6, MSG_WAITALL);
  pthread_join(th, 0);
  send(c, "xy", 2, 0);
  msleep(30);
  take("waitall with dontwait", s, 6, MSG_WAITALL | MSG_DONTWAIT);
  pthread_create(&th, 0, late_close, 0);
  take("waitall until eof", s, 9, MSG_WAITALL);
  take("after eof", s, 9, MSG_WAITALL);
  take("peek at eof", s, 9, MSG_PEEK);
  pthread_join(th, 0);
  close(c); close(s);

  tcp_pair(&c, &s);
  send(c, "abcdef", 6, 0);
  msleep(30);
  take("tcp trunc discards", s, 4, MSG_TRUNC);
  take("left", s, 8, 0);

  /* flags that change nothing a program can see on a stream */
  int flags[] = {MSG_MORE, MSG_EOR, MSG_CONFIRM, MSG_DONTROUTE, MSG_BATCH, MSG_CMSG_CLOEXEC, MSG_DONTWAIT, MSG_NOSIGNAL, MSG_PEEK, MSG_WAITALL, MSG_TRUNC,
                 MSG_WAITFORONE, MSG_CTRUNC, MSG_PROXY, MSG_FIN, MSG_SYN, MSG_RST, MSG_ZEROCOPY};
  const char *names[] = {"MORE", "EOR", "CONFIRM", "DONTROUTE", "BATCH", "CMSG_CLOEXEC", "DONTWAIT", "NOSIGNAL", "PEEK", "WAITALL", "TRUNC",
                         "WAITFORONE", "CTRUNC", "PROXY", "FIN", "SYN", "RST", "ZEROCOPY"};
  for (unsigned i = 0; i < sizeof flags / sizeof *flags; i++) {
    errno = 0;
    long n = send(c, "q", 1, flags[i]);
    if (n < 0) { printf("send %s: %s\n", names[i], en(errno)); continue; }
    if (flags[i] == MSG_MORE) send(c, "", 0, 0);
    char b[4] = {0};
    long m = recv(s, b, 1, 0);
    printf("send %s: %ld arrives %ld %s\n", names[i], n, m, b);
  }
  for (unsigned i = 0; i < sizeof flags / sizeof *flags; i++) {
    if (flags[i] == MSG_TRUNC || flags[i] == MSG_PEEK) continue;
    send(c, "r", 1, 0);
    msleep(5);
    char label[32];
    snprintf(label, sizeof label, "recv %s", names[i]);
    take(label, s, 1, flags[i]);
    if (errno) take("  left", s, 1, MSG_DONTWAIT);
  }
  R("recv OOB none", recv(s, (char[4]){0}, 1, MSG_OOB));
  R("recv ERRQUEUE empty", recv(s, (char[4]){0}, 1, MSG_ERRQUEUE | MSG_DONTWAIT));

  /* MSG_NOSIGNAL and SIGPIPE */
  shutdown(c, SHUT_WR);
  R("nosignal", send(c, "x", 1, MSG_NOSIGNAL));
  printf("signals: %d\n", pipes);
  R("plain", send(c, "x", 1, 0));
  printf("signals: %d\n", pipes);
  R("write too", write(c, "x", 1));
  printf("signals: %d\n", pipes);
  close(c); close(s);

  /* MSG_MORE on TCP: all of it arrives, in order */
  tcp_pair(&c, &s);
  send(c, "one ", 4, MSG_MORE);
  send(c, "two ", 4, MSG_MORE);
  send(c, "three", 5, 0);
  msleep(100);
  take("more joined", s, 40, 0);
  close(c); close(s);
  return 0;
}
