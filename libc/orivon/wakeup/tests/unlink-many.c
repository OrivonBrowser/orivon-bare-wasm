// build: eh
// limit: 200
// Thousands of files are removed one by one: a removal costs about what making the file did, or a program that drops
// them sits for minutes with every process asleep. One is held against the other, so that a slow or busy computer slows
// both alike; the limit only ends a program that hangs.
// covers: f:close f:unlink
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static double seconds(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec / 1e9;
}

int main(void) {
  char name[32];
  int made = 0, gone = 0;
  mkdir("many", 0700);
  double began = seconds();
  for (int i = 0; i < 4000; i++) {
    snprintf(name, sizeof name, "many/%d", i);
    int fd = open(name, O_CREAT | O_WRONLY, 0600);
    if (fd >= 0) { made++; close(fd); }
  }
  double making = seconds() - began;
  double start = seconds();
  for (int i = 0; i < 4000; i++) {
    snprintf(name, sizeof name, "many/%d", i);
    if (!unlink(name)) gone++;
  }
  double removing = seconds() - start;
  printf("made %d, removed %d\n", made, gone);
  printf("removing costs about what making did: %d\n", removing < 4 * making + 1);
  return rmdir("many") != 0;
}
