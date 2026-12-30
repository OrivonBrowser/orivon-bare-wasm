// One end of a connection whose other end is another program of the computer (far.py): what close() makes of what the other end has sent and goes
// on sending. program <mode> <port>.
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void ms (long n) { struct timespec t = { n / 1000, n % 1000 * 1000000 }; nanosleep(&t, 0); }
static long now (void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static struct sockaddr_in at (int port) { return (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }; }

static long all (int s, char c, long size) {
  static char b[65536]; memset(b, c, sizeof b); long done = 0;
  while (done < size) { long n = send(s, b, size - done < (long)sizeof b ? size - done : (long)sizeof b, MSG_NOSIGNAL); if (n < 0) { printf("send: %s\n", strerror(errno)); break; } done += n; }
  return done;
}
static long upto (int s, long size) {
  static char b[65536]; long done = 0, n;
  while (done < size && (n = recv(s, b, size - done < (long)sizeof b ? size - done : (long)sizeof b, 0)) > 0) done += n;
  return done;
}
static void closes (int s) { long from = now(); int r = close(s); printf("close %d, %s\n", r, now() - from < 1000 ? "at once" : "late"); }

int main (int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0); signal(SIGPIPE, SIG_IGN);
  const char *mode = argc > 1 ? argv[1] : ""; int port = argc > 2 ? atoi(argv[2]) : 0, on = 1;
  struct sockaddr_in a = at(port);

  if (!strcmp(mode, "udp")) {   /* a server of datagrams: a client that is gone when it is answered is no error of the server's */
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (bind(s, (void *)&a, sizeof a)) { perror("bind"); return 1; }
    struct timeval wait = { 10, 0 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    fprintf(stderr, "listening\n");
    for (int i = 0; i < 6; i++) {
      char b[64]; struct sockaddr_in from; socklen_t len = sizeof from; long n = recvfrom(s, b, sizeof b, 0, (void *)&from, &len);
      if (n < 0) { printf("recvfrom: %s\n", strerror(errno)); continue; }
      ms(100); for (int k = 0; k < 3; k++) { long sent = sendto(s, b, n, 0, (void *)&from, len); if (sent != n) printf("sendto: %s\n", strerror(errno)); }
      int error = -1; len = sizeof error; getsockopt(s, SOL_SOCKET, SO_ERROR, &error, &len); printf("%.*s answered, SO_ERROR %d\n", (int)n, b, error);
    }
    return 0;
  }

  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (!strcmp(mode, "accepted")) {
    int l = s; setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on); if (bind(l, (void *)&a, sizeof a) || listen(l, 8)) { perror("listen"); return 1; }
    fprintf(stderr, "listening\n"); s = accept(l, 0, 0);
  } else if (connect(s, (void *)&a, sizeof a)) { perror("connect"); return 1; }

  if (!strcmp(mode, "answers") || !strcmp(mode, "accepted")) { printf("read %ld\n", upto(s, 8)); all(s, 'a', 100); closes(s); ms(4000); }
  else if (!strcmp(mode, "says-nothing")) { printf("read %ld\n", upto(s, 8)); closes(s); ms(4000); }
  else if (!strcmp(mode, "exits")) { printf("read %ld\n", upto(s, 8)); all(s, 'a', 100); _exit(3); }
  else if (!strcmp(mode, "unread")) { printf("read %ld\n", upto(s, 8)); ms(300); all(s, 'e', 100); closes(s); ms(1000); }
  else if (!strcmp(mode, "unread-silent")) { printf("read %ld\n", upto(s, 8)); ms(300); closes(s); ms(1000); }
  else if (!strcmp(mode, "large")) { printf("sent %ld\n", all(s, 'l', 3000000)); closes(s); }
  else if (!strcmp(mode, "half")) { all(s, 'h', 100); printf("shutdown %d\n", shutdown(s, SHUT_WR)); printf("read %ld\n", upto(s, 500000)); closes(s); ms(4000); }
  else if (!strcmp(mode, "shared")) {   /* two processes hold it: the first close() ends nothing */
    printf("read %ld\n", upto(s, 8)); fflush(stdout);
    if (fork() == 0) { ms(1500); printf("the child read %ld\n", upto(s, 5)); all(s, 'c', 100); _exit(0); }
    closes(s); wait(0); ms(4000);
  } else if (!strcmp(mode, "lingers")) {   /* a linger of no time drops the connection */
    struct linger none = { 1, 0 }; printf("read %ld\n", upto(s, 8)); setsockopt(s, SOL_SOCKET, SO_LINGER, &none, sizeof none); closes(s); ms(1000);
  }
  return 0;
}
