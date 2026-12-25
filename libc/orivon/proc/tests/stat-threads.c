// The state /proc gives a process is its first thread's; each thread has its own under task.
// build: eh
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

static volatile int stop, tid;
static int ends[2];

static char state(const char *path) {
  char buf[512] = { 0 };
  FILE *f = fopen(path, "r");
  if (!f) return '?';
  fread(buf, 1, sizeof buf - 1, f);
  fclose(f);
  char *at = strrchr(buf, ')');
  return at ? at[2] : '?';
}

static char word(void) {
  char line[256], found = '?';
  FILE *f = fopen("/proc/self/status", "r");
  while (f && fgets(line, sizeof line, f))
    if (!strncmp(line, "State:", 6)) found = line[7];
  if (f) fclose(f);
  return found;
}

static void *spins(void *unused) {
  tid = syscall(SYS_gettid);
  usleep(200000);
  char path[64];
  snprintf(path, sizeof path, "/proc/%d/stat", getpid());
  printf("the process %c, its status %c\n", state(path), word());
  snprintf(path, sizeof path, "/proc/self/task/%d/stat", getpid());
  printf("the first thread %c\n", state(path));
  snprintf(path, sizeof path, "/proc/self/task/%d/stat", tid);
  printf("this thread %c\n", state(path));
  stop = 1;
  write(ends[1], "x", 1);
  return 0;
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  pipe(ends);
  pthread_t thread;
  pthread_create(&thread, 0, spins, 0);
  char byte;
  read(ends[0], &byte, 1);
  pthread_join(thread, 0);
  printf("running, the process %c\n", state("/proc/self/stat"));
  return 0;
}
