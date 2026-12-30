// A program file that a descriptor has open for writing is not run, and one that runs is not opened to be written: ETXTBSY.
// build: fork
// covers: f:execv f:open f:truncate
#include "common.h"

static void starts(const char *what, const char *path) {
  char *a[] = {"x", "again", 0};
  fflush(stdout);
  pid_t p = fork();
  if (p == 0) { execv(path, a); printf("exec: -1 %s\n", en(errno)); fflush(stdout); _exit(99); }
  await(what, p);
}

static void opens(const char *what, const char *path, int flags) {
  int fd = open(path, flags, 0755);
  printf("%s: %s\n", what, fd < 0 ? en(errno) : "ok");
  if (fd >= 0) close(fd);
}

int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "stay")) { char c; write(4, "r", 1); read(3, &c, 1); return 5; }
  if (argc > 1) { printf("child ran\n"); return 7; }
  if (copyself("busy", 0755)) return 1;
  int w = open("busy", O_WRONLY);
  starts("while open to be written", "./busy");
  close(w);
  w = open("busy", O_RDWR);
  starts("while open for both", "./busy");
  close(w);
  w = open("busy", O_RDONLY);
  starts("while open to be read", "./busy");
  close(w);
  link("busy", "other");
  w = open("other", O_WRONLY);
  starts("while its other name is open", "./busy");
  close(w);
  starts("after close", "./busy");

  int s = open("script", O_CREAT | O_WRONLY, 0755);
  write(s, "#!./busy\n", 9);
  starts("a script that is open", "./script");
  close(s);
  w = open("busy", O_WRONLY);
  starts("a script whose interpreter is open", "./script");
  close(w);

  int in[2], up[2];
  pipe(in); pipe(up);
  fflush(stdout);
  pid_t p = fork();
  if (p == 0) {
    dup2(in[0], 13); dup2(up[1], 14); close(in[1]); dup2(13, 3); dup2(14, 4);
    execl("./busy", "x", "stay", (char *)0);
    _exit(99);
  }
  char c;
  read(up[0], &c, 1);
  opens("running, O_WRONLY", "busy", O_WRONLY);
  opens("running, O_RDWR", "busy", O_RDWR);
  opens("running, O_CREAT|O_TRUNC", "busy", O_WRONLY | O_CREAT | O_TRUNC);
  opens("running, O_CREAT|O_EXCL", "busy", O_WRONLY | O_CREAT | O_EXCL);
  opens("running, by its other name", "other", O_WRONLY);
  opens("running, O_RDONLY", "busy", O_RDONLY);
  printf("truncate: %s\n", truncate("busy", 3) ? en(errno) : "ok");
  printf("rename: %s\n", rename("busy", "moved") ? en(errno) : "ok");
  opens("renamed, O_WRONLY", "moved", O_WRONLY);
  printf("unlink: %s\n", unlink("moved") ? en(errno) : "ok");
  opens("a new file of the name", "busy", O_WRONLY | O_CREAT);
  write(in[1], "x", 1);
  await("the one that ran", p);
  opens("over, O_WRONLY", "other", O_WRONLY);
  errno = 0;
  int r = truncate("other", 3);
  struct stat st; stat("other", &st);
  printf("over, truncate: %d %s size %d\n", r, en(errno), (int)st.st_size);
  return 0;
}
