// A round that does not come back is the fault these programs look for: a watcher process reads the count in shared memory
// and, when it stands still for long, says where and ends everything.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define STILL_SECONDS 8

static volatile unsigned long *progress;

static void napping(long ns) {
  struct timespec t = { ns / 1000000000, ns % 1000000000 };
  while (nanosleep(&t, &t)) {}
}

static void *shared(size_t size) {
  void *p = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED) { perror("mmap"); exit(2); }
  return p;
}

// Runs `body` in a child and watches it. Answers in the parent only.
static int watched(const char *name, int (*body)(long), long rounds) {
  progress = shared(sizeof *progress);
  fflush(stdout);
  pid_t child = fork();
  if (!child) { setpgid(0, 0); exit(body(rounds)); }
  setpgid(child, child);
  unsigned long seen = 0;
  int still = 0, status;
  for (;;) {
    if (waitpid(child, &status, WNOHANG) == child) break;
    napping(50000000);
    if (*progress != seen) { seen = *progress; still = 0; continue; }
    if (++still > STILL_SECONDS * 20) {
      printf("%s: STALL after round %lu\n", name, seen);
      fflush(stdout);
      kill(-child, SIGKILL);
      waitpid(child, &status, 0);
      return 1;
    }
  }
  int ok = WIFEXITED(status) && !WEXITSTATUS(status);
  printf("%s: %s\n", name, ok ? "every round came back" : "failed");
  return !ok;
}

static long rounds_of(int argc, char **argv, long usual) { return argc > 1 ? atol(argv[1]) : usual; }
