// A child made by fork while other threads change the environment has it to itself: it sets, finds and clears variables, and no lock
// another thread held as it was made keeps it waiting.
// build: fork
// covers: f:fork f:setenv f:clearenv
// linux: no, glibc's child waits for ever where another thread held the lock of the environment
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int over;
static void *churn(void *arg) {
  char name[16];
  for (int i = 0; !over; i++) {
    snprintf(name, sizeof name, "T%ld_%d", (long)arg, i % 20);
    setenv(name, i % 2 ? "one" : "another value", 1);
    if (i % 3 == 0) unsetenv(name);
  }
  return 0;
}

int main(void) {
  setenv("KEEP", "kept", 1);
  pthread_t busy[2];
  for (long id = 0; id < 2; id++) pthread_create(&busy[id], 0, churn, (void *)id);
  int bad = 0;
  for (int i = 0; i < 30; i++) {
    pid_t pid = fork();
    if (pid == 0) {
      char *keep = getenv("KEEP");
      if (!keep || strcmp(keep, "kept")) _exit(1);
      if (setenv("CHILD", "1", 1) || strcmp(getenv("CHILD"), "1")) _exit(2);
      _exit(clearenv() || getenv("KEEP") ? 3 : 0);
    }
    int status;
    if (waitpid(pid, &status, 0) != pid || status) bad++;
  }
  over = 1;
  for (int id = 0; id < 2; id++) pthread_join(busy[id], 0);
  printf("children: bad %d, KEEP=%s\n", bad, getenv("KEEP"));
  return 0;
}
