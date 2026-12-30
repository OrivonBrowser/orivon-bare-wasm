// build: fork
// flags: -pthread
// A program started with the arena that also names what shares goes on past its first thread as it is.
// covers: f:ftruncate f:pthread_create f:pthread_join f:sem_post f:sem_wait
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
__attribute__((export_name("__orivon_shared_always"))) void __orivon_shared_always(void) {}
static int *m; static volatile int stop;
static void *work(void *arg) { while (!stop) usleep(1000); m[1] = 2; return arg; }
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  static int kept[1000];
  for (int i = 0; i < 1000; i++) kept[i] = i;
  pthread_t t; SAY(pthread_create(&t, NULL, work, NULL));
  shm_unlink("/named-always"); sem_unlink("/named-always");
  int fd = shm_open("/named-always", O_CREAT | O_RDWR, 0600);
  SAY(fd >= 0); SAY(ftruncate(fd, 4096));
  m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  SAY(m != MAP_FAILED);
  sem_t *s = sem_open("/named-always", O_CREAT, 0600, 0);
  SAY(s != SEM_FAILED);
  pid_t child = fork();
  if (child == 0) { m[0] = 7; sem_post(s); _exit(0); }
  SAY(sem_wait(s)); SAY(m[0]); waitpid(child, NULL, 0);
  stop = 1; pthread_join(t, NULL); SAY(m[1]); SAY(kept[999]);
  shm_unlink("/named-always"); sem_unlink("/named-always");
  return 0;
}
