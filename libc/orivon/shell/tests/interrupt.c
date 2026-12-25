// build: fork
// ^C at an interactive sh ends the command it waits for, and the shell goes on.
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int master;
static char seen[8192];
static size_t length;

static int until(const char *text) {
  while (!strstr(seen, text)) {
    ssize_t got = read(master, seen + length, sizeof seen - 1 - length);
    if (got <= 0) return 0;
    length += got, seen[length] = 0;
  }
  return 1;
}

static void type(const char *text) { write(master, text, strlen(text)); }

int main(void) {
  pid_t child = forkpty(&master, 0, 0, 0);
  if (child == 0) {
    execl("/bin/sh", "-sh", "-i", (char *)0);
    _exit(127);
  }
  type("echo re\"\"ady\n");
  printf("started: %d\n", until("ready"));
  type("sleep 30\n");
  sleep(2);
  type("\003");
  sleep(1);
  type("echo aft\"\"er $?\n");
  printf("after ^C: %d\n", until("after 130"));
  type("exit 3\n");
  while (read(master, seen, sizeof seen) > 0) {}
  int status = 0;
  waitpid(child, &status, 0);
  printf("exit %d\n", WEXITSTATUS(status));
  return 0;
}
