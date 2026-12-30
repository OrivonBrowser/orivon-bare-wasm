// getrlimit, setrlimit, prlimit, ulimit, getdtablesize: read, changed, refused, and acted upon.
// build: fork
// limit: 60
// covers: f:getrlimit f:setrlimit f:prlimit f:getdtablesize f:ulimit
#include "common.h"
#include <sys/resource.h>
#include <ulimit.h>

static void fsize(void) {
  struct rlimit r, o;
  // FSIZE acts.
  getrlimit(RLIMIT_FSIZE, &o);
  r = o; r.rlim_cur = 100;
  SAY("set FSIZE 100", setrlimit(RLIMIT_FSIZE, &r));
  { signal(SIGXFSZ, SIG_IGN); int fd = open("big", O_WRONLY | O_CREAT | O_TRUNC, 0600); char b[150] = {0};
    SAY("write 150", write(fd, b, 150)); SAY("write more", write(fd, b, 1)); SAY("ftruncate past", ftruncate(fd, 200)); SAY("ftruncate to it", ftruncate(fd, 100)); close(fd);
    signal(SIGXFSZ, SIG_DFL); pid_t c = fork(); if (c == 0) { int f = open("big", O_WRONLY | O_APPEND); if (write(f, b, 1) < 0) {} _exit(0); } await("write past with the signal", c); }
  setrlimit(RLIMIT_FSIZE, &o);

}
static void ulimits(void) {
  struct rlimit r;
  // ulimit: the file size in 512-byte blocks.
  SAY("ulimit get is big", ulimit(UL_GETFSIZE) > 1000000);
  SAY("ulimit set 4", ulimit(UL_SETFSIZE, 4L));
  SAY("ulimit get", ulimit(UL_GETFSIZE));
  getrlimit(RLIMIT_FSIZE, &r); printf("rlimit says %d\n", (int)r.rlim_cur);
  SAY("ulimit bad", ulimit(77));
}
static void piped(void (*part)(void)) {
  int p[2];
  if (pipe(p)) return;
  pid_t c = fork();
  if (c == 0) { close(p[0]); dup2(p[1], 1); part(); _exit(0); }
  close(p[1]);
  char b[512];
  ssize_t n;
  while ((n = read(p[0], b, sizeof b)) > 0)
    if (write(1, b, n) != n) break;
  close(p[0]);
  await("part", c);
}

int main(void) {
  struct rlimit r, o;
  static const struct { int n; const char *s; } all[] = {
#define R(x) {x, #x}
    R(RLIMIT_CPU), R(RLIMIT_FSIZE), R(RLIMIT_DATA), R(RLIMIT_STACK), R(RLIMIT_CORE), R(RLIMIT_RSS), R(RLIMIT_NPROC), R(RLIMIT_NOFILE),
    R(RLIMIT_MEMLOCK), R(RLIMIT_AS), R(RLIMIT_LOCKS), R(RLIMIT_SIGPENDING), R(RLIMIT_MSGQUEUE), R(RLIMIT_NICE), R(RLIMIT_RTPRIO), R(RLIMIT_RTTIME)};
  for (unsigned i = 0; i < sizeof all / sizeof *all; i++) {
    errno = 0;
    int e = getrlimit(all[i].n, &r);
    printf("%s: %d %s sane %d\n", all[i].s, e, en(e ? errno : 0), !e && r.rlim_cur <= r.rlim_max);
  }
  SAY("getrlimit bad", getrlimit(99, &r));
  SAY("setrlimit bad", setrlimit(99, &r));
  SAY("getrlimit NULL", getrlimit(RLIMIT_NOFILE, (struct rlimit *)8 - 7));
  getrlimit(RLIMIT_NOFILE, &o);
  printf("files: at least 64 %d, getdtablesize agrees %d\n", o.rlim_cur >= 64, getdtablesize() == (int)o.rlim_cur);

  // NOFILE acts.
  r = o; r.rlim_cur = 10;
  SAY("set NOFILE 10", setrlimit(RLIMIT_NOFILE, &r));
  getrlimit(RLIMIT_NOFILE, &r); printf("now %d, dtablesize %d\n", (int)r.rlim_cur, getdtablesize());
  { int fds[20], n = 0; while (n < 20 && (fds[n] = open("/dev/null", O_RDONLY)) >= 0) n++; printf("opened %d then %s\n", n, en(errno));
    int p[2]; SAY("pipe past it", pipe(p)); SAY("dup past it", dup(0)); SAY("dup2 past it", dup2(0, 10)); SAY("dup2 below it", dup2(0, 9)); SAY("F_DUPFD past it", fcntl(0, F_DUPFD, 10));
    while (n) close(fds[--n]); close(9); }
  { pid_t c = fork(); if (c == 0) { struct rlimit x; getrlimit(RLIMIT_NOFILE, &x); printf("child inherits %d\n", (int)x.rlim_cur); fflush(stdout); _exit(0); } await("child", c); }
  SAY("cur back up", setrlimit(RLIMIT_NOFILE, &o));
  r.rlim_cur = o.rlim_max; r.rlim_max = o.rlim_max - 1; SAY("cur over max", setrlimit(RLIMIT_NOFILE, &r));
  r.rlim_cur = 10; r.rlim_max = o.rlim_max + 1000000000; SAY("raise hard", setrlimit(RLIMIT_NOFILE, &r));
  r.rlim_cur = 20; r.rlim_max = 30; SAY("lower hard", setrlimit(RLIMIT_NOFILE, &r));
  r.rlim_max = 31; SAY("raise it again", setrlimit(RLIMIT_NOFILE, &r));
  getrlimit(RLIMIT_NOFILE, &r); printf("%d %d\n", (int)r.rlim_cur, (int)r.rlim_max);

  piped(fsize);
  // prlimit.
  getrlimit(RLIMIT_CORE, &o);
  r = o; r.rlim_cur = 0;
  struct rlimit was;
  SAY("prlimit self set and get", prlimit(0, RLIMIT_CORE, &r, &was)); printf("was cur %d\n", was.rlim_cur == o.rlim_cur);
  SAY("prlimit own pid get", prlimit(getpid(), RLIMIT_CORE, 0, &was)); printf("cur %d\n", (int)was.rlim_cur);
  SAY("prlimit bad", prlimit(0, 99, 0, &was));
  SAY("prlimit nobody", prlimit(999999, RLIMIT_CORE, 0, &was));
  { int p[2]; if (pipe(p)) return 1; fflush(stdout); pid_t c = fork();
    if (c == 0) { close(p[1]); char b; if (read(p[0], &b, 1) < 0) {} struct rlimit x; getrlimit(RLIMIT_NOFILE, &x); printf("child's limit was set from outside %d\n", (int)x.rlim_cur); fflush(stdout); _exit(0); }
    struct rlimit x = {15, 30};
    SAY("prlimit child", prlimit(c, RLIMIT_NOFILE, &x, &was));
    SAY("prlimit child get", prlimit(c, RLIMIT_NOFILE, 0, &was)); printf("child has %d, own %d\n", (int)was.rlim_cur, (getrlimit(RLIMIT_NOFILE, &x), (int)x.rlim_cur));
    close(p[0]); close(p[1]); await("limited child", c); }

  piped(ulimits);
  return 0;
}
