// A first shared mapping made while other threads run is shared or it fails: never a mapping of the program's own, which
// a child or the file's other readers would not see.
// build: fork
// flags: -pthread
// covers: f:mmap
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
static volatile int stop;
static void *work(void *arg) { while (!stop) usleep(1000); return arg; }

// A child writes through the mapping: the parent sees it, or there is no mapping at all.
static int shared_or_refused(void *at) {
  if (at == MAP_FAILED) return 1;
  volatile int *word = at;
  pid_t child = fork();
  if (child == 0) { *word = 7; _exit(0); }
  waitpid(child, NULL, 0);
  return child > 0 && *word == 7;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create(&t, NULL, work, NULL);
  printf("anonymous %d\n", shared_or_refused(mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0)));
  int fd = open("data", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(fd, 4096);
  printf("file %d\n", shared_or_refused(mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0)));
  int object = memfd_create("object", 0);
  ftruncate(object, 4096);
  printf("object %d\n", shared_or_refused(mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, object, 0)));
  // Reading a file's own bytes through a shared mapping works whatever the program is.
  write(fd, "text", 4);
  char *read_only = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0);
  printf("read-only %d %.4s\n", read_only != MAP_FAILED, read_only);
  stop = 1;
  pthread_join(t, NULL);
  unlink("data");
  return 0;
}
