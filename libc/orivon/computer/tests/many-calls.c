// A burst of calls that name a file, from many threads at once: none fails and none is held to a rate.
// covers: l:25
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int bad[16];
static void *work(void *a) {
  int me = (int)(long)a; char name[32], other[32]; snprintf(name, sizeof name, "f%d", me); snprintf(other, sizeof other, "g%d", me);
  for (int i = 0; i < 40; i++) {
    struct stat s; int fd = open(name, O_CREAT | O_RDWR, 0600);
    if (fd < 0 || write(fd, "x", 1) != 1 || close(fd)) bad[me]++;
    if (stat(name, &s) || s.st_size != 1) bad[me]++;
    if (rename(name, other) || access(other, R_OK) || unlink(other)) bad[me]++;
  }
  return 0;
}

int main(void) {
  struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
  pthread_t t[16]; for (int i = 0; i < 16; i++) pthread_create(&t[i], 0, work, (void *)(long)i);
  int total = 0; for (int i = 0; i < 16; i++) { pthread_join(t[i], 0); total += bad[i]; }
  clock_gettime(CLOCK_MONOTONIC, &b);
  // 4480 calls: a hundred a second would be 45 seconds.
  printf("failed %d, quicker than a hundred a second %d\n", total, b.tv_sec - a.tv_sec < 40);
  return 0;
}
