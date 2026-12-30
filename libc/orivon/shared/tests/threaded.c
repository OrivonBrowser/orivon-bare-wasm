// build: fork
// flags: -pthread
// covers: f:pthread_join
#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
static int *m; static volatile int stop;
static void *work(void *arg) { while (!stop) usleep(1000); m[1] = 2; return arg; }
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  SAY(m != MAP_FAILED);
  pthread_t t; pthread_create(&t, NULL, work, NULL);
  int *n = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  SAY(n != MAP_FAILED); n[0] = 3; stop = 1; pthread_join(t, NULL);
  SAY(n[0]); SAY(m[1]);
  return 0;
}
