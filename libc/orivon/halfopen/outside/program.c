// One end of a TCP connection whose other end is another program of the computer (far.py): what a program sees of a connection whose two sides
// end apart. program <mode> <port>.
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static const char *en (int e) { return e == EPIPE ? "EPIPE" : e == ECONNRESET ? "ECONNRESET" : e == ECONNREFUSED ? "ECONNREFUSED" : e == EACCES ? "EACCES" : e == ENOTCONN ? "ENOTCONN" : strerror(e); }
static void ms (long n) { struct timespec t = { n / 1000, n % 1000 * 1000000 }; nanosleep(&t, 0); }
static long now (void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }

static int dial (int port) {
  int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  if (connect(s, (void *)&a, sizeof a)) { printf("connect: %s\n", en(errno)); exit(1); }
  return s;
}

/* everything until the end; how many bytes */
static long drain (int s) {
  static char b[65536]; long all = 0, n;
  while ((n = recv(s, b, sizeof b, 0)) > 0) all += n;
  if (n < 0) printf("recv: %s\n", en(errno));
  return all;
}

static long all (int s, char c, long size) {
  static char b[65536]; memset(b, c, sizeof b); long at = 0;
  while (at < size) { long n = send(s, b, size - at < (long)sizeof b ? size - at : (long)sizeof b, MSG_NOSIGNAL); if (n < 0) { printf("send after %s: %s\n", at ? "some" : "none", en(errno)); return at; } at += n; }
  return at;
}

static void events (const char *label, int s, int timeout) {
  struct pollfd p = { s, POLLIN | POLLOUT | POLLRDHUP, 0 }; poll(&p, 1, timeout);
  printf("%s:%s%s%s%s%s\n", label, p.revents & POLLIN ? " IN" : "", p.revents & POLLOUT ? " OUT" : "", p.revents & POLLRDHUP ? " RDHUP" : "", p.revents & POLLHUP ? " HUP" : "", p.revents & POLLERR ? " ERR" : "");
}

static int sock; static void *writer (void *arg) { (void)arg; printf("another thread sent %ld\n", all(sock, 't', 300000)); return 0; }

int main (int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0); signal(SIGPIPE, SIG_IGN);
  const char *mode = argc > 1 ? argv[1] : ""; int port = argc > 2 ? atoi(argv[2]) : 0;
  if (!strcmp(mode, "refused")) dial(port);
  if (!strcmp(mode, "serve")) {   /* a server that reads a request to its end, and then answers; three clients at once, a child for each */
    int l = socket(AF_INET, SOCK_STREAM, 0), on = 1; struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on); if (bind(l, (void *)&a, sizeof a) || listen(l, 8)) { perror("listen"); return 1; }
    fprintf(stderr, "listening\n");
    for (int i = 0; i < 3; i++) {
      int c = accept(l, 0, 0);
      if (fork() == 0) { long n = drain(c); ms(200); char line[64]; int k = snprintf(line, sizeof line, "%ld bytes\n", n); send(c, line, k, 0); all(c, 's', 2000000); close(c); _exit(0); }
      close(c);
    }
    close(l); int status, good = 0; while (wait(&status) > 0) good += WIFEXITED(status) && !WEXITSTATUS(status);
    printf("%d children answered\n", good); return 0;
  }
  sock = dial(port); int s = sock;
  if (!strcmp(mode, "answer")) {
    printf("got %ld\n", drain(s)); printf("again %ld\n", (long)recv(s, (char[8]){0}, 8, 0));
    events("after its end", s, 0); ms(300);
    printf("sent %ld\n", all(s, 'a', 14)); ms(100); printf("sent %ld\n", all(s, 'b', 3000000));
    pthread_t t; pthread_create(&t, 0, writer, 0); pthread_join(t, 0);
    int d = dup(s); close(s); printf("through a dup %ld\n", all(d, 'd', 5));
    if (fork() == 0) { printf("a child sent %ld\n", all(d, 'c', 7)); _exit(0); }
    wait(0); printf("shutdown %d\n", shutdown(d, SHUT_WR)); events("both ended", d, 0);
    printf("send then: %s\n", send(d, "x", 1, MSG_NOSIGNAL) < 0 ? en(errno) : "taken"); close(d);
  } else if (!strcmp(mode, "gone")) {   /* the far end closed for good: a send is taken, the next is not */
    printf("got %ld\n", drain(s)); ms(300);
    printf("first send: %s\n", send(s, "x", 1, MSG_NOSIGNAL) < 0 ? en(errno) : "taken"); ms(500);
    events("after the reset", s, 3000);
    printf("second send: %s\n", send(s, "x", 1, MSG_NOSIGNAL) < 0 ? en(errno) : "taken"); close(s);
  } else if (!strcmp(mode, "never")) {   /* a far end that ends nothing and reads nothing more: close comes back at once */
    printf("sent %ld\n", all(s, 'n', 20)); long from = now(); close(s); printf("close %s\n", now() - from < 1000 ? "at once" : "late");
  } else if (!strcmp(mode, "first")) {   /* this side ends first and goes on reading */
    printf("sent %ld\n", all(s, 'f', 20)); printf("shutdown %d\n", shutdown(s, SHUT_WR)); printf("got %ld\n", drain(s)); close(s);
  }
  return 0;
}
