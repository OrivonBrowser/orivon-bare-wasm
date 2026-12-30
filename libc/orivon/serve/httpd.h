// A small HTTP and WebSocket server, in three shapes: one process with epoll, a thread a connection, a process a
// connection. GET /n/<bytes> sends that many bytes of a pattern, POST /sum answers the length and checksum of its body,
// GET /file/<name> sends a file with sendfile, /ws echoes WebSocket frames.
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void sha1 (const unsigned char *data, size_t len, unsigned char out[20]) {
  uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
  unsigned char m[256] = { 0 };
  memcpy(m, data, len);
  m[len] = 0x80;
  size_t total = (len + 8) / 64 * 64 + 64;
  for (int i = 0; i < 8; i++) m[total - 1 - i] = (unsigned char) (((uint64_t) len * 8) >> (8 * i));
  for (size_t at = 0; at < total; at += 64) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t) m[at + 4 * i] << 24 | m[at + 4 * i + 1] << 16 | m[at + 4 * i + 2] << 8 | m[at + 4 * i + 3];
    for (int i = 16; i < 80; i++) { uint32_t x = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]; w[i] = x << 1 | x >> 31; }
    for (int i = 0; i < 80; i++) {
      uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
      uint32_t k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6;
      uint32_t t = (a << 5 | a >> 27) + f + e + k + w[i];
      e = d, d = c, c = b << 30 | b >> 2, b = a, a = t;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
  }
  for (int i = 0; i < 20; i++) out[i] = (unsigned char) (h[i / 4] >> (24 - 8 * (i % 4)));
}

static void base64 (const unsigned char *d, int n, char *out) {
  static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (int i = 0; i < n; i += 3) {
    unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
    *out++ = t[v >> 18], *out++ = t[v >> 12 & 63], *out++ = i + 1 < n ? t[v >> 6 & 63] : '=', *out++ = i + 2 < n ? t[v & 63] : '=';
  }
  *out = 0;
}

static uint32_t sum_more (uint32_t s, const unsigned char *d, size_t n) { while (n--) s = (s ^ *d++) * 16777619u; return s; }
static unsigned char pattern (uint64_t i) { return (unsigned char) (i * 131 + (i >> 8) + (i >> 16)); }

// Everything is written or the peer is gone; waits where the socket is full.
static int send_all (int fd, const void *p, size_t n) {
  const char *c = p;
  while (n) {
    ssize_t w = send(fd, c, n, MSG_NOSIGNAL);
    if (w < 0 && errno == EINTR) continue;
    if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { usleep(1000); continue; }
    if (w <= 0) return -1;
    c += w, n -= w;
  }
  return 0;
}

// One connection, blocking: requests until the peer closes or asks for it.
static void serve_connection (int fd) {
  static __thread char buf[65536];
  size_t have = 0;
  for (;;) {
    char *end;
    while (!(end = have ? memmem(buf, have, "\r\n\r\n", 4) : 0)) {
      if (have == sizeof buf - 1) return;
      ssize_t r = recv(fd, buf + have, sizeof buf - 1 - have, 0);
      if (r < 0 && errno == EINTR) continue;
      if (r <= 0) return;
      have += r;
    }
    size_t head = end + 4 - buf;
    end[2] = 0;
    char method[8] = "", path[256] = "";
    sscanf(buf, "%7s %255s", method, path);
    long long length = 0;
    char *h = strcasestr(buf, "\r\nContent-Length:");
    if (h) length = atoll(h + 17);
    int closing = strcasestr(buf, "\r\nConnection: close") != 0 || (strstr(buf, "HTTP/1.0") && !strcasestr(buf, "keep-alive"));
    char *key = strcasestr(buf, "\r\nSec-WebSocket-Key:");
    char reply[512];
    if (key && !strcmp(path, "/ws")) {
      char k[128];
      sscanf(key + 20, " %90[^\r\n]", k);
      strcat(k, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
      unsigned char d[20]; char b[40];
      sha1((unsigned char *) k, strlen(k), d);
      base64(d, 20, b);
      int n = snprintf(reply, sizeof reply, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", b);
      if (send_all(fd, reply, n)) return;
      memmove(buf, buf + head, have -= head);
      unsigned char *msg = 0;
      for (;;) {
        unsigned char hd[14];
        size_t need = 2, got = 0;
        while (got < need) {
          if (have) { hd[got++] = buf[0]; memmove(buf, buf + 1, --have); }
          else { ssize_t r = recv(fd, hd + got, need - got, 0); if (r <= 0) goto wsend; got += r; }
          if (got == 2) need = 2 + ((hd[1] & 127) == 126 ? 2 : (hd[1] & 127) == 127 ? 8 : 0) + (hd[1] & 128 ? 4 : 0);
        }
        uint64_t len = hd[1] & 127;
        int at = 2;
        if (len == 126) len = hd[2] << 8 | hd[3], at = 4;
        else if (len == 127) { len = 0; for (int i = 0; i < 8; i++) len = len << 8 | hd[2 + i]; at = 10; }
        if (len > 1 << 24) goto wsend;
        msg = realloc(msg, len + 16);
        size_t m = have < len ? have : len;
        memcpy(msg, buf, m);
        memmove(buf, buf + m, have -= m);
        while (m < len) { ssize_t r = recv(fd, msg + m, len - m, 0); if (r <= 0) goto wsend; m += r; }
        if (hd[1] & 128) for (uint64_t i = 0; i < len; i++) msg[i] ^= hd[at + i % 4];
        unsigned char out[10];
        int o = 2;
        out[0] = hd[0];
        if (len < 126) out[1] = len;
        else if (len < 65536) out[1] = 126, out[2] = len >> 8, out[3] = len, o = 4;
        else { out[1] = 127; for (int i = 0; i < 8; i++) out[2 + i] = len >> (8 * (7 - i)); o = 10; }
        if (send_all(fd, out, o) || send_all(fd, msg, len) || (hd[0] & 15) == 8) goto wsend;
      }
    wsend:
      free(msg);
      return;
    }
    memmove(buf, buf + head, have -= head);
    if (!strcmp(method, "POST")) {
      static __thread unsigned char body[65536];
      long long left = length;
      uint32_t s = 2166136261u;
      size_t m = have < (size_t) left ? have : (size_t) left;
      s = sum_more(s, (unsigned char *) buf, m);
      memmove(buf, buf + m, have -= m);
      left -= m;
      while (left) {
        ssize_t r = recv(fd, body, left < (long long) sizeof body ? (size_t) left : sizeof body, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return;
        s = sum_more(s, body, r), left -= r;
      }
      char text[64];
      int t = snprintf(text, sizeof text, "%lld %08x\n", length, s);
      int n = snprintf(reply, sizeof reply, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n%s\r\n%s", t, closing ? "Connection: close\r\n" : "", text);
      if (send_all(fd, reply, n)) return;
    } else if (!strncmp(path, "/n/", 3)) {
      long long total = atoll(path + 3);
      int n = snprintf(reply, sizeof reply, "HTTP/1.1 200 OK\r\nContent-Length: %lld\r\n%s\r\n", total, closing ? "Connection: close\r\n" : "");
      if (send_all(fd, reply, n)) return;
      static __thread unsigned char out[65536];
      for (long long at = 0; at < total;) {
        size_t k = total - at < (long long) sizeof out ? (size_t) (total - at) : sizeof out;
        for (size_t i = 0; i < k; i++) out[i] = pattern(at + i);
        if (send_all(fd, out, k)) return;
        at += k;
      }
    } else if (!strncmp(path, "/file/", 6)) {
      int f = open(path + 6, O_RDONLY);
      struct stat st;
      if (f < 0 || fstat(f, &st)) return;
      int n = snprintf(reply, sizeof reply, "HTTP/1.1 200 OK\r\nContent-Length: %lld\r\n%s\r\n", (long long) st.st_size, closing ? "Connection: close\r\n" : "");
      if (send_all(fd, reply, n)) return;
      off_t off = 0;
      while (off < st.st_size) {
        ssize_t w = sendfile(fd, f, &off, st.st_size - off);
        if (w < 0 && (errno == EAGAIN || errno == EINTR)) { usleep(1000); continue; }
        if (w <= 0) { close(f); return; }
      }
      close(f);
    } else {
      int n = snprintf(reply, sizeof reply, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n%s\r\n", closing ? "Connection: close\r\n" : "");
      if (send_all(fd, reply, n)) return;
    }
    if (closing) return;
  }
}

static int listen_on (int port, int *got) {
  int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  socklen_t n = sizeof a;
  if (bind(s, (void *) &a, sizeof a) || listen(s, 511)) return -1;
  getsockname(s, (void *) &a, &n);
  if (got) *got = ntohs(a.sin_port);
  return s;
}

static void *thread_main (void *p) { int fd = (int) (intptr_t) p; serve_connection(fd); close(fd); return 0; }

static void serve_threads (int s) {
  for (;;) {
    int c = accept(s, 0, 0);
    if (c < 0) { if (errno == EINTR || errno == ECONNABORTED) continue; perror("accept"); return; }
    pthread_t t;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&a, 262144);
    if (pthread_create(&t, &a, thread_main, (void *) (intptr_t) c)) { perror("thread"); close(c); }
  }
}

#ifdef HTTPD_FORK
static void serve_forks (int s) {
  signal(SIGCHLD, SIG_IGN);
  for (;;) {
    int c = accept(s, 0, 0);
    if (c < 0) { if (errno == EINTR || errno == ECONNABORTED) continue; perror("accept"); return; }
    pid_t p = fork();
    if (p == 0) { close(s); serve_connection(c); close(c); _exit(0); }
    if (p < 0) perror("fork");
    close(c);
  }
}
#endif

// One process, one thread: a connection is served whole once its request head has arrived, and the listener is taken
// from epoll while descriptors are short.
static void serve_epoll (int s) {
  int ep = epoll_create1(EPOLL_CLOEXEC);
  struct epoll_event e = { .events = EPOLLIN, .data.fd = s }, ev[64];
  fcntl(s, F_SETFL, O_NONBLOCK);
  epoll_ctl(ep, EPOLL_CTL_ADD, s, &e);
  for (;;) {
    int n = epoll_wait(ep, ev, 64, -1);
    if (n < 0) { if (errno == EINTR) continue; perror("epoll_wait"); return; }
    for (int i = 0; i < n; i++) {
      int fd = ev[i].data.fd;
      if (fd == s) {
        for (;;) {
          int c = accept4(s, 0, 0, SOCK_NONBLOCK);
          if (c < 0) break;
          struct epoll_event ce = { .events = EPOLLIN | EPOLLRDHUP, .data.fd = c };
          epoll_ctl(ep, EPOLL_CTL_ADD, c, &ce);
        }
      } else {
        char peek[16];
        ssize_t r = recv(fd, peek, sizeof peek, MSG_PEEK);
        if (r > 0) {
          fcntl(fd, F_SETFL, 0);
          serve_connection(fd);
        } else if (r < 0 && errno == EAGAIN) continue;
        epoll_ctl(ep, EPOLL_CTL_DEL, fd, 0);
        close(fd);
      }
    }
  }
}
