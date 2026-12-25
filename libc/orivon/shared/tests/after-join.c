// build: fork
// A program whose other threads have been joined is alone, as on Linux: its first shared mapping is shared at once.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static void *nothing(void *unused) { return unused; }

static int alone_again(void) {
  pthread_t thread[3];
  for (int i = 0; i < 3; i++) pthread_create(&thread[i], 0, nothing, 0);
  for (int i = 0; i < 3; i++) pthread_join(thread[i], 0);
  int *shared = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t child = fork();
  if (!child) { *shared = 1; _exit(0); }
  waitpid(child, 0, 0);
  return *shared != 1;
}

int main(void) {
  int own = 0;
  for (int i = 0; i < 30; i++) {
    pid_t child = fork();
    if (!child) _exit(alone_again());
    int status = 0;
    waitpid(child, &status, 0);
    own += !WIFEXITED(status) || WEXITSTATUS(status) != 0;
  }
  printf("mappings the program kept to itself: %d\n", own);
  return 0;
}
