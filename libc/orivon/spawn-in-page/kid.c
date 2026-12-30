// The program the spawn cases start: what it does is told by its first argument.
// Built by this computer's compiler for Linux and by wasixcc for the tab (see run.sh).
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <spawn.h>
#include <unistd.h>
#include <dirent.h>
#include <time.h>
#include <poll.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <linux/input.h>

extern char **environ;

static void all(int fd, const char *at, size_t left) {
  while (left > 0) {
    ssize_t n = write(fd, at, left);
    if (n < 0) { if (errno == EINTR) continue; _exit(90); }
    at += n; left -= (size_t)n;
  }
}
static void say(const char *s) { all(1, s, strlen(s)); }
static void say_err(const char *s) { all(2, s, strlen(s)); }
static void nap(long ms) {
  struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
  while (nanosleep(&t, &t) != 0 && errno == EINTR) {}
}
static void flood(int fd, long long size) {
  static char block[65536];
  for (int i = 0; i < 65536; i++) block[i] = (char)('a' + i % 26);
  while (size > 0) { size_t n = size < 65536 ? (size_t)size : 65536; all(fd, block, n); size -= (long long)n; }
}
static const char *kind(int fd) {
  struct stat s;
  if (fstat(fd, &s) != 0) return "closed";
  if (S_ISREG(s.st_mode)) return "file";
  if (S_ISDIR(s.st_mode)) return "dir";
  if (S_ISCHR(s.st_mode)) return "chr";
  if (S_ISFIFO(s.st_mode)) return "fifo";
  if (S_ISSOCK(s.st_mode)) return "sock";
  return "other";
}
static const char *err(void) {
  static char other[16];
  switch (errno) {
    case ENOENT: return "ENOENT"; case EACCES: return "EACCES"; case EROFS: return "EROFS"; case EEXIST: return "EEXIST";
    case EXDEV: return "EXDEV"; case EIO: return "EIO"; case EPERM: return "EPERM"; case ENOTDIR: return "ENOTDIR";
    case EISDIR: return "EISDIR"; case ENOTEMPTY: return "ENOTEMPTY"; case ECONNREFUSED: return "ECONNREFUSED"; case EADDRINUSE: return "EADDRINUSE";
    case EBUSY: return "EBUSY"; case ENOEXEC: return "ENOEXEC"; case EINVAL: return "EINVAL"; case ENODEV: return "ENODEV"; case EAGAIN: return "EAGAIN";
  }
  snprintf(other, sizeof other, "errno%d", errno); return other;
}
static volatile sig_atomic_t got;
static void note(int n) { got = n; }
static int order(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "";
  char line[4096];
  if (!strcmp(mode, "args")) {
    // The first is the program's name, which the tab serves as kid.wasm.
    char *name = strrchr(argv[0], '/') ? strrchr(argv[0], '/') + 1 : argv[0], *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    say("["); say(name); say("]\n");
    for (int i = 1; i < argc; i++) { say("["); say(argv[i]); say("]\n"); }
  } else if (!strcmp(mode, "argv0")) {
    say(argv[0]); say("\n");
  } else if (!strcmp(mode, "env")) {
    for (int i = 2; i < argc; i++) { const char *v = getenv(argv[i]); snprintf(line, sizeof line, "%s=%s\n", argv[i], v ? v : "<none>"); say(line); }
  } else if (!strcmp(mode, "environ")) {
    int n = 0; while (environ[n]) n++;
    char **copy = malloc(sizeof *copy * (n + 1)); memcpy(copy, environ, sizeof *copy * n);
    qsort(copy, n, sizeof *copy, order);
    for (int i = 0; i < n; i++) { say(copy[i]); say("\n"); }
  } else if (!strcmp(mode, "cwd")) {
    if (!getcwd(line, sizeof line)) return 2;
    say(line); say("\n");
    int f = open("here.txt", O_RDONLY);
    if (f >= 0) { char c[64]; ssize_t n = read(f, c, sizeof c); if (n > 0) all(1, c, (size_t)n); close(f); }
  } else if (!strcmp(mode, "ids")) {
    snprintf(line, sizeof line, "uid=%u euid=%u gid=%u egid=%u\n", (unsigned)getuid(), (unsigned)geteuid(), (unsigned)getgid(), (unsigned)getegid()); say(line);
  } else if (!strcmp(mode, "group")) {
    snprintf(line, sizeof line, "leader=%d session=%d\n", getpgrp() == getpid(), getsid(0) == getpid()); say(line);
  } else if (!strcmp(mode, "setsid")) {
    pid_t s = setsid(); snprintf(line, sizeof line, "%s\n", s < 0 ? err() : s == getpid() ? "new session" : "other"); say(line);
  } else if (!strcmp(mode, "evdev")) {
    int f = open(argv[2], O_RDONLY); if (f < 0) { say(err()); say("\n"); return 1; }
    char name[64] = ""; if (ioctl(f, EVIOCGNAME(sizeof name), name) < 0) say(err());
    say(name); say("\n");
    struct input_event e; for (int i = 0; i < 2; i++) { if (read(f, &e, sizeof e) != sizeof e) { say(err()); say("\n"); return 2; } snprintf(line, sizeof line, "%d %d %d\n", e.type, e.code, e.value); say(line); }
  } else if (!strcmp(mode, "cat")) {
    char c[65536]; ssize_t n;
    while ((n = read(0, c, sizeof c)) > 0) all(1, c, (size_t)n);
  } else if (!strcmp(mode, "count")) {
    static char c[65536]; long long total = 0; ssize_t n; long ms = argc > 2 ? atol(argv[2]) : 0;
    if (ms) nap(ms);
    while ((n = read(0, c, sizeof c)) > 0) total += n;
    snprintf(line, sizeof line, "count=%lld last=%zd\n", total, n); say(line);
  } else if (!strcmp(mode, "out")) {
    flood(argc > 3 ? atoi(argv[3]) : 1, atoll(argv[2]));
  } else if (!strcmp(mode, "beat")) {
    // A byte each 100 ms: who runs still is told by the file.
    int f = open(argv[2], O_WRONLY | O_CREAT | O_APPEND, 0644); if (f < 0) return 5;
    say("beating\n");
    for (int i = 0; i < atoi(argv[3]); i++) { if (write(f, ".", 1) != 1) return 6; nap(100); }
  } else if (!strcmp(mode, "outstay")) {
    flood(argc > 3 ? atoi(argv[3]) : 1, atoll(argv[2])); nap(1500);
  } else if (!strcmp(mode, "both")) {
    flood(1, atoll(argv[2])); flood(2, atoll(argv[3]));
  } else if (!strcmp(mode, "say")) {
    say(argc > 2 ? argv[2] : ""); if (argc > 3) all(2, argv[3], strlen(argv[3]));
  } else if (!strcmp(mode, "sayln")) {
    say(argc > 2 ? argv[2] : ""); say("\n");
  } else if (!strcmp(mode, "exit")) {
    say("bye\n"); return atoi(argv[2]);
  } else if (!strcmp(mode, "sleep")) {
    if (argc > 3) say("ready\n");
    nap(atol(argv[2])); say("slept\n");
  } else if (!strcmp(mode, "trap")) {
    struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = note;
    for (int n = 1; n < 32; n++) if (n != SIGKILL && n != SIGSTOP && n != SIGSEGV && n != SIGFPE && n != SIGILL && n != SIGBUS) sigaction(n, &a, 0);
    say("ready\n");
    for (int i = 0; i < 1000 && !got; i++) nap(5);
    snprintf(line, sizeof line, "got=%d\n", (int)got); say(line); return 3;
  } else if (!strcmp(mode, "deaf")) {
    signal(SIGTERM, SIG_IGN); signal(SIGINT, SIG_IGN); say("ready\n"); nap(atol(argv[2])); say("outlived\n");
  } else if (!strcmp(mode, "fds")) {
    for (int fd = 0; fd < (argc > 2 ? atoi(argv[2]) : 6); fd++) { snprintf(line, sizeof line, "%d:%s ", fd, kind(fd)); say(line); }
    say("\n");
  } else if (!strcmp(mode, "fdw")) {
    int fd = atoi(argv[2]); ssize_t n = write(fd, argv[3], strlen(argv[3]));
    snprintf(line, sizeof line, "wrote=%zd errno=%s\n", n, n < 0 ? strerror(errno) : "-"); say(line);
  } else if (!strcmp(mode, "fdr")) {
    int fd = atoi(argv[2]); char c[4096]; ssize_t n; size_t at = 0;
    while ((n = read(fd, c + at, sizeof c - at)) > 0) at += (size_t)n;
    snprintf(line, sizeof line, "read=%zu end=%zd [%.*s]\n", at, n, (int)at, c); say(line);
  } else if (!strcmp(mode, "seek")) {
    int fd = atoi(argv[2]); off_t at = lseek(fd, 0, SEEK_CUR);
    snprintf(line, sizeof line, "%s:%s\n", kind(fd), at < 0 ? strerror(errno) : "seekable"); all(2, line, strlen(line));
  } else if (!strcmp(mode, "tty")) {
    snprintf(line, sizeof line, "%d %d %d\n", isatty(0), isatty(1), isatty(2)); say(line);
  } else if (!strcmp(mode, "family")) {
    // Starts a copy of itself that sleeps, says so, and waits: for groups and for what is left behind.
    char *next[] = { argv[0], "sleep", argv[2], 0 }; pid_t pid;
    if (posix_spawn(&pid, argv[0], 0, 0, next, environ) != 0) return 4;
    say("ready\n"); int status; while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    say("waited\n");
  } else if (!strcmp(mode, "orphanbeat")) {
    char *next[] = { argv[0], "beat", argv[2], argv[3], 0 }; pid_t pid;
    if (posix_spawn(&pid, argv[0], 0, 0, next, environ) != 0) return 4;
    say("parent\n");
  } else if (!strcmp(mode, "orphan")) {
    // Starts a copy that keeps the streams and leaves at once.
    char *next[] = { argv[0], "sleep", argv[2], 0 }; pid_t pid;
    if (posix_spawn(&pid, argv[0], 0, 0, next, environ) != 0) return 4;
    say("parent\n");
  } else if (!strcmp(mode, "closein")) {
    char c[4]; if (read(0, c, sizeof c) > 0) say("read\n"); close(0); nap(atol(argv[2])); say("done\n");
  } else if (!strcmp(mode, "closeout")) {
    say("closing\n"); close(1); close(2); nap(atol(argv[2])); return 0;
  } else if (!strcmp(mode, "lines")) {
    // A write for each line, then an end of the kind named.
    int n = atoi(argv[2]);
    for (int i = 0; i < n; i++) { snprintf(line, sizeof line, "%d\n", i); say(line); }
    if (argc > 3 && !strcmp(argv[3], "exit")) _exit(0);
    if (argc > 3 && !strcmp(argv[3], "abort")) abort();
    if (argc > 3 && !strcmp(argv[3], "raise")) raise(SIGKILL);
  } else if (!strcmp(mode, "turns")) {
    int n = atoi(argv[2]);
    for (int i = 0; i < n; i++) { snprintf(line, sizeof line, "%d\n", i); all(1, line, strlen(line)); all(2, line, strlen(line)); }
  } else if (!strcmp(mode, "prompt")) {
    say("a\n"); nap(200); say("b"); say("\n"); nap(atol(argv[2])); say("c\n");
  } else if (!strcmp(mode, "nonblock")) {
    // Fills the pipe nobody reads until it says so, then waits for room in poll, select and epoll in turn.
    unsigned lines = (unsigned)atol(argv[2]) / 8, at = 0; int full = 0;
    char *text = malloc(lines * 8 + 1);
    for (unsigned i = 0; i < lines; i++) snprintf(text + i * 8, 9, "%07u\n", i);
    fcntl(1, F_SETFL, fcntl(1, F_GETFL) | O_NONBLOCK);
    int ep = epoll_create1(0); struct epoll_event want = { .events = EPOLLOUT | EPOLLET, .data = { .fd = 1 } }, have;
    if (epoll_ctl(ep, EPOLL_CTL_ADD, 1, &want)) return 6;
    while (at < lines * 8) {
      size_t size = at % 3 == 0 ? 8 : at % 3 == 1 ? 5000 : 70000;
      ssize_t n = write(1, text + at, lines * 8 - at < size ? lines * 8 - at : size);
      if (n >= 0) { at += (unsigned)n; continue; }
      if (errno != EAGAIN) return 9;
      if (!full++) say_err("full\n");
      int ready;
      if (full % 3 == 0) { struct pollfd p = { 1, POLLOUT, 0 }; ready = poll(&p, 1, 20000) == 1 && (p.revents & POLLOUT); }
      else if (full % 3 == 1) { fd_set out; FD_ZERO(&out); FD_SET(1, &out); struct timeval w = { 20, 0 }; ready = select(2, 0, &out, 0, &w) == 1; }
      else ready = epoll_wait(ep, &have, 1, 20000) == 1 && (have.events & EPOLLOUT);
      if (!ready) return 10 + full % 3;
    }
    return full ? 0 : 7;
  } else if (!strcmp(mode, "stat")) {
    for (int i = 2; i < argc; i++) {
      struct stat st;
      if (stat(argv[i], &st)) snprintf(line, sizeof line, "%s %s\n", argv[i], err());
      else snprintf(line, sizeof line, "%s %c%o %lld %lld\n", argv[i], S_ISDIR(st.st_mode) ? 'd' : '-', (unsigned)(st.st_mode & 07777), S_ISDIR(st.st_mode) ? 0LL : (long long)st.st_size, (long long)st.st_mtime);
      say(line);
    }
  } else if (!strcmp(mode, "read")) {
    for (int i = 2; i < argc; i++) {
      int f = open(argv[i], O_RDONLY);
      if (f < 0) { snprintf(line, sizeof line, "%s open %s\n", argv[i], err()); say(line); continue; }
      static char c[65536]; long long total = 0; unsigned long sum = 0; ssize_t n; char head[25] = ""; int at = 0;
      while ((n = read(f, c, sizeof c)) > 0) { for (ssize_t j = 0; j < n; j++) { sum = sum * 31 + (unsigned char)c[j]; if (at < 24) head[at++] = c[j] == '\n' ? ' ' : c[j]; } total += n; }
      if (n < 0) snprintf(line, sizeof line, "%s read %s after %lld\n", argv[i], err(), total);
      else snprintf(line, sizeof line, "%s %lld %lu [%s]\n", argv[i], total, sum & 0xffffffffUL, head);
      say(line); close(f);
    }
  } else if (!strcmp(mode, "ls")) {
    for (int i = 2; i < argc; i++) {
      DIR *d = opendir(argv[i]);
      if (!d) { snprintf(line, sizeof line, "%s %s\n", argv[i], err()); say(line); continue; }
      char *names[256]; int n = 0; struct dirent *e;
      while ((e = readdir(d)) && n < 256) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) names[n++] = strdup(e->d_name);
      qsort(names, n, sizeof *names, order); say(argv[i]); say(":"); for (int j = 0; j < n; j++) { say(" "); say(names[j]); } say("\n"); closedir(d);
    }
  } else if (!strcmp(mode, "touch")) {
    char other[600]; snprintf(other, sizeof other, "%s.x", argv[2]);
    int f = open(argv[2], O_WRONLY); snprintf(line, sizeof line, "open-w %s\n", f < 0 ? err() : "ok"); say(line);
    snprintf(line, sizeof line, "unlink %s\n", unlink(argv[2]) ? err() : "ok"); say(line);
    snprintf(line, sizeof line, "rename %s\n", rename(argv[2], other) ? err() : "ok"); say(line);
    snprintf(line, sizeof line, "mkdir %s\n", mkdir(argv[2], 0755) ? err() : "ok"); say(line);
    snprintf(line, sizeof line, "link %s\n", link(argv[2], other) ? err() : "ok"); say(line);
    f = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644); snprintf(line, sizeof line, "create %s\n", f < 0 ? err() : "ok"); say(line);
  } else if (!strcmp(mode, "self")) {
    ssize_t n = readlink("/proc/self/exe", line, sizeof line - 1); if (n < 0) { say(err()); return 1; }
    line[n] = 0; say(line); say("\n");
    char *next[] = { "x", "say", "again", 0 }; pid_t pid; int e = posix_spawn(&pid, "/proc/self/exe", 0, 0, next, environ), status = 0;
    if (e) { errno = e; say(err()); return 2; }
    waitpid(pid, &status, 0); snprintf(line, sizeof line, " status=%d\n", status); say(line);
    char *byname[] = { argv[0], "say", "by-argv0", 0 }; e = posix_spawn(&pid, argv[0], 0, 0, byname, environ);
    if (e) { errno = e; say(err()); say("\n"); } else { waitpid(pid, &status, 0); snprintf(line, sizeof line, " status=%d\n", status); say(line); }
  } else if (!strcmp(mode, "exec")) {
    execv(argv[2], argv + 2); say(err()); say("\n"); return 1;
  } else if (!strcmp(mode, "listen")) {
    int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(atoi(argv[2])), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    if (bind(s, (void *)&a, sizeof a) || listen(s, 4)) { say(err()); say("\n"); return 1; }
    say("listening\n"); nap(atol(argv[3])); close(s); say("closed\n"); nap(200);
  } else if (!strcmp(mode, "connect")) {
    int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(atoi(argv[3])) };
    inet_pton(AF_INET, argv[2], &a.sin_addr);
    say(connect(s, (void *)&a, sizeof a) ? err() : "connected"); say("\n");
  } else if (!strcmp(mode, "unix")) {
    int s = socket(AF_UNIX, SOCK_STREAM, 0); struct sockaddr_un a = { .sun_family = AF_UNIX }; strncpy(a.sun_path, argv[2], sizeof a.sun_path - 1);
    if (connect(s, (void *)&a, sizeof a)) { say(err()); say("\n"); return 1; }
    if (write(s, "ping", 4) != 4) return 2;
    ssize_t n = read(s, line, sizeof line - 1); line[n > 0 ? n : 0] = 0; say("got "); say(line); say("\n");
    n = read(s, line, sizeof line - 1); snprintf(line, sizeof line, "then %zd\n", n); say(line);
  } else if (strstr(mode, "chan.js")) {
    const char *at = getenv("NODE_CHANNEL_FD"); int fd = at ? atoi(at) : -1;
    snprintf(line, sizeof line, "channel=%d argc=%d\n", fd >= 0, argc); say(line);
    char c[4096]; ssize_t n = read(fd, c, sizeof c - 1); if (n <= 0) return 8; c[n] = 0;
    say("got "); say(c); if (write(fd, "{\"reply\":1}\n", 12) != 12) return 9;
    nap(200);
  } else if (!strcmp(mode, "segv")) {
    abort();
  } else {
    say("kid\n");
  }
  return 0;
}
