// build: fork
// covers: f:fork f:madvise f:mincore f:mprotect f:msync f:munmap f:pthread_barrier_init f:pthread_barrierattr_setpshared
// covers: f:pthread_condattr_setpshared f:pthread_mutex_init f:pthread_mutexattr_setpshared f:pthread_rwlockattr_setpshared f:sem_init f:wait
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
struct all { atomic_int counter; int plain; sem_t go, done; pthread_mutex_t lock; pthread_cond_t ready; pthread_rwlock_t rw; pthread_barrier_t barrier; int flag; char text[64]; };
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  static int ordinary = 1;
  struct all *s = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  SAY(s != MAP_FAILED);
  int *private = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  SAY(private != MAP_FAILED);
  pthread_mutexattr_t ma; pthread_mutexattr_init(&ma);
  SAY(pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_SHARED));
  SAY(pthread_mutex_init(&s->lock, &ma));
  pthread_condattr_t ca; pthread_condattr_init(&ca);
  SAY(pthread_condattr_setpshared(&ca, PTHREAD_PROCESS_SHARED));
  pthread_cond_init(&s->ready, &ca);
  pthread_rwlockattr_t ra; pthread_rwlockattr_init(&ra);
  SAY(pthread_rwlockattr_setpshared(&ra, PTHREAD_PROCESS_SHARED));
  pthread_rwlock_init(&s->rw, &ra);
  pthread_barrierattr_t ba; pthread_barrierattr_init(&ba);
  SAY(pthread_barrierattr_setpshared(&ba, PTHREAD_PROCESS_SHARED));
  SAY(pthread_barrier_init(&s->barrier, &ba, 4));
  SAY(sem_init(&s->go, 1, 0)); SAY(sem_init(&s->done, 1, 0));
  for (int i = 0; i < 3; i++) {
    if (fork() == 0) {
      ordinary = 2; private[0] = 2;
      sem_wait(&s->go);
      pthread_barrier_wait(&s->barrier);
      for (int k = 0; k < 20000; k++) {
        atomic_fetch_add(&s->counter, 1);
        pthread_mutex_lock(&s->lock); s->plain++; pthread_mutex_unlock(&s->lock);
      }
      pthread_mutex_lock(&s->lock);
      while (!s->flag) pthread_cond_wait(&s->ready, &s->lock);
      pthread_mutex_unlock(&s->lock);
      pthread_rwlock_rdlock(&s->rw); pthread_rwlock_unlock(&s->rw);
      sem_post(&s->done);
      _exit(0);
    }
  }
  pthread_rwlock_wrlock(&s->rw);
  for (int i = 0; i < 3; i++) sem_post(&s->go);
  pthread_barrier_wait(&s->barrier);
  usleep(50000);
  pthread_mutex_lock(&s->lock); s->flag = 1; pthread_cond_broadcast(&s->ready); pthread_mutex_unlock(&s->lock);
  pthread_rwlock_unlock(&s->rw);
  for (int i = 0; i < 3; i++) sem_wait(&s->done);
  while (wait(NULL) > 0) {}
  SAY(atomic_load(&s->counter)); SAY(s->plain); SAY(ordinary); SAY(private[0]);
  if (fork() == 0) { strcpy(s->text, "written by a child"); fork() == 0 ? (strcat(s->text, " and its child"), _exit(0)) : (void)wait(NULL); _exit(0); }
  wait(NULL);
  printf("%s\n", s->text);
  SAY(madvise(s, sizeof *s, MADV_NORMAL));
  unsigned char in[1]; SAY(mincore(s, 4096, in)); SAY(in[0] & 1);
  SAY(mprotect(s, 4096, PROT_READ | PROT_WRITE));
  SAY(msync(s, 4096, MS_SYNC));
  SAY(munmap(s, sizeof *s));
  char *big = mmap(NULL, 3 << 20, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  big[(3 << 20) - 1] = 7;
  char *bigger = mremap(big, 3 << 20, 5 << 20, MREMAP_MAYMOVE);
  SAY(bigger != MAP_FAILED); SAY(bigger[(3 << 20) - 1]);
  SAY(munmap(bigger, 5 << 20));
  return 0;
}
