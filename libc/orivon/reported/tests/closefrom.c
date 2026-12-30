// build: fork
// covers: f:fork f:pipe
// What GLib does in a child between fork and exec: everything above the standard streams is closed (close_range, closefrom, a walk of
// /proc/self/fd, a close of each number), and the child goes on: it opens files, forks, starts programs and ends as it says.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

/* As GLib, Go and systemd declare what the call answers. */
struct entry { unsigned long long d_ino; long long d_off; unsigned short d_reclen; unsigned char d_type; char d_name[]; };

static int is_open(int fd) { return fcntl(fd, F_GETFD) >= 0; }
static int walk(int low) {
  char b[4096];
  int d = open("/proc/self/fd", O_RDONLY | O_DIRECTORY), n = 0;
  if (d < 0) return -1;
  for (long got; (got = syscall(SYS_getdents64, d, b, sizeof b)) > 0;)
    for (long at = 0; at < got;) {
      struct entry *e = (void *)(b + at);
      at += e->d_reclen;
      int fd = atoi(e->d_name);
      if (e->d_name[0] != '.' && fd >= low && fd != d) { close(fd); n++; }
    }
  close(d);
  return n;
}
static void closes(int way, int low) {
  if (way == 0) close_range(low, ~0u, 0);
  else if (way == 1) closefrom(low);
  else if (way == 2) walk(low);
  else for (int i = low; i < 1024; i++) close(i);
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  signal(SIGPIPE, SIG_IGN);
  const char *names[] = { "close_range", "closefrom", "a walk of /proc/self/fd", "close of each" };
  for (int way = 0; way < 4; way++) {
    int p[2], q[2], s;
    pipe(p); pipe(q);
    pid_t pid = fork();
    if (pid == 0) {
      dup2(p[1], 1);
      closes(way, 3);
      printf("  closed %d %d %d %d\n", !is_open(p[0]), !is_open(p[1]), !is_open(q[0]), !is_open(q[1]));
      struct stat st;
      printf("  stat . %d, / %d\n", stat(".", &st), stat("/", &st));
      int f = open("made", O_CREAT | O_RDWR | O_TRUNC, 0644);
      printf("  open gives %d, write %d\n", f, (int)write(f, "x", 1));
      mkdir("deep", 0755);
      printf("  chdir %d\n", chdir("deep"));
      printf("  from there %d\n", access("../made", F_OK));
      int inner = fork();
      if (inner == 0) _exit(5);
      waitpid(inner, &s, 0);
      printf("  a child's child %d\n", WEXITSTATUS(s));
      fflush(stdout);
      printf("  a shell %d\n", WEXITSTATUS(system("echo '  said by a shell'; test -f ../made && exit 6")));
      fflush(stdout);
      if (way & 1) execlp("sh", "sh", "-c", "echo '  exec'; exit 7", (char *)0);
      _exit(7);
    }
    close(p[1]);
    printf("%s\n", names[way]);
    char b[512];
    for (int n; (n = read(p[0], b, sizeof b)) > 0;) fwrite(b, 1, n, stdout);
    waitpid(pid, &s, 0);
    printf("  ended with %d\n", WIFEXITED(s) ? WEXITSTATUS(s) : -WTERMSIG(s));
    close(p[0]); close(q[0]); close(q[1]);
  }
  /* The program itself, and one it starts without its standard streams. */
  closes(0, 3);
  int f = open("made", O_RDONLY);
  printf("the program itself: open %d\n", f);
  pid_t pid = fork();
  int s;
  if (pid == 0) { closefrom(0); int n = open("made", O_RDONLY); _exit(n == 0 ? 3 : 4); }
  waitpid(pid, &s, 0);
  printf("a child without any: %d\n", WEXITSTATUS(s));
  return 0;
}
