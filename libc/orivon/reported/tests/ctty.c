// build: fork
// covers: f:setsid f:open f:openat f:fopen f:posix_openpt f:ptsname f:tcgetsid
// A session leader with no controlling terminal gets the pseudo terminal it opens, however it is opened, unless O_NOCTTY is said; nobody else does.
// What xterm, script and sshpass do: open the slave in the child, then /dev/tty.
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

extern char **environ;
static char name[64];
static int master;
enum { OPEN, NOCTTY, NO_LEADER, STREAM, BY_FOLDER, RELATIVE, BY_LINK, SECOND, WAYS };
static const char *ways[] = { "open", "open with O_NOCTTY", "open, no session leader", "fopen", "openat in /dev/pts", "from the folder /dev/pts", "by a symbolic link", "a second terminal" };

static void look(int fd) {
  int tty = open("/dev/tty", O_RDWR);
  if (tty < 0) { printf("  /dev/tty: %s\n", errno == ENXIO ? "ENXIO" : strerror(errno)); return; }
  printf("  /dev/tty opens, its session is %s, foreground %s\n", tcgetsid(fd) == getsid(0) ? "ours" : "another", tcgetpgrp(tty) == getpgrp() ? "ours" : "another");
  write(tty, "typed out\n", 10);
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (argc > 1) { look(0); return 0; }
  symlink("/dev/pts", "terminals");
  for (int way = 0; way < WAYS; way++) {
    master = posix_openpt(O_RDWR | O_NOCTTY);
    grantpt(master); unlockpt(master);
    strcpy(name, ptsname(master));
    printf("%s\n", ways[way]);
    pid_t child = fork();
    if (child == 0) {
      char text[128];
      int fd = -1, other;
      if (way == NO_LEADER) { setsid(); if (fork()) { wait(0); _exit(0); } }
      else setsid();
      switch (way) {
        case NOCTTY: fd = open(name, O_RDWR | O_NOCTTY); break;
        case STREAM: fd = fileno(fopen(name, "r+")); break;
        case BY_FOLDER: fd = openat(open("/dev/pts", O_RDONLY | O_DIRECTORY), strrchr(name, '/') + 1, O_RDWR); break;
        case RELATIVE: chdir("/dev/pts"); fd = open(strrchr(name, '/') + 1, O_RDWR); break;
        case BY_LINK: snprintf(text, sizeof text, "terminals/%s", strrchr(name, '/') + 1); fd = open(text, O_RDWR); break;
        case SECOND:
          fd = open(name, O_RDWR);
          other = posix_openpt(O_RDWR | O_NOCTTY); grantpt(other); unlockpt(other);
          printf("  the second is %s\n", tcgetsid(open(ptsname(other), O_RDWR)) < 0 ? "nobody's" : "ours");
          break;
        default: fd = open(name, O_RDWR);
      }
      if (fd < 0) printf("  not opened: %s\n", strerror(errno));
      look(fd);
      _exit(0);
    }
    waitpid(child, 0, 0);
    char out[64] = "";
    fcntl(master, F_SETFL, O_NONBLOCK);
    int n = read(master, out, sizeof out);
    printf("  the master reads %d\n", n);
    close(master);
  }
  /* A new session made by posix_spawn, whose actions open the terminal. */
  printf("posix_spawn\n");
  master = posix_openpt(O_RDWR | O_NOCTTY);
  grantpt(master); unlockpt(master);
  posix_spawnattr_t attr; posix_spawnattr_init(&attr); posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID);
  posix_spawn_file_actions_t actions; posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, 0, ptsname(master), O_RDWR, 0);
  char *again[] = { argv[0], "look", 0 };
  pid_t p;
  int err = posix_spawn(&p, "/proc/self/exe", &actions, &attr, again, environ);
  waitpid(p, 0, 0);
  printf("  %d\n", err);
  return 0;
}
