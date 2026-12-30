// On a terminal, a prompt with no newline is on the screen before the program waits for the answer: fgets, scanf and getchar.
// build: fork
// covers: f:printf f:fgets f:scanf b:63
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <poll.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char seen[4096];
static size_t have;

/* Reads the terminal until `want` is on it; 0 when it does not come in ten seconds. */
static int shows(int m, const char *want) {
  while (!strstr(seen, want)) {
    struct pollfd p = {m, POLLIN, 0};
    if (poll(&p, 1, 10000) <= 0) return 0;
    ssize_t n = read(m, seen + have, sizeof seen - 1 - have);
    if (n <= 0) return 0;
    have += n;
    seen[have] = 0;
  }
  return 1;
}

int main(void) {
  int m;
  pid_t c = forkpty(&m, NULL, NULL, NULL);
  if (c < 0) return 1;
  if (!c) {
    char name[32] = "";
    int age = 0;
    printf("name? ");
    if (!fgets(name, sizeof name, stdin)) _exit(2);
    printf("age? ");
    if (scanf("%d", &age) != 1) _exit(3);
    getchar();
    printf("key? ");
    int k = getchar();
    printf("got %d %c %s", age, k, name);
    fflush(stdout);
    _exit(0);
  }
  printf("fgets prompt %d\n", shows(m, "name? "));
  write(m, "bob\n", 4);
  printf("scanf prompt %d\n", shows(m, "age? "));
  write(m, "41\n", 3);
  printf("getchar prompt %d\n", shows(m, "key? "));
  write(m, "y\n", 2);
  printf("answer %d\n", shows(m, "got 41 y bob"));
  kill(c, SIGKILL);
  waitpid(c, NULL, 0);
  return 0;
}
