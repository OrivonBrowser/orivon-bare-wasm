// The calls with neighbours: O_APPEND from two processes and many threads at once, rename over a file as it is read, and a signal arriving
// during the writing.
// build: fork
// covers: o:O_APPEND f:write f:rename f:pwrite f:pread
// limit: 90
#include "t.h"
#include <sys/wait.h>
#include <pthread.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/socket.h>

#define EACH 500
static void line(int fd, char who, int i) {
  char b[32];
  int n = snprintf(b, sizeof b, "%c%06d-------\n", who, i);
  if (write(fd, b, n) != n) printf("short write\n");
}
static void check(const char *path, const char *whos) {
  FILE *f = fopen(path, "r");
  char b[64];
  int count[256] = {0}, last[256], bad = 0, total = 0;
  memset(last, -1, sizeof last);
  while (fgets(b, sizeof b, f)) {
    total++;
    unsigned char w = b[0];
    int i = atoi(b + 1);
    if (strlen(b) != 15 || !strchr(whos, w) || i <= last[w]) bad++; else last[w] = i;
    count[w]++;
  }
  fclose(f);
  printf("%s: lines %d bad %d", path, total, bad);
  for (const char *p = whos; *p; p++) printf(" %c=%d", *p, count[(unsigned char)*p]);
  putchar('\n');
}
static void *thread(void *arg) {
  int fd = open("t", O_WRONLY | O_APPEND);
  for (int i = 0; i < EACH; i++) line(fd, *(char *)arg, i);
  close(fd);
  return 0;
}
static volatile int ticks;
static void tick(int s) { ticks++; }

int main(void) {
  close(open("p", O_WRONLY | O_CREAT, 0644));
  close(open("t", O_WRONLY | O_CREAT, 0644));
  fflush(stdout);
  pid_t pid[2];
  for (int k = 0; k < 2; k++) {
    pid[k] = fork();
    if (pid[k] == 0) {
      int fd = open("p", O_WRONLY | O_APPEND);
      for (int i = 0; i < EACH; i++) line(fd, "AB"[k], i);
      _exit(0);
    }
  }
  for (int k = 0; k < 2; k++) waitpid(pid[k], 0, 0);
  check("p", "AB");
  // One description shared by parent and child, each writing without O_APPEND: the offset is shared.
  int fd = open("s", O_WRONLY | O_CREAT, 0644);
  fflush(stdout);
  pid_t c = fork();
  if (c == 0) { for (int i = 0; i < EACH; i++) line(fd, 'C', i); _exit(0); }
  for (int i = 0; i < EACH; i++) line(fd, 'P', i);
  waitpid(c, 0, 0);
  close(fd);
  check("s", "CP");
  pthread_t th[4];
  static char who[] = "WXYZ";
  for (int k = 0; k < 4; k++) pthread_create(&th[k], 0, thread, &who[k]);
  for (int k = 0; k < 4; k++) pthread_join(th[k], 0);
  check("t", "WXYZ");
  // A reader of a name that is replaced over and over always finds a whole old or whole new file.
  put("r", "0000000000000000");
  fflush(stdout);
  c = fork();
  if (c == 0) {
    for (int i = 0; i < 300; i++) {
      char b[32];
      snprintf(b, sizeof b, "%016d", i);
      put("r.new", b);
      if (rename("r.new", "r")) { printf("rename %s\n", en(errno)); break; }
    }
    fflush(stdout);
    _exit(0);
  }
  int broken = 0, missing = 0, back = 0, last = -1, st;
  for (;;) {
    int f = open("r", O_RDONLY);
    if (f < 0) missing++;
    else {
      char b[32] = {0};
      ssize_t n = read(f, b, sizeof b - 1);
      if (n != 16) broken++;
      else { int v = atoi(b); if (v < last) back++; last = v; }
      close(f);
    }
    if (waitpid(c, &st, WNOHANG) == c) break;
  }
  printf("readers: missing %d broken %d going back %d\n", missing, broken, back);
  printf("r is %s\n", slurp("r"));
  // Signals arriving while files are written and read: with SA_RESTART nothing is lost.
  struct sigaction a = {0};
  a.sa_handler = tick;
  a.sa_flags = SA_RESTART;
  sigaction(SIGALRM, &a, 0);
  struct itimerval it = {{0, 1000}, {0, 1000}};
  setitimer(ITIMER_REAL, &it, 0);
  fd = open("sig", O_RDWR | O_CREAT | O_TRUNC, 0644);
  int wrong = 0;
  for (int i = 0; i < 2000; i++) {
    char b[512];
    memset(b, 'a' + i % 26, sizeof b);
    if (pwrite(fd, b, sizeof b, i * 512L) != 512) wrong++;
    if (pread(fd, b, sizeof b, i * 512L) != 512 || b[511] != 'a' + i % 26) wrong++;
  }
  for (int i = 0; i < 30 && !ticks; i++) usleep(1000);
  memset(&it, 0, sizeof it);
  setitimer(ITIMER_REAL, &it, 0);
  printf("with signals: wrong %d size %lld signals arrived %d\n", wrong, size_of("sig"), ticks > 0);
  return 0;
}
