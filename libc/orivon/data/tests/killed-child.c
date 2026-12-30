// build: fork
// covers: f:kill f:waitpid
// After waitpid says a killed child is gone, nothing that child asked for may still happen.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static char buf[65536];
static void look (char *out, int n) { struct stat s; int e = stat("late-j", &s); int f = open("late-w", O_RDONLY); char c = '-'; off_t size = 0; if (f >= 0) { size = lseek(f, 0, SEEK_END); pread(f, &c, 1, 0); close(f); } snprintf(out, n, "j=%s size=%lld w=%lld/%d", e ? "gone" : "there", e ? 0LL : (long long)s.st_size, (long long)size, c); }
int main (void) {
  alarm(120); setvbuf(stdout, 0, _IOLBF, 0); int late = 0, open_no = 0;
  for (int r = 0; r < 60; r++) {
    int p[2]; pipe(p); unlink("late-j"); unlink("late-w");
    pid_t child = fork();
    if (!child) {
      int w = open("late-w", O_CREAT | O_RDWR, 0600);
      for (int i = 1; ; i++) {
        memset(buf, i % 100, sizeof buf); pwrite(w, buf, sizeof buf, 0); pwrite(w, buf, sizeof buf, sizeof buf * (i % 8)); fsync(w);
        int f = open("late-j", O_CREAT | O_RDWR, 0600); if (f < 0) _exit(3); write(f, buf, 512 + i % 7); close(f); if (unlink("late-j")) _exit(4);
        if (i == 3) write(p[1], "x", 1);
      }
    }
    char x; read(p[0], &x, 1); usleep((r * 331) % 3000); kill(child, SIGKILL); int st; waitpid(child, &st, 0);
    char a[80], b[80]; look(a, sizeof a);
    int there = !strncmp(a, "j=there", 7); if (there) { int f = open("late-j", O_RDONLY); if (f < 0) open_no++; else close(f); }
    usleep(30000); look(b, sizeof b);
    if (strcmp(a, b)) { if (late++ < 5) printf("round %d: at waitpid %s, 30 ms later %s\n", r, a, b); }
    close(p[0]); close(p[1]);
  }
  printf("changed after waitpid: %d of 60; there but not openable: %d\n", late, open_no);
  return late || open_no;
}
