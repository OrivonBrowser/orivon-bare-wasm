// build: fork
// A signal sent to a forked child that has done nothing but wait for it: pause makes no call of its own.
// covers: f:fgets f:fork
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t seen;
static void taken(int signal) { seen = signal; }

static char state_of(pid_t pid) {
  char path[64], line[256] = "";
  snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
  FILE *file = fopen(path, "r");
  if (!file) return '?';
  if (!fgets(line, sizeof line, file)) line[0] = 0;
  fclose(file);
  char *end = strrchr(line, ')');
  return end ? end[2] : '?';
}

// A child that sleeps again after a signal has run its handler: a parent that waits for that sleep sees what it did.
static void answered_before_it_sleeps(void) {
  pid_t children[8];
  int told[2];
  pipe(told);
  fcntl(told[0], F_SETFL, O_NONBLOCK);
  signal(SIGUSR2, taken);
  for (int i = 0; i < 8; i++) {
    if (!(children[i] = fork())) {
      pause();
      write(told[1], "x", 1);
      pause();
      _exit(0);
    }
  }
  int answers = 0;
  for (int round = 0; round < 2; round++) {
    for (int i = 0; i < 8; i++)
      while (state_of(children[i]) != 'S') usleep(1000);
    char byte;
    while (read(told[0], &byte, 1) == 1) answers++;
    if (round == 0)
      for (int i = 0; i < 8; i++) kill(children[i], SIGUSR2);
  }
  printf("answered before sleeping again: %d\n", answers);
  for (int i = 0; i < 8; i++) kill(children[i], SIGUSR2);
  for (int i = 0; i < 8; i++) waitpid(children[i], NULL, 0);
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  signal(SIGUSR1, taken);
  signal(SIGTERM, taken);
  int sent[] = {SIGUSR1, SIGTERM};
  for (int i = 0; i < 2; i++) {
    pid_t child = fork();
    if (!child) {
      while (!seen) pause();
      _exit(seen == sent[i] ? 3 : 4);
    }
    usleep(300000);
    kill(child, sent[i]);
    int status = 0;
    waitpid(child, &status, 0);
    printf("child of %d: exited %d, code %d\n", sent[i], WIFEXITED(status) != 0, WEXITSTATUS(status));
  }
  answered_before_it_sleeps();
  return 0;
}
