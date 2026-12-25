// Starts a program with one end of a socket pair as its descriptor 3, as a host does, and talks to it:
//   ipc-host.wasm <program.wasm> [args]
// It writes `ping`, prints what comes back, closes its end, and prints what else comes until the program closes its own.
#define _GNU_SOURCE
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void
check(int failed, const char *what) {
  if (!failed) return;
  fprintf(stderr, "ipc-host: %s: %s\n", what, strerror(errno));
  exit(70);
}

int
main(int argc, char *argv[]) {
  int pair[2];
  check(argc < 2, "no program named");
  check(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0, "socketpair");

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, pair[1], 3);
  if (pair[0] != 3) posix_spawn_file_actions_addclose(&actions, pair[0]);
  if (pair[1] != 3) posix_spawn_file_actions_addclose(&actions, pair[1]);

  pid_t pid;
  errno = posix_spawn(&pid, argv[1], &actions, NULL, argv + 1, environ);
  check(errno != 0, "posix_spawn");
  close(pair[1]);

  check(write(pair[0], "ping", 4) != 4, "write");

  char buffer[4096];
  ssize_t length;
  while ((length = read(pair[0], buffer, sizeof(buffer))) > 0) {
    printf("from the program: %.*s\n", (int) length, buffer);
    fflush(stdout);
    shutdown(pair[0], SHUT_WR);
  }
  check(length < 0, "read");

  int status;
  check(waitpid(pid, &status, 0) != pid, "waitpid");
  printf("the program ended with %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
  return 0;
}
