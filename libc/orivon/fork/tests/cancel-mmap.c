// build: eh
// mmap is no cancellation point: a thread with a cancellation pending gets its mapping, ends at the next point, and the
// other threads go on mapping. msync is one.
// covers: f:munmap f:write
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static int fd;
static const char *volatile reached;

static void *mapper(void *arg) {
  pthread_cancel(pthread_self());
  char *p = mmap(0, 8192, PROT_READ, MAP_PRIVATE, fd, 0);
  reached = p != MAP_FAILED && p[0] == 'a' ? "mmap returned the file" : "mmap failed";
  if (arg) {
    munmap(p, 8192);
    reached = "munmap returned";
  }
  pthread_testcancel();
  reached = "not cancelled";
  return 0;
}

static void *syncer(void *arg) {
  char *p = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  p[1] = 'b';
  pthread_cancel(pthread_self());
  reached = "before msync";
  msync(p, 8192, MS_SYNC);
  reached = "msync returned";
  return 0;
}

static void one(const char *name, void *(*run)(void *), void *arg) {
  pthread_t t;
  void *result;
  pthread_create(&t, 0, run, arg);
  pthread_join(t, &result);
  printf("%s: %s, %s\n", name, reached, result == PTHREAD_CANCELED ? "cancelled" : "returned");
  alarm(5);
  void *p = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  printf("%s: mapping after it %s\n", name, p != MAP_FAILED && !munmap(p, 65536) ? "works" : "fails");
  p = mmap(0, 8192, PROT_READ, MAP_PRIVATE, fd, 0);
  printf("%s: mapping the file after it %s\n", name, p != MAP_FAILED && !munmap(p, 8192) ? "works" : "fails");
  alarm(0);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  char page[8192];
  memset(page, 'a', sizeof page);
  fd = open("cancel-mmap.data", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd < 0 || write(fd, page, sizeof page) != sizeof page) return 1;
  one("mmap", mapper, 0);
  one("munmap", mapper, (void *)1);
  one("msync", syncer, 0);
  unlink("cancel-mmap.data");
  return 0;
}
