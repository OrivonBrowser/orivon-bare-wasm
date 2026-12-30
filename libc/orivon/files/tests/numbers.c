// build: fork
// A program's own descriptors start at 3: the folders its paths are resolved from are not among them.
// covers: f:close f:dirfd f:fork f:fstat f:posix_spawn f:read f:stat
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void open_first(const char *what) {
  int fd = open("here", O_RDONLY);
  printf("%s: opens at %d\n", what, fd);
  if (fd >= 0) close(fd);
}

static void listed(void) {
  DIR *d = opendir("/proc/self/fd");
  if (!d) { printf("no /proc/self/fd\n"); return; }
  char seen[64] = {0};
  struct dirent *e;
  while ((e = readdir(d))) {
    int fd = atoi(e->d_name);
    if (e->d_name[0] != '.' && fd < 64 && fd != dirfd(d)) seen[fd] = 1;
  }
  closedir(d);
  printf("listed:");
  for (int i = 0; i < 64; i++) if (seen[i]) printf(" %d", i);
  printf("\n");
}

static void show(void) {
  struct stat st;
  for (int fd = 3; fd < 7; fd++) {
    if (fstat(fd, &st)) printf("%d: closed %d\n", fd, errno == EBADF);
    else printf("%d: %s\n", fd, S_ISSOCK(st.st_mode) ? "socket" : S_ISDIR(st.st_mode) ? "folder" : "other");
  }
}

static int child(const char *how) {
  printf("%s\n", how);
  show();
  char got[8] = {0};
  if (read(3, got, sizeof got - 1) > 0) printf("read %s\n", got);
  open_first("child");
  return 0;
}

static void wait_for(pid_t pid) {
  int status;
  waitpid(pid, &status, 0);
  printf("child ended %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IONBF, 0);
  for (int fd = 3; fd < 64; fd++) if (argc == 1) close(fd);
  if (argc > 1) return child(argv[1]);
  close(open("here", O_WRONLY | O_CREAT, 0600));

  printf("before any open\n");
  show();
  printf("close 3: %d %d\n", close(3), errno == EBADF);
  printf("dup of 3: %d %d\n", dup(3), errno == EBADF);
  open_first("parent");
  listed();

  for (int fd = 3; fd < 1024; fd++) close(fd);
  open_first("after closing 3 to 1023");
  closefrom(3);
  open_first("after closefrom");
  struct stat st;
  printf("paths: %d %d\n", stat("here", &st), stat("/", &st));

  struct rlimit limit;
  getrlimit(RLIMIT_NOFILE, &limit);
  rlim_t before = limit.rlim_cur;
  limit.rlim_cur = 8;
  setrlimit(RLIMIT_NOFILE, &limit);
  int count = 0;
  while (open("here", O_RDONLY) >= 0) count++;
  printf("under a limit of 8: %d more, EMFILE %d\n", count, errno == EMFILE);
  closefrom(3);
  limit.rlim_cur = before;
  setrlimit(RLIMIT_NOFILE, &limit);

  printf("own file on 3\n");
  int fd = open("here", O_RDONLY);
  printf("at %d, path %d\n", fd, stat("here", &st));
  dup2(1, 5);
  printf("dup2 onto 5, path %d\n", stat("/", &st));
  close(5);
  close(fd);
  show();

  int pair[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  printf("pair at %d %d\n", pair[0], pair[1]);
  dup2(pair[1], 10);
  close(pair[1]);
  dup2(pair[0], 3);
  for (int i = 0; i < 3; i++) {
    write(10, "hello", 5);
    pid_t pid;
    char *args[] = {argv[0], i == 0 ? "fork" : i == 1 ? "exec" : "spawn", 0};
    if (i == 2) {
      posix_spawn_file_actions_t actions;
      posix_spawn_file_actions_init(&actions);
      posix_spawn_file_actions_addclose(&actions, 10);
      if (posix_spawn(&pid, "/proc/self/exe", &actions, 0, args, environ)) printf("spawn failed\n");
    } else if ((pid = fork()) == 0) {
      close(10);
      if (i == 0) _exit(child("fork"));
      execv("/proc/self/exe", args);
      _exit(127);
    }
    wait_for(pid);
  }
  unlink("here");
  return 0;
}
